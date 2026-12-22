// The game's start-up and frame loop: nnMain calls StartGame, which creates the managers and
// their processes, then MainLoop. The file's name is not known.

#include <string.h>

#include "as/handle.h"
#include "as/manager.h"
#include "collision/shape/shape.h"
#include "dbg/draw_manager.h"
#include "dbg/manager.h"
#include "eft/manager.h"
#include "fade/fade.h"
#include "font/manager.h"
#include "fs/manager.h"
#include "gfx/manager.h"
#include "gfx/task.h"
#include "mov/manager.h"
#include "mem/manager.h"
#include "msg/manager.h"
#include "nn/oe/oe_ApplicationApi.h"
#include "nn/oe/oe_PerformanceApi.h"
#include "nn/os/os_LightEvent.h"
#include "nn/os/os_Thread.h"
#include "nn/settings/settings_Language.h"
#include "nn/time/time_Api.h"
#include "pouch/pouch.h"
#include "save/manager.h"
#include "scene/manager.h"
#include "scene/scene.h"
#include "script/game.h"
#include "snd/game.h"
#include "snd/gogo_s.h"
#include "snd/manager.h"
#include "snd/proxy_mem_snd.h"
#include "sys/fiber/fiber.h"
#include "sys/proc/proc.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "ui/hud/hud.h"
#include "ui/hud/message_window.h"
#include "ui/ui.h"
#include "util/handle.h"
#include "wld/fld/cases/manager.h"
#include "wld/fld/manager.h"
#include "wld/manager.h"

namespace nn {
namespace oe {
settings::LanguageCode GetDesiredLanguage();
}  // namespace oe
namespace settings {
s32 GetAvailableLanguageCodes(LanguageCode* outCodes, s32 count);
}  // namespace settings
namespace time {
Result Initialize();
}  // namespace time
}  // namespace nn

namespace as {
namespace dbg {
namespace text {
void Main();
}  // namespace text
namespace graph {
void Main();
}  // namespace graph
}  // namespace dbg
}  // namespace as

namespace ui {
namespace hud {
void CounterMain();
}  // namespace hud
}  // namespace ui

namespace util {
void InitializeHandles();
}  // namespace util

// FIXME: the pointer at 0x71024f4d08 was typed here as a HandheldState* g_HandheldState with a
// flag at 0x74; it is snd::Game::s_Instance, and 0x74 is Game::m_FinalMixEnabled (the final
// mix's filter is on only for the built-in speakers).

// The start-up unit's objects: it creates the managers, so it defines the pointers to them
// (0x7102525000 onward; main reaches them directly from here and through the GOT elsewhere).
namespace snd {
Manager* g_Manager;
}  // namespace snd
namespace save {
Manager* g_Manager;
}  // namespace save
namespace sys {
namespace proc {
Manager* g_Manager;
}  // namespace proc
}  // namespace sys
namespace scene {
Manager* g_Manager;
}  // namespace scene
wld::Manager* g_Wld;
namespace pouch {
PouchData* g_PouchData;
}  // namespace pouch
namespace msg {
Manager* g_Manager;
}  // namespace msg
namespace ui {
SceneNodes* g_SceneNodes;  // 0x7102520578
Manager* g_Manager;
}  // namespace ui
namespace hid {
Manager* g_Manager;
}  // namespace hid
namespace fade {
Manager* g_Manager;
}  // namespace fade
namespace fs {
Manager* g_Manager;
}  // namespace fs
namespace eft {
Manager* g_Manager;
}  // namespace eft
CollisionWorld* g_CollisionScene;
namespace font {
Manager* g_Manager;
}  // namespace font
namespace mov {
Manager* g_Manager;
}  // namespace mov
namespace wld {
namespace fld {
Manager* g_Manager;
}  // namespace fld
}  // namespace wld

namespace mem {
// The memory manager (0x71025250a8): defined by the start-up unit, reached directly from it.
Manager* g_Manager;
}  // namespace mem

