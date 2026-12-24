#include "snd/proxy_mem_snd.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gfx/camera.h"
#include "gfx/script_targets.h"
#include "math/vector.h"
#include "mem/manager.h"
#include "nn/os/os_Thread.h"
#include "nn/os/os_Tick.h"
#include "snd/data/data.h"
#include "snd/game.h"
#include "snd/battle.h"
#include "snd/evt/evt.h"
#include "snd/file_manager.h"
#include "snd/fnd/fast_alloc.h"
#include "snd/gogo_s.h"
#include "snd/group_ctrl.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "snd/target/audio_system.h"
#include "snd/target/base_nx.h"
#include "snd/target/file.h"
#include "snd/target_file.h"
#include "snd/voice.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
// Set for the length of a battle, from the moment the field enters it. The sound library then uses the battle's volumes
// and ranges in the sound data and marks every new sound as the battle's.
bool g_IsInBattle;
}  // namespace fld
}  // namespace wld

namespace snd {
namespace fnd {

// The pools of s_FilePool and s_VibrationPool.
// Kept (possibly original): instantiated here, the file that has the code in the original.
template class FastAlloc<TargetFile, 32>;
template class FastAlloc<TargetVibration, 0>;

}  // namespace fnd
}  // namespace snd

// Set once SetupThread has loaded the sound data (the boot scene waits for it).
bool g_IsStartupDone;

