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
// Set while the field enters a battle and cleared by the field, the map loader and Setup
// (0x7102545650 is defined here: the sound back end reaches it directly, the field through the
// GOT). While it is set the sound back end reports four channels and output mode 2 and drops
// voice occlusion.
bool g_BattleEntryPending;
}  // namespace fld
}  // namespace wld

namespace snd {
namespace fnd {

// The pools of s_FilePool and s_VibrationPool: their destructors open this unit in main
// (0x71003be890, 0x71003be960).
// Kept (possibly original): instantiated here, the file that has the code in main.
template class FastAlloc<TargetFile, 32>;
template class FastAlloc<TargetVibration, 0>;

}  // namespace fnd
}  // namespace snd

// Set once SetupThread has loaded the sound data (0x7102545654; the boot scene waits for it).
bool g_IsStartupDone;

namespace snd {

// The proxies (0x7102545548, 0x7102545550) and the setup thread with its stack (0x7102545388,
// 0x7102545380).
// FAKE: a pointer built by a call, so its global is set by the unit's static initialiser (main
// stores null into s_SetupThreadStack and both s_Sound3DEngines there; a plain or `= nullptr`
// global is constant-initialised).
template <typename T>
static T* NoPointer() {
    return nullptr;
}

static ProxyMemSnd* s_ProxyMem;
static ProxySnd* s_Proxy;
static void* s_SetupThreadStack = NoPointer<void>();  // FAKE: null through a call (see NoPointer)
static nn::os::ThreadType s_SetupThread;
// The sound data modules: the sound data, the system data, the events and the vibrations
// (0x7102545558 onward), and the voice data of each category (0x7102545598). The static
// initialiser of this unit is 0x71003c0a50.
// FAKE: built by the non-constexpr Handle constructor, so main's initialiser stores {0, 0x2000}
// into each.
static Handle s_DataElf(static_cast<const HandlePtr*>(nullptr));
static Handle s_SystemElf(static_cast<const HandlePtr*>(nullptr));
static Handle s_EventElf(static_cast<const HandlePtr*>(nullptr));
static Handle s_VibrationElf(static_cast<const HandlePtr*>(nullptr));
static std::vector<VoiceDataElf> s_VoiceElfs;

// Adds a category's voice data to s_VoiceElfs.
// FAKE: weak keeps push_back out of SetupThread until the link, as in main: its growth path is
// optimised with the builtin operator new (the vector's begin and end stay in registers across
// the allocation), and once inlined the allocation is a plain call, so the category is read
// back from `elf` (`ldr x9, [sp, #0x20]`).
__attribute__((weak)) void AddVoiceElf(const VoiceDataElf& elf) {
    s_VoiceElfs.push_back(elf);
}
// The pools of the back end's files (0x71025455b0) and vibrations (0x7102545600).
static fnd::FastAlloc<TargetFile, 32> s_FilePool;
static fnd::FastAlloc<TargetVibration, 0> s_VibrationPool;
// The 3D engines of the two archives (0x7102545660, 0x7102545668).
static TargetSound3DEngine* s_Sound3DEngines[2] = {NoPointer<TargetSound3DEngine>(),
                                                   NoPointer<TargetSound3DEngine>()};  // FAKE: null through a call (see NoPointer)
// The player silhouette's fade GetVoiceOcclusion last read (0x7102545670).
static f32 s_PlayerSilhouetteFade;

// The game's sound manager (0x7102546140; snd::g_GogoS holds it too).
static GogoS* s_GogoS;

// The fade lengths in milliseconds and the volumes SetupThread takes from the define data
// (0x7100eca818-0x7100eca84c); these are their values until it does.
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

// 0x71003bf1e0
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
    wld::fld::g_BattleEntryPending = false;
}

// 0x71003bf170
// FAKE: weak keeps the definition inexact, so per-unit dead-argument elimination leaves the
// unused `size` at SetupThread's call (main passes `mov w1, #0x100`).
__attribute__((weak)) s32 Sprintf(char* buffer, size_t size, const char* format, ...) {
    va_list args;
    va_start(args, format);
    s32 length = vsprintf(buffer, format, args);
    va_end(args);
    return length;
}

