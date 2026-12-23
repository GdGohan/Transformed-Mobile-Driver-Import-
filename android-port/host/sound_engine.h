// Plays the game's sound: what its sound banks describe, as the calls of the game ask for it. Everything below Engine::Render runs on one
// thread; the game's calls are queued and carried out together at the game's own update, as the original sound engine does.
#pragma once
#include "sound_bank.h"
#include <deque>
#include <functional>
#include <mutex>
#include <random>
#include <set>
namespace sound
{
	const int kRate = 48000, kFrames = 512; const Id kAll = 0xffffffff; inline int64_t Frames(double ms) { return (int64_t)llround(ms * kRate / 1000); }
	struct Vec { float x = 0, y = 0, z = 0; Vec operator-(const Vec& o) const { return { x - o.x, y - o.y, z - o.z }; } float Dot(const Vec& o) const { return x * o.x + y * o.y + z * o.z; } Vec Cross(const Vec& o) const { return { y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x }; } };
	struct Ramp { float v = 1, to = 1, step = 0; void Go(float t, float ms) { to = t; if (ms <= 0) { v = t; step = 0; } else step = fabsf(t - v) / (ms * kRate / 1000); if (step == 0) v = t; } float Next(int n) { if (v < to) v = std::min(to, v + step * n); else if (v > to) v = std::max(to, v - step * n); return v; } };
	struct Send { Id bus; float level; };
	struct Object { Id id = 0; bool there = false; Vec at, front; uint32_t listeners = 1; std::unordered_map<Id, float> rtpc; std::unordered_map<Id, Id> switches; std::vector<Send> sends; float scale = 1, obstruction = 0, occlusion = 0; };
	struct Play { Id id = 0, event = 0; Object* object = nullptr; uint32_t flags = 0, cookie = 0; int holds = 0; };
	struct Told { uint32_t type, cookie, object, play, event; float beat, bar, grid, offset; };
	struct Music; struct Stretch;
	// a container that goes on after it started: a playlist, or a switch that is followed
	struct Run { Node* node; Play* play; Object* object; Run* run; std::vector<Id> order; size_t at = 0; unsigned left = 0; int active = 0; bool dead = false, follow = false, held = false; Id current = 0; Id sequence = 0; };
	struct Voice
	{
		Node* node = nullptr; Play* play = nullptr; Object* object = nullptr; Run* run = nullptr; Music* music = nullptr; Stretch* stretch = nullptr; std::unique_ptr<Reader> reader; unsigned loops = 1; bool ended = false, over = false, stopping = false; int pauses = 0; bool above = false;
		std::vector<float> in; double at = 0; Ramp fade; Ramp pause; float gain[2][2] = { }; float wet[2] = { }; float state[2][4] = { }; float lpf = -1, c[5] = { }; int64_t start = 0, stop = INT64_MAX; float volume = 0, pitch = 0, low = 0; uint32_t loopFrom = 0, loopTo = 0; int64_t order = 0; bool fresh = true; float loud = 0; double skipped = 0;
	};
	// the walk through a music playlist
	struct Walk
	{
		struct Step { size_t item; size_t child; int count; }; const Node* list = nullptr; std::vector<Step> stack; std::vector<std::vector<size_t>> children; bool over = false;
		void Make(const Node* n) { list = n; stack.clear(); over = false; children.assign(n->items.size(), {}); size_t next = 1; std::function<void(size_t)> fill = [&](size_t i) { for (unsigned k = 0; k < n->items[i].children && next < n->items.size(); ++k) { const size_t c = next++; children[i].push_back(c); fill(c); } }; if (!n->items.empty()) { fill(0); stack.push_back({ 0, 0, 0 }); } }
		void Jump(Id item) { std::function<bool(size_t)> find = [&](size_t i) { stack.push_back({ i, 0, 0 }); if (list->items[i].id == item) return true; for (size_t k = 0; k < children[i].size(); ++k) { stack.back().child = k + 1; if (find(children[i][k])) return true; } stack.pop_back(); return false; }; if (list->items.empty()) return; const auto old = stack; stack.clear(); if (!find(0)) stack = old; }
		Id Next() { for (int guard = 0; guard < 1000 && !stack.empty(); ++guard) { Step& s = stack.back(); const Node::Item& i = list->items[s.item]; if (children[s.item].empty()) { if (i.segment && (i.loop == 0 || s.count < i.loop)) { ++s.count; return i.segment; } stack.pop_back(); continue; } if (s.child < children[s.item].size()) { const size_t c = children[s.item][s.child++]; stack.push_back({ c, 0, 0 }); continue; } ++s.count; if (i.loop == 0 || s.count < i.loop) { s.child = 0; continue; } stack.pop_back(); } return 0; }
	};
	// a segment of music that sounds: from its entry to its exit, in the music's own time
	struct Stretch { Node* node; int64_t entry, exit; Ramp fade; int64_t beat = 0, grid = 0; bool entered = false, stopping = false; int voices = 0; };
	struct Music
	{
		Play* play; Object* object; Node* root; int64_t clock = 0; Ramp fade, pause; bool started = false, stopping = false; int pauses = 0; std::vector<Node*> path; Node* source = nullptr; Walk walk; Stretch* now = nullptr; std::vector<Stretch*> all; bool middle = false; int seekTo = -1; float seekPart = -1;
		bool waiting = false; int64_t when = 0; std::vector<Node*> next; const Rule* rule = nullptr; int voices = 0;
	};
	struct Sequence { Play* play; std::deque<Id> items; bool playing = false, closed = false; int active = 0; };
	struct Reverb
	{
		std::vector<float> line[8]; unsigned at[8] = { }; float damp[8] = { }, keep[8] = { }, damping = 0.3f, level = 0; std::vector<float> before; unsigned beforeAt = 0; bool used = false; float left = 0;
		void Make(float seconds, float ratio, float gain, float beforeMs) { static const int kLength[8] = { 1433, 1601, 1867, 2053, 2251, 2399, 2617, 2797 }; seconds = std::clamp(seconds, 0.1f, 12.0f); for (int i = 0; i < 8; ++i) { line[i].assign(kLength[i], 0); keep[i] = powf(10, -3.0f * kLength[i] / (seconds * kRate)); } damping = std::clamp(1 - 1 / std::max(1.0f, ratio), 0.05f, 0.8f); float energy = 0; for (float k : keep) energy += 1 / (1 - k * k); level = gain * sqrtf(8 / energy); before.assign(std::max<int64_t>(1, Frames(std::min(beforeMs, 500.0f))), 0); }
		void Add(const float* in, float* out, int n) { for (int f = 0; f < n; ++f) { float x = before[beforeAt]; before[beforeAt] = in[f]; if (++beforeAt == before.size()) beforeAt = 0; float v[8], sum = 0; for (int i = 0; i < 8; ++i) { const float y = line[i][at[i]]; damp[i] += (y - damp[i]) * (1 - damping); v[i] = damp[i] * keep[i]; sum += v[i]; } sum *= 0.25f; for (int i = 0; i < 8; ++i) { line[i][at[i]] = x + v[i] - sum; if (++at[i] == line[i].size()) at[i] = 0; } out[f * 2] += (v[0] - v[2] + v[4] - v[6]) * 0.5f * level; out[f * 2 + 1] += (v[1] - v[3] + v[5] - v[7]) * 0.5f * level; } }
	};
	struct Listener { Vec at, front{ 0, 0, 1 }, top{ 0, 1, 0 }; bool on = true, spatial = true; };

