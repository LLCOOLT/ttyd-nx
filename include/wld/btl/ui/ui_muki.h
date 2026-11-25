#pragma once

// The display of Sweet Treat (RTTI wld::btl::ui::UIMuki, vtable 0x7100ee4238).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIMuki : public UIBase {
public:
    ~UIMuki() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base;  // 0x1f0: AC_SpSkill4_Layout
    UILayer* m_Panels[9];  // 0x1f8: AC_SpSkill4_TargetStar
    UILayer* m_Cursor;  // 0x240: AC_SpSkill4_Cursor
    UILayer* m_Button;  // 0x248: AC_Parts_Key
    u8 pad_250[0x6e4 - 0x250];
    // MUKI_STATE_*
    s32 m_State;  // 0x6e4
};

// UIMuki::m_State: off, shown, ending, closing (until the base layout's two closing animations
// have played), closed.
const s32 MUKI_STATE_NONE = 0;
const s32 MUKI_STATE_SHOWN = 1;
const s32 MUKI_STATE_END = 2;
const s32 MUKI_STATE_CLOSING = 3;
const s32 MUKI_STATE_CLOSED = 4;

}  // namespace ui
}  // namespace btl
}  // namespace wld