namespace snd {

/** A null pointer. */
// FAKE: a function gives the null pointer, so that the start-up code of this file stores it.
template <typename T>
static T* NoPointer() {
    return nullptr;
}

// The proxies and the setup thread with its stack.
static ProxyMemSnd* s_ProxyMem;
static ProxySnd* s_Proxy;
// FAKE: null through a call (see NoPointer).
static void* s_SetupThreadStack = NoPointer<void>();
static nn::os::ThreadType s_SetupThread;

// The sound data modules: the sound data, the system data, the events, the vibrations and the voice data of each
// category.
// FAKE: the null pointer picks a constructor that runs when the program starts, as in the original.
static Handle s_DataElf(static_cast<const HandlePtr*>(nullptr));
static Handle s_SystemElf(static_cast<const HandlePtr*>(nullptr));
static Handle s_EventElf(static_cast<const HandlePtr*>(nullptr));
static Handle s_VibrationElf(static_cast<const HandlePtr*>(nullptr));
static std::vector<VoiceDataElf> s_VoiceElfs;

/** Adds a category's voice data to s_VoiceElfs. */
// FAKE: weak keeps the function apart from SetupThread.
__attribute__((weak)) void AddVoiceElf(const VoiceDataElf& elf) {
    s_VoiceElfs.push_back(elf);
}

// The pools of the back end's files and vibrations.
static fnd::FastAlloc<TargetFile, 32> s_FilePool;
static fnd::FastAlloc<TargetVibration, 0> s_VibrationPool;
// The 3D engines of the two archives.
// FAKE: null through a call (see NoPointer).
static TargetSound3DEngine* s_Sound3DEngines[2] = {NoPointer<TargetSound3DEngine>(),
                                                   NoPointer<TargetSound3DEngine>()};
// The player silhouette's fade GetVoiceOcclusion last read.
static f32 s_PlayerSilhouetteFade;

// The game's sound manager (snd::g_GogoS holds it too).
static GogoS* s_GogoS;

// The fade lengths in milliseconds and the volumes SetupThread takes from the define data; these
// are their values until it does.
s32 SND_FADE_ULTRA_SLOW = 5000;
s32 SND_FADE_SUPER_SLOW = 4000;
s32 SND_FADE_VERY_SLOW = 3000;
s32 SND_FADE_SLOW = 2000;
s32 SND_FADE_NORMAL = 1000;
s32 SND_FADE_FAST = 500;
s32 SND_FADE_VERY_FAST = 250;
s32 SND_FADE_SUPER_FAST = 100;
s32 SND_FADE_ULTRA_FAST = 50;
s32 SND_FADE_CHANGEMAP = 500;
s32 SND_FADE_BATTLE_IN = 1000;
s32 SND_FADE_BATTLE_OUT = 500;
f32 SND_VOLUME_UROURO_FOOTSTEP = 1.0f;
f32 SND_SILHOUETTE_LPF_RATE = 0.5f;

/**
 * Makes the proxies, the library's manager and the game's sound manager, and starts the "sndSetup"
 * thread.
 */
void Setup() {
    // Advances the random sequence by the low byte of the time in nanoseconds.
    u64 count = nn::os::ConvertToTimeSpan(nn::os::GetSystemTick()).GetNanoSeconds() & 0xff;
    for (; count != 0; count--) {
        rand();
    }
    s_ProxyMem = new (mem::g_Manager->Alloc(sizeof(ProxyMemSnd), 0x10, 0)) ProxyMemSnd;
    SetProxyMem(s_ProxyMem);
    s_FilePool.Setup(0x200);
    s_VibrationPool.Setup(0x80);
    Manager* manager = Manager::Create();
    g_Manager = manager;
    s_Proxy = new (mem::g_Manager->Alloc(sizeof(ProxySnd), 0x10, 0)) ProxySnd(manager);
    SetProxy(s_Proxy);
    g_Manager->Initialize();
    GogoS* gogo = new (mem::g_Manager->Alloc(sizeof(GogoS), 0x10, 0)) GogoS;
    s_GogoS = gogo;
    g_GogoS = gogo;
    s_SetupThreadStack = mem::g_Manager->Alloc(0x10000, 0x1000, 0);
    s32 core = nn::os::GetCurrentCoreNumber();
    nn::os::CreateThread(&s_SetupThread, SetupThread, nullptr, s_SetupThreadStack, 0x10000, 0x10, core);
    nn::os::SetThreadName(&s_SetupThread, "sndSetup");
    nn::os::StartThread(&s_SetupThread);
    wld::fld::g_IsInBattle = false;
}

/** Formats into `buffer`. `size` is not checked. */
// FAKE: weak keeps the unused `size` at SetupThread's call.
__attribute__((weak)) s32 Sprintf(char* buffer, size_t size, const char* format, ...) {
    va_list args;
    va_start(args, format);
    s32 length = vsprintf(buffer, format, args);
    va_end(args);
    return length;
}

/** Sets `value` to the define data `name`, if there is one. */
static void SetDefineInt(s32* value, const char* name) {
    if (const data::DefineData* data = data::GetDefineData(name)) {
        *value = static_cast<s32>(data->value.f);
    }
}

/** Sets `value` to the number the sound data defines as `name`; without one it stays. */
static void SetDefineFloat(f32* value, const char* name) {
    if (const data::DefineData* data = data::GetDefineData(name)) {
        *value = data->value.f;
    }
}

/** The thread: opens and loads the sound data modules. */
void SetupThread(void* argument) {
    s_DataElf = g_Manager->m_FileManager->OpenElfFile("data/data_snd.elf", 0x40);
    s_DataElf.Get<target::File>()->LoadNow();
    s_SystemElf = g_Manager->m_FileManager->OpenElfFile("data/data_sndSystem.elf", 0x40);
    s_SystemElf.Get<target::File>()->LoadNow();
    s_EventElf = g_Manager->m_FileManager->OpenElfFile("data/data_sndEvent.elf", 0x40);
    s_EventElf.Get<target::File>()->LoadNow();
    s_VibrationElf = g_Manager->m_FileManager->OpenElfFile("data/data_sndVibration.elf", 0x40);
    s_VibrationElf.Get<target::File>()->LoadNow();
    data::InitializeCategoryData();
    for (s32 i = 0; i < data::GetCategoryDataNum(); i++) {
        const char* category = data::GetCategoryData(i);
        char path[0x100];
        Sprintf(path, sizeof(path), "data/voice/data_sound_%s.elf", category);
        VoiceDataElf elf;
        elf.m_File = g_Manager->m_FileManager->OpenElfFile(path, 0x40);
        elf.m_File.Get<target::File>()->LoadNow();
        elf.m_Category = category;
        AddVoiceElf(elf);
    }
    data::LoadGroupData("data/data_sndDispos.elf");
    data::LoadDisposData("data/data_sndDispos.elf");
    data::LoadEnvData("data/data_sndDispos.elf");
    data::LoadCtrlBgmData("data/data_sndSystem.elf");
    g_BattleElf = Manager::GetInstance()->m_FileManager->OpenElfFile("data/data_sndBattle.elf", 0x40);
    g_BattleElf.Get<target::File>()->LoadNow();
    data::LoadSoundSignalFile("data/data_sndSignal.elf");
    data::LoadEffectSignalFile("data/data_eftSignal.elf");
    // The fade lengths the scripts use, in whole milliseconds, and two volumes.
    SetDefineInt(&SND_FADE_ULTRA_SLOW, "SND_FADE_ULTRA_SLOW");
    SetDefineInt(&SND_FADE_SUPER_SLOW, "SND_FADE_SUPER_SLOW");
    SetDefineInt(&SND_FADE_VERY_SLOW, "SND_FADE_VERY_SLOW");
    SetDefineInt(&SND_FADE_SLOW, "SND_FADE_SLOW");
    SetDefineInt(&SND_FADE_NORMAL, "SND_FADE_NORMAL");
    SetDefineInt(&SND_FADE_FAST, "SND_FADE_FAST");
    SetDefineInt(&SND_FADE_VERY_FAST, "SND_FADE_VERY_FAST");
    SetDefineInt(&SND_FADE_SUPER_FAST, "SND_FADE_SUPER_FAST");
    SetDefineInt(&SND_FADE_ULTRA_FAST, "SND_FADE_ULTRA_FAST");
    SetDefineInt(&SND_FADE_CHANGEMAP, "SND_FADE_CHANGEMAP");
    SetDefineInt(&SND_FADE_BATTLE_IN, "SND_FADE_BATTLE_IN");
    SetDefineInt(&SND_FADE_BATTLE_OUT, "SND_FADE_BATTLE_OUT");
    SetDefineFloat(&SND_VOLUME_UROURO_FOOTSTEP, "SND_VOLUME_UROURO_FOOTSTEP");
    SetDefineFloat(&SND_SILHOUETTE_LPF_RATE, "SND_SILHOUETTE_LPF_RATE");
    evt::RegisterScriptParsers();
    // A 3D engine for each of the two archives.
    for (s32 archive = 0; archive < 2; archive++) {
        Manager* manager = g_Manager;
        TargetSound3DEngine* engine =
            new (g_ProxyMem->Alloc(sizeof(TargetSound3DEngine), 0x20)) TargetSound3DEngine(manager, 0, archive);
        engine->m_Engine = new (g_ProxyMem->Alloc(sizeof(Sound3DEngineGogoS), 0x20)) Sound3DEngineGogoS;
        s_Sound3DEngines[archive] = engine;
    }
    g_Manager->SetSound3DEngine(s_Sound3DEngines[0], 0, 0);
    // The first engine is passed for both slots.
    g_Manager->SetSound3DEngine(s_Sound3DEngines[0], 0, 1);
    g_Manager->LoadArchive("sound.bfsar", "sound", Game::s_Instance->m_ContentArchive);
    g_GogoS->Initialize();
    g_GogoS->Setup();
    ::g_IsStartupDone = true;
}

/** Allocates from the game's sound heap. */
void* ProxyMemSnd::Alloc(size_t size, s32 alignment) {
    return mem::g_Manager->Alloc(size, alignment, 2);
}

/** Gives memory back to the heap it came from. */
void ProxyMemSnd::Free(void* ptr) {
    if (ptr != nullptr) {
        mem::g_Manager->GetAllocator(2)->Free(ptr);
    }
}

ProxyMemSnd::~ProxyMemSnd() {}

ProxySnd::~ProxySnd() {}

/** How many sounds the play list can hold. */
s32 ProxyMemSnd::GetPlayListCount() {
    return 0x400;
}

/** How many mixer slots there can be at once. */
s32 ProxyMemSnd::GetSlotCount() {
    return 0x40;
}

/** How many listeners there can be at once. */
s32 ProxyMemSnd::GetListenerCount() {
    return 2;
}

/** How many actors there can be at once. */
s32 ProxyMemSnd::GetActorCount() {
    return 0x800;
}

/** How many plain voices there can be at once. */
s32 ProxyMemSnd::GetVoiceCount() {
    return 0x100;
}

/** How many sequences there can be at once. */
s32 ProxyMemSnd::GetSeqVoiceCount() {
    return 0x100;
}

/** How many vibrations there can be at once. */
s32 ProxyMemSnd::GetVibVoiceCount() {
    return 0x100;
}

/** How many sound signals there can be at once. */
s32 ProxyMemSnd::GetSoundSignalCount() {
    return 0x800;
}

/** How many effect signals there can be at once. */
s32 ProxyMemSnd::GetEffectSignalCount() {
    return 0x800;
}

/** How many sound events there can be at once. */
s32 ProxyMemSnd::GetEventCount() {
    return 0x40;
}

/** How many event flags there can be at once. */
s32 ProxyMemSnd::GetEventFlagCount() {
    return 0x20;
}

/** How many sound scripts there can be at once. */
s32 ProxyMemSnd::GetScriptCount() {
    return 0x20;
}

/** How many sound triggers there can be at once. */
s32 ProxyMemSnd::GetTriggerCount() {
    return 0x100;
}

/** How many sets of sound triggers there can be at once. */
s32 ProxyMemSnd::GetTriggerSetCount() {
    return 0x80;
}

/** How many sound actions there can be at once. */
s32 ProxyMemSnd::GetActionCount() {
    return 0x80;
}

/** How many sets of sound actions there can be at once. */
s32 ProxyMemSnd::GetActionSetCount() {
    return 0x40;
}

/** The size of the heap the sound groups are loaded into. */
size_t ProxySnd::GetSoundHeapSize() {
    return 0x400000;
}

/** The size of the memory for the effects' buffers. */
size_t ProxySnd::GetMemoryPoolSize() {
    return 0x800000;
}

/** The size of the memory for the wave data. */
size_t ProxySnd::GetDataHeapSize() {
    return 0xb000000;
}

/** The length of an audio frame in microseconds. */
s32 ProxySnd::GetFrameMicroSeconds() {
    return 5000;
}

/** The length of an audio frame in milliseconds. */
f32 ProxySnd::GetFrameMilliSeconds() {
    return 5.0f;
}

/**
 * Whether the sound library feeds the audio output itself. The game leaves that to the system's
 * sound renderer.
 */
bool ProxySnd::IsAudioOutEnabled() {
    return false;
}

/** The library never asks for this. */
s32 ProxySnd::UnusedFlag1() {
    return 1;
}

/** The library never asks for this. */
s32 ProxySnd::UnusedFlag2() {
    return 0;
}

/** The processor core of the toolkit's sound thread. */
s32 ProxySnd::GetSoundThreadCoreNumber() {
    return 1;
}

/** The processor core of the toolkit's task thread, which reads files. */
s32 ProxySnd::GetTaskThreadCoreNumber() {
    return 2;
}

/** The priority of the toolkit's sound thread. */
s32 ProxySnd::GetSoundThreadPriority() {
    return 0;
}

/** The priority of the toolkit's task thread. */
s32 ProxySnd::GetTaskThreadPriority() {
    return 0;
}

/** How many commands can wait for the toolkit's sound thread. */
s32 ProxySnd::GetSoundThreadCommandQueueCount() {
    return 0x20;
}

/** How many commands can wait for the toolkit's task thread. */
s32 ProxySnd::GetTaskThreadCommandQueueCount() {
    return 0x50;
}

/** The priority of the task thread's file accesses. */
s32 ProxySnd::GetTaskThreadFsPriority() {
    return 0;
}

/** The priority of the thread that loads the sound groups. */
s32 ProxySnd::GetLoadThreadPriority() {
    return 30;
}

/** The processor core of the thread that runs the library's frames. */
s32 ProxySnd::GetUpdateThreadCoreNumber() {
    return 1;
}

/** The priority of the thread that runs the library's frames. */
s32 ProxySnd::GetUpdateThreadPriority() {
    return 10;
}

/** The library never asks for this. */
s32 ProxySnd::GetUnusedThreadCoreNumber() {
    return 1;
}

/** The library never asks for this. */
s32 ProxySnd::GetUnusedThreadPriority() {
    return 10;
}

/** Whether a thread of its own loads the sound groups. */
bool ProxySnd::IsLoadThreadEnabled() {
    return true;
}

/** Whether a thread of its own runs the library's frames. */
bool ProxySnd::IsUpdateThreadEnabled() {
    return true;
}

/** Whether that thread also updates the library's objects. */
bool ProxySnd::IsObjectUpdateOnThread() {
    return true;
}

/** Whether that thread also updates the mixer slots. */
bool ProxySnd::IsSlotUpdateOnThread() {
    return true;
}

/** Whether that thread also hands the values to the toolkit. */
bool ProxySnd::IsApplyOnThread() {
    return true;
}

/** The sample rate the sound is mixed at. */
s32 ProxySnd::GetRendererSampleRate() {
    return 48000;
}

/** Whether the sound goes through sub mixes with effect buses. */
bool ProxySnd::IsAuxBusEnabled() {
    return true;
}

/** The number of sub mixes. */
s32 ProxySnd::GetSubMixCount() {
    return 1;
}

/** Whether the library remembers the sounds it played last. */
bool ProxySnd::IsPlayHistoryEnabled() {
    return true;
}

/** The processor core of the thread that loads the sound groups: the one the caller runs on. */
s32 ProxySnd::GetLoadThreadCoreNumber() {
    return nn::os::GetCurrentCoreNumber();
}

/** The directory of the sound data. */
const char* ProxySnd::GetSoundDirectory() {
    return "contents:/sound/";
}

/** The directory of the streams, inside that of the sound data. */
const char* ProxySnd::GetStreamDirectory() {
    return "";
}

/** The directory of the sound groups, inside that of the sound data. */
const char* ProxySnd::GetGroupDirectory() {
    return "userManagementFiles/";
}

/** The directory of the vibrations, inside that of the sound data. */
const char* ProxySnd::GetVibrationDirectory() {
    return "vibration/";
}

/** Debug output, which this build leaves out. */
void ProxySnd::Print(const char* format, ...) {}

/** Error output, which this build leaves out. */
void ProxySnd::PrintError(const char* format, ...) {}

/** The list of the mixer slots' data in the sound data. */
const void* ProxySnd::GetSlotDataList() {
    return s_DataElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_slotDataList");
}

/** The general settings in the sound data. */
const void* ProxySnd::GetSettingData() {
    return s_DataElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_settingData");
}

/** The list of the names of the voice categories in the sound data. */
const void* ProxySnd::GetCategoryData() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_categoryData");
}