	class Engine
	{
	public:
		Library lib;
		// ---- the game's side, on any thread
		void Do(std::function<void()> f) { std::lock_guard<std::mutex> hold(m_lock); m_asked.push_back(std::move(f)); }
		void Commit() { std::lock_guard<std::mutex> hold(m_lock); for (auto& f : m_asked) m_ready.push_back(std::move(f)); m_asked.clear(); }
		Id Post(Id event, Id object, uint32_t flags, uint32_t cookie)
		{
			Id id; { std::lock_guard<std::mutex> hold(m_lock); auto it = lib.events.find(event); if (it == lib.events.end()) return 0; bool there = false; for (Bank* b : it->second.banks) there |= b->loaded > 0; if (!there || (object != kAll && !m_known.count(object))) return 0; id = ++m_lastPlay; m_playing[id] = { event, object }; }
			Do([=] { Play* p = Begin(id, event, object, flags, cookie); for (Id a : lib.events[event].actions) { auto it = lib.actions.find(a); if (it != lib.actions.end()) Act(it->second, p, 0); } End(p); }); return id;
		}
		std::vector<Id> Playing(Id object) { std::lock_guard<std::mutex> hold(m_lock); std::vector<Id> v; for (auto& p : m_playing) if (p.second.second == object) v.push_back(p.first); return v; }
		Id EventOf(Id play) { std::lock_guard<std::mutex> hold(m_lock); auto it = m_playing.find(play); return it == m_playing.end() ? 0 : it->second.first; }
		void Know(Id object, bool on) { { std::lock_guard<std::mutex> hold(m_lock); if (on) m_known.insert(object); else m_known.erase(object); } Do([=] { Of(object)->there = on; if (on) { Object* o = Of(object); o->rtpc.clear(); o->switches.clear(); o->sends.clear(); o->listeners = 1; o->scale = 1; o->obstruction = o->occlusion = 0; } }); }
		bool Load(Id bank, bool on) { std::lock_guard<std::mutex> hold(m_lock); auto it = lib.banks.find(bank); if (it == lib.banks.end()) return false; Bank* b = it->second; m_asked.push_back([this, b, on] { (void)b; if (!on) Unloaded(); }); if (on) ++b->loaded; else if (b->loaded) --b->loaded; return true; }
		int Loaded(Id bank) { auto it = lib.banks.find(bank); return it == lib.banks.end() ? -1 : it->second->loaded; }
		Id OpenSequence(Id object, uint32_t flags, uint32_t cookie) { Id id; { std::lock_guard<std::mutex> hold(m_lock); if (!m_known.count(object)) return 0; id = ++m_lastPlay; m_playing[id] = { 0, object }; } Do([=] { Sequence* s = new Sequence; s->play = Begin(id, 0, object, flags, cookie); m_sequences[id] = s; }); return id; }
		void Enqueue(Id id, Id node) { Do([=] { auto it = m_sequences.find(id); if (it != m_sequences.end() && node) { it->second->items.push_back(node); } }); }
		void SequencePlay(Id id) { Do([=] { auto it = m_sequences.find(id); if (it != m_sequences.end()) { it->second->playing = true; Advance(it->second); } }); }
		void SequenceClose(Id id) { Do([=] { auto it = m_sequences.find(id); if (it != m_sequences.end()) { it->second->closed = true; Advance(it->second); } }); }
		Id Choose(Id event, const Id* args, unsigned n)
		{
			std::lock_guard<std::mutex> hold(m_lock); auto it = lib.dialogues.find(event); if (it == lib.dialogues.end()) return 0; const auto& d = it->second; if (d.tree.empty() || n != d.groups.size()) return 0; std::function<Id(size_t, unsigned)> down = [&](size_t i, unsigned depth) -> Id { const auto& l = d.tree[i]; if (depth == n) return l.node; for (int pass = 0; pass < 2; ++pass) for (unsigned k = 0; k < l.count; ++k) { const size_t c = l.first + k; if (c < d.tree.size() && d.tree[c].key == (pass ? 0 : args[depth])) if (const Id r = down(c, depth + 1)) return r; } return 0; }; return down(0, 0);
		}
		void StopObject(Id object, float ms = 0) { Do([=] { StopWhere([=](Play* p, Node*) { return object == kAll || p->object->id == object; }, ms); }); }
		void StopPlay(Id play, float ms) { Do([=] { StopWhere([=](Play* p, Node*) { return p->id == play; }, ms); }); }
		void SetRtpc(Id id, Id object, float v, bool reset) { Do([=] { auto& m = object == kAll ? m_rtpc : Of(object)->rtpc; if (reset) m.erase(id); else m[id] = v; }); }
		void SetSwitch(Id group, Id v, Id object) { Do([=] { Of(object)->switches[group] = v; }); }
		void SetState(Id group, Id v) { Do([=] { State& s = m_states[group]; if (s.to == v) return; int ms = 0; auto it = lib.changes.find(group); if (it != lib.changes.end()) { ms = it->second.standard; auto c = it->second.custom.find({ s.to, v }); if (c != it->second.custom.end()) ms = c->second; } s.from = s.to; s.to = v; s.part = ms > 0 ? 0 : 1; s.step = ms > 0 ? 1.0f / Frames(ms) : 1; }); }
		void Seek(Id event, Id object, int ms, float part) { Do([=] { for (Music* m : m_music) if (m->play->event == event && (object == kAll || m->object->id == object)) { m->seekTo = ms; m->seekPart = part; } for (size_t i = 0; i < m_voices.size(); ++i) { Voice* v = m_voices[i]; if (!v->music && v->reader && v->play->event == event && (object == kAll || v->object->id == object)) { const Wave& w = v->reader->Of(); v->reader->Seek(ms >= 0 ? (uint32_t)((uint64_t)ms * w.m_rate / 1000) : (uint32_t)(part * w.m_samples)); v->in.clear(); v->at = 0; v->over = false; } } }); }
		void Forget(uint32_t cookie, Id play) { std::lock_guard<std::mutex> hold(m_told); if (cookie) { m_silent.insert(cookie); m_out.erase(std::remove_if(m_out.begin(), m_out.end(), [&](const Told& t) { return t.cookie == cookie; }), m_out.end()); } else m_out.erase(std::remove_if(m_out.begin(), m_out.end(), [&](const Told& t) { return t.play == play; }), m_out.end()); Do([=] { for (auto& p : m_plays) if (cookie ? p.second->cookie == cookie : p.first == play) p.second->flags = 0; if (cookie) { std::lock_guard<std::mutex> h(m_told); m_silent.erase(cookie); } }); }
		bool Take(Told& t) { std::lock_guard<std::mutex> hold(m_told); if (m_out.empty()) return false; t = m_out.front(); m_out.pop_front(); return true; }
		Object* Of(Id id) { Object*& o = m_objects[id]; if (!o) { o = new Object; o->id = id; } return o; }
		Listener m_listeners[8]; std::unordered_map<Id, float> m_rtpc; Id m_language = 0; int64_t m_now = 0; unsigned m_missing = 0, m_started = 0, m_loudest = 0; float m_peak = 0;
		void Language(const char* name) { std::string n; for (const char* c = name; *c; ++c) n += (char)tolower(*c); std::lock_guard<std::mutex> hold(m_lock); auto it = lib.languages.find(n); if (it != lib.languages.end()) m_language = it->second; }
		size_t Voices() const { return m_voices.size(); }

