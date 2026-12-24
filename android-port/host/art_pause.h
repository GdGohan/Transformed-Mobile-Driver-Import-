// The pause menu of the iOS version (pause_ios.py makes the same file on a computer, and tells what every step is for).
// A part of art.cpp, which includes it.

const Id kBoldPage = 0x70550b00, kDinPage = 0x70550b01; // the pages of letters
const Id kFirstPauseFont = 0x70571000;                  // the names of its fonts, in the order they are met
const Id kOwnName = 0x70580000;                         // what the names of the button to go back are changed with
const Id kButtonBar = 0x64448f7d;                       // its scene
const Id kMissingPicture = 0x10601bec;                  // in neither version
const Id kPauseIcons[] = { 0xd8da74fa, 0x71101cb2, 0x194eb136 };
const int kSmallPicture = 100; // up to this size a picture is made twice as large

struct PauseFile
{
	const char* name; // without its language
	std::set<Id> scenes;
};

const PauseFile kPauseFiles[] = {
	{ "pausemenu/pausemenu_", { 0x0849ce9d, 0x1aae6742, 0xc422ad70 } },
	{ "ioscommonprojects/ioscommonprojects_", { kButtonBar, 0x6c6c0e6c, 0x925435ad, 0xe3f99ef5, 0xb8339331 } },
};

struct Chunk
{
	string name;
	Bytes data;
	Bytes relocations; // the places of its addresses, as the game's files have them: pairs of 1 and the place, then two zeros
};

Bytes Relocations(const vector<uint32_t>& places)
{
	Bytes result;
	for (uint32_t place : places)
	{
		AddU(result, 1);
		AddU(result, place);
	}
	result.resize(result.size() + 8);
	return result;
}

void AddChunk(Bytes& to, const string& name, const Bytes& head, const Bytes& data)
{
	const uint32_t used = uint32_t(head.size() + data.size());
	const uint32_t size = (16 + used + 63) & ~63u;
	const size_t end = to.size() + size;
	to.insert(to.end(), name.begin(), name.end());
	AddU(to, size);
	AddU(to, used);
	AddU(to, 0x44332211);
	to.insert(to.end(), head.begin(), head.end());
	to.insert(to.end(), data.begin(), data.end());
	to.resize(end);
}

struct PauseScene
{
	Id name;
	uint32_t fitMode;
	vector<Id> objects;
	Bytes rest; // of its record
};

vector<PauseScene> WantedScenes(const Bytes& library, const std::set<Id>& wanted)
{
	vector<PauseScene> result;
	const uint32_t count = U(library, 0);
	for (uint32_t i = 0; i < count; ++i)
	{
		const size_t record = 4 + 24ull * i;
		PauseScene scene;
		scene.name = U(library, record);
		if (!wanted.count(scene.name))
		{
			continue;
		}
		scene.fitMode = U(library, record + 8);
		const uint32_t objects = U(library, record + 4), first = U(library, record + 12);
		if (scene.name == kButtonBar)
		{
			scene.objects.push_back(Hash("BUTTON_BAR\\BACK_BUTTON"));
		}
		else
		{
			for (uint32_t k = 0; k < objects; ++k)
			{
				scene.objects.push_back(U(library, first + 4ull * k));
			}
		}
		const uint8_t* const rest = At(library, record + 16, 8);
		scene.rest.assign(rest, rest + 8);
		result.push_back(std::move(scene));
	}
	return result;
}

Chunk SceneChunk(const vector<PauseScene>& scenes)
{
	Bytes records, lists;
	vector<uint32_t> places;
	const uint32_t firstList = uint32_t(4 + 24 * scenes.size());
	AddU(records, uint32_t(scenes.size()));
	for (const PauseScene& scene : scenes)
	{
		const Id own = scene.name == kButtonBar ? kOwnName : 0;
		places.push_back(uint32_t(records.size() + 12));
		AddU(records, scene.name ^ own);
		AddU(records, uint32_t(scene.objects.size()));
		AddU(records, scene.fitMode);
		AddU(records, firstList + uint32_t(lists.size()));
		records.insert(records.end(), scene.rest.begin(), scene.rest.end());
		for (Id object : scene.objects)
		{
			AddU(lists, object ^ own);
		}
	}
	records.insert(records.end(), lists.begin(), lists.end());
	return { "SCNE", records, Relocations(places) };
}

// The pictures and fonts that the wanted scenes show, in the order they are met.
struct PauseUse
{
	const Ios& scene;
	std::set<Id> seen;
	vector<Id> pictures, fonts;

