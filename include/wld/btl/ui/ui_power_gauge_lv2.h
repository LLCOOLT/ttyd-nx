#pragma once

// The gauge display of an action command that mashes a button to a star (RTTI
// wld::btl::ui::UIPowerGaugeLv2, vtable 0x7100ee3db0).

#include <stddef.h>

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIPowerGaugeLv2 : public UIBase {
public:
    using UIBase::UIBase;
    ~UIPowerGaugeLv2() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    // Opens the display when the command starts (0x710081a69c).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    UILayer* m_Gauge = nullptr;  // 0x1f8: AC_Gauge_Meter
    UILayer* m_Key = nullptr;  // 0x200: AC_Parts_Key
    UILayer* m_Check = nullptr;  // 0x208: AC_Parts_Check
    UILayer* m_Star = nullptr;  // 0x210: AC_Parts_Redstar
    math::Vec3 m_StarPosition = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x220 (provisional names; set by the constructor)
    math::Vec3 m_StarScale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x230
    // Cleared when the display opens.
    f32 m_GaugeTime = 0.0f;  // 0x240
    // The gauge as drawn the last frame (the level sounds play as it passes each).
    f32 m_PrevGauge = 0.0f;  // 0x244
    // The sounds of the held key and of the rising gauge.
    snd::Handle m_PushSound;  // 0x248
    snd::Handle m_GaugeSound;  // 0x258
    // POWER_GAUGE_LV2_STATE_*
    s32 m_State = 0;  // 0x268
};
static_assert(sizeof(UIPowerGaugeLv2) == 0x270, "UIPowerGaugeLv2 layout");
static_assert(offsetof(UIPowerGaugeLv2, m_Base) == 0x1f0, "UIPowerGaugeLv2 layout");
static_assert(offsetof(UIPowerGaugeLv2, m_StarScale) == 0x230, "UIPowerGaugeLv2 layout");
static_assert(offsetof(UIPowerGaugeLv2, m_State) == 0x268, "UIPowerGaugeLv2 layout");

// UIPowerGaugeLv2::m_State: off, shown, closing.
const s32 POWER_GAUGE_LV2_STATE_NONE = 0;
const s32 POWER_GAUGE_LV2_STATE_SHOWN = 1;
const s32 POWER_GAUGE_LV2_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