		// ---- the sound thread
		void Render(float* out)
		{
			std::vector<std::function<void()>> work; { std::lock_guard<std::mutex> hold(m_lock); work.swap(m_ready); } for (auto& f : work) f(); memset(out, 0, sizeof(float) * 2 * kFrames); m_fresh = 0;
			for (size_t i = 0; i < m_later.size();) { if (m_later[i].at <= m_now) { Later l = m_later[i]; m_later.erase(m_later.begin() + i); Act(*l.action, l.play, 1); End(l.play); } else ++i; }
			for (auto& s : m_states) if (s.second.part < 1) s.second.part = std::min(1.0f, s.second.part + s.second.step * kFrames);
			Buses(); for (size_t i = 0; i < m_runs.size(); ++i) if (m_runs[i]->follow && !m_runs[i]->dead) Follow(m_runs[i]); for (size_t i = 0; i < m_music.size(); ++i) Step(m_music[i]);
			for (size_t i = 0; i < m_voices.size(); ++i) Mix(m_voices[i], out);  // (a playlist may add voices meanwhile)
			for (size_t i = 0; i < m_voices.size();) { if (m_voices[i]->ended) { delete m_voices[i]; m_voices[i] = m_voices.back(); m_voices.pop_back(); } else ++i; }
			for (size_t i = 0; i < m_runs.size();) { if (m_runs[i]->dead && !m_runs[i]->active) { if (m_runs[i]->held) End(m_runs[i]->play); delete m_runs[i]; m_runs[i] = m_runs.back(); m_runs.pop_back(); } else ++i; }
			for (size_t i = 0; i < m_music.size();) { Music* m = m_music[i]; if (!m->voices && ((m->stopping) || (m->started && !m->now && !m->waiting && !m->source && m->root->type != 12))) { for (Stretch* s : m->all) delete s; Play* p = m->play; delete m; m_music[i] = m_music.back(); m_music.pop_back(); End(p); } else ++i; }
			for (auto& w : m_wet) { Reverb& r = m_reverbs[w.first]; float loud = 0; for (float v : w.second) loud = std::max(loud, fabsf(v)); if (loud > 0) r.left = 15; if (r.left > 0 && r.level > 0) { r.Add(w.second.data(), out, kFrames); r.left -= kFrames / (float)kRate; } std::fill(w.second.begin(), w.second.end(), 0.0f); }
			// nothing louder than full
			float peak = 0; for (int i = 0; i < 2 * kFrames; ++i) peak = std::max(peak, fabsf(out[i])); m_peak = std::max(m_peak, peak); const float want = peak > 0.97f ? 0.97f / peak : 1, from = m_limit, to = want < m_limit ? want : std::min(want, m_limit + (1 - m_limit) * 0.05f + 0.0005f); for (int i = 0; i < kFrames; ++i) { const float g = from + (to - from) * std::min(1.0f, i * 4.0f / kFrames); for (int c = 0; c < 2; ++c) out[i * 2 + c] = std::clamp(out[i * 2 + c] * g, -1.0f, 1.0f); } m_limit = to; m_now += kFrames;
		}
		// what sounds now, for the log
		std::vector<std::string> List() { std::vector<std::string> all; char s[200]; for (Voice* v : m_voices) { std::string up; for (Node* n = v->node; n; n = n->up) { up += up.empty() ? "" : "<"; up += std::to_string(n->type); if (!n->up) up += ":" + std::to_string(n->id); } Bus* b = BusOf(v->node); snprintf(s, sizeof(s), "event %u object %u source %u (%s) %.1f dB, bus %u %.1f dB, left %.3f right %.3f, wet %.3f, filter %.0f%s%s%s", v->play->event, v->object->id, v->node->type == 2 ? v->node->source.id : 0, up.c_str(), v->loud, b ? b->id : 0, BusGain(b), v->gain[0][0], v->gain[1][0], v->wet[0], v->lpf, v->above ? "" : ", not heard", v->stopping ? ", stopping" : "", v->music ? ", music" : ""); all.push_back(s); } return all; }
	private:
		struct State { Id from = 0, to = 0; float part = 1, step = 0; }; struct Later { int64_t at; const Action* action; Play* play; };
		std::mutex m_lock, m_told; std::vector<std::function<void()>> m_asked, m_ready; Id m_lastPlay = 0; std::map<Id, std::pair<Id, Id>> m_playing; std::set<Id> m_known; std::deque<Told> m_out; std::set<uint32_t> m_silent;
		std::unordered_map<Id, Object*> m_objects; std::unordered_map<Id, Play*> m_plays; std::vector<Voice*> m_voices; std::vector<Run*> m_runs; std::vector<Music*> m_music; std::vector<Later> m_later; std::unordered_map<Id, State> m_states; std::unordered_map<Id, Sequence*> m_sequences; std::unordered_map<const Wave*, int> m_unused; std::unordered_map<Id, std::deque<Id>> m_history; std::unordered_map<Id, size_t> m_turn; std::unordered_map<const uint8_t*, std::weak_ptr<Wave>> m_waves;
		std::map<Id, std::vector<float>> m_wet; std::unordered_map<Id, Reverb> m_reverbs; struct Ducked { Bus* to; const Bus::Duck* duck; float db = 0; int64_t since = 0; bool on = false; }; std::unordered_map<Bus*, std::vector<Ducked>> m_ducks; std::unordered_map<Bus*, float> m_busDb; std::mt19937 m_random{ 12345 }; float m_limit = 1; int m_fresh = 0; int64_t m_order = 0;
		float Random(float a, float b) { return std::uniform_real_distribution<float>(a, b)(m_random); }

		void Tell(Play* p, uint32_t type, float beat = 0, float bar = 0, float grid = 0, float offset = 0) { if (!(p->flags & type)) return; std::lock_guard<std::mutex> hold(m_told); if (!m_silent.count(p->cookie)) m_out.push_back({ type, p->cookie, p->object->id, p->id, p->event, beat, bar, grid, offset }); }
		Play* Begin(Id id, Id event, Id object, uint32_t flags, uint32_t cookie) { Play* p = new Play; p->id = id; p->event = event; p->object = Of(object); p->flags = flags; p->cookie = cookie; p->holds = 1; m_plays[id] = p; return p; }
		void End(Play* p) { if (--p->holds) return; { std::lock_guard<std::mutex> hold(m_lock); m_playing.erase(p->id); } Tell(p, 1); m_plays.erase(p->id); delete p; }

		float Value(Id rtpc, const Object* o) const { if (o) { auto it = o->rtpc.find(rtpc); if (it != o->rtpc.end()) return it->second; } auto it = m_rtpc.find(rtpc); if (it != m_rtpc.end()) return it->second; auto d = lib.defaults.find(rtpc); return d == lib.defaults.end() ? 0 : d->second; }
		Id StateOf(Id group) const { auto it = m_states.find(group); return it == m_states.end() ? 0 : it->second.to; }
		float FromStates(const std::vector<StateUse>& use, int prop) const { float sum = 0; for (auto& u : use) { auto it = m_states.find(u.group); if (it == m_states.end()) continue; auto of = [&](Id s) { for (auto& p : u.states) if (p.first == s) { auto q = lib.states.find(p.second); if (q != lib.states.end()) return q->second.v[prop]; } return 0.0f; }; const State& s = it->second; sum += s.part >= 1 ? of(s.to) : of(s.from) + (of(s.to) - of(s.from)) * s.part; } return sum; }

