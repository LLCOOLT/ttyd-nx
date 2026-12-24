// hid::JoyPad, hid::DebugPad and hid::Manager.

#include <cstring>

#include "hid/base_pad.h"
#include "hid/joy_vibration.h"
#include "nn/hid/hid_Npad.h"
#include "nn/oe/oe_ApplicationApi.h"
#include "nn/os/os_TimerEvent.h"
#include "script/game.h"
#include "wld/system.h"

namespace sys {
bool IsHandheld();
}  // namespace sys

namespace hid {

namespace {

/** The controllers the game reads: the first player's and the handheld one. */
const nn::hid::NpadIdType s_NpadIds[] = {nn::hid::NpadId_No1, nn::hid::NpadId_Handheld};

}  // namespace

/** Clears the buttons and the sticks. */
void DebugPad::read(u32* hold, f32 (*sticks)[4]) {
    m_IsConnected = false;
    *hold = 0;
    (*sticks)[0] = 0.0f;
    (*sticks)[1] = 0.0f;
    (*sticks)[2] = 0.0f;
    (*sticks)[3] = 0.0f;
}

/** Sets up the controllers the game allows and their rumble. */
// FAKE: noinline: the original calls it as a function from Manager::Manager.
__attribute__((noinline)) JoyPad::JoyPad() : m_JoyVibration(nullptr), m_IsJoyDual(false), m_IsHandheld(false), m_IsFullKey(false) {
    nn::hid::InitializeNpad();
    nn::hid::SetSupportedNpadIdType(s_NpadIds, 2);
    nn::hid::SetSupportedNpadStyleSet(7);
    nn::hid::SetNpadJoyHoldType(nn::hid::NpadJoyHoldType_Horizontal);
    JoyVibration::initialize();
    JoyVibration* vibration = new JoyVibration;
    JoyVibration* old = m_JoyVibration;
    m_JoyVibration = vibration;
    delete old;
}

/** Reads the handheld controller, two Joy-Con or a Pro Controller, whichever is connected. */
void JoyPad::read(u32* hold, f32 (*sticks)[4]) {
    *hold = 0;
    (*sticks)[0] = 0.0f;
    (*sticks)[1] = 0.0f;
    (*sticks)[2] = 0.0f;
    (*sticks)[3] = 0.0f;
    m_IsJoyDual = false;
    m_IsHandheld = false;
    m_IsFullKey = false;
    // The first player's controller first, then the handheld one.
    nn::hid::NpadIdType id;
    u64 buttons = 0;
    s32 lx = 0;
    s32 ly = 0;
    s32 rx = 0;
    s32 ry = 0;
    bool connected = false;
    for (s32 i = 0; i < 2; i++) {
        id = i == 0 ? nn::hid::NpadId_No1 : nn::hid::NpadId_Handheld;
        nn::hid::NpadStyleSet styles = nn::hid::GetNpadStyleSet(id);
        if ((styles & 2) != 0) {
            nn::hid::NpadHandheldState state = {};
            nn::hid::GetNpadState(&state, id);
            if ((state.attributes & nn::hid::NpadAttribute_IsConnected) != 0) {
                buttons = state.buttons;
                lx = state.analogStickL.x;
                ly = state.analogStickL.y;
                rx = state.analogStickR.x;
                ry = state.analogStickR.y;
                m_IsJoyDual = true;
                m_IsHandheld = true;
                m_JoyVibration->setNpad(id, 2);
                connected = true;
                break;
            }
        } else if ((styles & 4) != 0) {
            nn::hid::NpadJoyDualState state = {};
            nn::hid::GetNpadState(&state, id);
            const u32 both = nn::hid::NpadAttribute_IsLeftConnected | nn::hid::NpadAttribute_IsRightConnected;
            if ((state.attributes & both) == both) {
                buttons = state.buttons;
                lx = state.analogStickL.x;
                ly = state.analogStickL.y;
                rx = state.analogStickR.x;
                ry = state.analogStickR.y;
                m_IsJoyDual = true;
                m_JoyVibration->setNpad(id, 4);
                connected = true;
                break;
            }
        } else if ((styles & 1) != 0) {
            nn::hid::NpadFullKeyState state = {};
            nn::hid::GetNpadState(&state, id);
            if ((state.attributes & nn::hid::NpadAttribute_IsConnected) != 0) {
                buttons = state.buttons;
                lx = state.analogStickL.x;
                ly = state.analogStickL.y;
                rx = state.analogStickR.x;
                ry = state.analogStickR.y;
                m_IsJoyDual = true;
                m_IsFullKey = true;
                m_JoyVibration->setNpad(id, 1);
                connected = true;
                break;
            }
        }
    }
    if (connected) {
        if ((buttons & (1ULL << 0)) != 0) {
            *hold |= PAD_A;
        }
        if ((buttons & (1ULL << 1)) != 0) {
            *hold |= PAD_B;
        }
        if ((buttons & (1ULL << 2)) != 0) {
            *hold |= PAD_X;
        }
        if ((buttons & (1ULL << 3)) != 0) {
            *hold |= PAD_Y;
        }
        if ((buttons & (1ULL << 6)) != 0) {
            *hold |= PAD_L;
        }
        if ((buttons & (1ULL << 7)) != 0) {
            *hold |= PAD_R;
        }
        if ((buttons & (1ULL << 8)) != 0) {
            *hold |= PAD_ZL;
        }
        if ((buttons & (1ULL << 9)) != 0) {
            *hold |= PAD_ZR;
        }
        if (g_Manager->m_ReadStartSelect != 0) {
            if ((buttons & (1ULL << 11)) != 0) {
                *hold |= PAD_SELECT;
            }
            if ((buttons & (1ULL << 10)) != 0) {
                *hold |= PAD_START;
            }
        } else {
            if ((buttons & (1ULL << 11)) != 0) {
                *hold |= PAD_MINUS;
            }
            if ((buttons & (1ULL << 10)) != 0) {
                *hold |= PAD_PLUS;
            }
        }
        if ((buttons & (1ULL << 13)) != 0) {
            *hold |= PAD_UP;
        }
        if ((buttons & (1ULL << 15)) != 0) {
            *hold |= PAD_DOWN;
        }
        if ((buttons & (1ULL << 12)) != 0) {
            *hold |= PAD_LEFT;
        }
        if ((buttons & (1ULL << 14)) != 0) {
            *hold |= PAD_RIGHT;
        }
        if ((buttons & (1ULL << 17)) != 0) {
            *hold |= PAD_LS_UP;
        }
        if ((buttons & (1ULL << 19)) != 0) {
            *hold |= PAD_LS_DOWN;
        }
        if ((buttons & (1ULL << 16)) != 0) {
            *hold |= PAD_LS_LEFT;
        }
        if ((buttons & (1ULL << 18)) != 0) {
            *hold |= PAD_LS_RIGHT;
        }
        if ((buttons & (1ULL << 21)) != 0) {
            *hold |= PAD_RS_UP;
        }
        if ((buttons & (1ULL << 23)) != 0) {
            *hold |= PAD_RS_DOWN;
        }
        if ((buttons & (1ULL << 20)) != 0) {
            *hold |= PAD_RS_LEFT;
        }
        if ((buttons & (1ULL << 22)) != 0) {
            *hold |= PAD_RS_RIGHT;
        }
        if ((buttons & (1ULL << 4)) != 0) {
            *hold |= PAD_STICK_L;
        }
        if ((buttons & (1ULL << 5)) != 0) {
            *hold |= PAD_STICK_R;
        }
        float32x4_t stickVec = {
            static_cast<f32>(lx) / 32767.0f,
            static_cast<f32>(ly) / 32767.0f,
            static_cast<f32>(rx) / 32767.0f,
            static_cast<f32>(ry) / 32767.0f,
        };
        *reinterpret_cast<float32x4_t*>(sticks) =
            vaddq_f32(stickVec, *reinterpret_cast<float32x4_t*>(sticks));
        if ((*hold & (PAD_UP | PAD_DOWN)) == (PAD_UP | PAD_DOWN)) {
            *hold &= ~PAD_DOWN;
        }
        if ((*hold & (PAD_LEFT | PAD_RIGHT)) == (PAD_LEFT | PAD_RIGHT)) {
            *hold &= ~PAD_RIGHT;
        }
    }
}

/** Whether npad `id` is connected; its buttons go to `outButtons` if that is not null. */
static inline bool IsNpadConnected(const nn::hid::NpadIdType& id, u64* outButtons) {
    nn::hid::NpadStyleSet style = nn::hid::GetNpadStyleSet(id);
    if ((style & 2) != 0) {
        nn::hid::NpadHandheldState state = {};
        nn::hid::GetNpadState(&state, id);
        if (outButtons != nullptr) {
            *outButtons = state.buttons;
        }
        return (state.attributes & nn::hid::NpadAttribute_IsConnected) != 0;
    } else if ((style & 4) != 0) {
        nn::hid::NpadJoyDualState state = {};
        nn::hid::GetNpadState(&state, id);
        if (outButtons != nullptr) {
            *outButtons = state.buttons;
        }
        const u32 both = nn::hid::NpadAttribute_IsLeftConnected | nn::hid::NpadAttribute_IsRightConnected;
        return (state.attributes & both) == both;
    } else if ((style & 1) != 0) {
        nn::hid::NpadFullKeyState state = {};
        nn::hid::GetNpadState(&state, id);
        if (outButtons != nullptr) {
            *outButtons = state.buttons;
        }
        return (state.attributes & nn::hid::NpadAttribute_IsConnected) != 0;
    }
    return false;
}

/** Whether npad `id` is connected. */
static inline bool IsNpadConnected(nn::hid::NpadIdType id) {
    return IsNpadConnected(id, nullptr);
}

Manager::Manager() : m_Pads() {
    nn::os::InitializeTimerEvent(&m_Timer, nn::os::EventClearMode_AutoClear);
    m_PadHold = 0;
    m_PadRepeat = 0;
    m_PadTrigger = 0;
    m_PadRelease = 0;
    m_IsConsoleMode = false;
    m_No1Connected = false;
    m_HandheldConnected = false;
    m_DisconnectPending = false;
    m_OperationMode = false;
    m_No1Connected = IsNpadConnected(nn::hid::NpadId_No1);
    m_HandheldConnected = IsNpadConnected(nn::hid::NpadId_Handheld);
    if (m_No1Connected && m_HandheldConnected) {
        m_No1Connected = false;
        m_HandheldConnected = false;
    }
    if (!m_No1Connected && !m_HandheldConnected) {
        m_No1Connected = true;
        m_HandheldConnected = true;
    }
    m_OperationMode = nn::oe::GetOperationMode() == nn::oe::OperationMode_Handheld;
}

/** One frame of the input: reads the pads and makes the button masks the game reads. */
bool Manager::main() {
    m_Pads.m_DebugPad.update();
    JoyPad* joyPad = &m_Pads.m_JoyPad;
    joyPad->update();
    m_Pads.m_DebugInput.update();

    m_PadHold = joyPad->m_Hold;
    m_PadRepeat = joyPad->m_Repeat[0];
    m_PadTrigger = joyPad->m_Trigger;
    m_PadRelease = joyPad->m_Release;
    std::memcpy(&m_Sticks, joyPad->m_Sticks, sizeof(joyPad->m_Sticks));

    bool no1Connected = IsNpadConnected(nn::hid::NpadId_No1);
    bool handheldPressed = false;
    bool handheldConnected;
    {
        nn::hid::NpadIdType handheldId = nn::hid::NpadId_Handheld;
        u64 handheldButtons;
        handheldConnected = IsNpadConnected(handheldId, &handheldButtons);
        const bool useHandheld = sys::IsHandheld() && no1Connected;
        if (useHandheld && handheldConnected) {
            if (handheldButtons != 0) {
                handheldPressed = true;
            }
            handheldConnected = true;
        }
    }

    bool oneJoyCon = false;
    {
        nn::hid::NpadIdType no1Id = nn::hid::NpadId_No1;
        if ((nn::hid::GetNpadStyleSet(no1Id) & 4) != 0) {
            nn::hid::NpadJoyDualState state = {};
            nn::hid::GetNpadState(&state, no1Id);
            oneJoyCon = (state.attributes & nn::hid::NpadAttribute_IsLeftConnected) == 0
                            ? (state.attributes & nn::hid::NpadAttribute_IsRightConnected) != 0
                            : (state.attributes & nn::hid::NpadAttribute_IsRightConnected) == 0;
        }
    }

    if (!m_DisconnectPending &&
        (m_No1Connected != no1Connected || m_HandheldConnected != handheldConnected ||
         handheldPressed || oneJoyCon)) {
        if (m_ResumeCount == 0) {
            nn::os::SignalTimerEvent(&m_Timer);
            m_IsConsoleMode = false;
            m_DisconnectPending = false;
        } else if (m_ResumeCount == 1) {
            if (!no1Connected && !handheldConnected) {
                nn::os::SignalTimerEvent(&m_Timer);
                m_IsConsoleMode = false;
                m_DisconnectPending = false;
            }
        } else if (m_ResumeCount == 2) {
            if ((nn::oe::GetOperationMode() != nn::oe::OperationMode_Handheld && m_OperationMode) ||
                (!no1Connected && !handheldConnected)) {
                nn::os::StartOneShotTimerEvent(&m_Timer, nn::TimeSpan::FromMilliSeconds(5000));
                m_IsConsoleMode = false;
                m_DisconnectPending = true;
            } else {
                nn::os::SignalTimerEvent(&m_Timer);
                m_IsConsoleMode = false;
                m_DisconnectPending = false;
            }
        }
    }

    bool showedSupport = false;
    {
        nn::hid::ControllerSupportArg arg;
        if (nn::os::TryWaitTimerEvent(&m_Timer)) {
            if (m_IsConsoleMode) {
                nn::os::StartOneShotTimerEvent(&m_Timer, nn::TimeSpan::FromMilliSeconds(5000));
                m_IsConsoleMode = false;
                m_DisconnectPending = true;
            } else {
                arg.SetDefault();
                arg.enableSingleMode = true;
                showedSupport = true;
                if (nn::hid::ShowControllerSupport(arg) != 0) {
                    nn::os::SignalTimerEvent(&m_Timer);
                    m_DisconnectPending = true;
                    showedSupport = false;
                } else {
                    m_DisconnectPending = false;
                }
            }
        } else if (m_DisconnectPending && (no1Connected || handheldConnected)) {
            nn::os::StopTimerEvent(&m_Timer);
            m_IsConsoleMode = false;
            m_DisconnectPending = false;
        }
    }

    m_No1Connected = IsNpadConnected(nn::hid::NpadId_No1);
    m_HandheldConnected = IsNpadConnected(nn::hid::NpadId_Handheld);
    m_OperationMode = sys::IsHandheld();

    m_ResumeLock.AcquireWriteLock();
    m_ResumeCount = 2;
    m_ResumeLock.ReleaseWriteLock();

    if (showedSupport && !m_No1Connected && !m_HandheldConnected) {
        nn::os::SignalTimerEvent(&m_Timer);
        m_DisconnectPending = true;
    }

    wld::MakeKey();
    return true;
}

}  // namespace hid