/** The list of the settings for the final mix in the sound data. */
const void* ProxySnd::GetFinalMixDataList() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_finalMixDataList");
}

/** The list of the distance settings in the sound data. */
const void* ProxySnd::GetSurroundDataList() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_surroundDataList");
}

/** The list of the effect sets in the sound data. */
const void* ProxySnd::GetEffectDataList() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_effectDataList");
}

/** The list of the fades in the sound data. */
const void* ProxySnd::GetFadeDataList() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_fadeDataList");
}

/** The list of the vibrations in the sound data. */
const void* ProxySnd::GetVibrationDataList() {
    return s_VibrationElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_vibrationDataList");
}

/** The list of the sounds replaced under a badge or the moon in the sound data. */
const void* ProxySnd::GetReplaceFlagDataList() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_replaceFlagDataList");
}

/** The list of the constants in the sound data. */
const void* ProxySnd::GetDefineDataList() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_defineDataList");
}

/** The list of the event flags in the sound data. */
const void* ProxySnd::GetEventFlagDataList() {
    return s_EventElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_eventFlagDataList");
}

/** The list of the sound events in the sound data. */
const void* ProxySnd::GetEventDataList() {
    return s_EventElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_eventDataList");
}

/** The list of the sound triggers in the sound data. */
const void* ProxySnd::GetTriggerDataList() {
    return s_EventElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_triggerDataList");
}