		// ---- actions
		static bool Under(Node* n, Id target) { for (; n; n = n->up) if (n->id == target) return true; return false; }
		Bus* BusOf(Node* n) const { for (; n; n = n->up) if (n->bus) return lib.BusOf(n->bus); return nullptr; }
		bool UnderBus(Node* n, Id target) const { for (Bus* b = BusOf(n); b; b = b->up) if (b->id == target) return true; return false; }
		void Act(const Action& a, Play* p, int pass)
		{
			float wait = a.props.Has(P_Delay) ? (float)a.props.raw[P_Delay] : 0, fade = a.props.Has(P_Fade) ? (float)a.props.raw[P_Fade] : 0; for (auto& r : a.props.ranges) { int32_t lo, hi; memcpy(&lo, &r.low, 4); memcpy(&hi, &r.high, 4); if (r.id == P_Delay) wait += Random((float)lo, (float)hi); if (r.id == P_Fade) fade += Random((float)lo, (float)hi); }
			if (wait > 0 && !pass) { ++p->holds; m_later.push_back({ m_now + Frames(wait), &a, p }); return; } const unsigned kind = a.kind >> 8, scope = a.kind & 255; const bool everywhere = scope == 2 || scope == 4;
			auto mine = [&](Play* q, Node* n) { if (!everywhere && q->object != p->object) return false; if (q == p) return false; for (Id e : a.except) if (Under(n, e)) return false; return scope >= 4 && kind != 4 ? true : a.isBus ? UnderBus(n, a.target) : Under(n, a.target); };
			switch (kind)
			{
			case 1: StopWhere(mine, fade); for (size_t i = 0; i < m_later.size();) { Later& l = m_later[i]; Node* n = lib.Of(l.action->target); if (l.action->kind >> 8 == 4 && l.play != p && n && mine(l.play, n)) { Play* q = l.play; m_later.erase(m_later.begin() + i); End(q); } else ++i; } break;
			case 2: case 3: { const int by = kind == 2 ? 1 : -1; for (Voice* v : m_voices) if (!v->music && mine(v->play, v->node)) { v->pauses = std::max(0, v->pauses + by); v->pause.Go(v->pauses ? 0 : 1, std::max(10.0f, fade)); } for (Music* m : m_music) if (mine(m->play, m->root)) { m->pauses = std::max(0, m->pauses + by); m->pause.Go(m->pauses ? 0 : 1, std::max(10.0f, fade)); } if (a.isBus) if (Bus* b = lib.BusOf(a.target)) b->paused = kind == 2; break; }
			case 4: if (Node* n = lib.Of(a.target)) Start(n, p, p->object, nullptr, fade, m_now); break;
			case 6: case 7: if (a.isBus) { if (Bus* b = lib.BusOf(a.target)) { Ramp r; r.v = b->mute; r.Go(kind == 6 ? 0 : 1, fade); b->mute = r.v; b->muteTo = r.to; b->muteStep = r.step; } } break;
			}
		}
		template <class F> void StopWhere(F which, float ms)
		{
			for (size_t i = 0; i < m_voices.size(); ++i) { Voice* v = m_voices[i]; if (v->music || !which(v->play, v->node)) continue; for (Run* r = v->run; r; r = r->run) { r->dead = true; if (r->sequence) { auto it = m_sequences.find(r->sequence); if (it != m_sequences.end()) { it->second->items.clear(); } } } Stop(v, ms); }
			for (size_t i = 0; i < m_runs.size(); ++i) { Run* r = m_runs[i]; if (r->dead || r->sequence || !which(r->play, r->node)) continue;  // (what is over may have outlived its play)
				 r->dead = true; if (r->held) { r->held = false; End(r->play); } }
			for (Music* m : m_music) { bool hit = which(m->play, m->root); if (!hit) for (Node* n : m->path) hit |= which(m->play, n); if (!hit) continue; m->stopping = true; m->waiting = false; m->fade.Go(0, std::max(5.0f, ms)); }
		}
		void Stop(Voice* v, float ms) { if (v->stopping && ms > 5) return; v->stopping = true; if (v->fresh) { v->fade.v = 0; v->fade.to = 0; } else v->fade.Go(0, std::max(5.0f, ms)); }
		void Unloaded() { for (Voice* v : m_voices) if (!v->node->source.stream && v->node->type == 2 && !lib.Find(v->node->source, m_language)) Stop(v, 10); }

