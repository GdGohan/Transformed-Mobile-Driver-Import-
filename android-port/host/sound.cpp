#include <unistd.h>
// The game's sound on Android: the engine in sound_engine.h on a thread of its own, played with AAudio, and the functions the game calls.
// SASRT_SOUND: null = everything runs but nothing is played, mute = the same with the phone's output open and given silence, file = the same, written to sound.raw next to the log (48000 Hz, stereo, 16 bits).
#include "guest.h"
#include "run.h"
#include "sound_engine.h"
#include "movie.h"
#include <aaudio/AAudio.h>
#include <atomic>
#include <jni.h>
#include <pthread.h>
#include <sys/resource.h>
bool HostInFront();  // (app.cpp, main.cpp)
namespace
{
	sound::Engine* g_engine; std::atomic<bool> g_open; std::vector<u8> g_books; std::atomic<bool> g_lost; pthread_t g_thread; std::mutex g_packages;
	// the movie that plays, its clock the sound that has been made since its first picture was ready
	std::mutex g_movieLock; std::unique_ptr<movie::Movie> g_movie; double g_movieSound, g_movieAt; bool g_movieHeard, g_movieGoes;
	double MovieTime() { return g_movieGoes ? std::max(0.0, g_movieSound + std::min(0.03, Seconds() - g_movieAt) - 0.05) : -1; }  // (what is made now is heard ~50 ms later)
	void AddMovie(float* out) { std::lock_guard<std::mutex> hold(g_movieLock); if (!g_movie || !g_movie->m_ready) return; g_movieGoes = true; float gone[2 * sound::kFrames]; if (g_movieHeard) g_movie->Sound(out, sound::kFrames); else { memset(gone, 0, sizeof(gone)); g_movie->Sound(gone, sound::kFrames); } g_movieSound += double(sound::kFrames) / sound::kRate; g_movieAt = Seconds(); }
	bool Books()
	{
		auto take = [](std::vector<u8> v) { if (v.size() < 2396 + 1000) return false; g_books = std::move(v); auto& b = g_engine->lib.books; b.m_at.resize(599); memcpy(b.m_at.data(), g_books.data(), 2396); b.m_data = g_books.data() + 2396; return true; };
		auto all = [](const std::string& p) { std::vector<u8> v; if (FILE* f = fopen(p.c_str(), "rb")) { fseek(f, 0, SEEK_END); v.resize(ftell(f)); rewind(f); v.resize(fread(v.data(), 1, v.size(), f)); fclose(f); } return v; };
		if (take(all(HostPath("Data\\sound\\books.bin", false)))) return true;
		// otherwise from the game's own program, whose Vorbis decoder has them: 599 pointers, 71991 bytes from the first to the last
		const std::vector<u8> b = all(HostPath("ASN_App_PcDx9_Final.exe", false)); auto u = [&](size_t o) { u32 v = 0; if (o + 4 <= b.size()) memcpy(&v, &b[o], 4); return v; }; if (b.size() < 4096 || b[0] != 'M') return false; const u32 pe = u(0x3c), count = u(pe + 6) & 0xffff, first = pe + 24 + (u(pe + 20) & 0xffff), base = u(pe + 52);
		auto place = [&](u32 va) -> size_t { for (u32 i = 0; i < count; ++i) { const u32 s = first + i * 40, at = u(s + 12); if (va - base >= at && va - base < at + u(s + 16)) return va - base - at + u(s + 20); } return 0; };
		for (size_t o = 0; o + 2396 <= b.size(); o += 4) { const u32 a = u(o); if (u(o + 598 * 4) - a != 71991) continue; bool good = true; for (int i = 0; i < 598 && good; ++i) good = u(o + i * 4) < u(o + i * 4 + 4); const size_t data = good ? place(a) : 0; if (!data || data + 71991 > b.size()) continue; std::vector<u8> v(2396 + 71991); for (int i = 0; i < 599; ++i) { const u32 d = u(o + i * 4) - a; memcpy(&v[i * 4], &d, 4); } memcpy(&v[2396], &b[data], 71991); return take(v); }
		return false;
	}
	void OnError(AAudioStream*, void*, aaudio_result_t) { g_lost = true; }  // (headphones in or out)
	AAudioStream* Open()
	{
		AAudioStreamBuilder* b = nullptr; if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return nullptr; AAudioStreamBuilder_setSampleRate(b, sound::kRate); AAudioStreamBuilder_setChannelCount(b, 2); AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT); AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_GAME); AAudioStreamBuilder_setContentType(b, AAUDIO_CONTENT_TYPE_SONIFICATION); AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY); AAudioStreamBuilder_setBufferCapacityInFrames(b, 4096); AAudioStreamBuilder_setErrorCallback(b, OnError, nullptr);
		AAudioStream* s = nullptr; const aaudio_result_t r = AAudioStreamBuilder_openStream(b, &s); AAudioStreamBuilder_delete(b); if (r != AAUDIO_OK) { Log("sound: no output (%s)", AAudio_convertResultToText(r)); return nullptr; } const int size = AAudioStream_setBufferSizeInFrames(s, 2048); g_lost = false; AAudioStream_requestStart(s); Log("sound: output open, %d frames kept ready of %d", size, AAudioStream_getBufferCapacityInFrames(s)); return s;
	}
	void* Thread(void*)
	{
		pthread_setname_np(pthread_self(), "sound"); setpriority(PRIO_PROCESS, 0, -16); const char* how = getenv("SASRT_SOUND"); const std::string to = how ? how : ""; const bool play = to.empty() || to == "mute"; FILE* file = to == "file" ? fopen((g_gameFolder + "/sound.raw").c_str(), "wb") : nullptr; AAudioStream* stream = nullptr; double due = Seconds(), report = Seconds() + 10, spent = 0; int blocks = 0, retry = 0; float out[2 * sound::kFrames]; int late = 0;
		while (g_open)
		{
			if (!HostInFront()) { if (stream) { AAudioStream_close(stream); stream = nullptr; } retry = 0; usleep(30000); due = Seconds(); continue; }
			if (play && (!stream || g_lost) && retry-- <= 0) { if (stream) { late += AAudioStream_getXRunCount(stream); AAudioStream_close(stream); } stream = Open(); retry = 100; }
			const double t = Seconds(); { std::lock_guard<std::mutex> hold(g_packages); g_engine->Render(out); g_engine->Tick(); } AddMovie(out); spent += Seconds() - t; ++blocks;
			if (to == "mute") memset(out, 0, sizeof(out));
			if (stream) { if (AAudioStream_write(stream, out, sound::kFrames, 200000000) < 0) g_lost = true; }
			else { if (file) { int16_t s[2 * sound::kFrames]; for (int i = 0; i < 2 * sound::kFrames; ++i) s[i] = int16_t(out[i] * 32767); fwrite(s, sizeof(s), 1, file); } due += double(sound::kFrames) / sound::kRate; const double wait = due - Seconds(); if (wait > 0) usleep(useconds_t(wait * 1e6)); else if (wait < -0.5) due = Seconds(); }
			if (Seconds() > report) { report = Seconds() + 10; Log("sound: %zu voices, %u started, %u not found, %.2f ms a buffer of 10.7, highest %.2f, %d gaps", g_engine->Voices(), g_engine->m_started, g_engine->m_missing, spent * 1000 / std::max(1, blocks), g_engine->m_peak, late + (stream ? AAudioStream_getXRunCount(stream) : 0)); if (getenv("SASRT_SOUNDLIST")) { std::lock_guard<std::mutex> hold(g_packages); for (auto& s : g_engine->List()) Log("  %s", s.c_str()); } g_engine->m_peak = 0; spent = 0; blocks = 0; if (file) fflush(file); }
		}
		if (stream) AAudioStream_close(stream); if (file) fclose(file); return nullptr;
	}
	u32 h_SndHash(const char* s) { return s ? sound::Hash(s) : 0; }
	int h_SndStart() { if (g_engine) return 1; g_engine = new sound::Engine; if (!Books()) Log("sound: no code books found; music will be missing"); g_open = true; pthread_create(&g_thread, nullptr, Thread, nullptr); return 1; }
	// (speech in a language whose file the player has not copied: the English)
	int h_SndPackage(const char* name) { if (!g_engine) return 0; if (!strncmp(name, "Streams", 7) && access(HostPath((std::string("Data\\sound\\") + name).c_str(), false).c_str(), R_OK)) { Log("sound package %s: not there, the English one instead", name); name = "StreamsEng.pck"; } std::lock_guard<std::mutex> hold(g_packages); const bool good = g_engine->lib.Package(HostPath((std::string("Data\\sound\\") + name).c_str(), false)); g_engine->lib.Link(); Log("sound package %s: %s; %zu objects, %zu streams, %d not understood", name, good ? "there" : "not there", g_engine->lib.nodes.size(), g_engine->lib.streams.size(), g_engine->lib.bad); return good; }
	void h_SndLanguage(const char* name) { if (g_engine) g_engine->Language(name); }
	void h_SndCommit() { if (g_engine) g_engine->Commit(); } int h_SndTake(sound::Told* t) { return g_engine && g_engine->Take(*t); }
	int h_SndBank(u32 id, int on) { if (!g_engine) return 2; if (g_engine->lib.banks.empty()) return 1;  // (without the sound files the game runs in silence)
		const int had = g_engine->Loaded(id); if (had < 0) { Log("sound: bank %u is not there", id); return 66; } if (on && had) return 69; if (getenv("SASRT_SOUNDLIST")) Log("sound: bank %u %s", id, on ? "loaded" : "unloaded"); return g_engine->Load(id, on != 0) ? 1 : 2; }
	void h_SndObject(u32 id, int on) { if (g_engine) g_engine->Know(id, on != 0); }
	u32 h_SndPost(u32 event, u32 object, u32 flags, u32 cookie)
	{
		if (!g_engine) return 0; const u32 id = g_engine->Post(event, object, flags, cookie); if (id) return id; static int told; if (told++ > 200) return 0; auto it = g_engine->lib.events.find(event); std::string banks; if (it != g_engine->lib.events.end()) for (auto* b : it->second.banks) banks += " " + std::to_string(b->id) + (b->loaded ? "+" : "-");
		Log("sound: event %u on %u refused; %s%s", event, object, it == g_engine->lib.events.end() ? "unknown" : "banks", banks.c_str()); return 0;
	}
	int h_SndPlaying(u32 object, u32* ids, int room) { if (!g_engine) return 0; const auto v = g_engine->Playing(object); for (int i = 0; ids && i < room && i < int(v.size()); ++i) ids[i] = v[i]; return int(v.size()); }
	u32 h_SndEventOf(u32 play) { return g_engine ? g_engine->EventOf(play) : 0; }
	void h_SndStop(u32 object) { if (g_engine) g_engine->StopObject(object); } void h_SndStopPlay(u32 play, int ms) { if (g_engine) g_engine->StopPlay(play, float(ms)); }
	void h_SndForget(u32 cookie, u32 play) { if (g_engine) g_engine->Forget(cookie, play); } void h_SndRtpc(u32 id, u32 object, float v, int reset) { if (g_engine) g_engine->SetRtpc(id, object, v, reset != 0); }
	void h_SndSwitch(u32 group, u32 v, u32 object) { if (g_engine) g_engine->SetSwitch(group, v, object); } void h_SndState(u32 group, u32 v) { if (g_engine) g_engine->SetState(group, v); }
	void h_SndSeek(u32 event, u32 object, int ms, float part) { if (g_engine) g_engine->Seek(event, object, ms, part); }
	void h_SndPosition(u32 object, const float* v) { if (!g_engine) return; const sound::Vec at{ v[0], v[1], v[2] }, front{ v[3], v[4], v[5] }; g_engine->Do([=] { auto* o = g_engine->Of(object); o->at = at; o->front = front; }); }
	void h_SndListener(u32 i, const float* v) { if (!g_engine || i > 7) return; sound::Listener l; l.front = { v[0], v[1], v[2] }; l.top = { v[3], v[4], v[5] }; l.at = { v[6], v[7], v[8] }; g_engine->Do([=] { auto& q = g_engine->m_listeners[i]; q.at = l.at; q.front = l.front; q.top = l.top; }); }
	void h_SndListenerMode(u32 i, int on, int spatial) { if (!g_engine || i > 7) return; g_engine->Do([=] { auto& q = g_engine->m_listeners[i]; if (on >= 0) q.on = on != 0; if (spatial >= 0) q.spatial = spatial != 0; }); }
	void h_SndObjectListeners(u32 object, u32 mask) { if (g_engine) g_engine->Do([=] { g_engine->Of(object)->listeners = mask; }); } void h_SndObjectScale(u32 object, float s) { if (g_engine) g_engine->Do([=] { g_engine->Of(object)->scale = s; }); }
	void h_SndObjectBlocked(u32 object, u32 listener, float a, float b) { if (g_engine && !listener) g_engine->Do([=] { auto* o = g_engine->Of(object); o->obstruction = a; o->occlusion = b; }); }
	void h_SndObjectSends(u32 object, const sound::Send* v, u32 n) { if (!g_engine) return; std::vector<sound::Send> s; if (v) s.assign(v, v + std::min(n, 8u)); g_engine->Do([=] { g_engine->Of(object)->sends = s; }); }
	void h_SndAuxVolume(u32 bus, float v) { if (g_engine) g_engine->Do([=] { if (auto* b = g_engine->lib.BusOf(bus)) b->speakers = v; }); }
	u32 h_SndSequence(u32 object, u32 flags, u32 cookie) { return g_engine ? g_engine->OpenSequence(object, flags, cookie) : 0; } void h_SndSequenceAdd(u32 id, u32 node) { if (g_engine) g_engine->Enqueue(id, node); } void h_SndSequencePlay(u32 id) { if (g_engine) g_engine->SequencePlay(id); } void h_SndSequenceClose(u32 id) { if (g_engine) g_engine->SequenceClose(id); }
	u32 h_SndDialogue(u32 event, const u32* v, u32 n) { return g_engine ? g_engine->Choose(event, v, n) : 0; }
	// starts a movie; 0 when it is not there
	int h_MovieOpen(const char* name, int loop, int heard)
	{
		h_SndStart(); std::unique_ptr<movie::Movie> m(new movie::Movie); const std::string path = HostPath((std::string("Data\\Movies\\") + name + ".usm").c_str(), false); const bool good = m->Open(path.c_str(), loop != 0); Log("movie %s: %s", name, good ? "opened" : "not there"); { std::lock_guard<std::mutex> hold(g_movieLock); std::swap(g_movie, m); if (!good) g_movie.reset(); g_movieSound = 0; g_movieGoes = false; g_movieHeard = heard != 0; } return good;
	}
	void h_MovieStop() { std::unique_ptr<movie::Movie> m; std::lock_guard<std::mutex> hold(g_movieLock); std::swap(g_movie, m); g_movieGoes = false; }
	// 0 no movie, 1 not ready, 2 playing, 3 over
	int h_MovieState(int* width, int* height) { std::lock_guard<std::mutex> hold(g_movieLock); if (!g_movie) return 0; if (!g_movieGoes) return 1; *width = g_movie->m_width; *height = g_movie->m_height; return !*width || g_movie->Over(MovieTime()) ? 3 : 2; }
	int h_MovieDue() { std::lock_guard<std::mutex> hold(g_movieLock); return g_movie && g_movieGoes && g_movie->Due(MovieTime()); }
	int h_MoviePicture(u8* to, int pitch) { std::lock_guard<std::mutex> hold(g_movieLock); return g_movie && g_movie->Take(MovieTime(), to, pitch); }
