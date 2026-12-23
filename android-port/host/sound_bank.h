// The game's sound packages (*.pck) and the sound banks in them (Wwise's bank version 72), read in place from the mapped files.
#pragma once
#include "sound_codec.h"
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <map>
#include <string>
#include <unordered_map>
namespace sound
{
	typedef uint32_t Id;
	inline float ToGain(float db) { return db <= -96 ? 0 : powf(10, db / 20); }
	inline float ToDb(float gain) { return gain <= 0.000016f ? -96.3f : 20 * log10f(gain); }
	inline Id Hash(const char* s) { Id h = 2166136261u; for (; *s; ++s) { const uint8_t c = *s >= 'A' && *s <= 'Z' ? *s + 32 : *s; h = h * 16777619u ^ c; } return h; }
	inline float Bend(float t, unsigned kind)
	{
		t = std::clamp(t, 0.0f, 1.0f); const float r = 1 - t;
		switch (kind) { case 0: return 1 - r * r * r; case 1: return sinf(t * (float)M_PI / 2); case 2: return t * (3 - t) / 2; case 3: return t < 0.5f ? 0.5f * (1 - powf(1 - 2 * t, 3)) : 0.5f + 0.5f * powf(2 * t - 1, 3); case 5: return t * t * (3 - 2 * t); case 6: return t * (1 + t) / 2; case 7: return 1 - cosf(t * (float)M_PI / 2); case 8: return t * t * t; case 9: return 0; default: return t; }
	}
	struct Curve
	{
		struct Point { float x, y; uint32_t kind; }; std::vector<Point> p; bool db = false;
		float Raw(float x) const { if (p.empty()) return 0; if (x <= p[0].x) return p[0].y; for (size_t i = 1; i < p.size(); ++i) if (x < p[i].x) { const Point &a = p[i - 1], &b = p[i]; return a.kind == 9 ? a.y : a.y + (b.y - a.y) * Bend((x - a.x) / (b.x - a.x), a.kind); } return p.back().y; }
		float At(float x) const { const float v = Raw(x); return !db ? v : v < 0 ? ToDb(1 + v) : v > 0 ? -ToDb(1 - v) : 0; }  // decibels are kept as 1 - the gain
	};
	struct In
	{
		const uint8_t *p, *e; bool bad = false; In(const uint8_t* a, size_t n) : p(a), e(a + n) {}
		template <class T> T Get() { T v = T(); if (p + sizeof(T) > e) { bad = true; p = e; } else { memcpy(&v, p, sizeof(T)); p += sizeof(T); } return v; }
		uint8_t U8() { return Get<uint8_t>(); } uint16_t U16() { return Get<uint16_t>(); } uint32_t U32() { return Get<uint32_t>(); } float F() { return Get<float>(); } double D() { return Get<double>(); } void Skip(size_t n) { if (n > (size_t)(e - p)) { bad = true; p = e; } else p += n; }
		size_t Count() { const uint32_t n = U32(); if (n > (size_t)(e - p)) { bad = true; return 0; } return n; }
		void Points(Curve& c, size_t n) { c.p.resize(bad ? 0 : n); for (auto& q : c.p) { q.x = F(); q.y = F(); q.kind = U32(); } }
	};
	enum Prop { P_Volume = 0, P_Pitch = 2, P_Lpf = 3, P_BusVolume = 4, P_Priority = 5, P_PriorityOffset = 6, P_Loop = 7, P_PanX = 11, P_Delay = 14, P_Fade = 15, P_AuxVolume = 22, P_OutVolume = 23, P_Count = 32 };
	struct Props
	{
		float v[P_Count] = { }; int32_t raw[P_Count] = { }; uint32_t has = 0; struct Range { uint8_t id; float low, high; }; std::vector<Range> ranges;
		void Read(In& r, bool ranged) { std::vector<uint8_t> ids(r.U8()); for (auto& i : ids) i = r.U8(); for (uint8_t i : ids) { const uint32_t x = r.U32(); if (i < P_Count) { memcpy(&v[i], &x, 4); raw[i] = (int32_t)x; has |= 1u << i; } } if (!ranged) return; ids.resize(r.U8()); for (auto& i : ids) i = r.U8(); for (uint8_t i : ids) { Range q; q.id = i; q.low = r.F(); q.high = r.F(); ranges.push_back(q); } }
		bool Has(int i) const { return has >> i & 1; }
	};
	struct Rtpc { Id id; unsigned param; Curve curve; }; struct StateUse { Id group; std::vector<std::pair<Id, Id>> states; };
	struct Source { Id id = 0; unsigned plugin = 0, stream = 0; bool Plays() const { return (plugin & 15) == 1 && plugin; } };
	struct Rule { int src, dst; int outTime, outOffset; unsigned outCurve, sync; bool post; int inTime, inOffset; unsigned inCurve, entry; Id jump; bool pre; Id middle; int midInTime, midOutTime; bool midPre, midPost; };
	struct Node
	{
		int type = 0; Id id = 0, bus = 0, parent = 0; Node* up = nullptr; Props props; bool prioOver = false, prioDistance = false, posOver = false, is3d = false, panner = false; unsigned posType = 0; Id attenuation = 0; bool auxOver = false, useAux = false; uint8_t queue = 0, below = 0; bool killNewest = false, global = false, mostOver = false, voicesOver = false; unsigned most = 0; std::vector<StateUse> states; std::vector<Rtpc> rtpcs;
		Source source; std::vector<Id> children;
		// 5: one after the other or at random
		unsigned loops = 1; float between = 0; unsigned avoid = 0, change = 0; bool shuffle = false, sequence = false, weighted = false, restart = true, backward = false, continuous = false, shared = true; std::vector<std::pair<Id, unsigned>> list;
		// 6, 12: by a switch or a state
		bool byState = false; Id group = 0, standard = 0; bool follow = false; std::map<Id, std::vector<Id>> choices; struct Fade { int out, in; }; std::map<Id, Fade> fades;
		// 9: layers
		struct Layer { std::vector<Rtpc> rtpcs; Id by; std::map<Id, Curve> children; }; std::vector<Layer> layers;
		// 10 to 13: music
		double grid = 0, gridOffset = 0; bool meter = false; float tempo = 120; unsigned beats = 4, beatValue = 4; double duration = 0, entry = 0, exit = 0; struct Clip { Id source; double at, begin, end, length; }; std::vector<Clip> clips; std::vector<Source> sources; std::vector<Rule> rules; struct Item { Id segment, id; unsigned children; int kind; int loop; unsigned weight, avoid; bool shuffle; }; std::vector<Item> items;
		double Beat() const { return 60000.0 / tempo * 4 / beatValue; }
	};
	struct Bus { Id id = 0, parent = 0; Bus* up = nullptr; bool aux = false, killNewest = false; unsigned most = 0; Props props; int recovery = 0; struct Duck { Id bus; float volume; int out, in; unsigned curve; }; std::vector<Duck> ducks; std::vector<Id> effects; std::vector<StateUse> states; std::vector<Rtpc> rtpcs; int playing = 0; float mute = 1, muteTo = 1, muteStep = 0; bool paused = false; float speakers = 1; };
	struct Action { unsigned kind = 0; Id target = 0; bool isBus = false; Props props; unsigned curve = 4; bool pending = false; std::vector<Id> except; };
	struct Dialogue { std::vector<Id> groups; struct Leaf { Id key, node; uint16_t first, count; }; std::vector<Leaf> tree; }; struct Effect { unsigned plugin; std::vector<uint8_t> data; };
	struct Attenuation { int8_t use[4]; std::vector<Curve> curves; const Curve* Of(int i) const { return use[i] >= 0 && use[i] < (int)curves.size() ? &curves[use[i]] : nullptr; } };
	struct Bank { Id id = 0, language = 0; const uint8_t* data = nullptr; size_t size = 0; int loaded = 0; std::vector<Id> events; };
	struct Media { const uint8_t* data; size_t size; Bank* bank; Id language; };

