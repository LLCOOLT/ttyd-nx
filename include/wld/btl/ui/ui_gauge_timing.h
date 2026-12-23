#pragma once

// The gauge display of an action command that holds and releases the stick (RTTI
// wld::btl::ui::UIGaugeTiming, vtable 0x7100ee3038).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIGaugeTiming : public UIBase {
public:
    using UIBase::UIBase;
    ~UIGaugeTiming() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();
    // Opens the display when the command starts (0x71007e99dc; ac::GaugeTimingMain).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    UILayer* m_Gauge = nullptr;  // 0x1f8: AC_NOKT1
    UILayer* m_Gauge2 = nullptr;  // 0x200: AC_Gauge_Longpush
    UILayer* m_Star = nullptr;  // 0x208: AC_Parts_Redstar
    UILayer* m_Stick = nullptr;  // 0x210: AC_Parts_Stick
    UILayer* m_Check = nullptr;  // 0x218: AC_Parts_Check
    // Cleared by start(); one from the constructor (main stores the bits of 1.0f).
    f32 m_Frame = 1.0f;  // 0x220
    // Counts down from the start of the hold; the stick is drawn pushed once it has run out.
    f32 m_PressDelay = 0.0f;  // 0x224
    // GAUGE_TIMING_STATE_*
    s32 m_State = 0;  // 0x228
};
static_assert(sizeof(UIGaugeTiming) == 0x230, "UIGaugeTiming layout");
static_assert(offsetof(UIGaugeTiming, m_Base) == 0x1f0, "UIGaugeTiming layout");
static_assert(offsetof(UIGaugeTiming, m_State) == 0x228, "UIGaugeTiming layout");

// UIGaugeTiming::m_State: off, shown, closing.
const s32 GAUGE_TIMING_STATE_NONE = 0;
const s32 GAUGE_TIMING_STATE_SHOWN = 1;
const s32 GAUGE_TIMING_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