// Sets `value` to the define data `name`, if there is one (inlined into SetupThread).
static void SetDefineInt(s32* value, const char* name) {
    if (const data::DefineData* data = data::GetDefineData(name)) {
        *value = static_cast<s32>(data->value.f);
    }
}

static void SetDefineFloat(f32* value, const char* name) {
    if (const data::DefineData* data = data::GetDefineData(name)) {
        *value = data->value.f;
    }
}

// Opens the sound data module `path` and starts loading it.
static Handle OpenElf(const char* path) {
    Handle file = g_Manager->m_FileManager->OpenElfFile(path, 0x40);
    file.Get<target::File>()->LoadNow();
    return file;
}

// 0x71003bea30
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
        // Read before the allocation (main loads g_Manager ahead of each Alloc call).
        Manager* manager = g_Manager;
        TargetSound3DEngine* engine =
            new (g_ProxyMem->Alloc(sizeof(TargetSound3DEngine), 0x20)) TargetSound3DEngine(manager, 0, archive);
        engine->m_Engine = new (g_ProxyMem->Alloc(sizeof(Sound3DEngineGogoS), 0x20)) Sound3DEngineGogoS;
        s_Sound3DEngines[archive] = engine;
    }
    g_Manager->SetSound3DEngine(s_Sound3DEngines[0], 0, 0);
    // Main passes the first engine for both slots (`ldr x1, [x25]` again).
    g_Manager->SetSound3DEngine(s_Sound3DEngines[0], 0, 1);
    g_Manager->LoadArchive("sound.bfsar", "sound", Game::s_Instance->m_ContentArchive);
    g_GogoS->Initialize();
    g_GogoS->Setup();
    ::g_IsStartupDone = true;
}

// 0x71003c0274
void* ProxyMemSnd::Alloc(size_t size, s32 alignment) { return mem::g_Manager->Alloc(size, alignment, 2); }

// 0x71003c028c
void ProxyMemSnd::Free(void* ptr) {
    if (ptr != nullptr) {
        mem::g_Manager->GetAllocator(2)->Free(ptr);
    }
}

// 0x71003c0248
ProxyMemSnd::~ProxyMemSnd() {}

// 0x71003c02e8
ProxySnd::~ProxySnd() {}

// 0x71003bf4fc
s32 ProxyMemSnd::GetPlayListCount() { return 0x400; }

// 0x71003bf4c4
s32 ProxyMemSnd::GetSlotCount() { return 0x40; }

// 0x71003c02b8
s32 ProxyMemSnd::GetListenerCount() { return 2; }

// 0x71003bf4e4
s32 ProxyMemSnd::GetActorCount() { return 0x800; }

// 0x71003bf4cc
s32 ProxyMemSnd::GetVoiceCount() { return 0x100; }

// 0x71003bf4d4
s32 ProxyMemSnd::GetSeqVoiceCount() { return 0x100; }

// 0x71003bf4dc
s32 ProxyMemSnd::GetVibVoiceCount() { return 0x100; }

// 0x71003bf4ec
s32 ProxyMemSnd::GetSoundSignalCount() { return 0x800; }

// 0x71003bf4f4
s32 ProxyMemSnd::GetEffectSignalCount() { return 0x800; }

// 0x71003c02d0
s32 ProxyMemSnd::GetEventCount() { return 0x40; }

// 0x71003c02d8
s32 ProxyMemSnd::GetEventFlagCount() { return 0x20; }

// 0x71003c02e0
s32 ProxyMemSnd::GetScriptCount() { return 0x20; }

// 0x71003bf504
s32 ProxyMemSnd::GetTriggerCount() { return 0x100; }

// 0x71003bf50c
s32 ProxyMemSnd::GetTriggerSetCount() { return 0x80; }

// 0x71003bf514
s32 ProxyMemSnd::GetActionCount() { return 0x80; }

// 0x71003bf51c
s32 ProxyMemSnd::GetActionSetCount() { return 0x40; }

// 0x71003bf86c
size_t ProxySnd::GetSoundHeapSize() { return 0x400000; }

// 0x71003bf874
size_t ProxySnd::GetMemoryPoolSize() { return 0x800000; }

// 0x71003bf87c
size_t ProxySnd::GetDataHeapSize() { return 0xb000000; }

// 0x71003bf524
s32 ProxySnd::GetFrameMicroSeconds() { return 5000; }

