#pragma once

// The display of Art Attack's drawing (RTTI wld::btl::ui::UIScissor, vtable 0x7100ee42d8).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// The cursor and the places behind it.
const s32 SCISSOR_CURSOR_COUNT = 5;

class UIScissor : public UIBase {
public:
    using UIBase::UIBase;
    ~UIScissor() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();
    // Shows the layouts with the stick on the base's Lct_Stick and starts the cursors' fades
    // (0x710082e608). Called when the scissor game's star becomes the cursor.
    void open();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_SpSkill5_Layout
    UILayer* m_Stick = nullptr;  // 0x1f8: AC_Parts_Stick
    UILayer* m_Cursors[SCISSOR_CURSOR_COUNT] = {};  // 0x200: AC_SpSkill5_Cursor
    // SCISSOR_STATE_*
    s32 m_State = 0;  // 0x228
};
static_assert(sizeof(UIScissor) == 0x230, "UIScissor layout");
static_assert(offsetof(UIScissor, m_Base) == 0x1f0, "UIScissor layout");
static_assert(offsetof(UIScissor, m_State) == 0x228, "UIScissor layout");

// UIScissor::m_State: off, shown, closing.
const s32 SCISSOR_STATE_NONE = 0;
const s32 SCISSOR_STATE_SHOWN = 1;
const s32 SCISSOR_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