		// ---- starting what a node holds
		Id Choice(const Node* n, const Object* o) const { Id v = 0; if (n->byState) v = StateOf(n->group); else { auto it = o->switches.find(n->group); if (it != o->switches.end()) v = it->second; else { auto g = m_objects.find(kAll); if (g != m_objects.end()) { auto s = g->second->switches.find(n->group); if (s != g->second->switches.end()) v = s->second; } } } return v && n->choices.count(v) ? v : n->standard; }
		Id Pick(Node* n)
		{
			if (n->list.empty()) return n->children.empty() ? 0 : n->children[Random(0, 1) * 0.9999f * n->children.size()]; const size_t count = n->list.size(); if (n->sequence) { size_t& t = m_turn[n->id]; return n->list[t++ % count].first; } auto& past = m_history[n->id];
			std::vector<std::pair<Id, unsigned>> open; if (n->shuffle) { for (auto& c : n->list) if (std::find(past.begin(), past.end(), c.first) == past.end()) open.push_back(c); if (open.empty()) { const Id last = past.empty() ? 0 : past.back(); past.clear(); for (auto& c : n->list) if (c.first != last || count == 1) open.push_back(c); } } else { const size_t keep = std::min<size_t>(n->avoid, count - 1); while (past.size() > keep) past.pop_front(); for (auto& c : n->list) if (std::find(past.begin(), past.end(), c.first) == past.end()) open.push_back(c); }
			if (open.empty()) open = n->list; double all = 0; for (auto& c : open) all += std::max(1u, c.second); double at = Random(0, 1) * all; Id pick = open.back().first; for (auto& c : open) { at -= std::max(1u, c.second); if (at <= 0) { pick = c.first; break; } } past.push_back(pick); return pick;
		}
		void Order(Run* r) { r->order.clear(); if (r->node->list.empty()) r->order = r->node->children; else for (auto& c : r->node->list) r->order.push_back(c.first); if (!r->node->sequence) std::shuffle(r->order.begin(), r->order.end(), m_random); r->at = 0; }
		void Start(Node* n, Play* p, Object* o, Run* run, float fade, int64_t when, int depth = 0)
		{
			if (depth > 24) return;
			switch (n->type)
			{
			case 2: Sound(n, p, o, run, fade, when); break;
			case 5: if (!n->continuous) { if (Node* c = lib.Of(Pick(n))) Start(c, p, o, run, fade, when, depth + 1); break; } { Run* r = new Run{ n, p, o, run }; r->left = n->loops; Order(r); if (run) ++run->active; m_runs.push_back(r); Go(r, fade, when, depth); break; }
			case 6: if (n->follow) { Run* r = new Run{ n, p, o, run }; r->follow = r->held = true; r->current = Choice(n, o); if (run) ++run->active; ++p->holds; m_runs.push_back(r); Chosen(r, r->current, fade, when, depth); break; } { auto it = n->choices.find(Choice(n, o)); if (it != n->choices.end()) for (Id c : it->second) if (Node* k = lib.Of(c)) Start(k, p, o, run, fade, when, depth + 1); break; }
			case 9: for (Id c : n->children) if (Node* k = lib.Of(c)) Start(k, p, o, run, fade, when, depth + 1); break;
			case 10: case 12: case 13: { Music* m = new Music; m->play = p; m->object = o; m->root = n; ++p->holds; if (fade > 0) { m->fade.v = 0; m->fade.Go(1, fade); } m_music.push_back(m); break; }
			}
		}
		void Chosen(Run* r, Id value, float fade, int64_t when, int depth = 0) { auto it = r->node->choices.find(value); if (it != r->node->choices.end()) for (Id c : it->second) if (Node* k = lib.Of(c)) { auto f = r->node->fades.find(c); Start(k, r->play, r->object, r, std::max(fade, f == r->node->fades.end() || when < 0 ? 0.0f : 0.0f), when < 0 ? m_now : when, depth + 1); } }
		void Follow(Run* r)
		{
			const Id v = Choice(r->node, r->object); if (v == r->current) return; auto a = r->node->choices.find(r->current), b = r->node->choices.find(v); static const std::vector<Id> none; const auto &from = a == r->node->choices.end() ? none : a->second, &to = b == r->node->choices.end() ? none : b->second; r->current = v;
			for (Voice* w : m_voices) for (Run* q = w->run; q; q = q->run) if (q == r) { for (Id c : from) if (Under(w->node, c) && std::find(to.begin(), to.end(), c) == to.end()) { auto f = r->node->fades.find(c); Stop(w, f == r->node->fades.end() ? 0 : f->second.out); for (Run* i = w->run; i && i != r; i = i->run) i->dead = true; } break; }
			for (Id c : to) if (std::find(from.begin(), from.end(), c) == from.end()) if (Node* k = lib.Of(c)) { auto f = r->node->fades.find(c); Start(k, r->play, r->object, r, f == r->node->fades.end() ? 0 : f->second.in, m_now); }
		}
		// the next of a playlist
		void Go(Run* r, float fade, int64_t when, int depth)
		{
			for (int guard = 0; guard < 64; ++guard)
			{
				if (r->dead || r->order.empty() || m_fresh > 200) break; if (r->at >= r->order.size()) { if (r->left == 1) { r->dead = true; break; } if (r->left) --r->left; Order(r); } Node* c = lib.Of(r->order[r->at++]); if (!c) continue; const int before = r->active; ++r->active; Start(c, r->play, r->object, r, fade, when, depth + 1); --r->active; if (r->active > before) return;
			}
			r->dead = true; if (!r->active) Done(r->run, when);
		}
		// one thing in a container is over
		void Done(Run* r, int64_t when) { if (!r) return; --r->active; if (r->active > 0) return; if (r->sequence) { r->dead = true; auto it = m_sequences.find(r->sequence); if (it != m_sequences.end()) { it->second->active = 0; Tell(it->second->play, 2); Advance(it->second); } return; } if (r->follow && !r->dead) return; if (r->dead) { Done(r->run, when); return; } Go(r, 0, when, 0); }
		void Advance(Sequence* s)
		{
			while (s->playing && !s->active && !s->items.empty()) { Node* n = lib.Of(s->items.front()); s->items.pop_front(); if (!n) continue; Run* r = new Run{ n, s->play, s->play->object, nullptr }; r->sequence = s->play->id; m_runs.push_back(r); s->active = 1; r->active = 1; Start(n, s->play, s->play->object, r, 0, m_now); if (--r->active == 0) { r->dead = true; s->active = 0; } }
			if (s->closed && !s->active && s->items.empty()) { m_sequences.erase(s->play->id); End(s->play); delete s; }
		}
		std::shared_ptr<Wave> Get(const Source& s) { const Media* m = lib.Find(s, m_language); if (!m) { ++m_missing; return nullptr; } auto& kept = m_waves[m->data]; if (auto w = kept.lock()) return w; auto w = std::make_shared<Wave>(); if (!w->Open(m->data, m->size, lib.books)) { ++m_missing; return nullptr; } const uintptr_t a = (uintptr_t)m->data & ~(uintptr_t)16383; madvise((void*)a, std::min<size_t>(m->size, 1 << 20) + 16384, MADV_WILLNEED); kept = w; return w; }
		float Priority(Node* n) const { Node* own = n; while (own->up && !own->prioOver) own = own->up; return own->props.Has(P_Priority) ? own->props.v[P_Priority] : 50; }
		// room for one more under a limit: the least wanted, oldest one goes; false when that is the new one itself
		template <class F> bool Room(unsigned most, bool newest, float priority, F same) { unsigned count = 0; Voice* worst = nullptr; float low = 0; for (Voice* v : m_voices) { if (v->ended || v->stopping || !same(v)) continue; ++count; const float p = Priority(v->node); if (!worst || p < low || (p == low && (newest ? v->order > worst->order : v->order < worst->order))) { worst = v; low = p; } } if (count < most) return true; if (!worst || low > priority || (low == priority && newest)) return false; worst->stopping = true; worst->fade.Go(0, 10); return true; }
		void Sound(Node* n, Play* p, Object* o, Run* run, float fade, int64_t when)
		{
			if (!n->source.Plays()) return; auto w = Get(n->source); if (!w) return; const float priority = Priority(n);
			for (Node* k = n; k; k = k->up) if (k->most && (k->mostOver || !k->up) && !Room(k->most, k->killNewest, priority, [&](Voice* v) { return Under(v->node, k->id) && (k->global || v->object == o); })) return;
			for (Bus* b = BusOf(n); b; b = b->up) if (b->most && !Room(b->most, b->killNewest, priority, [&](Voice* v) { return UnderBus(v->node, b->id); })) return;
			Voice* v = New(n, p, o, w, when); v->run = run; if (run) ++run->active; if (fade > 0) { v->fade.v = 0; v->fade.Go(1, fade); } v->loops = n->props.Has(P_Loop) ? (unsigned)n->props.raw[P_Loop] : 1; if (w->m_loop && v->loops != 1) { v->loopFrom = w->m_loopFrom; v->loopTo = std::min(w->m_loopTo, w->m_samples); }
		}
		Voice* New(Node* n, Play* p, Object* o, std::shared_ptr<Wave> w, int64_t when) { Voice* v = new Voice; v->node = n; v->play = p; v->object = o; v->start = when; v->order = ++m_order; v->loopTo = w->m_samples; v->reader = std::make_unique<Reader>(w); for (Node* k = n; k; k = k->up) for (auto& r : k->props.ranges) { const float x = Random(r.low, r.high); if (r.id == P_Volume) v->volume += x; if (r.id == P_Pitch) v->pitch += x; if (r.id == P_Lpf) v->low += x; } ++p->holds; ++m_started; ++m_fresh; m_voices.push_back(v); m_loudest = std::max<unsigned>(m_loudest, (unsigned)m_voices.size()); return v; }
		void Finish(Voice* v, int64_t when) { if (v->ended) return; v->ended = true; if (v->music) { --v->music->voices; if (v->stretch) --v->stretch->voices; } Done(v->run, when); End(v->play); }

