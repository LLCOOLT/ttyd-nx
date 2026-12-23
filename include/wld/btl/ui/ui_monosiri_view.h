#pragma once

// The enemy's picture and notes that Tattle shows (RTTI wld::btl::ui::UIMonosiriView, vtable
// 0x7100ee3258).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace data {
struct UNITDATA;
}  // namespace data
namespace ui {

class UIMonosiriView : public UIBase {
public:
    using UIBase::UIBase;
    ~UIMonosiriView() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();
    void draw() override;
    // Opens the picture and notes of the unit kind `data` (0x71007ee8a0; the name invented after
    // the Tattle natives that call it).
    void open(const data::UNITDATA* data);

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    UILayer* m_Photo = nullptr;  // 0x1f8: List_Enemy_Thumb
    UILayer* m_Memo = nullptr;  // 0x200: List_Enemy_Status
    // The texts of the HP, of the attack and defence, and of the place.
    char16_t m_HpText[0x100] = {};     // 0x208
    char16_t m_PowerText[0x100] = {};  // 0x408
    char16_t m_PlaceText[0x100] = {};  // 0x608
    // The unit kind shown.
    const data::UNITDATA* m_Data = nullptr;  // 0x808
    // MONOSIRI_VIEW_STATE_*
    s32 m_State = 0;  // 0x810
};
static_assert(sizeof(UIMonosiriView) == 0x820, "UIMonosiriView layout");
static_assert(offsetof(UIMonosiriView, m_Base) == 0x1f0, "UIMonosiriView layout");
static_assert(offsetof(UIMonosiriView, m_State) == 0x810, "UIMonosiriView layout");

// UIMonosiriView::m_State: off, shown, closing.
const s32 MONOSIRI_VIEW_STATE_NONE = 0;
const s32 MONOSIRI_VIEW_STATE_SHOWN = 1;
const s32 MONOSIRI_VIEW_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
