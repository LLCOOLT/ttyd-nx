#pragma once

// The display of an action command that answers signal lights (RTTI wld::btl::ui::UISignalTiming,
// vtable 0x7100ee3b30).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// A signal light of the display.
struct UISignalTimingSignal {
    UILayer* m_Layer = nullptr;  // AC_Parts_Smalllight
    // Placement and scale (provisional names; set by the constructor).
    math::Vec3 m_Position = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x10
    math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x20
};
static_assert(sizeof(UISignalTimingSignal) == 0x30, "UISignalTimingSignal layout");
static_assert(offsetof(UISignalTimingSignal, m_Scale) == 0x20, "UISignalTimingSignal layout");

// The stick, the button and the check of one of the display's inputs.
struct UISignalTimingKey {
    UILayer* m_Stick = nullptr;   // AC_Parts_Stick
    UILayer* m_Button = nullptr;  // AC_Parts_Key
    UILayer* m_Check = nullptr;   // AC_Parts_Check
    // Placement and scale (provisional names; set by the constructor).
    math::Vec3 m_Position = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x20
    math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x30
};
static_assert(sizeof(UISignalTimingKey) == 0x40, "UISignalTimingKey layout");
static_assert(offsetof(UISignalTimingKey, m_Scale) == 0x30, "UISignalTimingKey layout");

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

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    UILayer* m_Plate = nullptr;  // 0x1f8: AC_VVA1
    UILayer* m_Clda = nullptr;  // 0x200: AC_CLDA4
    UILayer* m_Bomb = nullptr;  // 0x208: AC_BOMB3
    UISignalTimingSignal m_Signals[3];  // 0x210
    UISignalTimingKey m_Keys[3];  // 0x2a0
    UILayer* m_Button = nullptr;  // 0x360: AC_Parts_Key
    UILayer* m_Check = nullptr;  // 0x368: AC_Parts_Check
    // ACWork::m_SignalTime as drawn the last frame (the go sound plays as it passes a signal).
    f32 m_PrevTime = 0.0f;  // 0x370
    // SIGNAL_TIMING_STATE_*
    s32 m_State = 0;  // 0x374
};
static_assert(sizeof(UISignalTiming) == 0x380, "UISignalTiming layout");
static_assert(offsetof(UISignalTiming, m_Base) == 0x1f0, "UISignalTiming layout");
static_assert(offsetof(UISignalTiming, m_Keys) == 0x2a0, "UISignalTiming layout");
static_assert(offsetof(UISignalTiming, m_State) == 0x374, "UISignalTiming layout");

// UISignalTiming::m_State: off, shown, closing.
const s32 SIGNAL_TIMING_STATE_NONE = 0;
const s32 SIGNAL_TIMING_STATE_SHOWN = 1;
const s32 SIGNAL_TIMING_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
