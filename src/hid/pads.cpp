// hid::JoyPad, hid::DebugPad and hid::Manager.

#include "hid/base_pad.h"
#include "nn/hid/hid_Npad.h"
#include "script/game.h"

namespace hid {

namespace {

// The controllers the game reads: the first player's and the handheld one.
const nn::hid::NpadIdType s_NpadIds[] = {nn::hid::NpadId_No1, nn::hid::NpadId_Handheld};

}  // namespace

// 0x71003116c0
void DebugPad::read(u32* hold, f32 (*sticks)[4]) {
    m_IsConnected = false;
    *hold = 0;
    (*sticks)[0] = 0.0f;
    (*sticks)[1] = 0.0f;
    (*sticks)[2] = 0.0f;
    (*sticks)[3] = 0.0f;
}

// 0x71003116d0
JoyPad::JoyPad() : m_Device(nullptr), m_IsJoyDual(false), m_IsHandheld(false), m_IsFullKey(false) {
    m_Hold = 0;
    m_Source = nullptr;
    nn::hid::InitializeNpad();
    nn::hid::SetSupportedNpadIdType(s_NpadIds, 2);
    nn::hid::SetSupportedNpadStyleSet(7);
    nn::hid::SetNpadJoyHoldType(1);
    // TODO: then 0x7100277178 runs, and m_Device is replaced by a new 0x238-byte Device
    // (constructor 0x7100276ea4); the old one's two parts (+0x18, +0x120) are finalized by
    // 0x71002768b4 and it is freed.
}

// 0x71003117dc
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
    nn::hid::NpadState state = {};
    for (s32 i = 0; i < 2; i++) {
        const nn::hid::NpadIdType& id = s_NpadIds[i];
        nn::hid::NpadStyleSet styles = nn::hid::GetNpadStyleSet(id);
        if ((styles & 2) != 0) {
            nn::hid::GetNpadState(static_cast<nn::hid::NpadHandheldState*>(&state), id);
            if ((state.attributes & nn::hid::NpadAttribute_IsConnected) != 0) {
                m_IsHandheld = true;
                break;
            }
        } else if ((styles & 4) != 0) {
            nn::hid::GetNpadState(static_cast<nn::hid::NpadJoyDualState*>(&state), id);
            const u32 both = nn::hid::NpadAttribute_IsLeftConnected | nn::hid::NpadAttribute_IsRightConnected;
            if ((state.attributes & both) == both) {
                m_IsJoyDual = true;
                break;
            }
        } else if ((styles & 1) != 0) {
            nn::hid::GetNpadState(static_cast<nn::hid::NpadFullKeyState*>(&state), id);
            if ((state.attributes & nn::hid::NpadAttribute_IsConnected) != 0) {
                m_IsFullKey = true;
                break;
            }
        }
    }
    // TODO: converts state.buttons to the PAD_* bits in *hold and the sticks to [-1, 1] in
    // *sticks (the rest of the 1084 bytes).
}

// 0x7100311c18
Manager::Manager() {
    // TODO (700 bytes): zeroes the manager's pad, constructs the joy pad at 0x1b0 and the debug
    // pad at 0x2e0 (vtable only), initializes the reader-writer lock at 0x418 and the timer
    // event at 0x450, then reads whether the first player's controller and the handheld one
    // are connected (0x491, 0x492; both set when neither is, both cleared when both are) and
    // whether the console is handheld (0x494: nn::oe::GetOperationMode() == 0).
}

// 0x7100311ed4
void Manager::main() {
    // TODO (1212 bytes): updates the manager's pad, the joy pad and the debug pad
    // (BasePad::update), copies the joy pad's masks and sticks to m_PadHold onward, then
    // follows the controllers' connection as the constructor does, starting the one-shot timer
    // and taking the write lock when it changes.
}

}  // namespace hid