/** The list of the sets of sound triggers in the sound data. */
const void* ProxySnd::GetTriggerSetDataList() {
    return s_EventElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_triggerSetDataList");
}

/** The list of the sound actions in the sound data. */
const void* ProxySnd::GetActionDataList() {
    return s_EventElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_actionDataList");
}

/** The list of the sets of sound actions in the sound data. */
const void* ProxySnd::GetActionSetDataList() {
    return s_EventElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_actionSetDataList");
}

/** The list of voices of a category, from an archive or one added to it. */
const void* ProxySnd::GetVoiceDataList(const void* archive, const void* addon, const char* category) {
    const void* list = nullptr;
    for (size_t i = 0; i < s_VoiceElfs.size(); i++) {
        if (strcmp(s_VoiceElfs[i].m_Category, category) == 0) {
            list = s_VoiceElfs[i].m_File.DynamicCast<target::ElfFile>()->FindFunction(
                "snd::data::s_voiceDataList");
            break;
        }
    }
    // FAKE: an empty asm, so that the call of FindFunction is not the function's last step.
    FAKE_BARRIER();
    return list;
}

/** The list of sequences of a category, from an archive or one added to it. */
const void* ProxySnd::GetSeqVoiceDataList(const void* archive, const void* addon, const char* category) {
    const void* list = nullptr;
    for (size_t i = 0; i < s_VoiceElfs.size(); i++) {
        if (strcmp(s_VoiceElfs[i].m_Category, category) == 0) {
            list = s_VoiceElfs[i].m_File.DynamicCast<target::ElfFile>()->FindFunction(
                "snd::data::s_seqVoiceDataList");
            break;
        }
    }
    // FAKE: an empty asm, so that the call of FindFunction is not the function's last step.
    FAKE_BARRIER();
    return list;
}

