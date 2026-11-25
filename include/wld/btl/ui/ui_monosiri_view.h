#pragma once

// The enemy's picture and notes that Tattle shows (RTTI wld::btl::ui::UIMonosiriView, vtable
// 0x7100ee3258).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIMonosiriView : public UIBase {
public:
    ~UIMonosiriView() override;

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

    UILayer* m_Base;  // 0x1f0: AC_Layout
    UILayer* m_Photo;  // 0x1f8: List_Enemy_Thumb
    UILayer* m_Memo;  // 0x200: List_Enemy_Status
    u8 pad_208[0x810 - 0x208];
    // MONOSIRI_VIEW_STATE_*
    s32 m_State;  // 0x810
};

// UIMonosiriView::m_State: off, shown, closing.
const s32 MONOSIRI_VIEW_STATE_NONE = 0;
const s32 MONOSIRI_VIEW_STATE_SHOWN = 1;
const s32 MONOSIRI_VIEW_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
