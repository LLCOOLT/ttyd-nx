#pragma once

// The gauge display of an action command that mashes a button (RTTI wld::btl::ui::UIAirGauge,
// vtable 0x7100ee3a90).

#include <stddef.h>

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIAirGauge : public UIBase {
public:
    using UIBase::UIBase;
    ~UIAirGauge() override;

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
    // Opens the display when the command starts (0x7100811b30).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    UILayer* m_Gauge = nullptr;  // 0x1f8: AC_Gauge_Meter
    UILayer* m_Key = nullptr;  // 0x200: AC_Parts_Key
    UILayer* m_Check = nullptr;  // 0x208: AC_Parts_Check
    math::Vec3 m_CheckPosition = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x210 (provisional names; set by the constructor)
    math::Vec3 m_CheckScale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x220
    // Cleared by draw.
    s32 m_Step = 0;  // 0x230
    // Cleared when the display opens.
    f32 m_PrevGauge = 0.0f;  // 0x234
    // Frames the key stays up after a press.
    f32 m_PressTimer = 0.0f;  // 0x238
    u8 pad_23c[0x240 - 0x23c];
    // The sound of the rising gauge.
    snd::Handle m_Sound;  // 0x240
    // AIR_GAUGE_STATE_*
    s32 m_State = 0;  // 0x250
};
static_assert(sizeof(UIAirGauge) == 0x260, "UIAirGauge layout");
static_assert(offsetof(UIAirGauge, m_Base) == 0x1f0, "UIAirGauge layout");
static_assert(offsetof(UIAirGauge, m_CheckScale) == 0x220, "UIAirGauge layout");
static_assert(offsetof(UIAirGauge, m_State) == 0x250, "UIAirGauge layout");

// UIAirGauge::m_State: off, shown, closing.
const s32 AIR_GAUGE_STATE_NONE = 0;
const s32 AIR_GAUGE_STATE_SHOWN = 1;
const s32 AIR_GAUGE_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