	class Library
	{
	public:
		std::unordered_map<Id, Node*> nodes; std::unordered_map<Id, Bus*> buses; std::unordered_map<Id, Action> actions; struct Event { std::vector<Id> actions; std::vector<Bank*> banks; }; std::unordered_map<Id, Event> events; std::unordered_map<Id, Props> states; std::unordered_map<Id, Attenuation> attenuations; std::unordered_map<Id, Effect> effects; std::unordered_map<Id, Dialogue> dialogues;
		std::unordered_map<Id, Bank*> banks; std::unordered_multimap<Id, Media> media, streams; std::unordered_map<Id, float> defaults; struct Change { int standard = 0; std::map<std::pair<Id, Id>, int> custom; }; std::unordered_map<Id, Change> changes; Curve blocked[2][2]; float threshold = -48; Codebooks books; std::map<std::string, Id> languages; int bad = 0; std::vector<Id> unknown;
		// a package, once; its banks' contents are known from then on but count only once the game loads them
		bool Package(const std::string& path)
		{
			const int f = open(path.c_str(), O_RDONLY); if (f < 0) return false; struct stat s; fstat(f, &s); const size_t size = (size_t)s.st_size; void* m = size > 32 ? mmap(nullptr, size, PROT_READ, MAP_PRIVATE, f, 0) : MAP_FAILED; close(f); if (m == MAP_FAILED) return false; const uint8_t* p = (const uint8_t*)m; if (memcmp(p, "AKPK", 4)) { munmap(m, size); return false; }
			auto u = [&](size_t o) { uint32_t v = 0; if (o + 4 <= size) memcpy(&v, p + o, 4); return v; }; const uint32_t head = u(4), lang = u(12), bankBytes = u(16), streamBytes = u(20); size_t at = lang + bankBytes + streamBytes + 16 < head ? 28 : 24;
			for (uint32_t i = 0, n = u(at); i < n && i < 64; ++i) { const size_t o = at + u(at + 4 + i * 8); const Id id = u(at + 8 + i * 8); std::string name; if (o + 2 < size && p[o + 1]) name = (const char*)p + o; else for (size_t k = o; k + 1 < size && p[k]; k += 2) name += (char)p[k]; languages[name] = id; } at += lang;
			for (int part = 0; part < 2; ++part) { for (uint32_t i = 0, n = u(at); i < n; ++i) { const size_t e = at + 4 + i * 20, off = (size_t)u(e + 12) * std::max(1u, u(e + 4)), len = u(e + 8); if (off + len > size) { ++bad; continue; } if (part) streams.insert({ u(e), { p + off, len, nullptr, u(e + 16) } }); else { Bank* b = banks[u(e)]; if (b) continue; b = banks[u(e)] = new Bank; b->id = u(e); b->language = u(e + 16); b->data = p + off; b->size = len; Contents(*b); } } at += part ? streamBytes : bankBytes; }
			madvise(m, size, MADV_RANDOM); return true;
		}
		// parents found, once all packages are there
		void Link() { for (auto& n : nodes) { auto it = nodes.find(n.second->parent); n.second->up = it == nodes.end() ? nullptr : it->second; } for (auto& b : buses) { auto it = buses.find(b.second->parent); b.second->up = it == buses.end() ? nullptr : it->second; } }
		Node* Of(Id id) const { auto it = nodes.find(id); return it == nodes.end() ? nullptr : it->second; } Bus* BusOf(Id id) const { auto it = buses.find(id); return it == buses.end() ? nullptr : it->second; }
		const Media* Find(const Source& s, Id language) const { const Media* best = nullptr; auto& where = s.stream ? streams : media; auto r = where.equal_range(s.id); for (auto it = r.first; it != r.second; ++it) { const Media& m = it->second; if (m.bank && !m.bank->loaded) continue; if (m.language == language) return &m; if (!m.language || !best) best = &m; } return best; }
	private:
		void Contents(Bank& bank)
		{
			const uint8_t *index = nullptr, *media_ = nullptr; size_t indexed = 0, mediaSize = 0;
			for (size_t o = 0; o + 8 <= bank.size;)
			{
				uint32_t n; memcpy(&n, bank.data + o + 4, 4); const uint8_t* c = bank.data + o + 8; if (n > bank.size - o - 8) break; const char* name = (const char*)bank.data + o; if (!memcmp(name, "DIDX", 4)) { index = c; indexed = n / 12; } else if (!memcmp(name, "DATA", 4)) { media_ = c; mediaSize = n; }
				else if (!memcmp(name, "HIRC", 4)) { In r(c, n); for (uint32_t k = r.U32(); k-- && !r.bad;) { const int type = r.U8(); const uint32_t size = r.U32(); const uint8_t* at = r.p; r.Skip(size); if (r.bad) break; In x(at, size); Object(bank, type, x); if (x.bad || x.p != x.e) { ++bad; if (unknown.size() < 20) { uint32_t id; memcpy(&id, at, 4); unknown.push_back(id); } } } }
				else if (!memcmp(name, "STMG", 4)) { In r(c, n); threshold = r.F(); r.U16(); for (uint32_t k = r.U32(); k-- && !r.bad;) { Change& g = changes[r.U32()]; g.standard = (int)r.U32(); for (uint32_t i = r.U32(); i-- && !r.bad;) { const Id from = r.U32(), to = r.U32(); g.custom[{ from, to }] = (int)r.U32(); } } for (uint32_t k = r.U32(); k-- && !r.bad;) { r.U32(); r.U32(); Curve w; r.Points(w, r.U32()); } for (uint32_t k = r.U32(); k-- && !r.bad;) { const Id id = r.U32(); defaults[id] = r.F(); } }
				else if (!memcmp(name, "ENVS", 4)) { In r(c, n); for (auto& a : blocked) for (auto& w : a) { const bool on = r.U8(); w.db = r.U8() == 2; r.Points(w, r.U16()); if (!on) w.p.clear(); } }
				o += 8 + (size_t)n;
			}
			for (size_t i = 0; i < indexed; ++i) { uint32_t v[3]; memcpy(v, index + i * 12, 12); if (media_ && (size_t)v[1] + v[2] <= mediaSize) media.insert({ v[0], { media_ + v[1], v[2], &bank, bank.language } }); }
		}
		static void ReadRtpcs(In& r, std::vector<Rtpc>& to) { for (unsigned n = r.U16(); n-- && !r.bad;) { Rtpc q; q.id = r.U32(); q.param = r.U32(); r.U32(); q.curve.db = r.U8() == 2; r.Points(q.curve, r.U16()); to.push_back(std::move(q)); } }
		static void ReadStates(In& r, std::vector<StateUse>& to) { for (uint32_t n = r.U32(); n-- && !r.bad;) { StateUse s; s.group = r.U32(); r.U8(); for (unsigned k = r.U16(); k-- && !r.bad;) { const Id a = r.U32(), b = r.U32(); s.states.push_back({ a, b }); } to.push_back(std::move(s)); } }
		static void ReadIds(In& r, std::vector<Id>& to) { const size_t n = r.Count(); for (size_t i = 0; i < n; ++i) to.push_back(r.U32()); }
		static Source ReadSource(In& r) { Source s; s.plugin = r.U32(); s.stream = r.U32(); s.id = r.U32(); r.U32(); if (s.stream != 1) r.Skip(8); r.U8(); if ((s.plugin & 15) == 2) r.Skip(r.U32()); return s; }
		static void Base(In& r, Node& n)
		{
			r.U8(); if (const unsigned k = r.U8()) r.Skip(1 + k * 7); n.bus = r.U32(); n.parent = r.U32(); n.prioOver = r.U8(); n.prioDistance = r.U8(); n.props.Read(r, true); n.posOver = r.U8();
			if (n.posOver) { n.is3d = r.U8(); if (!n.is3d) n.panner = r.U8(); else { n.posType = r.U32(); n.attenuation = r.U32(); r.U8(); if (n.posType == 2) { r.Skip(10); r.Skip((size_t)r.U32() * 16); r.Skip((size_t)r.U32() * 16); } else if (n.posType == 3) r.U8(); } }
			n.auxOver = r.U8(); n.useAux = r.U8(); r.U8(); if (r.U8()) r.Skip(16); n.queue = r.U8(); n.killNewest = r.U8(); r.U8(); n.most = r.U16(); n.global = r.U8(); n.below = r.U8(); n.mostOver = r.U8(); n.voicesOver = r.U8(); ReadStates(r, n.states); ReadRtpcs(r, n.rtpcs); r.U32();
		}
		static void Music(In& r, Node& n) { Base(r, n); ReadIds(r, n.children); n.grid = r.D(); n.gridOffset = r.D(); n.tempo = r.F(); n.beats = std::max<unsigned>(1, r.U8()); n.beatValue = std::max<unsigned>(1, r.U8()); if (n.tempo <= 1) n.tempo = 120; n.meter = r.U8(); r.Skip((size_t)r.U32() * 24); }
		static void Rules(In& r, Node& n)
		{
			for (uint32_t k = r.U32(); k-- && !r.bad;) { Rule q = { }; q.src = (int)r.U32(); q.dst = (int)r.U32(); q.outTime = (int)r.U32(); q.outCurve = r.U32(); q.outOffset = (int)r.U32(); q.sync = r.U32(); r.U32(); q.post = r.U8(); q.inTime = (int)r.U32(); q.inCurve = r.U32(); q.inOffset = (int)r.U32(); r.U32(); q.jump = r.U32(); q.entry = r.U16(); q.pre = r.U8(); r.U8(); r.U8(); q.middle = r.U32(); q.midInTime = (int)r.U32(); r.Skip(8); q.midOutTime = (int)r.U32(); r.Skip(8); q.midPre = r.U8(); q.midPost = r.U8(); n.rules.push_back(q); }
		}
		void Object(Bank& bank, int type, In& r)
		{
			const Id id = r.U32(); Node* n = nullptr; bool known = false; if (type == 2 || (type >= 5 && type <= 7) || (type >= 9 && type <= 13)) { known = nodes.count(id); n = new Node; n->type = type; n->id = id; }
			switch (type)
			{
			case 1: { Props p; p.Read(r, false); states[id] = p; return; }
			case 2: n->source = ReadSource(r); Base(r, *n); break;
			case 3: { Action a; a.kind = r.U16(); a.target = r.U32(); a.isBus = r.U8(); a.props.Read(r, true); const unsigned k = a.kind >> 8; if (k == 4) { a.curve = r.U8(); r.U32(); } else if (k == 1 || k == 2 || k == 3 || k == 6 || k == 7) { a.curve = r.U8(); if (k == 2 || k == 3) a.pending = r.U8(); for (size_t c = r.Count(); c--;) { a.except.push_back(r.U32()); r.U8(); } } else r.bad = true; actions[id] = std::move(a); return; }
			case 4: { std::vector<Id> list; ReadIds(r, list); Event& e = events[id]; if (e.actions.empty()) e.actions = list; e.banks.push_back(&bank); bank.events.push_back(id); return; }
			case 5: { Base(r, *n); n->loops = r.U16(); n->between = r.F(); r.Skip(8); n->avoid = r.U16(); n->change = r.U8(); n->shuffle = r.U8(); n->sequence = r.U8(); n->weighted = r.U8(); n->restart = r.U8(); n->backward = r.U8(); n->continuous = r.U8(); n->shared = r.U8(); ReadIds(r, n->children); for (unsigned k = r.U16(); k-- && !r.bad;) { const Id c = r.U32(); const unsigned w = r.U32(); n->list.push_back({ c, w }); } break; }
			case 6: { Base(r, *n); n->byState = r.U32() == 1; n->group = r.U32(); n->standard = r.U32(); n->follow = r.U8(); ReadIds(r, n->children); for (size_t k = r.Count(); k-- && !r.bad;) { const Id s = r.U32(); ReadIds(r, n->choices[s]); } for (size_t k = r.Count(); k-- && !r.bad;) { const Id c = r.U32(); r.Skip(6); const int out = (int)r.U32(), in = (int)r.U32(); n->fades[c] = { out, in }; } break; }
			case 7: Base(r, *n); ReadIds(r, n->children); break;
			case 9: { Base(r, *n); ReadIds(r, n->children); for (size_t k = r.Count(); k-- && !r.bad;) { Node::Layer l; r.U32(); ReadRtpcs(r, l.rtpcs); l.by = r.U32(); for (size_t c = r.Count(); c-- && !r.bad;) { const Id child = r.U32(); r.Points(l.children[child], r.Count()); } n->layers.push_back(std::move(l)); } break; }
			case 10: { Music(r, *n); n->duration = r.D(); std::vector<double> at; for (size_t k = r.Count(); k-- && !r.bad;) { r.U32(); at.push_back(r.D()); r.Skip(r.U32()); } n->entry = at.empty() ? 0 : at.front(); n->exit = at.empty() ? n->duration : at.back(); break; }
			case 11: { for (size_t k = r.Count(); k-- && !r.bad;) n->sources.push_back(ReadSource(r)); const size_t k = r.Count(); for (size_t i = 0; i < k && !r.bad; ++i) { Node::Clip c; r.U32(); c.source = r.U32(); c.at = r.D(); c.begin = r.D(); c.end = r.D(); c.length = r.D(); n->clips.push_back(c); } if (k) r.U32(); for (size_t i = r.Count(); i-- && !r.bad;) { r.Skip(8); Curve c; r.Points(c, r.Count()); } Base(r, *n); r.Skip(8); break; }
			case 12: { Music(r, *n); Rules(r, *n); n->byState = r.U32() == 1; n->group = r.U32(); n->standard = r.U32(); n->follow = r.U8(); for (size_t k = r.Count(); k-- && !r.bad;) { const Id s = r.U32(), c = r.U32(); n->choices[s].push_back(c); } break; }
			case 13: { Music(r, *n); Rules(r, *n); for (size_t k = r.Count(); k-- && !r.bad;) { Node::Item i; i.segment = r.U32(); i.id = r.U32(); i.children = r.U32(); i.kind = (int)r.U32(); i.loop = r.U16(); i.weight = r.U32(); i.avoid = r.U16(); r.U8(); i.shuffle = r.U8(); n->items.push_back(i); } break; }
			case 14: { Attenuation a; if (r.U8()) r.Skip(16); for (auto& u : a.use) u = (int8_t)r.U8(); a.curves.resize(r.U8()); for (auto& c : a.curves) { c.db = r.U8() == 2; r.Points(c, r.U16()); } std::vector<Rtpc> none; ReadRtpcs(r, none); attenuations[id] = std::move(a); return; }
			case 15: { Dialogue d; for (size_t k = r.Count(); k-- && !r.bad;) d.groups.push_back(r.U32()); const uint32_t bytes = r.U32(); r.U8(); r.U8(); for (uint32_t k = bytes / 12; k-- && !r.bad;) { Dialogue::Leaf l; l.key = r.U32(); l.node = r.U32(); l.first = (uint16_t)l.node; l.count = (uint16_t)(l.node >> 16); r.U32(); d.tree.push_back(l); } dialogues[id] = std::move(d); return; }
			case 16: case 17: case 18: case 19: { Effect e; e.plugin = r.U32(); const uint32_t k = r.U32(); if (k <= (size_t)(r.e - r.p)) e.data.assign(r.p, r.p + k); if (type == 16 || type == 18) effects[id] = std::move(e); r.p = r.e; return; }
			case 8: case 20:
			{
				if (buses.count(id)) { r.p = r.e; return; } Bus* b = new Bus; b->id = id; b->aux = type == 20; b->parent = r.U32(); b->props.Read(r, false); b->killNewest = r.U8(); r.U8(); b->most = r.U16(); r.U8(); r.U32(); b->recovery = (int)r.U32(); r.F(); for (size_t k = r.Count(); k-- && !r.bad;) { Bus::Duck d; d.bus = r.U32(); d.volume = r.F(); d.out = (int)r.U32(); d.in = (int)r.U32(); d.curve = r.U8(); r.U8(); b->ducks.push_back(d); }
				if (const unsigned k = r.U8()) { r.U8(); for (unsigned i = 0; i < k; ++i) { r.U8(); b->effects.push_back(r.U32()); r.U16(); } } ReadRtpcs(r, b->rtpcs); ReadStates(r, b->states); r.U32(); buses[id] = b; return;
			}
			default: r.bad = true; return;
			}
			if (!known) { nodes[id] = n; return; } Node* old = nodes[id]; if (old->type == type) { for (Id c : n->children) if (std::find(old->children.begin(), old->children.end(), c) == old->children.end()) old->children.push_back(c); for (auto& c : n->choices) { auto& to = old->choices[c.first]; for (Id x : c.second) if (std::find(to.begin(), to.end(), x) == to.end()) to.push_back(x); } if (type == 9) for (size_t i = 0; i < n->layers.size() && i < old->layers.size(); ++i) for (auto& c : n->layers[i].children) old->layers[i].children.insert(c); if (type == 5 && n->list.size() > old->list.size()) old->list = n->list; } delete n;
		}
	};
}