		// ---- buses
		void Buses()
		{
			for (auto& b : lib.buses) b.second->playing = 0; for (Voice* v : m_voices) if (v->above && !v->stopping) for (Bus* b = BusOf(v->node); b; b = b->up) ++b->playing;
			std::unordered_map<Bus*, float> ducked; for (auto& e : lib.buses) { Bus* b = e.second; if (b->ducks.empty()) continue; auto& list = m_ducks[b]; if (list.empty()) for (auto& d : b->ducks) { Ducked q; q.to = lib.BusOf(d.bus); q.duck = &d; list.push_back(q); } for (auto& q : list) { if (!q.to) continue; if (b->playing) { q.on = true; q.since = m_now; } else if (m_now - q.since > Frames(b->recovery)) q.on = false; const float full = fabsf(q.duck->volume), ms = (float)std::max(1, q.on ? q.duck->out : q.duck->in), step = full * kFrames / Frames(ms); q.db = q.on ? std::min(full, q.db + step) : std::max(0.0f, q.db - step); ducked[q.to] -= q.db; } }
			m_busDb.clear(); for (auto& e : lib.buses) { Bus* b = e.second; Ramp r; r.v = b->mute; r.to = b->muteTo; r.step = b->muteStep; b->mute = r.Next(kFrames); float db = b->props.v[P_BusVolume] + b->props.v[P_Volume] + FromStates(b->states, P_BusVolume) + FromStates(b->states, P_Volume); for (auto& q : b->rtpcs) if (q.param == P_BusVolume || q.param == P_Volume) db += q.curve.At(Value(q.id, nullptr)); auto d = ducked.find(b); if (d != ducked.end()) db += d->second; m_busDb[b] = db + ToDb(b->mute); }
		}
		float BusGain(Bus* b) { float db = 0; for (; b; b = b->up) db += m_busDb[b]; return db; }

		// ---- music
		std::vector<Node*> Path(Node* n, Object* o) const { std::vector<Node*> p{ n }; while (n && n->type == 12) { auto it = n->choices.find(Choice(n, o)); n = it == n->choices.end() || it->second.empty() ? nullptr : lib.Of(it->second[0]); if (n) p.push_back(n); if (p.size() > 16) break; } if (p.back()->type == 12) p.push_back(nullptr); return p; }
		static const Node* Meter(const Node* n) { while (!n->meter && n->up && n->up->type >= 10) n = n->up; return n; }
		Stretch* Segment(Music* m, Node* s, int64_t entry, float fade)
		{
			Stretch* q = new Stretch; q->node = s; q->entry = entry; q->exit = entry + std::max<int64_t>(kFrames, Frames(s->exit - s->entry)); if (fade > 0) { q->fade.v = 0; q->fade.Go(1, fade); } m->all.push_back(q); const int64_t begin = entry - Frames(s->entry);
			for (Id t : s->children) if (Node* track = lib.Of(t)) for (auto& c : track->clips)
			{
				const Source* from = nullptr; for (auto& x : track->sources) if (x.id == c.source) from = &x; if (!from || !from->Plays()) continue; auto w = Get(*from); if (!w || !w->m_samples) continue; int64_t start = begin + Frames(c.at + c.begin), stop = begin + Frames(c.at + c.length + c.end); if (stop <= m->clock) continue; int64_t skip = 0; if (start < m->clock) { skip = m->clock - start; start = m->clock; }
				Voice* v = New(track, m->play, m->object, w, start); v->music = m; v->stretch = q; v->stop = stop; v->loops = c.begin < 0 || c.end > 1 ? 0 : 1; ++m->voices; ++q->voices; const double at = c.begin * w->m_rate / 1000 + (double)skip * w->m_rate / kRate; int64_t sample = (int64_t)llround(at) % (int64_t)w->m_samples; if (sample < 0) sample += w->m_samples; if (sample) v->reader->Seek((uint32_t)sample);
			}
			return q;
		}
		void Leave(Stretch* s, float ms) { if (s && !s->stopping) { s->stopping = true; s->fade.Go(0, std::max(4.0f, ms)); } }
		void Source_(Music* m, const std::vector<Node*>& path, Id jump) { m->path = path; m->source = path.back(); if (m->source && m->source->type == 13) { m->walk.Make(m->source); if (jump) m->walk.Jump(jump); } }
		Node* NextSegment(Music* m) { if (!m->source) return nullptr; if (m->source->type == 10) { Node* s = m->source; m->source = nullptr; return s; } Node* s = lib.Of(m->walk.Next()); if (!s) m->source = nullptr; return s; }
		void Step(Music* m)
		{
			if (m->pauses && m->pause.v <= 0) return; if (m->stopping && m->fade.v <= 0) { for (Voice* v : m_voices) if (v->music == m) Finish(v, m_now); m->clock += kFrames; return; } const int64_t end = m->clock + kFrames;
			if (!m->started) { m->started = true; Source_(m, Path(m->root, m->object), 0); if (Node* s = NextSegment(m)) m->now = Segment(m, s, m->clock, 0); m->waiting = false; }
			if (m->seekTo >= 0 || m->seekPart >= 0) { if (m->now) { Node* s = m->now->node; const double all = s->exit - s->entry; double to = m->seekTo >= 0 ? m->seekTo : m->seekPart * all; m->seekTo = -1; m->seekPart = -1; Leave(m->now, 4); while (to >= all && all > 0) { Node* next = m->source ? NextSegment(m) : nullptr; to -= all; if (next) s = next; if (s->exit - s->entry > to) break; } m->now = Segment(m, s, m->clock - Frames(to), 0); } }
			if (!m->stopping && m->root->type == 12) Switch(m);
			if (m->waiting && m->when < end)
			{
				const Rule* r = m->rule; m->waiting = false; const int64_t at = std::max(m->when, m->clock); if (r && r->middle && lib.Of(r->middle)) { Leave(m->now, (float)r->outTime); m->now = Segment(m, lib.Of(r->middle), at, (float)r->midInTime); m->middle = true; }
				else { Stretch* old = m->now; Arrive(m, at, old); if (old) Leave(old, r ? (float)r->outTime : 0); }
			}
			if (m->now && m->now->exit < end)
			{
				Stretch* old = m->now; const int64_t at = old->exit; if (m->middle) { m->middle = false; Arrive(m, at, nullptr); } else { Node* s = m->stopping ? nullptr : NextSegment(m); m->now = s ? Segment(m, s, at, 0) : nullptr; } Beats(m, old, end); (void)old;
			}
			else if (m->now) Beats(m, m->now, end);
			for (size_t i = 0; i < m->all.size();) { Stretch* s = m->all[i]; if (s != m->now && !s->voices) { delete s; m->all.erase(m->all.begin() + i); } else ++i; }
		}
		void Arrive(Music* m, int64_t at, Stretch* old) { const Rule* r = m->rule; Source_(m, m->next, r ? r->jump : 0); int64_t entry = at; if (r && r->entry == 1 && old && !r->jump) entry = old->entry; Node* s = NextSegment(m); if (s && entry < at) { const int64_t all = std::max<int64_t>(1, Frames(s->exit - s->entry)); entry = at - (at - entry) % all; } m->now = s ? Segment(m, s, entry, r ? (float)r->inTime : 0) : nullptr; }
		void Switch(Music* m)
		{
			const std::vector<Node*> path = Path(m->root, m->object); if (path == (m->waiting || m->middle ? m->next : m->path)) return; if (!m->waiting && !m->middle && path == m->path) return; if (m->waiting && path == m->path) { m->waiting = false; return; } if (m->middle) { m->next = path; return; }
			size_t k = 0; while (k < path.size() && k < m->path.size() && path[k] == m->path[k]) ++k; Node* where = k ? path[k - 1] : m->root; const Rule* rule = nullptr; auto fits = [&](int id, const std::vector<Node*>& p, const Node* extra) { if (id == -1) return true; if (extra && (Id)id == extra->id) return true; for (size_t i = k; i < p.size(); ++i) if (p[i] ? p[i]->id == (Id)id : id == 0) return true; return false; };
			for (auto& r : where->rules) if (fits(r.src, m->path, m->now ? m->now->node : nullptr) && fits(r.dst, path, nullptr)) rule = &r; m->rule = rule; m->next = path; m->waiting = true; m->when = m->clock;
			if (m->now && rule) { const Node* t = Meter(m->now->node); const double beat = t->Beat(), grid = t->grid > 0 ? t->grid : beat * t->beats; auto next = [&](double each, double off) { const double at = (m->clock - m->now->entry) * 1000.0 / kRate - off; return m->now->entry + Frames(off + ceil(at / each - 1e-6) * each); }; switch (rule->sync) { case 1: m->when = next(grid, t->gridOffset); break; case 2: m->when = next(beat * t->beats, 0); break; case 3: m->when = next(beat, 0); break; case 7: m->when = m->now->exit; break; } if (m->when > m->now->exit) m->when = m->now->exit; }
		}
		void Beats(Music* m, Stretch* s, int64_t end)
		{
			if (!(m->play->flags & 0xff00)) return; const Node* t = Meter(s->node); const double beat = t->Beat(), bar = beat * t->beats, grid = t->grid > 0 ? t->grid : bar; const float b = (float)beat / 1000, r = (float)bar / 1000, g = (float)grid / 1000, o = (float)t->gridOffset / 1000; if (!s->entered) { if (s->entry >= end) return; s->entered = true; s->beat = s->entry < m->clock ? (int64_t)ceil((m->clock - s->entry) * 1000.0 / kRate / beat) : 0; s->grid = s->entry < m->clock ? (int64_t)ceil((m->clock - s->entry) * 1000.0 / kRate / grid) : 0; Tell(m->play, 0x400, b, r, g, o); }
			const int64_t to = std::min(end, s->exit); for (; s->entry + Frames(s->beat * beat) < to; ++s->beat) { Tell(m->play, 0x100, b, r, g, o); if (s->beat % t->beats == 0) Tell(m->play, 0x200, b, r, g, o); } for (; s->entry + Frames(t->gridOffset + s->grid * grid) < to; ++s->grid) Tell(m->play, 0x1000, b, r, g, o); if (s->exit < end) Tell(m->play, 0x800, b, r, g, o);
		}

