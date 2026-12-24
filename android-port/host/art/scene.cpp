#include "scene.h"

namespace art
{
	namespace
	{
		const size_t kMovementRecord = 20, kKeyFrame = 0x28, kKeyFrameWithCorners = 0x38;

		Glyph ReadGlyph(const Bytes& data, size_t at)
		{
			const auto small = [&](size_t offset)
			{
				return int(Read<int16_t>(data, at + offset));
			};
			const auto large = [&](size_t offset)
			{
				return int(ReadU32(data, at + offset));
			};
			Glyph glyph;
			glyph.picture = ReadU32(data, at);
			glyph.x = large(4);
			glyph.y = large(8);
			glyph.width = large(12);
			glyph.height = large(16);
			glyph.quadWidth = small(20);
			glyph.quadHeight = small(22);
			glyph.letter = Read<uint16_t>(data, at + 24);
			glyph.left = small(26);
			glyph.step = small(28);
			glyph.up = small(30);
			glyph.isShown = Read<uint16_t>(data, at + 32);
			return glyph;
		}

		Font ReadFont(const Bytes& data, size_t at)
		{
			const int glyphs = Read<uint16_t>(data, at + 4), pairs = Read<uint16_t>(data, at + 6);
			Font font;
			for (int i = 0; i < glyphs; ++i)
			{
				font.glyphs.push_back(ReadGlyph(data, ReadU32(data, at + 16) + kGlyphRecord * i));
			}
			font.displacements = ReadList(data, ReadU32(data, at + 8), glyphs);
			if (pairs)
			{
				font.pairDisplacements = ReadList(data, ReadU32(data, at + 12), pairs);
				font.pairs = ReadList(data, ReadU32(data, at + 20), 2 * pairs);
			}
			font.unknownLetter = ReadU32(data, at + 24);
			font.lineHeight = int32_t(ReadU32(data, at + 28));
			return font;
		}

		std::vector<std::pair<Id, Font>> ReadFonts(const Bytes& data)
		{
			std::vector<std::pair<Id, Font>> fonts;
			for (uint32_t at : ReadList(data, ReadU32(data, 16), ReadU32(data, 8)))
			{
				const Id name = ReadU32(data, at);
				bool isKnown = false;
				for (auto& font : fonts)
				{
					if (font.first == name)
					{
						font.second = ReadFont(data, at);
						isKnown = true;
					}
				}
				if (!isKnown)
				{
					fonts.push_back({name, ReadFont(data, at)});
				}
			}
			return fonts;
		}
	} // namespace

	const Font& FindFont(const std::vector<std::pair<Id, Font>>& fonts, Id name)
	{
		for (const auto& font : fonts)
		{
			if (font.first == name)
			{
				return font.second;
			}
		}
		Fail("letters are missing in the game's files");
	}

	bool IsKnownKind(const std::string& kind)
	{
		return kind == "TXTR" || kind == "TEXT" || kind == "GROP" || kind == "GORD";
	}

	ObjectLayout LayoutOf(const std::string& kind)
	{
		if (kind == "TXTR")
		{
			return {8, 0x34, 0x3c};
		}
		if (kind == "TEXT")
		{
			return {8, 0x3c, 0x44};
		}
		if (kind == "GROP")
		{
			return {0, 0x14, 0x24};
		}
		return {0, 0x20, 0x28};
	}

	void Scene::ReadChunks(const Bytes& file)
	{
		size_t at = 0;
		while (at + 16 <= file.size() && !memcmp(&file[at + 12], "\x11\x22\x33\x44", 4))
		{
			const uint32_t size = ReadU32(file, at + 4), used = ReadU32(file, at + 8);
			const uint8_t* const data = At(file, at + 16, used);
			chunks.emplace(std::string(file.begin() + at, file.begin() + at + 4), Bytes(data, data + used));
			if (!size)
			{
				break;
			}
			at += size;
		}
		m_movementData = chunks.count("KFRM") ? chunks["KFRM"] : Bytes(8); // (empty ones)
		m_objectData = chunks.count("OBJS") ? chunks["OBJS"] : Bytes(20);
		if (chunks.count("FONT"))
		{
			fonts = ReadFonts(chunks["FONT"]);
		}
		ReadTexts();
		ReadMovements();
		ReadObjects();
	}

