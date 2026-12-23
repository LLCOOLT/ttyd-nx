#pragma once

// The gauge display of the action commands that mash a button or the stick by levels (RTTI
// wld::btl::ui::UIRepeatDlyLv, vtable 0x7100ee39f0).

#include <stddef.h>

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIRepeatDlyLv : public UIBase {
public:
    using UIBase::UIBase;
    ~UIRepeatDlyLv() override;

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

    // draw: the keys, the gauge and their sounds of the running command (inlined).
    void drawAC();
    // Opens the display when the command starts (0x71008103b0).
    void start();

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    UILayer* m_Gauge = nullptr;  // 0x1f8: AC_Gauge_Meter
    UILayer* m_Key = nullptr;  // 0x200: AC_Parts_Key
    UILayer* m_Mash = nullptr;  // 0x208: AC_Parts_Mash
    UILayer* m_Key2 = nullptr;  // 0x210: AC_Parts_Key
    UILayer* m_Stick = nullptr;  // 0x218: AC_Parts_Stick
    UILayer* m_Check = nullptr;  // 0x220: AC_Parts_Check
    UILayer* m_Star = nullptr;  // 0x228: AC_Parts_Redstar
    u8 pad_230[0x240 - 0x230] = {};
    math::Vec3 unk_240 = math::Vec3(1.0f, 1.0f, 1.0f);  // 0x240
    // How long the first and the second key still glow after a press (12 frames).
    f32 m_KeyGlow = 0.0f;  // 0x250
    f32 m_Key2Glow = 0.0f;  // 0x254
    // The gauge as drawn, and as drawn the last frame (the level sounds play as it passes each).
    f32 m_GaugeValue = 0.0f;  // 0x258
    f32 m_PrevGaugeValue = 0.0f;  // 0x25c
    // ACWork::m_RepeatLvCount as drawn the last frame.
    s32 m_PrevCount = 0;  // 0x260
    u8 pad_264[0x268 - 0x264];
    // The sounds of the gauge.
    snd::Handle m_Sounds[4];  // 0x268
    // How long the charge voices have played.
    f32 m_ChargeVoiceTime;  // 0x2a8
    f32 m_ChargeVoiceTime2;  // 0x2ac
    // The width of the percentage text.
    f32 m_PercentWidth = 0.0f;  // 0x2b0
    u8 pad_2b4[0x4b0 - 0x2b4] = {};
    // REPEAT_DLY_LV_STATE_*
    s32 m_State = 0;  // 0x4b0
};
static_assert(sizeof(UIRepeatDlyLv) == 0x4c0, "UIRepeatDlyLv layout");
static_assert(offsetof(UIRepeatDlyLv, m_Base) == 0x1f0, "UIRepeatDlyLv layout");
static_assert(offsetof(UIRepeatDlyLv, m_Key2Glow) == 0x254, "UIRepeatDlyLv layout");
static_assert(offsetof(UIRepeatDlyLv, m_State) == 0x4b0, "UIRepeatDlyLv layout");

// UIRepeatDlyLv::m_State: off, shown, closing.
const s32 REPEAT_DLY_LV_STATE_NONE = 0;
const s32 REPEAT_DLY_LV_STATE_SHOWN = 1;
const s32 REPEAT_DLY_LV_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