/** The game has no sets for the effect buses. */
const void* ProxySnd::GetAuxBusDataList() {
    return nullptr;
}

/** The game has no list of vibration groups. */
const void* ProxySnd::GetVibrationGroupDataList() {
    return nullptr;
}

/** Takes a slot of the file pool; aborts when the pool is full. */
static void* TakeFileSlot() {
    fnd::FastAlloc<TargetFile, 32>::List& list = s_FilePool.m_List;
    nn::os::LockMutex(&list.m_Mutex);
    nn::os::LockMutex(&list.m_Mutex);
    u16 used = list.m_Used;
    u16 capacity = list.m_Capacity;
    nn::os::UnlockMutex(&list.m_Mutex);
    if (used >= capacity) {
        fnd::AbortFull(&list.m_Mutex);
        nn::diag::detail::AbortImpl();
    }
    u16 index = list.m_Indices[list.m_Used];
    list.m_Indices[list.m_Used++] = 0xffff;
    void* slot = list.At(index);
    nn::os::UnlockMutex(&list.m_Mutex);
    return slot;
}

/** Makes a file object for `path` in the pool. */
target::File* ProxySnd::CreateFile(Manager* owner, const char* path, s32 flags) {
    return new (TakeFileSlot()) TargetFile(owner, path, flags);
}

