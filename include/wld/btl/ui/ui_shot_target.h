#pragma once

// The aiming display of Koops's and Bobbery's shots (RTTI wld::btl::ui::UIShotTarget, vtable
// 0x7100ee3950).

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIShotTarget : public UIBase {
public:
    ~UIShotTarget() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Aim;  // 0x1f0: AC_CLDA1_Cursor
    UILayer* m_Target;  // 0x1f8: AC_CLDA1_Aimicon
    UILayer* m_Check;  // 0x200: AC_Parts_Check
    UILayer* m_Base;  // 0x208: AC_SpSkill5_Layout
    UILayer* m_Stick;  // 0x210: AC_Parts_Stick
    u8 pad_218[0x220 - 0x218];
    // The sound of the moving cursor.
    snd::Handle m_Sound;  // 0x220
    u8 pad_230[0x234 - 0x230];
    // SHOT_TARGET_STATE_*
    s32 m_State;  // 0x234
};

// UIShotTarget::m_State: off, shown, closing.
const s32 SHOT_TARGET_STATE_NONE = 0;
const s32 SHOT_TARGET_STATE_SHOWN = 1;
const s32 SHOT_TARGET_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
