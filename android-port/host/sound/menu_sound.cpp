// The start screen's sound (app/java/nl/sasrt/sound/Sound.java): the game's own menu music and menu sounds, by the same
// engine, in the start screen's process. All of it happens on a thread of its own; the start screen only says what it
// wants.
//
// SASRT_SOUND in options.txt, where the game's files are, counts as for the game itself: null, or file (menu.raw).
#include "guest.h"
#include "run.h"
#include "codebooks_file.h"
#include "engine.h"
#include "output.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <jni.h>
#include <mutex>
#include <pthread.h>
#include <sys/resource.h>

namespace
{
	const sound::Id kObject = 1; // that all sounds of the start screen come from

	// What the start screen wants.
	std::atomic<bool> g_isWanted;
	std::atomic<u32> g_music; // the hash of a state of FE_Music, or of "Loading"; 0: none yet
	std::mutex g_soundsLock;
	std::vector<u32> g_sounds; // events, to be played once

	std::string g_optionsFolder;
	pthread_t g_thread;
	bool g_hasThread;
	sound::Output g_output;

	// The thread's. They stay when the start screen goes out of sight and comes back.
	sound::Engine* g_engine;
	std::vector<u8> g_codebooks;
	u32 g_musicPlaying;

	// ---- the thread

	// false: the sound files aren't there (yet).
	bool LoadSounds()
	{
		static bool s_isLoaded;
		if (s_isLoaded)
		{
			return true;
		}
		g_engine = new sound::Engine;
		sound::Library& library = g_engine->GetLibrary();
		g_codebooks = sound::ReadCodebooks(
			{HostPath("Data\\sound\\books.bin", false), HostPath("ASN_App_PcDx9_Final.exe", false)});
		if (g_codebooks.empty())
		{
			Log("start screen: no code books found");
		}
		else
		{
			library.codebooks.Use(g_codebooks.data());
		}
		for (const char* path : {"Data\\sound\\StreamsMulti.pck", "Data\\sound\\SoundBanks.pck"})
		{
			if (!library.AddPackage(HostPath(path, false)))
			{
				Log("start screen: no sound files");
				return false;
			}
		}
		library.Link();
		for (const auto& bank : library.banks)
		{
			g_engine->LoadBank(bank.first);
		}
		g_engine->RegisterObject(kObject);
		for (const char* slider : {"Slider_Music", "Slider_SFX"})
		{
			g_engine->SetRtpc(sound::Hash(slider), sound::kAllObjects, 75); // as the game has them at first
		}
		g_engine->SetState(sound::Hash("MixStates"), sound::Hash("Frontend"));
		s_isLoaded = true;
		return true;
	}

	void Post(u32 event)
	{
		g_engine->Post(event, kObject, 0, 0);
	}

	void FollowMusic()
	{
		// As a state of FE_Music it is only the first quarter; the whole piece is an event of its own.
		static const u32 kLoading = sound::Hash("Loading");
		const u32 wanted = g_music;
		if (!wanted || wanted == g_musicPlaying)
		{
			return;
		}
		if (wanted == kLoading)
		{
			if (g_musicPlaying)
			{
				Post(sound::Hash("Stop_00_FE"));
			}
			Post(sound::Hash("Play_Loading"));
		}
		else
		{
			if (g_musicPlaying == kLoading)
			{
				Post(sound::Hash("Stop_Loading"));
			}
			g_engine->SetState(sound::Hash("FE_Music"), wanted);
			if (!g_musicPlaying || g_musicPlaying == kLoading)
			{
				Post(sound::Hash("Play_00_FE"));
			}
		}
		g_musicPlaying = wanted;
	}

	void PlayWantedSounds()
	{
		std::lock_guard<std::mutex> hold(g_soundsLock);
		for (u32 event : g_sounds)
		{
			Post(event);
		}
		g_sounds.clear();
	}

	void MakeBuffer(float* out)
	{
		FollowMusic();
		PlayWantedSounds();
		g_engine->Commit();
		g_engine->Render(out);
		sound::Callback callback;
		while (g_engine->TakeCallback(callback))
		{
		}
	}