/**
 * The ELF file is built in a slot of the same pool (its slots are 0xe0 bytes, room for either
 * class).
 */
target::File* ProxySnd::CreateElfFile(Manager* owner, const char* path, s32 flags) {
    return new (TakeFileSlot()) TargetElfFile(owner, path, flags);
}

/** Destroys a file the proxy made. */
void ProxySnd::DestroyFile(target::File* file) {
    file->~File();
    fnd::FastAlloc<TargetFile, 32>::List& list = s_FilePool.m_List;
    nn::os::LockMutex(&list.m_Mutex);
    list.m_Used--;
    list.m_Indices[list.m_Used] = list.IndexOf(static_cast<TargetFile*>(file));
    nn::os::UnlockMutex(&list.m_Mutex);
}

/** Takes a vibration of controller `npad` from the pool. */
TargetVibration* ProxySnd::CreateVibration(Manager* owner, s32 npad) {
    return s_VibrationPool.Create(owner, npad);
}

/** Gives a vibration back to the pool. */
void ProxySnd::DestroyVibration(TargetVibration* vibration) {
    s_VibrationPool.FreeIndexFirst(vibration);
}

/** How many effects there can be at once. */
s32 ProxyMemSnd::GetFxCount() {
    return 0x40;
}

/** How many effect lists there can be at once. */
s32 ProxyMemSnd::GetFxListCount() {
    return 0x40;
}

/** The most voices the renderer mixes at once. */
s32 ProxySnd::GetVoiceCountMax() {
    return 0x60;
}

/** The most sounds that play at once. */
s32 ProxySnd::GetPlayLimit() {
    return 0x60;
}

