#pragma once

// The display of Supernova (RTTI wld::btl::ui::UIZubastar, vtable).

#include <stddef.h>

#include "snd/fade.h"
#include "snd/handle_ptr.h"
#include "snd/snd.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

/** UIZubastarLine::m_Step: plays the glow, waits for its end, then loops. */
const s32 ZUBASTAR_LINE_STEP_START = 0;
const s32 ZUBASTAR_LINE_STEP_GLOW = 1;

/** One of the display's star lines and the state of its drawing. */
struct UIZubastarLine {
    UILayer* m_Layer = nullptr;  // SpSkill8_Line
    bool m_Active = false;
    u8 pad_9[0xc - 0x9];
    // The ends of the line on the screen, from the origin (draw stretches the layer between).
    f32 m_FromX = 0.0f;  // 0xc
    f32 m_FromY = 0.0f;  // 0x10
    f32 m_ToX = 0.0f;    // 0x14
    f32 m_ToY = 0.0f;    // 0x18
    s32 m_Step = 0;      // 0x1c: ZUBASTAR_LINE_STEP_*; it stays one past the last while the line loops
};
static_assert(sizeof(UIZubastarLine) == 0x20, "UIZubastarLine layout");
static_assert(offsetof(UIZubastarLine, m_ToY) == 0x18, "UIZubastarLine layout");

const s32 ZUBASTAR_LINE_MAX = 16;

/** UIZubastar::m_State: off, shown, closing. */
const s32 ZUBASTAR_STATE_NONE = 0;
const s32 ZUBASTAR_STATE_SHOWN = 1;
const s32 ZUBASTAR_STATE_END = 2;

class UIZubastar : public UIBase {
public:
    using UIBase::UIBase;
    ~UIZubastar() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void show() override;
    void hide() override;
    // Once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    // The part of update that counts down the press glow; pressing A restarts it.
    void updatePress();
    // The press glow, the gauge and its sound, and the star lines.
    void draw() override;
    // The part of draw that shows the press glow, the gauge and its sound.
    void drawGauge();
    // Opens the display when the game starts.
    void start();
    // Closes the gauge and stops its sound (sac::ZubaStarMain calls it).
    void end() {
        m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
        if (m_Sound.isValid()) {
            snd::se::Stop(m_Sound, snd::Fade(0.0f));
        }
        m_State = ZUBASTAR_STATE_END;
    }

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    UILayer* m_Gauge = nullptr;  // 0x1f8: AC_Gauge_Meter
    UILayer* m_Button = nullptr;  // 0x200: AC_Parts_Key
    UILayer* m_Mash = nullptr;  // 0x208: AC_Parts_Mash
    UIZubastarLine m_Lines[ZUBASTAR_LINE_MAX];  // 0x210
    // Where the battle's origin is on the screen (start); the lines are drawn from it.
    math::Vec3 m_OriginScreenPos;  // 0x410
    // ZUBASTAR_STATE_*
    s32 m_State = 0;  // 0x420
    // Set at each press of A and counted down (update).
    f32 m_PressTimer = 0.0f;  // 0x424
    // The gauge's fill last frame.
    f32 m_LastRate = 0.0f;  // 0x428
    u8 pad_42c[0x430 - 0x42c];
    // The sound of the gauge.
    snd::Handle m_Sound;  // 0x430
};
static_assert(sizeof(UIZubastar) == 0x440, "UIZubastar layout");
static_assert(offsetof(UIZubastar, m_Base) == 0x1f0, "UIZubastar layout");
static_assert(offsetof(UIZubastar, m_OriginScreenPos) == 0x410, "UIZubastar layout");
static_assert(offsetof(UIZubastar, m_Sound) == 0x430, "UIZubastar layout");

}  // namespace ui
}  // namespace btl
}  // namespace wld