	PauseUse(const Ios& of, const vector<PauseScene>& scenes) : scene(of)
	{
		for (Id icon : kPauseIcons)
		{
			AddPicture(icon);
		}
		for (const PauseScene& wanted : scenes)
		{
			for (Id object : wanted.objects)
			{
				Walk(object);
			}
		}
	}

	static void AddOnce(vector<Id>& to, Id name)
	{
		if (std::find(to.begin(), to.end(), name) == to.end())
		{
			to.push_back(name);
		}
	}

	void AddPicture(Id name)
	{
		if (scene.rec.count(name))
		{
			AddOnce(pictures, name);
		}
	}

	void Walk(Id name)
	{
		const auto found = scene.obj.find(name);
		if (found == scene.obj.end() || !seen.insert(name).second)
		{
			return;
		}
		const Object& object = found->second;
		if (object.type == "TXTR")
		{
			AddPicture(U(scene.o, object.at));
			AddPicture(U(scene.o, object.at + 4));
		}
		else if (object.type == "TEXT")
		{
			AddOnce(fonts, U(scene.o, object.at));
		}
		for (Id child : scene.Kids(object))
		{
			Walk(child);
		}
	}
};

bool IsDin(Id font) { return font == 0x4002a581 || font == 0xc248b6b9 || font == 0xd0f78c6b; }
Id PcFontOf(Id font) { return IsDin(font) ? DIN_PC : BOLD_PC; }
Id PageOf(Id font) { return IsDin(font) ? kDinPage : kBoldPage; }

// The fonts of a file with the Windows version's larger letters, each as large as the iOS version's own.
Chunk FontChunk(Ios& scene, const vector<Id>& fonts, Keep& letters, Id first)
{
	Blob blob;
	blob.b.assign(20, 0);
	vector<uint32_t> made;
	vector<Id> names;
	for (size_t i = 0; i < fonts.size(); ++i)
	{
		const Id base = PcFontOf(fonts[i]);
		const Font& font = FontOf(letters.pcf, base);
		const std::map<int, std::pair<int, int>>& places = letters.at[base];
		double across, down;
		const Font& original = FontOf(scene.fonts, fonts[i]);
		Fit(scene, original.glyphs, { &font.glyphs, &letters.white[base], &places }, across, down);

		Bytes glyphs;
		for (size_t j = 0; j < font.glyphs.size(); ++j)
		{
			const Glyph& glyph = font.glyphs[j];
			const auto place = places.find(int(j));
			const bool shown = place != places.end();
			AddU(glyphs, shown ? PageOf(fonts[i]) : 0);
			AddU(glyphs, uint32_t(shown ? place->second.first : 0));
			AddU(glyphs, uint32_t(shown ? place->second.second : 0));
			AddU(glyphs, uint32_t(glyph.w));
			AddU(glyphs, uint32_t(glyph.h));
			for (int value : { glyph.a, glyph.b, int(glyph.ch), glyph.left, glyph.step, glyph.up, int(shown), 0 })
			{
				AddH(glyphs, value);
			}
		}
		const uint32_t table = blob.Add(Words(font.disp));
		const uint32_t glyphsAt = blob.Add(glyphs);

		const int kerned = int(font.kdisp.size());
		names.push_back(first + Id(i));
		Bytes record;
		AddU(record, names.back());
		AddH(record, int(font.glyphs.size()));
		AddH(record, kerned);
		record.resize(record.size() + 16);
		AddU(record, font.unknown);
		AddU(record, uint32_t(nearbyint(original.line / 768.0 / down))); // the distance between two lines as on iOS
		AddF(record, across / AR);
		AddF(record, down);
		const uint32_t at = blob.Add(record);
		blob.Link(at + 8, table);
		blob.Link(at + 16, glyphsAt);
		if (kerned)
		{
			const uint32_t displacements = blob.Add(Words(font.kdisp));
			blob.Link(at + 12, displacements);
			const uint32_t pairs = blob.Add(Words(font.pairs));
			blob.Link(at + 20, pairs);
		}
		made.push_back(at);
	}

	vector<uint32_t> displacements;
	vector<Id> order;
	TwoLevel(names, displacements, order);
	PutU(blob.b, 8, uint32_t(names.size()));
	const uint32_t displacementsAt = blob.Add(Words(displacements));
	blob.Link(12, displacementsAt);
	const uint32_t table = blob.Add(Bytes(4 * names.size()));
	for (size_t i = 0; i < order.size(); ++i)
	{
		blob.Link(uint32_t(table + 4 * i), made[order[i] - first]);
	}
	blob.Link(16, table);
	return { "FONT", blob.b, Relocations(blob.fix) };
}

