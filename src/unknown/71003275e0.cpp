// The game's start-up and frame loop: nnMain calls StartGame, which creates the managers and
// their processes, then MainLoop. The file's name is not known.

#include <string.h>

#include "as/handle.h"
#include "as/manager.h"
#include "dbg/manager.h"
#include "gfx/manager.h"
#include "mov/manager.h"
#include "nn/oe/oe_ApplicationApi.h"
#include "nn/oe/oe_PerformanceApi.h"
#include "nn/os/os_LightEvent.h"
#include "nn/os/os_Thread.h"
#include "save/manager.h"
#include "script/game.h"
#include "snd/game.h"
#include "sys/proc/proc.h"
#include "sys/system.h"
#include "wld/fld/cases/manager.h"
#include "wld/fld/manager.h"

// FIXME: the pointer at 0x71024f4d08 was typed here as a HandheldState* g_HandheldState with a
// flag at 0x74; it is snd::Game::s_Instance, and 0x74 is Game::m_FinalMixEnabled (the final
// mix's filter is on only for the built-in speakers).

namespace sys {

u32 g_Counter;
u32 g_SystemFlagsIgnored;
u32 g_SystemFlags;
// Whether the console was in handheld mode at the last operation mode change (0x7102520814).
bool g_IsHandheld;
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
    nn::oe::OperationMode mode = nn::oe::GetOperationMode();
    if (mode == nn::oe::OperationMode_Console) {
        gfx::g_Manager->changeToConsole();
        if (snd::Game::s_Instance != nullptr) {
            snd::Game::s_Instance->m_FinalMixEnabled = false;
        }
        g_IsHandheld = false;
        hid::g_Manager->m_IsConsoleMode = true;
    } else if (mode == nn::oe::OperationMode_Handheld) {
        gfx::g_Manager->changeToHandheld();
        if (snd::Game::s_Instance != nullptr) {
            snd::Game::s_Instance->m_FinalMixEnabled = true;
        }
        g_IsHandheld = true;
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
    // TODO: the start-up block at 0x7100f0c8e8, nn::time::Initialize and the language lookup
    // (g_Language from nn::oe::GetDesiredLanguage among the available codes).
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
    // TODO: the managers and their processes.
    sys::proc::g_Manager->CreateFunctionChild("sys::NotificationMessage", 0x124, sys::NotificationMessage);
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