	void Scene::ReadTexts()
	{
		const Bytes& data = chunks["TEXT"];
		const uint32_t count = ReadU32(data, 8), table = ReadU32(data, 16);
		for (uint32_t i = 0; i < count; ++i)
		{
			const size_t entry = table + 12ull * i;
			const uint32_t text = ReadU32(data, entry + 4);
			texts[ReadU32(data, entry)] = text < data.size() ? ReadText(data, text) : std::string();
		}
	}

	void Scene::ReadMovements()
	{
		const uint32_t count = ReadU32(m_movementData, 0);
		for (uint32_t i = 0; i < count; ++i)
		{
			const size_t entry = 4 + kMovementRecord * i;
			m_movements[ReadU32(m_movementData, entry)] = {ReadU32(m_movementData, entry + 4),
				Read<uint16_t>(m_movementData, entry + 8), ReadFloat(m_movementData, entry + 12),
				ReadFloat(m_movementData, entry + 16)};
		}
	}

	void Scene::ReadObjects()
	{
		const uint32_t count = ReadU32(m_objectData, 8), table = ReadU32(m_objectData, 16);
		for (uint32_t i = 0; i < count; ++i)
		{
			const size_t entry = table + 16ull * i;
			const uint8_t* const kind = At(m_objectData, entry + 4, 4);
			objects[ReadU32(m_objectData, entry)] = {std::string(kind, kind + 4), ReadU32(m_objectData, entry + 8)};
		}
	}

	const Object& Scene::ObjectOf(Id name) const
	{
		const auto found = objects.find(name);
		if (found == objects.end())
		{
			Fail("a part of the screen is missing in the game's files");
		}
		return found->second;
	}

	std::vector<Id> Scene::ChildrenOf(const Object& object) const
	{
		if (object.kind != "GROP")
		{
			return {};
		}
		return ReadList(m_objectData, ReadU32(m_objectData, object.offset + kGroupChildren),
			ReadU32(m_objectData, object.offset + kGroupCount));
	}

	Movement Scene::MovementOf(const Object& object) const
	{
		const auto found = m_movements.find(ReadU32(m_objectData, object.offset + LayoutOf(object.kind).movement));
		if (found == m_movements.end())
		{
			Fail("a movement is missing in the game's files");
		}
		const MovementPlace& place = found->second;
		const bool hasCorners = object.kind == "GORD";
		Movement movement = {place.width, place.height, {}};
		for (int i = 0; i < place.count; ++i)
		{
			const size_t at = place.offset + (hasCorners ? kKeyFrameWithCorners : kKeyFrame) * i;
			KeyFrame frame;
			frame.name = ReadU32(m_movementData, at);
			frame.time = ReadU32(m_movementData, at + 4);
			memcpy(frame.colour, At(m_movementData, at + 8, 4), 4);
			frame.x = ReadFloat(m_movementData, at + 12);
			frame.y = ReadFloat(m_movementData, at + 16);
			frame.scaleX = ReadFloat(m_movementData, at + 20);
			frame.scaleY = ReadFloat(m_movementData, at + 24);
			memcpy(frame.layer, At(m_movementData, at + 28, 4), 4);
			frame.rotation = ReadFloat(m_movementData, at + 32);
			frame.unknown = ReadFloat(m_movementData, at + 36);
			if (hasCorners)
			{
				Append(frame.cornerColours, At(m_movementData, at + 40, 16), 16);
			}
			movement.frames.push_back(frame);
		}
		if (movement.frames.empty())
		{
			Fail("a movement without frames");
		}
		return movement;
	}

	const Sheet& Scene::SheetOf(uint32_t number)
	{
		auto found = m_sheets.find(number);
		if (found == m_sheets.end())
		{
			found = m_sheets.emplace(number, UnpackSheet(number)).first;
		}
		return found->second;
	}

	const Sheet& Scene::SheetWith(Id picture, Cut& cut)
	{
		const auto found = m_places.find(picture);
		if (found == m_places.end())
		{
			Fail("a picture is missing in the game's files");
		}
		const Sheet& sheet = SheetOf(found->second.sheet);
		cut = CutOf(sheet, found->second.corners);
		return sheet;
	}

	const Picture& Scene::PictureOf(Id name)
	{
		auto found = m_pictures.find(name);
		if (found == m_pictures.end())
		{
			Cut cut;
			const Sheet& sheet = SheetWith(name, cut);
			found = m_pictures.emplace(name, Multiplied(sheet, cut)).first;
		}
		return found->second;
	}
} // namespace art