#define S(n) { "_h_Snd" #n, (void*)&h_Snd##n }
	const Export snd[] = { S(Hash), S(Start), S(Package), S(Language), S(Commit), S(Take), S(Bank), S(Object), S(Post), S(Playing), S(EventOf), S(Stop), S(StopPlay), S(Forget), S(Rtpc), S(Switch), S(State), S(Seek), S(Position), S(Listener), S(ListenerMode), S(ObjectListeners), S(ObjectScale), S(ObjectBlocked), S(ObjectSends), S(AuxVolume), S(Sequence), S(SequenceAdd), S(SequencePlay), S(SequenceClose), S(Dialogue), { "_h_MovieOpen", (void*)&h_MovieOpen }, { "_h_MovieStop", (void*)&h_MovieStop }, { "_h_MovieState", (void*)&h_MovieState }, { "_h_MovieDue", (void*)&h_MovieDue }, { "_h_MoviePicture", (void*)&h_MoviePicture } };
	EXPORTS(snd);

	// The start screen's sound (app/java/nl/sasrt/Sound.java): the game's own menu music and menu sounds, by the same engine, in the start screen's process.
	// Everything of it happens on its thread; the start screen only says what it wants.
	std::string g_menuOptions; std::atomic<bool> g_menuOn; bool g_menuThere; pthread_t g_menuThread; std::atomic<u32> g_menuMusic; std::mutex g_menuLock; std::vector<u32> g_menuSounds;
	bool MenuLoad()
	{
		static bool good; if (good) return true; g_engine = new sound::Engine; if (!Books()) Log("start screen: no code books found"); bool all = true;
		for (const char* p : { "StreamsMulti.pck", "SoundBanks.pck" }) all &= g_engine->lib.Package(HostPath((std::string("Data\\sound\\") + p).c_str(), false));
		if (!all) { Log("start screen: no sound files"); return false; }
		g_engine->lib.Link(); for (auto& b : g_engine->lib.banks) g_engine->Load(b.first, true); g_engine->Know(1, true);
		for (const char* v : { "Slider_Music", "Slider_SFX" }) g_engine->SetRtpc(sound::Hash(v), sound::kAll, 75, false);  // (as the game has them at first)
		g_engine->SetState(sound::Hash("MixStates"), sound::Hash("Frontend")); return good = true;
	}
	void* MenuThread(void*)
	{
		pthread_setname_np(pthread_self(), "menu sound"); setpriority(PRIO_PROCESS, 0, -16); if (!MenuLoad()) return nullptr;
		// (options.txt where the game's files are, as for the game itself: SASRT_SOUND=null or file)
		std::string to; if (FILE* f = fopen((g_menuOptions + "/options.txt").c_str(), "r")) { char s[1000] = {}; fread(s, 1, 999, f); fclose(f); if (const char* a = strstr(s, "SASRT_SOUND=")) to.assign(a + 12, strcspn(a + 12, " \r\n")); }
		FILE* const file = to == "file" ? fopen((g_menuOptions + "/menu.raw").c_str(), "ab") : nullptr; AAudioStream* stream = nullptr; static u32 music; float out[2 * sound::kFrames], gain = 0; int retry = 0; double due = Seconds();
		while (g_menuOn || gain > 0)  // (it comes and goes in a few hundredths of a second, without a click)
		{
			if (to.empty() && (!stream || g_lost) && retry-- <= 0) { if (stream) AAudioStream_close(stream); stream = Open(); retry = 100; }
			if (const u32 want = g_menuMusic; want && want != music)  // (Loading: the whole piece, a sound of its own in the game's packages; as FE_Music it is only the first quarter)
			{
				const u32 whole = sound::Hash("Loading"); auto post = [](const char* e) { g_engine->Post(sound::Hash(e), 1, 0, 0); };
				if (want == whole) { if (music) post("Stop_00_FE"); post("Play_Loading"); }
				else { if (music == whole) post("Stop_Loading"); g_engine->SetState(sound::Hash("FE_Music"), want); if (!music || music == whole) post("Play_00_FE"); }
				music = want;
			}
			{ std::lock_guard<std::mutex> hold(g_menuLock); for (u32 s : g_menuSounds) g_engine->Post(s, 1, 0, 0); g_menuSounds.clear(); }
			g_engine->Commit(); g_engine->Render(out); g_engine->Tick(); sound::Told t; while (g_engine->Take(t)) {}
			const float next = g_menuOn ? std::min(1.0f, gain + 0.1f) : std::max(0.0f, gain - 0.2f); for (int i = 0; i < sound::kFrames; ++i) { const float g = gain + (next - gain) * i / sound::kFrames; out[2 * i] *= g; out[2 * i + 1] *= g; } gain = next;
			if (stream) { if (AAudioStream_write(stream, out, sound::kFrames, 200000000) < 0) g_lost = true; }
			else { if (file) { int16_t s[2 * sound::kFrames]; for (int i = 0; i < 2 * sound::kFrames; ++i) s[i] = int16_t(out[i] * 32767); fwrite(s, sizeof(s), 1, file); } due += double(sound::kFrames) / sound::kRate; const double wait = due - Seconds(); if (wait > 0) usleep(useconds_t(wait * 1e6)); else due = Seconds(); }
		}
		if (stream) { AAudioStream_requestStop(stream); usleep(60000); AAudioStream_close(stream); } if (file) fclose(file); return nullptr;
	}
}
#define MENU(name) extern "C" JNIEXPORT void JNICALL Java_nl_sasrt_Sound_##name
MENU(stop)(JNIEnv*, jclass) { g_menuOn = false; if (g_menuThere) pthread_join(g_menuThread, nullptr); g_menuThere = false; std::lock_guard<std::mutex> hold(g_menuLock); g_menuSounds.clear(); }
MENU(start)(JNIEnv* e, jclass, jstring sounds, jstring options)
{
	if (g_menuThere) { g_lost = true; return; }  // (it played on behind the screen for the folder; Android may have silenced that stream, so a new one)
	const char* c = e->GetStringUTFChars(sounds, 0); g_gameFolder = c; e->ReleaseStringUTFChars(sounds, c); c = e->GetStringUTFChars(options, 0); g_menuOptions = c; e->ReleaseStringUTFChars(options, c);
	g_menuOn = true; g_menuThere = !pthread_create(&g_menuThread, nullptr, MenuThread, nullptr);
}
MENU(music)(JNIEnv* e, jclass, jstring name) { const char* c = e->GetStringUTFChars(name, 0); g_menuMusic = sound::Hash(c); e->ReleaseStringUTFChars(name, c); }
MENU(play)(JNIEnv* e, jclass, jstring name) { if (!g_menuOn) return; const char* c = e->GetStringUTFChars(name, 0); { std::lock_guard<std::mutex> hold(g_menuLock); g_menuSounds.push_back(sound::Hash(c)); } e->ReleaseStringUTFChars(name, c); }
