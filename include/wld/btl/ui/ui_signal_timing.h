#pragma once

// The display of an action command that answers signal lights (RTTI wld::btl::ui::UISignalTiming,
// vtable 0x7100ee3b30).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// A signal light of the display.
struct UISignalTimingSignal {
    UILayer* m_Layer;  // AC_Parts_Smalllight
    u8 pad_8[0x30 - 0x8];
};

// The stick, the button and the check of one of the display's inputs.
struct UISignalTimingKey {
    UILayer* m_Stick;  // AC_Parts_Stick
    UILayer* m_Button;  // AC_Parts_Key
    UILayer* m_Check;  // AC_Parts_Check
    u8 pad_18[0x40 - 0x18];
};

class UISignalTiming : public UIBase {
public:
    using UIBase::UIBase;
    ~UISignalTiming() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // Opens the display when the command starts (0x7100814a7c).
    void start();

    UILayer* m_Base;  // 0x1f0: AC_Layout
    UILayer* m_Plate;  // 0x1f8: AC_VVA1
    UILayer* m_Clda;  // 0x200: AC_CLDA4
    UILayer* m_Bomb;  // 0x208: AC_BOMB3
    UISignalTimingSignal m_Signals[3];  // 0x210
    UISignalTimingKey m_Keys[3];  // 0x2a0
    UILayer* m_Button;  // 0x360: AC_Parts_Key
    UILayer* m_Check;  // 0x368: AC_Parts_Check
    // ACWork::m_SignalTime as drawn the last frame (the go sound plays as it passes a signal).
    f32 m_PrevTime;  // 0x370
    // SIGNAL_TIMING_STATE_*
    s32 m_State;  // 0x374
};

// UISignalTiming::m_State: off, shown, closing.
const s32 SIGNAL_TIMING_STATE_NONE = 0;
const s32 SIGNAL_TIMING_STATE_SHOWN = 1;
const s32 SIGNAL_TIMING_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
