#pragma once

// The gauge display of the action commands that mash a button or the stick by levels (RTTI
// wld::btl::ui::UIRepeatDlyLv, vtable).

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
    // Once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // draw: the keys, the gauge and their sounds of the running command (inlined).
    void drawAC();
    // Opens the display when the command starts.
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
    math::Vec3 reserved_240 = math::Vec3(1.0f, 1.0f, 1.0f);  // 0x240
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
    char16_t m_PercentText[0x100] = {};  // 0x2b0: the percentages are expanded here
    // REPEAT_DLY_LV_STATE_*
    s32 m_State = 0;  // 0x4b0
};
static_assert(sizeof(UIRepeatDlyLv) == 0x4c0, "UIRepeatDlyLv layout");
static_assert(offsetof(UIRepeatDlyLv, m_Base) == 0x1f0, "UIRepeatDlyLv layout");
static_assert(offsetof(UIRepeatDlyLv, m_Key2Glow) == 0x254, "UIRepeatDlyLv layout");
static_assert(offsetof(UIRepeatDlyLv, m_State) == 0x4b0, "UIRepeatDlyLv layout");

/**
 * ACWork::m_Params[0] of the command (ac::RepeatDlyLvMain): what is mashed. 2 to 5 are B, X, Y and R, 6 and 8 the
 * stick to the left; two keys are pressed in turn.
 */
const s32 REPEAT_DLY_LV_KEY_A = 1;
const s32 REPEAT_DLY_LV_KEY_STICK_FLICK = 7;  // the stick to the left, counted as it is let go
const s32 REPEAT_DLY_LV_KEY_A_B = 11;
const s32 REPEAT_DLY_LV_KEY_X_Y = 12;
const s32 REPEAT_DLY_LV_KEY_STICK_UP_DOWN = 13;
const s32 REPEAT_DLY_LV_KEY_STICK_LEFT_RIGHT = 14;
const s32 REPEAT_DLY_LV_KEY_L_R = 15;

/** UIRepeatDlyLv::m_State: off, shown, closing. */
const s32 REPEAT_DLY_LV_STATE_NONE = 0;
const s32 REPEAT_DLY_LV_STATE_SHOWN = 1;
const s32 REPEAT_DLY_LV_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