// 0x71003bf52c
f32 ProxySnd::GetFrameMilliSeconds() { return 5.0f; }

// 0x71003c0314
bool ProxySnd::IsAudioOutEnabled() { return false; }

// 0x71003c031c
s32 ProxySnd::UnusedFlag1() { return 1; }

// 0x71003c0324
s32 ProxySnd::UnusedFlag2() { return 0; }

// 0x71003bf5d8
s32 ProxySnd::GetSoundThreadCoreNumber() { return 1; }

// 0x71003bf5e0
s32 ProxySnd::GetTaskThreadCoreNumber() { return 2; }

// 0x71003bf5e8
s32 ProxySnd::GetSoundThreadPriority() { return 0; }

// 0x71003bf5f0
s32 ProxySnd::GetTaskThreadPriority() { return 0; }

// 0x71003bf5f8
s32 ProxySnd::GetSoundThreadCommandQueueCount() { return 0x20; }

// 0x71003bf600
s32 ProxySnd::GetTaskThreadCommandQueueCount() { return 0x50; }

// 0x71003bf608
s32 ProxySnd::GetTaskThreadFsPriority() { return 0; }

// 0x71003bf614
s32 ProxySnd::GetLoadThreadPriority() { return 30; }

// 0x71003bf61c
s32 ProxySnd::GetUpdateThreadCoreNumber() { return 1; }

// 0x71003bf624
s32 ProxySnd::GetUpdateThreadPriority() { return 10; }

// 0x71003bf62c
s32 ProxySnd::GetUnusedThreadCoreNumber() { return 1; }

// 0x71003bf634
s32 ProxySnd::GetUnusedThreadPriority() { return 10; }

// 0x71003bf534
bool ProxySnd::IsLoadThreadEnabled() { return true; }

// 0x71003bf53c
bool ProxySnd::IsUpdateThreadEnabled() { return true; }

// 0x71003bf544
bool ProxySnd::IsObjectUpdateOnThread() { return true; }

// 0x71003bf54c
bool ProxySnd::IsSlotUpdateOnThread() { return true; }

// 0x71003bf554
bool ProxySnd::IsApplyOnThread() { return true; }

// 0x71003c035c
s32 ProxySnd::GetRendererSampleRate() { return 48000; }

// 0x71003bf64c
bool ProxySnd::IsAuxBusEnabled() { return true; }

// 0x71003bf65c
s32 ProxySnd::GetFxChannelCount() { return 1; }

// 0x71003c03b4
bool ProxySnd::IsPlayHistoryEnabled() { return true; }

// 0x71003bf610
s32 ProxySnd::GetLoadThreadCoreNumber() { return nn::os::GetCurrentCoreNumber(); }

// 0x71003c032c
const char* ProxySnd::GetSoundDirectory() { return "contents:/sound/"; }

// 0x71003c0338
const char* ProxySnd::GetStreamDirectory() { return ""; }

// 0x71003c0344
const char* ProxySnd::GetGroupDirectory() { return "userManagementFiles/"; }

// 0x71003c0350
const char* ProxySnd::GetVibrationDirectory() { return "vibration/"; }

// 0x71003bf81c
void ProxySnd::Print(const char* format, ...) {}

// 0x71003bf844
void ProxySnd::PrintError(const char* format, ...) {}

// 0x71003bfac0
const void* ProxySnd::GetSlotDataList() {
    return s_DataElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_slotDataList");
}

// 0x71003bfcbc
const void* ProxySnd::GetSettingData() {
    return s_DataElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_settingData");
}

// 0x71003bfce8
const void* ProxySnd::GetCategoryData() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_categoryData");
}

// 0x71003bfc0c
const void* ProxySnd::GetFinalMixDataList() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_finalMixDataList");
}

// 0x71003bfc38
const void* ProxySnd::GetSurroundDataList() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_surroundDataList");
}

// 0x71003bfc64
const void* ProxySnd::GetEffectDataList() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_effectDataList");
}

// 0x71003bfc90
const void* ProxySnd::GetFadeDataList() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_fadeDataList");
}

// 0x71003bfd14
const void* ProxySnd::GetVibrationDataList() {
    return s_VibrationElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_vibrationDataList");
}

// 0x71003bfd40
const void* ProxySnd::GetReplaceFlagDataList() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_replaceFlagDataList");
}