	void Fade(float* samples, float from, float to)
	{
		for (int i = 0; i < sound::kBufferFrames; ++i)
		{
			const float gain = from + (to - from) * i / sound::kBufferFrames;
			samples[2 * i] *= gain;
			samples[2 * i + 1] *= gain;
		}
	}

	// SASRT_SOUND of options.txt; empty when it isn't there.
	std::string SoundOption()
	{
		const char kName[] = "SASRT_SOUND=";
		FILE* const file = fopen((g_optionsFolder + "/options.txt").c_str(), "r");
		if (!file)
		{
			return "";
		}
		char text[1000] = {};
		fread(text, 1, sizeof(text) - 1, file);
		fclose(file);
		const char* const option = strstr(text, kName);
		if (!option)
		{
			return "";
		}
		const char* const value = option + strlen(kName);
		return std::string(value, strcspn(value, " \r\n"));
	}

	void* PlayMenuSound(void*)
	{
		pthread_setname_np(pthread_self(), "menu sound");
		setpriority(PRIO_PROCESS, 0, -16);
		if (!LoadSounds())
		{
			return nullptr;
		}
		const std::string to = SoundOption();
		FILE* const file = to == "file" ? fopen((g_optionsFolder + "/menu.raw").c_str(), "ab") : nullptr;
		g_output.Start(to.empty(), file, 0);
		// It comes and goes in a few hundredths of a second, without a click.
		const float kFadeIn = 0.1f, kFadeOut = 0.2f; // each buffer
		float gain = 0;
		while (g_isWanted || gain > 0)
		{
			g_output.KeepOpen();
			float samples[2 * sound::kBufferFrames];
			MakeBuffer(samples);
			const float next = g_isWanted ? std::min(1.0f, gain + kFadeIn) : std::max(0.0f, gain - kFadeOut);
			Fade(samples, gain, next);
			gain = next;
			g_output.Write(samples);
		}
		g_output.FinishAndClose();
		if (file)
		{
			fclose(file);
		}
		return nullptr;
	}

	std::string TextOf(JNIEnv* env, jstring text)
	{
		const char* const characters = env->GetStringUTFChars(text, nullptr);
		const std::string result = characters;
		env->ReleaseStringUTFChars(text, characters);
		return result;
	}
} // namespace

// ---- what Sound.java calls

// gameFolder: where the sound files are.
extern "C" JNIEXPORT void JNICALL Java_nl_sasrt_sound_Sound_start(
	JNIEnv* env, jclass, jstring gameFolder, jstring optionsFolder)
{
	if (g_hasThread)
	{
		// It played on behind the screen where the player chooses a folder. Android may have silenced that stream: a
		// new one.
		g_output.SetLost();
		return;
	}
	g_gameFolder = TextOf(env, gameFolder);
	g_optionsFolder = TextOf(env, optionsFolder);
	g_isWanted = true;
	g_hasThread = !pthread_create(&g_thread, nullptr, PlayMenuSound, nullptr);
}

extern "C" JNIEXPORT void JNICALL Java_nl_sasrt_sound_Sound_stop(JNIEnv*, jclass)
{
	g_isWanted = false;
	if (g_hasThread)
	{
		pthread_join(g_thread, nullptr);
	}
	g_hasThread = false;
	std::lock_guard<std::mutex> hold(g_soundsLock);
	g_sounds.clear();
}

extern "C" JNIEXPORT void JNICALL Java_nl_sasrt_sound_Sound_music(JNIEnv* env, jclass, jstring name)
{
	g_music = sound::Hash(TextOf(env, name).c_str());
}

extern "C" JNIEXPORT void JNICALL Java_nl_sasrt_sound_Sound_play(JNIEnv* env, jclass, jstring event)
{
	if (g_isWanted)
	{
		std::lock_guard<std::mutex> hold(g_soundsLock);
		g_sounds.push_back(sound::Hash(TextOf(env, event).c_str()));
	}
}
