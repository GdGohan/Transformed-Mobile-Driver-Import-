#include "library.h"
#include "bank_reader.h"
#include <algorithm>
#include <cstring>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace sound
{
	namespace
	{
		struct File
		{
			const uint8_t* data = nullptr;
			size_t size = 0;

			// Maps a package into memory, for as long as the program runs. data stays null if it can't, or isn't one.
			explicit File(const std::string& path)
			{
				const int file = open(path.c_str(), O_RDONLY);
				if (file < 0)
				{
					return;
				}
				struct stat status;
				fstat(file, &status);
				size = size_t(status.st_size);
				void* const mapped = size > 32 ? mmap(nullptr, size, PROT_READ, MAP_PRIVATE, file, 0) : MAP_FAILED;
				close(file);
				if (mapped == MAP_FAILED)
				{
					return;
				}
				if (memcmp(mapped, "AKPK", 4))
				{
					munmap(mapped, size);
					return;
				}
				data = static_cast<const uint8_t*>(mapped);
			}

			uint32_t U32(size_t offset) const
			{
				uint32_t value = 0;
				if (offset + 4 <= size)
				{
					memcpy(&value, data + offset, 4);
				}
				return value;
			}
		};

		template <class Objects>
		auto Find(const Objects& objects, Id id) -> decltype(objects.begin()->second.get())
		{
			const auto found = objects.find(id);
			return found == objects.end() ? nullptr : found->second.get();
		}
	} // namespace

	// A package begins with three tables: the languages, the banks and the sounds. Each says first how much it has.
	struct Library::PackageTable
	{
		struct Entry
		{
			Id id, language;
			size_t offset, size;
		};

		const File& file;
		size_t offset;

		uint32_t Count() const { return file.U32(offset); }

		Entry At(uint32_t number) const // of the banks and the sounds
		{
			const size_t entry = offset + 4 + number * 20;
			const size_t blockSize = std::max(1u, file.U32(entry + 4));
			return {file.U32(entry), file.U32(entry + 16), file.U32(entry + 12) * blockSize, file.U32(entry + 8)};
		}
	};

	bool Library::AddPackage(const std::string& path)
	{
		const File file(path);
		if (!file.data)
		{
			return false;
		}
		const uint32_t headSize = file.U32(4);
		const uint32_t languagesSize = file.U32(12), banksSize = file.U32(16), mediaSize = file.U32(20);
		const bool hasFourthTable = languagesSize + banksSize + mediaSize + 16 < headSize; // (its size is also there)
		const PackageTable languageTable{file, hasFourthTable ? 28u : 24u};
		const PackageTable bankTable{file, languageTable.offset + languagesSize};
		const PackageTable mediaTable{file, bankTable.offset + banksSize};

		AddLanguages(languageTable);
		for (uint32_t i = 0, count = bankTable.Count(); i < count; ++i)
		{
			AddBank(bankTable, i);
		}
		for (uint32_t i = 0, count = mediaTable.Count(); i < count; ++i)
		{
			AddMedia(mediaTable, i);
		}
		madvise(const_cast<uint8_t*>(file.data), file.size, MADV_RANDOM); // from here on: a sound here, a sound there
		return true;
	}

	// The names are in letters of 8 or of 16 bits.
	void Library::AddLanguages(const PackageTable& table)
	{
		const uint32_t kMost = 64;
		const File& file = table.file;
		for (uint32_t i = 0, count = std::min(kMost, table.Count()); i < count; ++i)
		{
			const size_t entry = table.offset + 4 + i * 8;
			const size_t start = table.offset + file.U32(entry);
			std::string name;
			if (start + 2 < file.size && file.data[start + 1])
			{
				name = reinterpret_cast<const char*>(file.data) + start;
			}
			else
			{
				for (size_t at = start; at + 1 < file.size && file.data[at]; at += 2)
				{
					name += char(file.data[at]);
				}
			}
			languages[name] = file.U32(entry + 4);
		}
	}

	void Library::AddBank(const PackageTable& table, uint32_t number)
	{
		const PackageTable::Entry entry = table.At(number);
		if (entry.offset + entry.size > table.file.size)
		{
			++misreadObjects;
			return;
		}
		std::unique_ptr<Bank>& bank = banks[entry.id];
		if (bank)
		{
			return;
		}
		bank = std::make_unique<Bank>();
		bank->id = entry.id;
		bank->language = entry.language;
		bank->data = table.file.data + entry.offset;
		bank->size = entry.size;
		BankReader(*this, *bank).Read();
	}

	void Library::AddMedia(const PackageTable& table, uint32_t number)
	{
		const PackageTable::Entry entry = table.At(number);
		if (entry.offset + entry.size > table.file.size)
		{
			++misreadObjects;
			return;
		}
		packageMedia.insert({entry.id, {table.file.data + entry.offset, entry.size, nullptr, entry.language}});
	}

	void Library::Link()
	{
		for (auto& entry : nodes)
		{
			entry.second->parent = FindNode(entry.second->parentId);
		}
		for (auto& entry : buses)
		{
			entry.second->parent = FindBus(entry.second->parentId);
		}
	}

	Node* Library::FindNode(Id id) const
	{
		return Find(nodes, id);
	}

	Bus* Library::FindBus(Id id) const
	{
		return Find(buses, id);
	}

	Bus* Library::BusOf(const Node* node) const
	{
		while (node && !node->busId)
		{
			node = node->parent;
		}
		return node ? FindBus(node->busId) : nullptr;
	}

	const Media* Library::FindMedia(const Source& source, Id language) const
	{
		const Media* best = nullptr;
		const auto range = (source.streaming ? packageMedia : bankMedia).equal_range(source.id);
		for (auto entry = range.first; entry != range.second; ++entry)
		{
			const Media& media = entry->second;
			if (media.bank && !media.bank->timesLoaded)
			{
				continue;
			}
			if (media.language == language)
			{
				return &media;
			}
			if (!media.language || !best)
			{
				best = &media;
			}
		}
		return best;
	}
} // namespace sound
