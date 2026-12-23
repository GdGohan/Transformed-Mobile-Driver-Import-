// A stand-in for the sound engine interface the game calls. Written for this port from the calls in the game's
// source; the sound itself comes from the port's own player of the game's sound banks (host/sound_engine.h), reached through the h_Snd functions.
#pragma once
#include "../windows.h"
#include <alloca.h>
typedef unsigned char AkUInt8; typedef unsigned short AkUInt16; typedef unsigned long AkUInt32; typedef unsigned long long AkUInt64; typedef signed char AkInt8; typedef short AkInt16; typedef long AkInt32; typedef long long AkInt64; typedef float AkReal32; typedef double AkReal64; typedef wchar_t AkOSChar; typedef unsigned long AkUIntPtr;
typedef AkUInt32 AkUniqueID, AkStateID, AkStateGroupID, AkSwitchGroupID, AkSwitchStateID, AkRtpcID, AkPlayingID, AkFileID, AkBankID, AkPluginID, AkArgumentValueID, AkAuxBusID, AkDeviceID, AkGameObjectID; typedef AkInt32 AkTimeMs, AkMemPoolId; typedef AkInt8 AkPriority; typedef HANDLE AkFileHandle; typedef AkReal32 AkRtpcValue; typedef AkUInt32 AkCodecID;
static const AkGameObjectID AK_INVALID_GAME_OBJECT = (AkGameObjectID)-1;
enum AKRESULT { AK_NotImplemented = 0, AK_Success = 1, AK_Fail = 2, AK_PartialSuccess = 3, AK_InvalidLanguage = 21, AK_NoMoreData = 17, AK_DataReady = 45, AK_NoDataReady = 46, AK_InsufficientMemory = 52, AK_Cancelled = 53, AK_FileNotFound = 66, AK_BankAlreadyLoaded = 69 };
#define AK_INVALID_POOL_ID (-1)
#define AK_DEFAULT_POOL_ID (-1)
#define AK_INVALID_DEVICE_ID ((AkDeviceID)-1)
#define AK_INVALID_FILE_ID ((AkFileID)-1)
#define AK_INVALID_UNIQUE_ID 0
#define AK_INVALID_PLAYING_ID 0
#define AK_DEFAULT_PRIORITY 50
#define AK_MIN_PRIORITY 0
#define AK_MAX_PRIORITY 100
#define AK_SCHEDULER_BLOCKING 1
#define AK_SCHEDULER_DEFERRED_LINED_UP 2
#define AKCOMPANYID_AUDIOKINETIC 0
#define AKCOMPANYID_AUDIOKINETIC_EXTERNAL 1
#define AKCODECID_BANK 0
#define AKCODECID_VORBIS 4
#define AKCODECID_XMA 2
#define AKCODECID_FILE_PACKAGE 11
#define AK_SPEAKER_SETUP_MONO 4
#define AK_INT 0
#define AK_NONINTERLEAVED 0
#define AK_INTERLEAVED 1
#define AkAlloca(n) alloca(n)
#define AkMax(a,b) ((a) > (b) ? (a) : (b))
#define AkMin(a,b) ((a) < (b) ? (a) : (b))
#define AKPLATFORM_WCHAR 1
#define AKRESULT_DEFINED 1
enum AkOpenMode { AK_OpenModeRead, AK_OpenModeWrite, AK_OpenModeWriteOvrwr, AK_OpenModeReadWrite };
enum AkPluginType { AkPluginTypeNone, AkPluginTypeCodec, AkPluginTypeSource, AkPluginTypeEffect, AkPluginTypeMotionDevice, AkPluginTypeMotionSource };
enum AkCallbackType { AK_EndOfEvent = 1, AK_EndOfDynamicSequenceItem = 2, AK_Marker = 4, AK_Duration = 8, AK_MusicPlayStarted = 0x80, AK_MusicSyncBeat = 0x100, AK_MusicSyncBar = 0x200, AK_MusicSyncEntry = 0x400, AK_MusicSyncExit = 0x800, AK_MusicSyncGrid = 0x1000, AK_MusicSyncUserCue = 0x2000, AK_MusicSyncPoint = 0x4000 };
enum AkCurveInterpolation { AkCurveInterpolation_Linear = 4 }; enum AkSoundQuality { AkSoundQuality_High, AkSoundQuality_Low }; enum AkMemPoolAttributes { AkNoAlloc = 0, AkMalloc = 1, AkFixedSizeBlocksMode = 8 };
struct AkVector { AkReal32 X, Y, Z; }; struct AkSoundPosition { AkVector Position, Orientation; }; struct AkListenerPosition { AkVector OrientationFront, OrientationTop, Position; };
struct AkSpeakerVolumes { AkReal32 fFrontLeft, fFrontRight, fCenter, fRearLeft, fRearRight, fLfe; }; struct AkAuxSendValue { AkAuxBusID auxBusID; AkReal32 fControlValue; };
struct AkCallbackInfo { void* pCookie; AkGameObjectID gameObjID; }; struct AkEventCallbackInfo : AkCallbackInfo { AkPlayingID playingID; AkUniqueID eventID; }; struct AkMusicSyncCallbackInfo : AkCallbackInfo { AkPlayingID playingID; AkCallbackType musicSyncType; AkReal32 fBeatDuration, fBarDuration, fGridDuration, fGridOffset; };
typedef void (*AkCallbackFunc)(AkCallbackType, AkCallbackInfo*); typedef void (*AkBankCallbackFunc)(AkUInt32, AKRESULT, AkMemPoolId, void*); typedef void (*AkAssertHook)(const char*, const char*, int);
struct AkThreadProperties { int nPriority; DWORD dwAffinityMask; AkUInt32 uStackSize; };
struct AkInitSettings { AkAssertHook pfnAssertHook; AkUInt32 uMaxNumPaths, uMaxNumTransitions, uDefaultPoolSize; AkReal32 fDefaultPoolRatioThreshold; AkUInt32 uCommandQueueSize; AkMemPoolId uPrepareEventMemoryPoolID; bool bEnableGameSyncPreparation; AkUInt32 uMonitorPoolSize, uMonitorQueuePoolSize; };
struct AkPlatformInitSettings { HWND hWnd; AkThreadProperties threadLEngine, threadBankManager; AkUInt32 uLEngineDefaultPoolSize; AkReal32 fLEngineDefaultPoolRatioThreshold; AkUInt16 uNumRefillsInVoice; AkSoundQuality eAudioQuality; bool bGlobalFocus; }; struct AkMusicSettings { AkReal32 fStreamingLookAheadRatio; };
struct AkMemSettings { AkUInt32 uMaxNumPools; }; struct AkStreamMgrSettings { AkUInt32 uMemorySize; }; struct AkDeviceSettings { void* pIOMemory; AkUInt32 uIOMemorySize, uIOMemoryAlignment, ePoolAttributes, uGranularity, uSchedulerTypeFlags; AkThreadProperties threadProperties; AkReal32 fTargetAutoStmBufferLength; AkUInt32 uMaxConcurrentIO; AkReal32 fMaxCacheRatio; };
struct AkFileSystemFlags { AkUInt32 uCompanyID, uCodecID, uCustomParamSize; void* pCustomParam; bool bIsLanguageSpecific, bIsFromRSX; AkFileID uCacheID; }; struct AkFileDesc { AkInt64 iFileSize; AkUInt32 uSector, uCustomParamSize; void* pCustomParam; AkFileHandle hFile; AkDeviceID deviceID; };
struct AkIoHeuristics { AkReal32 fDeadline; AkPriority priority; }; struct AkIOTransferInfo { AkUInt64 uFilePosition; AkUInt32 uBufferSize, uRequestedSize; }; struct AkAsyncIOTransferInfo; typedef void (*AkIOCallback)(AkAsyncIOTransferInfo*, AKRESULT); struct AkAsyncIOTransferInfo : AkIOTransferInfo { AkIOCallback pCallback; void *pBuffer, *pCookie, *pUserData; }; struct AkDeviceDesc { AkDeviceID deviceID; }; struct AkDeviceData { AkDeviceID deviceID; };
struct AkAudioFormat { AkUInt32 uSampleRate, uChannelMask, uBitsPerSample, uBlockAlign, uTypeID, uInterleaveID; void SetAll(AkUInt32 a, AkUInt32 b, AkUInt32 c, AkUInt32 d, AkUInt32 e, AkUInt32 f) { uSampleRate = a; uChannelMask = b; uBitsPerSample = c; uBlockAlign = d; uTypeID = e; uInterleaveID = f; } };
struct AkAudioBuffer { void* pData; AkUInt32 uChannelMask; AKRESULT eState; AkUInt16 uMaxFrames, uValidFrames; void* GetInterleavedData() { return pData; } AkInt16* GetChannel(int) { return (AkInt16*)pData; } AkUInt16 MaxFrames() const { return uMaxFrames; } };
#define AkmmioFOURCC(a,b,c,d) ((AkUInt32)(AkUInt8)(a) | ((AkUInt32)(AkUInt8)(b) << 8) | ((AkUInt32)(AkUInt8)(c) << 16) | ((AkUInt32)(AkUInt8)(d) << 24))
struct AkTold { AkUInt32 type, cookie, object, play, event; AkReal32 beat, bar, grid, offset; };
extern "C" { AkUInt32 h_SndHash(const char*); int h_SndStart(); int h_SndPackage(const char*); void h_SndLanguage(const char*); void h_SndCommit(); int h_SndTake(AkTold*); int h_SndBank(AkUInt32, int); void h_SndObject(AkUInt32, int); AkUInt32 h_SndPost(AkUInt32, AkUInt32, AkUInt32, AkUInt32); int h_SndPlaying(AkUInt32, AkUInt32*, int); AkUInt32 h_SndEventOf(AkUInt32); void h_SndStop(AkUInt32); void h_SndStopPlay(AkUInt32, int); void h_SndForget(AkUInt32, AkUInt32); void h_SndRtpc(AkUInt32, AkUInt32, AkReal32, int); void h_SndSwitch(AkUInt32, AkUInt32, AkUInt32); void h_SndState(AkUInt32, AkUInt32); void h_SndSeek(AkUInt32, AkUInt32, int, AkReal32); void h_SndPosition(AkUInt32, const AkReal32*); void h_SndListener(AkUInt32, const AkReal32*); void h_SndListenerMode(AkUInt32, int, int); void h_SndObjectListeners(AkUInt32, AkUInt32); void h_SndObjectScale(AkUInt32, AkReal32); void h_SndObjectBlocked(AkUInt32, AkUInt32, AkReal32, AkReal32); void h_SndObjectSends(AkUInt32, const AkAuxSendValue*, AkUInt32); void h_SndAuxVolume(AkUInt32, AkReal32); AkUInt32 h_SndSequence(AkUInt32, AkUInt32, AkUInt32); void h_SndSequenceAdd(AkUInt32, AkUInt32); void h_SndSequencePlay(AkUInt32); void h_SndSequenceClose(AkUInt32); AkUInt32 h_SndDialogue(AkUInt32, const AkUInt32*, AkUInt32); }
namespace AK {
 void* AllocHook(size_t); void FreeHook(void*); void* VirtualAllocHook(void*, size_t, DWORD, DWORD); void VirtualFreeHook(void*, size_t, DWORD);
 class IAkPluginMemAlloc; class IAkPlugin; class IAkPluginParam; class IAkRTPC;
 typedef IAkPlugin* (*AkCreatePluginCallback)(IAkPluginMemAlloc*); typedef IAkPluginParam* (*AkCreateParamCallback)(IAkPluginMemAlloc*);
 struct IAkStdStream { virtual void Destroy() = 0; virtual void* GetFileDescriptor() = 0; virtual AkUInt32 GetBlockSize() = 0; virtual AKRESULT Read(void*, AkUInt32, bool, AkPriority, AkReal32, AkUInt32&) = 0; virtual AKRESULT SetStreamName(const AkOSChar*) = 0; };
 struct IAkStreamMgr { static IAkStreamMgr* Get() { return 0; } virtual void Destroy() = 0; virtual AKRESULT CreateStd(const AkOSChar*, AkFileSystemFlags*, AkOpenMode, IAkStdStream*&, bool) = 0; virtual AKRESULT CreateStd(AkFileID, AkFileSystemFlags*, AkOpenMode, IAkStdStream*&, bool) = 0; };
 namespace MemoryMgr { inline AKRESULT Init(AkMemSettings*) { return AK_Success; } inline bool IsInitialized() { return false; } inline void Term() {} inline AkMemPoolId CreatePool(void*, AkUInt32, AkUInt32, AkUInt32, AkUInt32 = 0) { return AK_INVALID_POOL_ID; } inline AKRESULT DestroyPool(AkMemPoolId) { return AK_Success; } inline AKRESULT CheckPoolId(AkMemPoolId) { return AK_Fail; } inline AkUInt32 GetPoolAttributes(AkMemPoolId) { return 0; } inline AkUInt32 GetBlockSize(AkMemPoolId) { return 0; } inline void* GetBlock(AkMemPoolId) { return 0; } inline AKRESULT ReleaseBlock(AkMemPoolId, void*) { return AK_Success; } inline void* Malloc(AkMemPoolId, size_t) { return 0; } inline AKRESULT Free(AkMemPoolId, void*) { return AK_Success; } inline AKRESULT SetPoolName(AkMemPoolId, const AkOSChar*) { return AK_Success; } }
 namespace StreamMgr {
  typedef void (*AkLanguageChangeHandler)(const AkOSChar*, void*);
  struct IAkFileLocationResolver { virtual ~IAkFileLocationResolver() {} virtual AKRESULT Open(const AkOSChar*, AkOpenMode, AkFileSystemFlags*, bool&, AkFileDesc&) = 0; virtual AKRESULT Open(AkFileID, AkOpenMode, AkFileSystemFlags*, bool&, AkFileDesc&) = 0; };
  struct IAkLowLevelIOHook { virtual ~IAkLowLevelIOHook() {} virtual AKRESULT Close(AkFileDesc&) = 0; virtual AkUInt32 GetBlockSize(AkFileDesc&) = 0; virtual void GetDeviceDesc(AkDeviceDesc&) = 0; virtual AkUInt32 GetDeviceData() = 0; };
  struct IAkIOHookBlocking : IAkLowLevelIOHook { virtual AKRESULT Read(AkFileDesc&, const AkIoHeuristics&, void*, AkIOTransferInfo&) = 0; virtual AKRESULT Write(AkFileDesc&, const AkIoHeuristics&, void*, AkIOTransferInfo&) = 0; };
  struct IAkIOHookDeferred : IAkLowLevelIOHook { virtual AKRESULT Read(AkFileDesc&, const AkIoHeuristics&, AkAsyncIOTransferInfo&) = 0; virtual AKRESULT Write(AkFileDesc&, const AkIoHeuristics&, AkAsyncIOTransferInfo&) = 0; virtual void Cancel(AkFileDesc&, AkAsyncIOTransferInfo&, bool&) = 0; };
  inline IAkStreamMgr* Create(const AkStreamMgrSettings&) { return 0; } inline void GetDefaultSettings(AkStreamMgrSettings& s) { memset(&s, 0, sizeof(s)); } inline void GetDefaultDeviceSettings(AkDeviceSettings& s) { memset(&s, 0, sizeof(s)); } inline IAkFileLocationResolver* GetFileLocationResolver() { return 0; } inline void SetFileLocationResolver(IAkFileLocationResolver*) {} inline AkDeviceID CreateDevice(const AkDeviceSettings&, IAkLowLevelIOHook*) { return AK_INVALID_DEVICE_ID; } inline AKRESULT DestroyDevice(AkDeviceID) { return AK_Success; }
  AKRESULT SetCurrentLanguage(const AkOSChar*); inline const AkOSChar* GetCurrentLanguage() { return L""; } inline AKRESULT AddLanguageChangeObserver(AkLanguageChangeHandler, void*) { return AK_Success; } inline void RemoveLanguageChangeObserver(void*) {} }
 namespace MusicEngine { inline AKRESULT Init(AkMusicSettings*) { return AK_Success; } inline void GetDefaultInitSettings(AkMusicSettings& s) { s.fStreamingLookAheadRatio = 1; } inline void Term() {} }
 namespace MotionEngine { template <class... A> inline AKRESULT RegisterMotionDevice(A...) { return AK_Success; } inline AKRESULT AddPlayerMotionDevice(AkUInt8, AkUInt32, AkUInt32) { return AK_Fail; } inline void RemovePlayerMotionDevice(AkUInt8, AkUInt32, AkUInt32) {} inline void SetPlayerListener(AkUInt8, AkUInt8) {} inline void SetPlayerVolume(AkUInt8, AkReal32) {} }
 namespace SoundEngine {
  enum PreparationType { Preparation_Load, Preparation_Unload }; enum AkBankContent { AkBankContent_StructureOnly, AkBankContent_All };
  extern AkCallbackFunc g_eventCallback; extern AkBankCallbackFunc g_bankCallback; typedef void* Cookie; inline AkUInt32 C(void* p) { return (AkUInt32)(size_t)p; }
  inline AkUInt32 GetIDFromString(const char* s) { return h_SndHash(s); } AkUInt32 GetIDFromString(const AkOSChar*);
  inline bool IsInitialized() { return false; } inline AKRESULT Init(AkInitSettings*, AkPlatformInitSettings*) { return AK_Fail; } inline void Term() {} inline void GetDefaultInitSettings(AkInitSettings& s) { memset(&s, 0, sizeof(s)); } inline void GetDefaultPlatformInitSettings(AkPlatformInitSettings& s) { memset(&s, 0, sizeof(s)); }
  AKRESULT RenderAudio();  // (rt_sound.cpp) carries the calls out, then the callbacks that are due
  AKRESULT Banked(AkUInt32 id, int on, AkBankCallbackFunc f, void* cookie);
  template <class... A> inline AKRESULT RegisterPlugin(A...) { return AK_Success; } template <class... A> inline AKRESULT RegisterCodec(A...) { return AK_Success; }
  inline AKRESULT LoadBank(const char* n, AkBankCallbackFunc f, void* c, AkMemPoolId, AkBankID& id) { id = h_SndHash(n); return Banked(id, 1, f, c); } inline AKRESULT UnloadBank(const char* n, AkBankCallbackFunc f, void* c, AkMemPoolId* = 0) { return Banked(h_SndHash(n), 0, f, c); }
  inline AKRESULT PrepareBank(PreparationType t, const char* n, AkBankCallbackFunc f, void* c, AkBankContent = AkBankContent_All) { return Banked(h_SndHash(n), t == Preparation_Load, f, c); } inline AKRESULT PrepareEvent(PreparationType, AkUniqueID*, AkUInt32, AkBankCallbackFunc f, void* c) { return Banked(0, 2, f, c); } inline AKRESULT ClearPreparedEvents() { return AK_Success; }
  inline AKRESULT RegisterGameObj(AkGameObjectID o, const char* = 0) { h_SndObject(o, 1); return AK_Success; } inline AKRESULT UnregisterGameObj(AkGameObjectID o) { h_SndObject(o, 0); return AK_Success; }
  inline AkPlayingID PostEvent(AkUniqueID e, AkGameObjectID o, AkUInt32 flags, AkCallbackFunc f, void* c) { g_eventCallback = f; return h_SndPost(e, o, c ? flags : 0, C(c)); } inline AkPlayingID PostEvent(const char* e, AkGameObjectID o, AkUInt32 flags, AkCallbackFunc f, void* c) { return PostEvent(h_SndHash(e), o, flags, f, c); }
  inline AKRESULT SetAttenuationScalingFactor(AkGameObjectID o, float s) { h_SndObjectScale(o, s); return AK_Success; } inline AKRESULT SeekOnEvent(AkUniqueID e, AkGameObjectID o, AkReal32 part, bool) { h_SndSeek(e, o, -1, part); return AK_Success; } inline AKRESULT SeekOnEvent(AkUniqueID e, AkGameObjectID o, AkTimeMs ms, bool) { h_SndSeek(e, o, (int)(ms < 0 ? 0 : ms), -1); return AK_Success; }
  inline AKRESULT SetListenerPipeline(AkUInt32 i, bool on, bool) { h_SndListenerMode(i, on, -1); return AK_Success; } inline AKRESULT SetListenerSpatialization(AkUInt32 i, bool on, AkSpeakerVolumes*) { h_SndListenerMode(i, -1, on); return AK_Success; } inline AKRESULT SetActiveListeners(AkGameObjectID o, AkUInt32 mask) { h_SndObjectListeners(o, mask); return AK_Success; }
  inline AKRESULT SetSwitch(AkSwitchGroupID g, AkSwitchStateID s, AkGameObjectID o) { h_SndSwitch(g, s, o); return AK_Success; } inline AKRESULT SetState(AkStateGroupID g, AkStateID s) { h_SndState(g, s); return AK_Success; }
  inline AKRESULT SetRTPCValue(AkRtpcID id, AkRtpcValue v, AkGameObjectID o) { h_SndRtpc(id, o, v, 0); return AK_Success; } inline AKRESULT SetRTPCValue(const char* id, AkRtpcValue v, AkGameObjectID o) { h_SndRtpc(h_SndHash(id), o, v, 0); return AK_Success; } inline AKRESULT ResetRTPCValue(AkRtpcID id, AkGameObjectID o) { h_SndRtpc(id, o, 0, 1); return AK_Success; }
  inline AKRESULT SetGameObjectAuxSendValues(AkGameObjectID o, AkAuxSendValue* v, AkUInt32 n) { h_SndObjectSends(o, v, n); return AK_Success; } inline AKRESULT SetAuxBusVolumes(AkAuxBusID b, const AkSpeakerVolumes& v) { h_SndAuxVolume(b, v.fFrontLeft); return AK_Success; } inline AKRESULT SetObjectObstructionAndOcclusion(AkGameObjectID o, AkUInt32 l, float a, float b) { h_SndObjectBlocked(o, l, a, b); return AK_Success; }
  inline AKRESULT SetPosition(AkGameObjectID o, const AkSoundPosition& p, AkUInt32 = 0) { h_SndPosition(o, &p.Position.X); return AK_Success; } inline AKRESULT SetListenerPosition(const AkListenerPosition& p, AkUInt32 i) { h_SndListener(i, &p.OrientationFront.X); return AK_Success; }
  inline void StopAll(AkGameObjectID o) { h_SndStop(o); } inline void StopPlayingID(AkPlayingID p, AkTimeMs ms, AkCurveInterpolation) { h_SndStopPlay(p, (int)ms); }
  void Cancel(void* cookie, AkPlayingID play); inline void CancelBankCallbackCookie(void* c) { Cancel(c, 0); } inline void CancelEventCallback(AkPlayingID p) { Cancel(0, p); } inline void CancelEventCallbackCookie(void* c) { Cancel(c, 0); }
  namespace DynamicDialogue { inline AkUniqueID ResolveDialogueEvent(AkUniqueID e, AkArgumentValueID* v, AkUInt32 n, AkPlayingID) { return h_SndDialogue(e, v, n); } }
  namespace DynamicSequence { enum DynamicSequenceType { DynamicSequenceType_SampleAccurate, DynamicSequenceType_NormalTransition }; struct Playlist { AkPlayingID m_id; AKRESULT Enqueue(AkUniqueID n, AkTimeMs = 0, void* = 0) { h_SndSequenceAdd(m_id, n); return AK_Success; } };
   inline AkPlayingID Open(AkGameObjectID o, AkUInt32 flags = 0, AkCallbackFunc f = 0, void* c = 0) { if (f) g_eventCallback = f; return h_SndSequence(o, c ? flags : 0, C(c)); } inline AKRESULT Close(AkPlayingID p) { h_SndSequenceClose(p); return AK_Success; } inline AKRESULT Play(AkPlayingID p) { h_SndSequencePlay(p); return AK_Success; } Playlist* LockPlaylist(AkPlayingID p); AKRESULT UnlockPlaylist(AkPlayingID); }
  namespace Query { inline AkUniqueID GetEventIDFromPlayingID(AkPlayingID p) { return h_SndEventOf(p); } inline AKRESULT GetPlayingIDsFromGameObject(AkGameObjectID o, AkUInt32& n, AkPlayingID* ids) { const int all = h_SndPlaying(o, ids, ids ? (int)n : 0); if (!ids || (AkUInt32)all < n) n = (AkUInt32)all; return AK_Success; } }
 }
}
#define SL_AKPLUG(n) inline AK::IAkPlugin* n(AK::IAkPluginMemAlloc*) { return 0; } inline AK::IAkPluginParam* n##Params(AK::IAkPluginMemAlloc*) { return 0; }
SL_AKPLUG(CreateRoomVerbFX) SL_AKPLUG(CreateAkSoundSeedImpactFX) SL_AKPLUG(CreateParametricEQFX) SL_AKPLUG(CreateDelayFX) SL_AKPLUG(CreatePeakLimiterFX) SL_AKPLUG(CreateAudioInputSource) SL_AKPLUG(CreateMeterFX) SL_AKPLUG(CreateMatrixReverbFX) SL_AKPLUG(AkCreateMotionGenerator) SL_AKPLUG(CreateSilenceSource) SL_AKPLUG(CreateVorbisFilePlugin) SL_AKPLUG(CreateVorbisBankPlugin) SL_AKPLUG(AkCreateRumblePlugin)
enum { AKEFFECTID_ROOMVERB = 1, AKEFFECTID_SOUNDSEEDIMPACT, AKEFFECTID_PARAMETRICEQ, AKEFFECTID_DELAY, AKEFFECTID_PEAKLIMITER, AKSOURCEID_AUDIOINPUT, AKEFFECTID_METER, AKEFFECTID_MATRIXREVERB, AKSOURCEID_MOTIONGENERATOR, AKMOTIONDEVICEID_RUMBLE, AKSOURCEID_SILENCE };
typedef void (*AkAudioInputPluginExecuteCallbackFunc)(AkPlayingID, AkAudioBuffer*); typedef void (*AkAudioInputPluginGetFormatCallbackFunc)(AkPlayingID, AkAudioFormat&); typedef AkReal32 (*AkAudioInputPluginGetGainCallbackFunc)(AkPlayingID);
template <class... A> inline void SetAudioInputCallbacks(A...) {}
namespace AKPLATFORM { inline AkInt32 AkWideCharToChar(const AkOSChar* s, AkUInt32 n, char* d) { AkUInt32 i = 0; for (; i + 1 < n && s[i]; ++i) d[i] = (char)s[i]; if (n) d[i] = 0; return (AkInt32)i; } inline void SafeStrCpy(AkOSChar* d, const AkOSChar* s, size_t n) { size_t i = 0; for (; i + 1 < n && s[i]; ++i) d[i] = s[i]; if (n) d[i] = 0; } }
namespace AK { namespace SoundFrame { struct IList { virtual ~IList() {} virtual long AddRef() = 0; virtual long Release() = 0; }; struct IObject { virtual const AkOSChar* GetName() = 0; virtual AkUniqueID GetID() = 0; }; struct IListOf : IList { virtual void Reset() = 0; virtual IObject* Next() = 0; }; struct IEventList : IListOf {}; struct IDialogueEventList : IListOf {}; struct ISoundObjectList : IListOf {}; struct IStateGroupList : IListOf {}; struct ISwitchGroupList : IListOf {}; struct IGameParameterList : IListOf {}; struct ITriggerList : IListOf {}; struct IArgumentList : IListOf {}; struct IAuxBusList : IListOf {}; struct IGameObjectList : IListOf {}; } }
