// The sound engine's calls back into the game, made from the game's own sound thread as in the original.
#include <AK/ak_min.h>
namespace
{
	const AkUInt32 kBank = 0x80000000;
	struct Waiting { AkUInt32 id, result; AkBankCallbackFunc call; void* cookie; }; Waiting s_banks[256]; int s_bankCount;
	CRITICAL_SECTION* Lock() { static CRITICAL_SECTION s_lock; static bool s_made = (InitializeCriticalSection(&s_lock), true); return s_made ? &s_lock : 0; }
	struct Hold { Hold() { EnterCriticalSection(Lock()); } ~Hold() { LeaveCriticalSection(Lock()); } };
}
namespace AK { namespace SoundEngine {
AkCallbackFunc g_eventCallback;
AKRESULT Banked(AkUInt32 id, int on, AkBankCallbackFunc f, void* cookie)
{
	const int result = on == 2 ? AK_Success : h_SndBank(id, on); if (result != AK_Success && result != AK_BankAlreadyLoaded) return AK_Fail;
	Hold hold; if (f && s_bankCount < 256) { Waiting& w = s_banks[s_bankCount++]; w.id = id; w.result = result; w.call = f; w.cookie = cookie; } return AK_Success;
}
AKRESULT RenderAudio()
{
	h_SndCommit(); Hold hold;
	while (s_bankCount) { const Waiting w = s_banks[0]; --s_bankCount; for (int i = 0; i < s_bankCount; ++i) s_banks[i] = s_banks[i + 1]; w.call(w.id, (AKRESULT)w.result, AK_DEFAULT_POOL_ID, w.cookie); }
	AkTold t;
	while (h_SndTake(&t))
	{
		if (!g_eventCallback || !t.cookie) continue;
		if (t.type < 0x80) { AkEventCallbackInfo i; i.pCookie = (void*)(size_t)t.cookie; i.gameObjID = t.object; i.playingID = t.play; i.eventID = t.event; g_eventCallback((AkCallbackType)t.type, &i); }
		else { AkMusicSyncCallbackInfo i; i.pCookie = (void*)(size_t)t.cookie; i.gameObjID = t.object; i.playingID = t.play; i.musicSyncType = (AkCallbackType)t.type; i.fBeatDuration = t.beat; i.fBarDuration = t.bar; i.fGridDuration = t.grid; i.fGridOffset = t.offset; g_eventCallback((AkCallbackType)t.type, &i); }
	}
	return AK_Success;
}
void Cancel(void* cookie, AkPlayingID play)
{
	Hold hold; if (cookie) { int n = 0; for (int i = 0; i < s_bankCount; ++i) if (s_banks[i].cookie != cookie) s_banks[n++] = s_banks[i]; s_bankCount = n; } h_SndForget(C(cookie), play);
}
namespace DynamicSequence { static Playlist s_list; Playlist* LockPlaylist(AkPlayingID p) { EnterCriticalSection(Lock()); s_list.m_id = p; return &s_list; } AKRESULT UnlockPlaylist(AkPlayingID) { LeaveCriticalSection(Lock()); return AK_Success; } }
} namespace StreamMgr { AKRESULT SetCurrentLanguage(const AkOSChar* name) { char n[64]; int i = 0; for (; name[i] && i < 63; ++i) n[i] = (char)name[i]; n[i] = 0; h_SndLanguage(n); return AK_Success; } } }