// 0x71003bfd6c
const void* ProxySnd::GetDefineDataList() {
    return s_SystemElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_defineDataList");
}

// 0x71003bfd98
const void* ProxySnd::GetEventFlagDataList() {
    return s_EventElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_eventFlagDataList");
}

// 0x71003bfdc4
const void* ProxySnd::GetEventDataList() {
    return s_EventElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_eventDataList");
}

// 0x71003bfdf0
const void* ProxySnd::GetTriggerDataList() {
    return s_EventElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_triggerDataList");
}

// 0x71003bfe1c
const void* ProxySnd::GetTriggerSetDataList() {
    return s_EventElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_triggerSetDataList");
}

// 0x71003bfe48
const void* ProxySnd::GetActionDataList() {
    return s_EventElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_actionDataList");
}

// 0x71003bfe74
const void* ProxySnd::GetActionSetDataList() {
    return s_EventElf.DynamicCast<target::ElfFile>()->FindFunction("snd::data::s_actionSetDataList");
}

// 0x71003bfaec
const void* ProxySnd::GetVoiceDataList(const void* data, const void* end, const char* category) {
    const void* list = nullptr;
    for (size_t i = 0; i < s_VoiceElfs.size(); i++) {
        if (strcmp(s_VoiceElfs[i].m_Category, category) == 0) {
            list = s_VoiceElfs[i].m_File.DynamicCast<target::ElfFile>()->FindFunction(
                "snd::data::s_voiceDataList");
            break;
        }
    }
    // FAKE: empty asm barrier: main does not tail-call FindFunction.
    FAKE_BARRIER();
    return list;
}

// 0x71003bfb7c
const void* ProxySnd::GetSeqVoiceDataList(const void* data, const void* end, const char* category) {
    const void* list = nullptr;
    for (size_t i = 0; i < s_VoiceElfs.size(); i++) {
        if (strcmp(s_VoiceElfs[i].m_Category, category) == 0) {
            list = s_VoiceElfs[i].m_File.DynamicCast<target::ElfFile>()->FindFunction(
                "snd::data::s_seqVoiceDataList");
            break;
        }
    }
    // FAKE: empty asm barrier: main does not tail-call FindFunction.
    FAKE_BARRIER();
    return list;
}

// 0x71003c03a4
const void* ProxySnd::GetAuxBusDataList() { return nullptr; }

// 0x71003c03ac
const void* ProxySnd::GetVibrationGroupDataList() { return nullptr; }

// Takes a slot of the file pool; aborts when the pool is full.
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
    void* slot = reinterpret_cast<u8*>(list.m_Buffer) + static_cast<size_t>(index) * (sizeof(TargetFile) + 32);
    nn::os::UnlockMutex(&list.m_Mutex);
    return slot;
}

// 0x71003bfea0
target::File* ProxySnd::CreateFile(Manager* owner, const char* path, s32 flags) {
    return new (TakeFileSlot()) TargetFile(owner, path, flags);
}

// The ELF file is built in a slot of the same pool (its slots are 0xe0 bytes, room for either
// class).
// 0x71003bff8c
target::File* ProxySnd::CreateElfFile(Manager* owner, const char* path, s32 flags) {
    return new (TakeFileSlot()) TargetElfFile(owner, path, flags);
}

// 0x71003c007c
void ProxySnd::DestroyFile(target::File* file) {
    file->~File();
    fnd::FastAlloc<TargetFile, 32>::List& list = s_FilePool.m_List;
    nn::os::LockMutex(&list.m_Mutex);
    list.m_Used--;
    list.m_Indices[list.m_Used] = static_cast<u16>((reinterpret_cast<uintptr_t>(file) - reinterpret_cast<uintptr_t>(list.m_Buffer)) / (sizeof(TargetFile) + 32));
    nn::os::UnlockMutex(&list.m_Mutex);
}

// 0x71003c00fc
TargetVibration* ProxySnd::CreateVibration(Manager* owner, s32 npad) {
    return s_VibrationPool.Create(owner, npad);
}

// 0x71003c01c0
void ProxySnd::DestroyVibration(TargetVibration* vibration) { s_VibrationPool.FreeIndexFirst(vibration); }

// 0x71003c02c0
s32 ProxyMemSnd::GetFxCount() { return 0x40; }