/** Whether a sound above that limit takes the place of a weaker one. */
bool ProxySnd::IsVoiceDropEnabled() {
    return true;
}

/** The number of buses of a sub mix. */
s32 ProxySnd::GetSubMixBusCount() {
    return 9;
}

/** The number of channels of a sub mix. */
s32 ProxySnd::GetSubMixChannelCount() {
    return 6;
}

/** The most effects on the buses. */
s32 ProxySnd::GetEffectCountMax() {
    return 0x18;
}

/** How many archives can be added to each sound archive. */
s32 ProxySnd::GetAddonArchiveCount() {
    return 0;
}

/** Whether the renderer sends the mixed sound to the audio device. */
bool ProxySnd::IsRendererOutputEnabled() {
    return true;
}

/** Whether the mixed sound also goes into a ring buffer, from which it can be recorded. */
bool ProxySnd::IsCircularBufferEnabled() {
    return false;
}

/** The library never asks for this. */
bool ProxySnd::UnusedFlag3() {
    return true;
}

/** Whether the toolkit's capture of the final output is on. */
bool ProxySnd::IsCaptureEnabled() {
    return false;
}

/** Whether headphones are plugged in. */
bool ProxySnd::IsHeadphoneOutput() {
    if (Game::s_Instance == nullptr) {
        return false;
    }
    return Game::s_Instance->m_Headphone;
}

/** 1 on the television and 2 in handheld mode: which of the volumes in the sound data counts. */
s32 ProxySnd::GetTvOutputMode() {
    if (Game::s_Instance == nullptr) {
        return 1;
    }
    return Game::s_Instance->m_FinalMixEnabled ? TV_OUTPUT_HANDHELD : TV_OUTPUT_TELEVISION;
}

/**
 * 1 in the field and 2 for the length of a battle: which of the two sets of volumes and ranges in
 * the sound data counts, and which sounds of an animation play.
 */
s32 ProxySnd::GetPlayMode() {
    return wld::fld::g_IsInBattle ? PLAY_MODE_BATTLE : PLAY_MODE_FIELD;
}

/** The flags that every new voice and actor starts out with: VOICE_FLAG_BATTLE during a battle. */
s32 ProxySnd::GetDefaultVoiceFlags() {
    return wld::fld::g_IsInBattle << 2;
}

/** Whether all sounds play in the field and in battles alike. */
bool ProxySnd::IsPlayModeIgnored() {
    return false;
}

/** The fewest streams that can play at once. */
s32 ProxySnd::GetStreamCountMin() {
    return 2;
}

/** The size of a stream's buffer in kilobytes. */
s32 ProxySnd::GetStreamBufferKiloBytes() {
    return 0x40;
}

/** The number of channels for single wave sounds. */
s32 ProxySnd::GetOpusDecoderCount() {
    return 9;
}

/** The number of streams the hardware can decode at once. */
s32 ProxySnd::GetHardwareOpusDecoderCount() {
    return 0;
}

/**
 * Whether the volume for headphones comes on top of that for the television or the console's
 * speaker, instead of replacing it.
 */
s32 ProxySnd::IsHeadphoneVolumeCombined() {
    return true;
}

/** The output mode the back end sets at the start: 2, surround. */
s32 ProxySnd::GetInitialOutputMode() {
    return 2;
}

/** Whether voices get quieter when their place is off the screen. */
bool ProxySnd::IsPositionVolumeEnabled() {
    return true;
}

/** How far off the screen they reach their lowest volume, as a share of half the screen. */
f32 ProxySnd::GetPositionVolumeRange() {
    return 0.3f;
}

/**
 * The speed of the game, for the pitch of the music, the fanfares and the sound effects. Always 1.
 */
f32 ProxySnd::GetPlaySpeed() {
    return 1.0f;
}

/** Called when a voice starts to play. Does nothing in this game. */
void ProxySnd::OnVoiceStart(Voice* voice) {}

/**
 * Whether the thread that runs the library's frames waits a whole frame after each one and lets
 * late frames go, instead of catching up.
 */
bool ProxySnd::IsLateFrameSkipped() {
    return true;
}

/**
 * How much a voice is muffled while Mario is behind something: the share of the data's low-pass
 * that his silhouette has faded in to.
 */