namespace sys {

// The frame counter (0x7102520810): hidden, main reads it with adrp from other units.
__attribute__((visibility("hidden"))) u32 g_Counter;
u32 g_SystemFlagsIgnored;
u32 g_SystemFlags;
// Whether the console was in handheld mode at the last operation mode change (0x7102520814).
__attribute__((visibility("hidden"))) bool g_IsHandheld;
// Signalled by the notification thread when the operation mode changes; the process
// sys::NotificationMessage waits on it (0x7102520820).
// 0x710032aa30 (its static initialiser; 0x7100329790 is the destructor it registers)
nn::os::LightEvent g_OperationModeEvent(nn::os::EventClearMode_AutoClear);
// The notification thread and its stack (0x7102520830, 0x7102521000).
nn::os::ThreadType g_NotificationThread;
alignas(0x1000) u8 g_NotificationStack[0x4000];

namespace {

// The script run control of the system flags in effect: the higher flags hold more of the
// contexts' priorities.
s32 GetRunCtrl(u32 flags) {
    s32 runCtrl = (flags & SYSTEM_FLAG_STOP) ? 7 : 0;
    if (flags & (SYSTEM_FLAG_BERO | SYSTEM_FLAG_EVENT)) {
        runCtrl = 0xf;
    }
    if (flags & SYSTEM_FLAG_ITEMGET) {
        runCtrl = 0x1f;
    }
    if (flags & SYSTEM_FLAG_MENU) {
        runCtrl = 0x3f;
    }
    if (flags & SYSTEM_FLAG_PAUSE) {
        runCtrl = 0x3ff;
    }
    if (flags & SYSTEM_FLAG_DEBUG_PAUSE) {
        runCtrl = 0x7fff;
    }
    if (flags & SYSTEM_FLAG_BTL) {
        runCtrl |= 0x7f;
    }
    if (flags & SYSTEM_FLAG_BTL_UNIT) {
        runCtrl |= 0x17f;
    }
    return runCtrl;
}

// Hands the flags in effect to the script contexts and the field's event cases.
void ApplySystemFlags(u32 flags) {
    as::Manager* manager = as::g_Manager;
    if (manager != nullptr) {
        s32 runCtrl = GetRunCtrl(flags);
        manager->m_FrameRunCtrl = runCtrl;
        for (s32 i = 0; i < as::PRIORITY_COUNT; i++) {
            manager->m_ScriptMutex.Lock();
            for (as::Context* context = manager->m_ContextLists[i]; context != nullptr;
                 context = context->m_Next) {
                if (context->m_HandleIndex != as::HandlePtr::INVALID_INDEX &&
                    as::g_HandleTable[context->m_HandleIndex].ptr == context &&
                    context->m_State == as::Context::STATE_RUNNING) {
                    context->m_FrameRunCtrl = runCtrl;
                }
            }
            manager->m_ScriptMutex.Unlock();
        }
    }
    wld::fld::Manager* field = wld::fld::g_Manager;
    if (field != nullptr && !field->m_CasesManager->m_KeepsSystemBusy) {
        field->m_CasesManager->m_IsSystemBusy =
            (flags & (SYSTEM_FLAG_STOP | SYSTEM_FLAG_BERO | SYSTEM_FLAG_ITEMGET | SYSTEM_FLAG_MENU |
                      SYSTEM_FLAG_PAUSE | SYSTEM_FLAG_DEBUG_PAUSE | SYSTEM_FLAG_BTL)) != 0;
    }
}

}  // namespace

// 0x7100329560
void NotificationMessage() {
    if (!g_OperationModeEvent.TryWait()) {
        return;
    }
    switch (nn::oe::GetOperationMode()) {
    case nn::oe::OperationMode_Handheld:
        gfx::g_Manager->changeToHandheld();
        if (snd::Game::s_Instance != nullptr) {
            snd::Game::s_Instance->m_FinalMixEnabled = true;
        }
        g_IsHandheld = true;
        break;
    case nn::oe::OperationMode_Console:
        gfx::g_Manager->changeToConsole();
        if (snd::Game::s_Instance != nullptr) {
            snd::Game::s_Instance->m_FinalMixEnabled = false;
        }
        g_IsHandheld = false;
        hid::g_Manager->m_IsConsoleMode = true;
        break;
    default:
        break;
    }
}

// 0x71003297a0
void NotificationThread(void* argument) {
    for (;;) {
        switch (nn::oe::PopNotificationMessage()) {
        case nn::oe::MessageExitRequest:
            // Lets the save thread finish, stops the movies, then waits for the system to end the
            // application.
            while (save::g_Manager != nullptr && !save::g_Manager->m_Storage->m_Tasks->isIdle()) {
                nn::os::SleepThread(nn::TimeSpan::FromMilliSeconds(16));
            }
            if (mov::g_Manager != nullptr) {
                mov::g_Manager->stopForExit();
            }
            nn::oe::LeaveExitRequestHandlingSection();
            for (;;) {
                nn::os::SleepThread(nn::TimeSpan::FromMilliSeconds(86400000));
            }
        case nn::oe::MessageFocusStateChanged:
            nn::oe::GetCurrentFocusState();
            break;
        case nn::oe::MessageResume: {
            hid::Manager* hid = hid::g_Manager;
            hid->m_ResumeLock.AcquireWriteLock();
            hid->m_ResumeCount = 1;
            hid->m_ResumeLock.ReleaseWriteLock();
            break;
        }
        case nn::oe::MessageOperationModeChanged:
            g_OperationModeEvent.Signal();
            break;
        case nn::oe::MessagePerformanceModeChanged:
            nn::oe::GetPerformanceMode();
            break;
        default:
            break;
        }
    }
}

// 0x71003298a0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void SetSystemFlag(u32 flags, bool on) {
    if (!on) {
        // Cleared at the end of the frame, by MainLoop.
        g_SystemFlagsIgnored |= flags;
        return;
    }
    g_SystemFlagsIgnored &= ~flags;
    g_SystemFlags |= flags;
    ApplySystemFlags(g_SystemFlags);
}

}  // namespace sys