// 0x71003c02c8
s32 ProxyMemSnd::GetFxListCount() { return 0x40; }

// 0x71003bf63c
s32 ProxySnd::GetVoiceCountMax() { return 0x60; }

// 0x71003bf644
s32 ProxySnd::GetPlayLimit() { return 0x60; }

// 0x71003c0364
bool ProxySnd::IsVoiceDropEnabled() { return true; }

// 0x71003bf654
s32 ProxySnd::GetSubMixBusCount() { return 9; }

// 0x71003bf664
s32 ProxySnd::GetSubMixChannelCount() { return 6; }

// 0x71003bf66c
s32 ProxySnd::GetEffectCountMax() { return 0x18; }

// 0x71003c036c
s32 ProxySnd::GetListenerNameCount() { return 0; }

// 0x71003c0374
bool ProxySnd::IsStreamEnabled() { return true; }

// 0x71003c037c
bool ProxySnd::IsDebugEnabled() { return false; }

// 0x71003c0384
bool ProxySnd::IsVirtualVoiceEnabled() { return true; }

// 0x71003c038c
bool ProxySnd::IsCaptureEnabled() { return false; }

// 0x71003bf5b0
bool ProxySnd::IsHeadphoneOutput() {
    if (Game::s_Instance == nullptr) {
        return false;
    }
    return Game::s_Instance->m_Headphone;
}

// 0x71003bf55c
s32 ProxySnd::GetTvOutputMode() {
    if (Game::s_Instance == nullptr) {
        return 1;
    }
    return Game::s_Instance->m_FinalMixEnabled ? 2 : 1;
}

// 0x71003bf580
s32 ProxySnd::GetOutputMode() { return wld::fld::g_BattleEntryPending ? 2 : 1; }

// 0x71003bf598
s32 ProxySnd::GetOutputChannelCount() { return wld::fld::g_BattleEntryPending << 2; }

// 0x71003bf5a8
bool ProxySnd::IsMonoOutput() { return false; }

// 0x71003bf884
s32 ProxySnd::GetStreamCountMin() { return 2; }

// 0x71003bf88c
s32 ProxySnd::GetStreamBufferKiloBytes() { return 0x40; }

// 0x71003bf894
s32 ProxySnd::GetWaveSoundCount() { return 9; }

// 0x71003bf89c
s32 ProxySnd::GetOutputLineCount() { return 0; }

// 0x71003c0394
s32 ProxySnd::IsLimiterEnabled() { return true; }

// 0x71003bf814
s32 ProxySnd::GetLimiterMode() { return 2; }

// 0x71003bf8a4
bool ProxySnd::IsPositionVolumeEnabled() { return true; }

// 0x71003bf8ac
f32 ProxySnd::GetPositionVolumeRange() { return 0.3f; }

// 0x71003c039c
f32 ProxySnd::GetDefaultVolume() { return 1.0f; }

// 0x71003bf9f0
void ProxySnd::OnVoiceStart(Voice* voice) {}

// 0x71003c0240
bool ProxySnd::IsVibrationEnabled() { return true; }

// 0x71003bf9f4
f32 ProxySnd::GetVoiceOcclusion(Voice* voice) {
    if (wld::fld::g_BattleEntryPending || voice->m_IsSeqVoice || !voice->IsOption(0x11)) {
        return 0.0f;
    }
    f32 occlusion = 0.0f;
    if (::g_Wld != nullptr && ::g_Wld->m_GfxObj != nullptr) {
        gfx::filters::Silhouette* silhouette = ::g_Wld->m_GfxObj->m_PlayerSilhouette;
        f32 fade = silhouette != nullptr ? silhouette->m_FadeElapsed : 0.0f;
        // Fading in (past the last fade) or out: both clamp alike. Main still compares the fade
        // with the last one; the compare is left with no use once the two branches merge.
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

// 0x71003bf8bc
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
            // A position the camera cannot see goes past the screen's corner, with a depth of 1 (a
            // constant at 0x7100c36b50, not a global: no store in the unit's initialiser).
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

// 0x71003bf674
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

// 0x71003c03bc
void AbortFull(nn::os::MutexType* mutex) {
    nn::os::UnlockMutex(mutex);
}

}  // namespace fnd

}  // namespace snd
