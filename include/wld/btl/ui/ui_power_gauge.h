#pragma once

// The gauge display of an action command that holds a button (RTTI wld::btl::ui::UIPowerGauge,
// vtable 0x7100ee3bd0).

#include <stddef.h>

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIPowerGauge : public UIBase {
public:
    using UIBase::UIBase;
    ~UIPowerGauge() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    // The part of draw() that follows the action command.
    void drawAC();
    // The part of update() that follows the action command.
    void updatePress();
    // Opens the display when the command starts (0x7100816704).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    UILayer* m_Plate = nullptr;  // 0x1f8: AC_Gauge_Longpush
    UILayer* m_Plate2 = nullptr;  // 0x200: AC_TYUR2
    UILayer* m_Button = nullptr;  // 0x208: AC_Parts_Key
    UILayer* m_Button2 = nullptr;  // 0x210: AC_Parts_Key
    UILayer* m_Check = nullptr;  // 0x218: AC_Parts_Check
    // The sound of the rising gauge.
    snd::Handle m_Sound;  // 0x220
    // Counts down from the start of the hold; the button is drawn pressed once it has run out.
    f32 m_PressDelay = 0.0f;  // 0x230
    // POWER_GAUGE_STATE_*
    s32 m_State = 0;  // 0x234
};
static_assert(sizeof(UIPowerGauge) == 0x240, "UIPowerGauge layout");
static_assert(offsetof(UIPowerGauge, m_Base) == 0x1f0, "UIPowerGauge layout");
static_assert(offsetof(UIPowerGauge, m_State) == 0x234, "UIPowerGauge layout");

// UIPowerGauge::m_State: off, shown, shown without the gauge's sound, closing.
const s32 POWER_GAUGE_STATE_NONE = 0;
const s32 POWER_GAUGE_STATE_SHOWN = 1;
const s32 POWER_GAUGE_STATE_STOPPED = 2;
const s32 POWER_GAUGE_STATE_END = 3;

}  // namespace ui
}  // namespace btl
}  // namespace wld