// 0x7100329608
bool dbg::Manager::main() {
    return true;
}

// 0x71003275e0
// TODO: only the opening is written: the SDK set-up, the language, the notification thread.
// The rest (8 KB: the managers' creation, the processes of the frame with their profiler
// labels, from "sys::NotificationMessage" and "gfx->postUpdate" to "dbg->main") is not drafted.
void StartGame() {
    nn::oe::Initialize();
    nn::oe::SetPerformanceConfiguration(nn::oe::PerformanceMode_Normal, 0x20004);
    nn::oe::SetPerformanceConfiguration(nn::oe::PerformanceMode_Boost, 0x10001);
    nn::oe::SetCpuBoostMode(nn::oe::CpuBoostMode_FastLoad);
    nn::os::SetThreadCoreMask(nn::os::GetCurrentThread(), 0, 1);

    nn::time::Initialize();
    sys::g_Language = static_cast<nn::settings::Language>(0);
    nn::settings::LanguageCode desired = nn::oe::GetDesiredLanguage();
    nn::settings::LanguageCode available[32];
    s32 availableCount = nn::settings::GetAvailableLanguageCodes(available, 32);
    for (s32 i = 0; i < availableCount; i++) {
        if (strcmp(desired.string, available[i].string) == 0) {
            sys::g_Language = static_cast<nn::settings::Language>(i);
            break;
        }
    }

    util::InitializeHandles();
    gfx::g_WorkerPool = new gfx::WorkerPool();

    nn::oe::SetFocusHandlingMode(nn::oe::FocusHandlingMode_InFocusOnly);
    nn::oe::SetOperationModeChangedNotificationEnabled(true);
    nn::oe::SetPerformanceModeChangedNotificationEnabled(true);
    nn::oe::EnterExitRequestHandlingSection();
    nn::oe::SetResumeNotificationEnabled(true);
    nn::os::CreateThread(&sys::g_NotificationThread, sys::NotificationThread, nullptr,
                         sys::g_NotificationStack, sizeof(sys::g_NotificationStack), 0);
    nn::os::SetThreadName(&sys::g_NotificationThread, "SYS_Notification");
    nn::os::StartThread(&sys::g_NotificationThread);
    sys::g_Counter = 0;

    fs::g_Manager = new fs::Manager();
    hid::g_Manager = new hid::Manager();
    gfx::g_Manager = new gfx::Manager();
    gfx::g_Manager->initialize();
    sys::time::g_Manager = sys::time::Manager::Create();
    sys::fiber::g_Manager = new sys::fiber::Manager();
    sys::proc::g_Manager = new sys::proc::Manager();

    // collision::shape::RegisterHitTests(...)
    g_CollisionScene = new CollisionWorld();
    collision::shape::RegisterHitTests(g_CollisionScene->m_Scene->m_Dispatcher);

    eft::g_Manager = new eft::Manager();
    save::g_Manager = new save::Manager();
    msg::g_Manager = new msg::Manager();
    dbg::DrawManager* drawMgr = new dbg::DrawManager();
    (void)drawMgr;
    snd::Setup();
    as::Manager::create();

    {
        sys::proc::Proc* parent = sys::proc::g_Manager->m_Current;
        sys::proc::g_Manager->m_NextName = "g_Scene->main";
        sys::proc::g_Manager->m_NextPriority = 0x14;
        // Placement new scene::Manager() omitted: referencing _ZTVN5scene7ManagerE from this TU
        // prevents ThinLTO from internalizing the vtable in scene/manager.cpp (+4B in ~Manager).
        scene::g_Manager = static_cast<scene::Manager*>(
            sys::proc::g_Manager->Alloc(sizeof(scene::Manager), sys::proc::Manager::LINK_CHILD));
        scene::g_Manager->m_Entries = scene::g_SceneEntries;
        scene::g_Manager->m_ChangeRequest = true;
        scene::g_Manager->m_HasNextEntry = false;
        scene::g_Manager->m_NextEntry = nullptr;
        scene::g_Manager->m_CurrentEntry = nullptr;
        scene::g_Manager->m_PrevEntry = nullptr;
        scene::g_Manager->m_Scene = nullptr;
        scene::g_Manager->m_NextLabel = nullptr;
        scene::g_Manager->m_LabelSet = false;
        scene::g_Manager->m_Tick = 0;
        scene::g_Manager->m_Params.reset(new scene::Params());
        for (s32 i = 0; i < scene::Params::RECORD_COUNT; i++) {
            scene::g_Manager->m_Params->m_Records[i].name[0] = '\0';
        }
        sys::proc::g_Manager->m_Current = parent;
        sys::proc::g_Manager->m_Lists[1].push_back(*scene::g_Manager);
    }
    sys::proc::g_Manager->CreateMethodChild("g_Fiber->main", 0x20, &sys::fiber::Manager::main, sys::fiber::g_Manager);
    sys::proc::g_Manager->CreateMethodChild("g_Save->main", 0x20, &save::Manager::main, save::g_Manager);
    sys::proc::g_Manager->CreateMethodChild("g_Fs->main", 0x20, &fs::Manager::updateSetup, fs::g_Manager);
    sys::proc::g_Manager->CreateMethodChild("gfx->main", 0x28, &gfx::Manager::calc, gfx::g_Manager);
    sys::proc::g_Manager->CreateMethodChild("gfx->postMain", 0x2a, &gfx::Manager::calcPostRenderObjs, gfx::g_Manager);
    sys::proc::g_Manager->CreateMethodChild("gfx->draw", 0x120, &gfx::Manager::draw, gfx::g_Manager);
    sys::proc::g_Manager->CreateMethodChild("g_Time->main", 0x122, &sys::time::Manager::Update, sys::time::g_Manager);
    sys::proc::g_Manager->CreateFunctionChild("sys::NotificationMessage", 0x124, sys::NotificationMessage);
    sys::proc::g_Manager->CreateMethodChild("gfx->postUpdate", 0x126, &gfx::Manager::main, gfx::g_Manager);
    {
        sys::proc::Proc* parent = sys::proc::g_Manager->m_Current;
        sys::proc::g_Manager->m_NextName = "g_Hid->main";
        sys::proc::g_Manager->m_NextPriority = 0;
        sys::proc::TProc* proc =
            new (sys::proc::g_Manager->Alloc(sizeof(sys::proc::TProc), sys::proc::Manager::LINK_CHILD))
                sys::proc::TProc();
        proc->m_Function = std::bind(&hid::Manager::main, hid::g_Manager);
        sys::proc::g_Manager->m_Current = parent;
        sys::proc::g_Manager->m_Lists[1].push_back(*proc);
    }
    sys::proc::g_Manager->CreateMethodChild("g_Collision->main", 0x10, &CollisionWorld::main, g_CollisionScene);
    sys::proc::g_Manager->CreateChild<sys::proc::TProc2>("g_SndGogoS->main", 0x1, std::function<void()>());
    sys::proc::g_Manager->CreateChild<sys::proc::TProc2>("g_SndGogoS->postMain", 0x28, std::function<void()>());
    sys::proc::g_Manager->CreateMethodChild("g_Snd->main", 0x1, &snd::Manager::Update, snd::g_Manager);
    sys::proc::g_Manager->CreateMethodChild("g_AS->main", 0xa, &as::Manager::updateThreaded, as::g_Manager);
    sys::proc::g_Manager->CreateMethodChild("g_AS->postMain", 0xc, &as::Manager::postMain, as::g_Manager);

    dbg::Manager* dbgMgr = new dbg::Manager();
    {
        sys::proc::Proc* parent = sys::proc::g_Manager->m_Current;
        sys::proc::g_Manager->m_NextName = "dbg->main";
        sys::proc::g_Manager->m_NextPriority = 0x1;
        sys::proc::TProc* proc =
            new (sys::proc::g_Manager->Alloc(sizeof(sys::proc::TProc), sys::proc::Manager::LINK_CHILD))
                sys::proc::TProc();
        proc->m_Function = std::bind(&dbg::Manager::main, dbgMgr);
        sys::proc::g_Manager->m_Current = parent;
        sys::proc::g_Manager->m_Lists[1].push_back(*proc);
    }
    sys::proc::g_Manager->CreateFunctionChild("as::dbg::text::Main", 0x2c, as::dbg::text::Main);
    sys::proc::g_Manager->CreateFunctionChild("as::dbg::graph::Main", 0x2c, as::dbg::graph::Main);

    eft::g_Manager->initialize(sys::time::g_Manager);
    sys::proc::g_Manager->CreateMethodChild("g_Eft->main", 0x29, &eft::Manager::main, eft::g_Manager);

    fade::g_Manager = new fade::Manager();
    {
        sys::proc::Proc* parent = sys::proc::g_Manager->m_Current;
        sys::proc::g_Manager->m_NextName = "g_Fade->main";
        sys::proc::g_Manager->m_NextPriority = 0x64;
        sys::proc::TProc* proc =
            new (sys::proc::g_Manager->Alloc(sizeof(sys::proc::TProc), sys::proc::Manager::LINK_CHILD))
                sys::proc::TProc();
        proc->m_Function = std::bind(&fade::Manager::main, fade::g_Manager);
        sys::proc::g_Manager->m_Current = parent;
        sys::proc::g_Manager->m_Lists[1].push_back(*proc);
    }

    font::g_Manager = new font::Manager();
    font::g_Manager->load();
    sys::proc::g_Manager->CreateMethodChild("g_Font->main", 0x64, &font::Manager::main, font::g_Manager);

    pouch::g_PouchData = new pouch::PouchData();
    ::g_Wld = new wld::Manager();
    ::g_Wld->initialize();
    sys::proc::g_Manager->CreateMethodChild("g_Wld->main", 0xb, &wld::Manager::main, ::g_Wld);
    sys::proc::g_Manager->CreateMethodChild("g_Wld->debugMain", 0x2a, &wld::Manager::debugMain, ::g_Wld);
    sys::proc::g_Manager->CreateMethodChild("g_Msg->main", 0x9, &msg::Manager::update, msg::g_Manager);

    {
        sys::proc::Proc* parent = sys::proc::g_Manager->m_Current;
        sys::proc::g_Manager->m_NextName = "g_UI->Main";
        sys::proc::g_Manager->m_NextPriority = 0x27;
        ui::SceneNodes* sceneNodes = new (sys::proc::g_Manager->Alloc(sizeof(ui::SceneNodes), sys::proc::Manager::LINK_CHILD))
            ui::SceneNodes();
        sys::proc::g_Manager->m_Current = parent;
        sys::proc::g_Manager->m_Lists[1].push_back(*sceneNodes);
        sceneNodes->addNode("root");
        ui::g_SceneNodes = sceneNodes;
    }

    {
        sys::proc::Proc* parent = sys::proc::g_Manager->m_Current;
        sys::proc::g_Manager->m_NextName = "g_Movie->main";
        sys::proc::g_Manager->m_NextPriority = 0x63;
        mov::g_Manager = new (sys::proc::g_Manager->Alloc(sizeof(mov::Manager), sys::proc::Manager::LINK_CHILD))
            mov::Manager();
        sys::proc::g_Manager->m_Current = parent;
        sys::proc::g_Manager->m_Lists[1].push_back(*mov::g_Manager);
    }

    ui::hud::InitMessageWindows();
    sys::proc::g_Manager->CreateFunctionChild("ui::hud::windowMain", 0x27, ui::hud::UpdateMessageWindows);
    ui::hud::g_CounterReady = true;
    ui::hud::g_CounterEntries = new ui::hud::CounterEntry[ui::hud::COUNTER_ENTRY_COUNT];
    memset(ui::hud::g_CounterEntries, 0, sizeof(ui::hud::CounterEntry) * ui::hud::COUNTER_ENTRY_COUNT);
    sys::proc::g_Manager->CreateFunctionChild("ui::hud::winMgrMain", 0x27, ui::hud::CounterMain);
    ui::g_Manager = new ui::hud::Manager();

    nn::oe::OperationMode mode = nn::oe::GetOperationMode();
    if (mode == nn::oe::OperationMode_Handheld) {
        gfx::g_Manager->setHandheldMode();
        if (snd::Game::s_Instance != nullptr) {
            snd::Game::s_Instance->m_FinalMixEnabled = true;
        }
        sys::g_IsHandheld = true;
    } else if (mode == nn::oe::OperationMode_Console) {
        gfx::g_Manager->setDockedMode();
        if (snd::Game::s_Instance != nullptr) {
            snd::Game::s_Instance->m_FinalMixEnabled = false;
        }
        sys::g_IsHandheld = false;
    }
    gfx::g_Manager->main();
}

// 0x7100329610
void MainLoop() {
    for (;;) {
        sys::g_Counter++;
        sys::proc::g_Manager->exec();
        u32 ignored = sys::g_SystemFlagsIgnored;
        if (ignored == 0) {
            continue;
        }
        sys::g_SystemFlagsIgnored = 0;
        sys::g_SystemFlags &= ~ignored;
        sys::ApplySystemFlags(sys::g_SystemFlags);
    }
}