// All pictures side by side on one sheet, as a texture pack of the game.
Chunk PictureChunk(vector<std::pair<Id, const Pic*>> pictures)
{
	const int kWidth = 2048;
	std::sort(pictures.begin(), pictures.end(), [](const std::pair<Id, const Pic*>& a, const std::pair<Id, const Pic*>& b)
	{
		return a.second->h != b.second->h ? a.second->h > b.second->h : a.first < b.first;
	});
	vector<std::pair<int, int>> places;
	int x = 1, y = 1, highest = 0;
	for (const auto& picture : pictures)
	{
		const Pic& pic = *picture.second;
		if (x + pic.w + 1 > kWidth)
		{
			x = 1;
			y += highest + 2;
			highest = 0;
		}
		places.push_back({ x, y });
		x += pic.w + 2;
		highest = std::max(highest, pic.h);
	}
	const int height = (y + highest + 64) & ~63;

	Bytes pixels(size_t(kWidth) * height * 4, 255);
	for (size_t i = 3; i < pixels.size(); i += 4)
	{
		pixels[i] = 0;
	}
	const auto whole = [](double value) { return uint8_t(nearbyint(std::max(0.0, std::min(255.0, value)))); };
	Bytes data;
	const uint32_t package = uint32_t(12 + 40 * pictures.size());
	AddU(data, uint32_t(pictures.size()));
	AddU(data, 1);
	AddU(data, package);
	for (size_t i = 0; i < pictures.size(); ++i)
	{
		const Pic& pic = *pictures[i].second;
		const int left = places[i].first, top = places[i].second, right = left + pic.w, bottom = top + pic.h;
		for (int v = 0; v < pic.h; ++v)
		{
			for (int u = 0; u < pic.w; ++u)
			{
				const double* const from = pic.at(u, v);
				uint8_t* const to = &pixels[(size_t(top + v) * kWidth + left + u) * 4];
				for (int c = 0; c < 3 && from[3] > 0.5; ++c)
				{
					to[2 - c] = whole(from[c] * 255 / from[3]);
				}
				to[3] = whole(from[3]);
			}
		}
		AddU(data, pictures[i].first);
		const int corners[4][2] = { { left, top }, { right, top }, { right, bottom }, { left, bottom } };
		for (const auto& corner : corners)
		{
			AddF(data, double(corner[0]) / kWidth);
			AddF(data, double(corner[1]) / height);
		}
		AddU(data, 0);
	}
	AddU(data, package + 8);
	AddU(data, uint32_t(128 + pixels.size()));
	for (uint32_t value : { 0x20534444u, 124u, 0x100fu, uint32_t(height), uint32_t(kWidth), uint32_t(kWidth * 4), 0u, 0u })
	{
		AddU(data, value);
	}
	data.resize(data.size() + 44);
	for (uint32_t value : { 32u, 0x41u, 0u, 32u, 0xff0000u, 0xff00u, 0xffu, 0xff000000u, 0x1000u, 0u, 0u, 0u, 0u })
	{
		AddU(data, value);
	}
	data.insert(data.end(), pixels.begin(), pixels.end());
	return { "PTEX", data, Relocations({ 8, package }) };
}

void AddPartsOf(const Ios& scene, Id name, std::set<Id>& to)
{
	if (to.insert(name).second)
	{
		for (Id child : scene.Kids(scene.Of(name)))
		{
			AddPartsOf(scene, child, to);
		}
	}
}

// Gives objects names of their own: in the table, and where others refer to them.
void Rename(Bytes& objects, const Ios& scene, const std::set<Id>& names)
{
	const auto renamed = [&](size_t at, uint32_t count)
	{
		for (uint32_t i = 0; i < count; ++i)
		{
			const Id name = U(objects, at + 4ull * i);
			if (names.count(name))
			{
				PutU(objects, at + 4ull * i, name ^ kOwnName);
			}
		}
	};
	for (const auto& entry : scene.obj)
	{
		const string& type = entry.second.type;
		const uint32_t at = entry.second.at;
		if (type == "TEXT" || type == "TXTR")
		{
			renamed(at + 0x0c, 2);
		}
		else if (type == "GORD" || type == "GNRC")
		{
			renamed(at + 4, 2);
		}
		else if (type == "GROP")
		{
			renamed(at + 4, 1);
			renamed(U(objects, at + 0x20), U(objects, at + 0x1c));
		}
	}

	const uint32_t count = U(objects, 8), displacementsAt = U(objects, 12), table = U(objects, 16);
	vector<Id> order;
	std::map<Id, Bytes> entries;
	for (uint32_t i = 0; i < count; ++i)
	{
		const uint32_t at = table + 16 * i;
		renamed(at, 1);
		const uint8_t* const entry = At(objects, at, 16);
		order.push_back(U(objects, at));
		entries[order.back()].assign(entry, entry + 16);
	}
	vector<uint32_t> displacements;
	vector<Id> slots;
	TwoLevel(order, displacements, slots);
	for (uint32_t i = 0; i < count; ++i)
	{
		PutU(objects, displacementsAt + 4 * i, displacements[i]);
		std::copy_n(entries[slots[i]].begin(), 16, objects.begin() + table + 16 * i);
	}
}

