#pragma once

// The aiming display of Koops's and Bobbery's shots (RTTI wld::btl::ui::UIShotTarget, vtable
// 0x7100ee3950).

#include <stddef.h>

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIShotTarget : public UIBase {
public:
    using UIBase::UIBase;
    ~UIShotTarget() override;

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
    // Opens the display when the command starts (0x710080d5d4).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Aim = nullptr;  // 0x1f0: AC_CLDA1_Cursor
    UILayer* m_Target = nullptr;  // 0x1f8: AC_CLDA1_Aimicon
    UILayer* m_Check = nullptr;  // 0x200: AC_Parts_Check
    UILayer* m_Base = nullptr;  // 0x208: AC_SpSkill5_Layout
    UILayer* m_Stick = nullptr;  // 0x210: AC_Parts_Stick
    // Counts down the closing display (update).
    f32 m_EndTimer = 0.0f;  // 0x218
    // Whether the stick is pushed (update).
    bool m_StickPushed = false;  // 0x21c
    u8 pad_21d[0x220 - 0x21d];
    // The sound of the moving cursor.
    snd::Handle m_Sound;  // 0x220
    // Whether the cursor was on the target when last drawn.
    bool m_OnTarget = false;  // 0x230
    u8 pad_231[0x234 - 0x231];
    // SHOT_TARGET_STATE_*
    s32 m_State = 0;  // 0x234
};
static_assert(sizeof(UIShotTarget) == 0x240, "UIShotTarget layout");
static_assert(offsetof(UIShotTarget, m_Aim) == 0x1f0, "UIShotTarget layout");
static_assert(offsetof(UIShotTarget, m_OnTarget) == 0x230, "UIShotTarget layout");
static_assert(offsetof(UIShotTarget, m_State) == 0x234, "UIShotTarget layout");

// UIShotTarget::m_State: off, shown, closing, closed.
const s32 SHOT_TARGET_STATE_NONE = 0;
const s32 SHOT_TARGET_STATE_SHOWN = 1;
const s32 SHOT_TARGET_STATE_END = 2;
// Set once the closing display has ended.
const s32 SHOT_TARGET_STATE_DONE = 3;

}  // namespace ui
}  // namespace btl
}  // namespace wld
