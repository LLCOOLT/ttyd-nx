#pragma once

// The aiming display of Goombella's Tattle (RTTI wld::btl::ui::UIMonosiriTarget, vtable
// 0x7100ee2f98).

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIMonosiriTarget : public UIBase {
public:
    ~UIMonosiriTarget() override;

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

    UILayer* m_Button;  // 0x1f0: AC_Parts_Key
    UILayer* m_ButtonBase;  // 0x1f8: AC_Key_Base
    UILayer* m_Aim;  // 0x200: AC_KURS2_Aimicon
    UILayer* m_Point;  // 0x208: AC_KURS2_Cursor
    UILayer* m_Check;  // 0x210: AC_Parts_Check
    u8 pad_218[0x248 - 0x218];
    // The sound of the moving cursor.
    snd::Handle m_Sound;  // 0x248
    u8 pad_258[0x25c - 0x258];
    // MONOSIRI_TARGET_STATE_*
    s32 m_State;  // 0x25c
};

// UIMonosiriTarget::m_State: off, shown, closing.
const s32 MONOSIRI_TARGET_STATE_NONE = 0;
const s32 MONOSIRI_TARGET_STATE_SHOWN = 1;
const s32 MONOSIRI_TARGET_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