// The objects, with the names that this file gives to the fonts and to the button to go back.
Chunk ObjectChunk(const Ios& scene, const Bytes& relocations, const vector<Id>& fonts, Id first)
{
	Bytes objects = scene.o;
	for (const auto& entry : scene.obj)
	{
		const uint32_t at = entry.second.at;
		const Id shown = U(objects, at);
		const auto font = std::find(fonts.begin(), fonts.end(), shown);
		if (entry.second.type == "TEXT" && font != fonts.end())
		{
			PutU(objects, at, first + Id(font - fonts.begin()));
		}
		if (entry.second.type == "TXTR" && shown == kMissingPicture)
		{
			PutU(objects, at, 0);
		}
	}
	const Id back = Hash("BUTTON_BAR\\BACK_BUTTON");
	if (scene.obj.count(back))
	{
		std::set<Id> names;
		AddPartsOf(scene, back, names);
		Rename(objects, scene, names);
	}
	return { "OBJS", objects, relocations };
}

vector<Chunk> PauseChunks(const string& ios, const PauseFile& file, Keep& letters, Id& firstFont)
{
	Ios scene(ios, string(file.name) + "en");
	const vector<PauseScene> scenes = WantedScenes(scene.c["SCNE"], file.scenes);
	const PauseUse use(scene, scenes);

	std::map<Id, Pic> larger;
	vector<std::pair<Id, const Pic*>> pictures;
	for (Id name : use.pictures)
	{
		const Pic& pic = scene.Soft(name);
		if (std::min(pic.w, pic.h) <= 0)
		{
			continue;
		}
		if (std::max(pic.w, pic.h) <= kSmallPicture)
		{
			pictures.push_back({ name, &(larger[name] = Twice(pic)) });
		}
		else
		{
			pictures.push_back({ name, &pic });
		}
	}
	std::set<Id> pages;
	for (Id font : use.fonts)
	{
		if (pages.insert(PageOf(font)).second)
		{
			pictures.push_back({ PageOf(font), &letters.white[PcFontOf(font)] });
		}
	}

	vector<Chunk> chunks;
	chunks.push_back(PictureChunk(pictures));
	chunks.push_back({ "KFRM", scene.k, scene.relocations["KFRM"] });
	chunks.push_back(ObjectChunk(scene, scene.relocations["OBJS"], use.fonts, firstFont));
	chunks.push_back(SceneChunk(scenes));
	chunks.push_back(FontChunk(scene, use.fonts, letters, firstFont));
	firstFont += Id(use.fonts.size());
	return chunks;
}

void Pause(const string& ios, Keep& letters, const string& to)
{
	vector<vector<Chunk>> files;
	Id firstFont = kFirstPauseFont;
	for (const PauseFile& file : kPauseFiles)
	{
		files.push_back(PauseChunks(ios, file, letters, firstFont));
	}
	for (const char* language : kLanguages)
	{
		for (const PauseFile& file : kPauseFiles)
		{
			Ios scene(ios, string(file.name) + language);
			files.push_back({ { "TEXT", scene.c["TEXT"], scene.relocations["TEXT"] } });
		}
	}

	// a mark, how many files, and of each its place and size, and those of its addresses
	Bytes out((8 + 16 * files.size() + 63) & ~size_t(63));
	memcpy(out.data(), "PIOS", 4);
	PutU(out, 4, uint32_t(files.size()));
	for (size_t i = 0; i < files.size(); ++i)
	{
		const uint32_t data = uint32_t(out.size());
		for (const Chunk& chunk : files[i])
		{
			AddChunk(out, chunk.name, {}, chunk.data);
		}
		const uint32_t relocations = uint32_t(out.size());
		for (const Chunk& chunk : files[i])
		{
			AddChunk(out, "RELO", Bytes(chunk.name.begin(), chunk.name.end()), chunk.relocations);
		}
		const uint32_t place[] = { data, relocations - data, relocations, uint32_t(out.size()) - relocations };
		for (size_t k = 0; k < 4; ++k)
		{
			PutU(out, 8 + 16 * i + 4 * k, place[k]);
		}
	}
	Save(to, out.data(), out.size());
}