f32 ProxySnd::GetVoiceOcclusion(Voice* voice) {
    if (wld::fld::g_IsInBattle || voice->m_IsSeqVoice ||
        !voice->IsOption(data::VoiceBuffer::OPTION_SILHOUETTE_LPF)) {
        return 0.0f;
    }
    f32 occlusion = 0.0f;
    if (::g_Wld != nullptr && ::g_Wld->m_GfxObj != nullptr) {
        gfx::filters::Silhouette* silhouette = ::g_Wld->m_GfxObj->m_PlayerSilhouette;
        f32 fade = silhouette != nullptr ? silhouette->m_FadeElapsed : 0.0f;
        // Fading in (past the last fade) or out: both clamp alike.
        if (fade > s_PlayerSilhouetteFade) {
            occlusion = fade < 0.0f ? 0.0f : fade;
            if (occlusion > 1.0f) {
                occlusion = 1.0f;
            }
        } else {
            occlusion = fade < 0.0f ? 0.0f : fade;
            if (occlusion > 1.0f) {
                occlusion = 1.0f;
            }
        }
        s_PlayerSilhouetteFade = silhouette != nullptr ? silhouette->m_FadeElapsed : 0.0f;
    }
    return occlusion > 0.0f ? occlusion * SND_SILHOUETTE_LPF_RATE + 0.0f : 0.0f;
}

/** A world position as the screen position the 3D sounds pan by, -1 to 1; false off screen. */
bool ProxySnd::ProjectToScreen(f32* x, f32* y, f32* z) {
    if (::g_Wld == nullptr || ::g_Wld->m_GfxObj == nullptr) {
        return false;
    }
    gfx::Camera* camera = ::g_Wld->m_GfxObj->getCamera3d();
    if (camera == nullptr) {
        return false;
    }
    nn::util::Vector3f screen;
    math::Vec3 world(*x, *y, *z);
    math::Vec3 pixel =
        camera->calcScreenPos(static_cast<math::Vec3*>(&screen), world)
            ? math::Vec3(static_cast<math::Vec3&>(screen).get_x() * 960.0f + 960.0f,
                         540.0f - static_cast<math::Vec3&>(screen).get_y() * 540.0f, 0.0f)
            // A position the camera cannot see goes past the screen's corner, with a depth of 1.
            : math::Vec3(1920.0f, 1080.0f, 1.0f);
    if (pixel.get_z() == 1.0f) {
        return false;
    }
    // From pixels to -1..1 across the screen.
    f32 sx = pixel.get_x() / 1920.0f + -0.5f;
    *x = sx + sx;
    f32 sy = pixel.get_y() / 1080.0f + -0.5f;
    *y = sy + sy;
    *z = 0.0f;
    return !isnan(*x) && !isnan(*y);
}

/** Sets up the final mix's sub-mix over the audio system's renderer. */
void ProxySnd::SetupSubMix() {
    target::BaseNX* target = static_cast<target::BaseNX*>(g_Target);
    nn::atk::OutputReceiver* finalMix = target::AudioSystem::GetInstance()->GetFinalMix();
    size_t size = nn::atk::SubMix::GetRequiredMemorySize(6, 4, finalMix->GetBusCount(),
                                                         finalMix->GetChannelCount());
    target->m_SubMixBuffers[0].reset(static_cast<u8*>(g_ProxyMem->Alloc(size, 4)));
    nn::atk::SubMix& subMix = target->m_Listeners[0];
    subMix.Initialize(6, 4, finalMix->GetBusCount(), finalMix->GetChannelCount(),
                      target->m_SubMixBuffers[0].get(), size);
    subMix.SetDestination(finalMix);
    subMix.SetBusVolume(0, 1.0f);
    // Every channel's bus 0 goes to the final mix at full volume.
    for (s32 bus = 0; bus < 6; bus++) {
        subMix.SetSend(bus, 0, 1.0f);
    }
}

namespace target {
}  // namespace target

namespace fnd {

/**
 * Unlocks `mutex` before a full pool stops the program; the caller aborts after it with
 * nn::diag::detail::AbortImpl.
 */
void AbortFull(nn::os::MutexType* mutex) {
    nn::os::UnlockMutex(mutex);
}

}  // namespace fnd

}  // namespace snd
