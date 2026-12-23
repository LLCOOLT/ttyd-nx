#pragma once

// The aiming display of Goombella's Tattle (RTTI wld::btl::ui::UIMonosiriTarget, vtable
// 0x7100ee2f98).

#include <stddef.h>

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIMonosiriTarget : public UIBase {
public:
    using UIBase::UIBase;
    ~UIMonosiriTarget() override;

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
    // Opens the display when the command starts (0x71007e8808).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Button = nullptr;  // 0x1f0: AC_Parts_Key
    UILayer* m_ButtonBase = nullptr;  // 0x1f8: AC_Key_Base
    UILayer* m_Aim = nullptr;  // 0x200: AC_KURS2_Aimicon
    UILayer* m_Point = nullptr;  // 0x208: AC_KURS2_Cursor
    UILayer* m_Check = nullptr;  // 0x210: AC_Parts_Check
    math::Vec3 m_CheckPosition = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x220 (provisional names; set by the constructor)
    math::Vec3 m_CheckScale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x230
    // Frames left before the closing display goes away.
    f32 m_EndTimer = 0.0f;  // 0x240
    // Whether the button has been drawn pressed.
    bool m_Pressed = false;  // 0x244
    u8 pad_245[0x248 - 0x245];
    // The sound of the moving cursor.
    snd::Handle m_Sound;  // 0x248
    // Whether the cursor was on the target when last drawn, and whether the result's sound
    // has been played.
    bool m_OnTarget = false;  // 0x258
    bool m_ResultShown = false;  // 0x259
    u8 pad_25a[0x25c - 0x25a];
    // MONOSIRI_TARGET_STATE_*
    s32 m_State = 0;  // 0x25c
};
static_assert(sizeof(UIMonosiriTarget) == 0x260, "UIMonosiriTarget layout");
static_assert(offsetof(UIMonosiriTarget, m_Button) == 0x1f0, "UIMonosiriTarget layout");
static_assert(offsetof(UIMonosiriTarget, m_CheckScale) == 0x230, "UIMonosiriTarget layout");
static_assert(offsetof(UIMonosiriTarget, m_State) == 0x25c, "UIMonosiriTarget layout");

// UIMonosiriTarget::m_State: off, shown, closing.
const s32 MONOSIRI_TARGET_STATE_NONE = 0;
const s32 MONOSIRI_TARGET_STATE_SHOWN = 1;
const s32 MONOSIRI_TARGET_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