		// ---- one voice into the mix
		void Mix(Voice* v, float* out)
		{
			if (v->ended) return; Music* const m = v->music; if (m ? (m->pauses && m->pause.v <= 0) : (v->pauses && v->pause.v <= 0)) return; const int64_t clock = m ? m->clock : m_now; if (v->stopping && v->fade.v <= 0) { Finish(v, m_now); return; } if (v->start >= clock + kFrames) return; Bus* const bus = BusOf(v->node); if (!m) for (Bus* b = bus; b; b = b->up) if (b->paused) return;
			// volume, pitch and filter from the sound up to its root
			Object* const o = v->object; float db = v->volume, pitch = v->pitch, low = v->low, linear = 1, pan = 0, auxDb = 0; bool panned = false; const Node *place = nullptr, *aux = nullptr, *rules = nullptr; const Node* from = nullptr;
			for (Node* n = v->node; n; from = n, n = n->up)
			{
				db += n->props.v[P_Volume] + FromStates(n->states, P_Volume); pitch += n->props.v[P_Pitch] + FromStates(n->states, P_Pitch); low += n->props.v[P_Lpf] + FromStates(n->states, P_Lpf); auxDb += n->props.v[P_AuxVolume]; if (n->props.Has(P_OutVolume)) db += n->props.v[P_OutVolume]; if (n->props.Has(P_PanX)) { pan += n->props.v[P_PanX]; panned = true; }
				auto one = [&](const Rtpc& q) { const float x = q.curve.At(Value(q.id, o)); switch (q.param) { case 0: db += x; break; case 2: pitch += x; break; case 3: low += x; break; case 20: pan += x; panned = true; break; case 22: db += x; break; } }; for (auto& q : n->rtpcs) one(q);
				if (n->type == 9 && from) for (auto& l : n->layers) { auto it = l.children.find(from->id); if (it == l.children.end()) continue; if (!it->second.p.empty()) linear *= std::clamp(it->second.Raw(Value(l.by, o)), 0.0f, 1.0f); for (auto& q : l.rtpcs) one(q); }
				if (!place && (n->posOver || !n->up)) place = n; if (!aux && (n->auxOver || !n->up)) aux = n; if (!rules && (n->voicesOver || !n->up)) rules = n;
			}
			db += BusGain(bus); const Wave& w = v->reader->Of(); const unsigned channels = w.m_channels; float want[2] = { 0, 0 }; float wet = 0, best = -200, bestLow = 0; const float base = db;
			if (place->is3d && place->posType == 3)
			{
				auto att = lib.attenuations.find(place->attenuation); const Attenuation* a = att == lib.attenuations.end() ? nullptr : &att->second; const float blockDb = lib.blocked[0][0].At(o->obstruction * 100) + lib.blocked[1][0].At(o->occlusion * 100), blockLow = lib.blocked[0][1].At(o->obstruction * 100) + lib.blocked[1][1].At(o->occlusion * 100);
				for (int i = 0; i < 8; ++i)
				{
					const Listener& l = m_listeners[i]; if (!(o->listeners >> i & 1) || !l.on) continue; const Vec d = o->at - l.at; const float far = sqrtf(d.Dot(d)), x = far / std::max(0.001f, o->scale); const float dry = base + blockDb + (a && a->Of(0) ? a->Of(0)->At(x) : 0), g = ToGain(dry); const float lp = blockLow + (a && a->Of(2) ? a->Of(2)->At(x) : 0); if (dry > best) { best = dry; bestLow = lp; }
					const float spread = a && a->Of(3) ? std::clamp(a->Of(3)->At(x) / 100, 0.0f, 1.0f) : 0; float side = 0; if (l.spatial && far > 0.001f) { Vec right = l.top.Cross(l.front); const float n = sqrtf(right.Dot(right)); if (n > 0) side = right.Dot(d) / (n * far); } side = std::clamp(side * (1 - spread), -1.0f, 1.0f); want[0] += g * sqrtf((1 - side) / 2); want[1] += g * sqrtf((1 + side) / 2); wet = std::max(wet, ToGain(base + auxDb + blockDb + (a && a->Of(1) ? a->Of(1)->At(x) : 0)));
				}
				low += bestLow; db = best;
			}
			else { const float g = ToGain(db), side = panned ? std::clamp(pan / 100, -1.0f, 1.0f) : 0; want[0] = g * sqrtf((1 - side) / 2); want[1] = g * sqrtf((1 + side) / 2); wet = ToGain(db + auxDb); }
			const float shape = linear * v->fade.Next(kFrames) * v->pause.Next(kFrames) * (m ? m->fade.v * m->pause.v * (v->stretch ? v->stretch->fade.v : 1) : 1); v->loud = db + ToDb(linear); const float each = channels == 2 ? 1.41421356f : 1; for (float& g : want) g = std::min(g * each, channels == 2 ? ToGain(db) * 1.0f : 1e9f) * shape; wet *= shape * (channels == 2 ? 0.7f : 1);
			// too soft to hear: over, or going on without being heard
			const bool heard = v->loud > lib.threshold; if (!heard && !m) { if (rules->below == 1) { for (Run* q = v->run; q && !q->follow; q = q->run) q->dead = true; Finish(v, m_now); return; } }  // (with the list it is from, which would otherwise go through its sounds for ever)
			const double step = (double)w.m_rate / kRate * pow(2.0, std::clamp(pitch, -4800.0f, 4800.0f) / 1200); if (!heard && !v->above && rules->below == 2 && !m && !v->stopping)
			{
				v->fresh = false; if (rules->queue == 1) v->skipped += step * kFrames; if (rules->queue == 1 && v->loops && v->reader->At() + v->skipped >= (double)w.m_samples * v->loops) { Finish(v, m_now); return; } return;
			}
			if (heard && !v->above && !v->fresh && rules->below == 2 && !m) { if (rules->queue == 0) { v->reader->Seek(0); v->in.clear(); v->at = 0; } else if (rules->queue == 1 && v->skipped > 0 && v->loopTo > v->loopFrom) { uint64_t to = v->reader->At() + (uint64_t)v->skipped; if (to >= v->loopTo) to = v->loopFrom + (to - v->loopFrom) % (v->loopTo - v->loopFrom); v->reader->Seek((uint32_t)to); v->in.clear(); v->at = 0; } v->skipped = 0; } v->above = heard;
			// samples at the pitch it has
			int first = (int)std::max<int64_t>(0, v->start - clock), last = kFrames; if (v->stop < clock + kFrames) last = (int)std::max<int64_t>(0, v->stop - clock); const int count = last - first; int done = 0; float* const b = m_block; bool over = false;
			if (count > 0)
			{
				const size_t need = (size_t)(v->at + step * count) + 4; if (v->in.empty()) { v->in.assign(channels, 0.0f); v->at += 1; } size_t have = v->in.size() / channels; while (have < need + 1 && !v->over) { const uint32_t to = v->loops == 1 ? w.m_samples : v->loopTo, at = v->reader->At(); if (at >= to) { if (v->loops == 1) { v->over = true; break; } if (v->loops) --v->loops; v->reader->Seek(v->loopFrom); continue; } const unsigned ask = (unsigned)std::min<size_t>(need + 1 - have, to - at); v->in.resize((have + ask) * channels); const unsigned got = v->reader->Read(&v->in[have * channels], ask); v->in.resize((have + got) * channels); have += got; if (!got) { v->over = true; break; } }
				const size_t ends = have; if (v->over) { v->in.resize((have + 3) * channels, 0.0f); have += 3; } const float* const in = v->in.data(); double at = v->at; for (; done < count; ++done, at += step) { const size_t i = (size_t)at; if (i >= ends || i + 2 >= have) { over = v->over; break; } const float t = (float)(at - i); for (unsigned c = 0; c < channels; ++c) { const float p0 = in[(i - 1) * channels + c], p1 = in[i * channels + c], p2 = in[(i + 1) * channels + c], p3 = in[(i + 2) * channels + c]; b[done * channels + c] = p1 + 0.5f * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0))); } }
				const size_t drop = std::min((size_t)at - 1, ends); if (v->over) v->in.resize(ends * channels); v->in.erase(v->in.begin(), v->in.begin() + drop * channels); v->at = at - drop; if (v->over && v->in.size() <= channels) over = true;
			}
			// the low pass of the original: straight down to 7000 Hz at 30, then ever lower
			low = std::clamp(low, 0.0f, 100.0f); if (low > 0.3f) { if (fabsf(low - v->lpf) > 0.2f) { v->lpf = low; const float f = low < 30 ? 7000 + 433.33334f * (30 - low) : powf(1.88625f, 16.79744f - low * 0.0949f), k = tanf((float)M_PI * std::min(f, 21000.0f) / kRate), n = 1 / (1 + 1.41421356f * k + k * k); v->c[0] = k * k * n; v->c[1] = 2 * v->c[0]; v->c[2] = v->c[0]; v->c[3] = 2 * (k * k - 1) * n; v->c[4] = (1 - 1.41421356f * k + k * k) * n; } for (unsigned c = 0; c < channels; ++c) { float* s = v->state[c]; for (int i = 0; i < done; ++i) { const float x = b[i * channels + c], y = v->c[0] * x + s[0]; s[0] = v->c[1] * x - v->c[3] * y + s[1]; s[1] = v->c[2] * x - v->c[4] * y; b[i * channels + c] = y; } } } else v->lpf = -1;
			if (v->fresh) { v->gain[0][0] = want[0]; v->gain[1][0] = want[1]; v->wet[0] = wet; v->fresh = false; } const float g0 = v->gain[0][0], g1 = v->gain[1][0], s0 = (want[0] - g0) / kFrames, s1 = (want[1] - g1) / kFrames; float* const to = out + first * 2; if (channels == 1) for (int i = 0; i < done; ++i) { to[i * 2] += b[i] * (g0 + s0 * i); to[i * 2 + 1] += b[i] * (g1 + s1 * i); } else for (int i = 0; i < done; ++i) { to[i * 2] += b[i * 2] * (g0 + s0 * i); to[i * 2 + 1] += b[i * 2 + 1] * (g1 + s1 * i); }
			if (aux->useAux && wet > 0.0005f) for (const Send& s : o->sends) { Bus* x = lib.BusOf(s.bus); if (!x || s.level <= 0) continue; auto& room = m_wet[s.bus]; if (room.empty()) { room.assign(kFrames, 0.0f); Prepare(x); } const float a = s.level * x->speakers * ToGain(BusGain(x)), w0 = v->wet[0] * a, w1 = (wet - v->wet[0]) * a / kFrames; if (channels == 1) for (int i = 0; i < done; ++i) room[first + i] += b[i] * (w0 + w1 * i); else for (int i = 0; i < done; ++i) room[first + i] += (b[i * 2] + b[i * 2 + 1]) * 0.5f * (w0 + w1 * i); }
			v->gain[0][0] = want[0]; v->gain[1][0] = want[1]; v->wet[0] = wet; if (over || v->stop <= clock + kFrames) Finish(v, m_now + first + done);
		}
		void Prepare(Bus* b)
		{
			Reverb& r = m_reverbs[b->id]; if (b->effects.empty()) return; auto it = lib.effects.find(b->effects[0]); if (it == lib.effects.end()) return; const auto& d = it->second.data; auto f = [&](size_t o) { float v = 0; if (o + 4 <= d.size()) memcpy(&v, &d[o], 4); return v; }; const unsigned kind = it->second.plugin >> 16;
			if (kind == 0x76) r.Make(f(0), f(4), 2 * std::max(ToGain(f(80)), ToGain(f(76))), f(89)); else if (kind == 0x73) r.Make(f(0), 1 / std::max(0.1f, f(4)), ToGain(f(20)) * 2, 0);
		}
		float m_block[kFrames * 2];
		friend struct Peek;
	public:
		// fades that belong to whole pieces of music, once a buffer; called after Render's mixing through Tick
		void Tick() { for (Music* m : m_music) { if (m->pauses && m->pause.v <= 0) continue; m->fade.Next(kFrames); m->pause.Next(kFrames); for (Stretch* s : m->all) { s->fade.Next(kFrames); if (s->stopping && s->fade.v <= 0) for (Voice* v : m_voices) if (v->stretch == s && !v->ended) Finish(v, m_now); } m->clock += kFrames; } }
	};
}
