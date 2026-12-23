#pragma once

// The display of an action command that mashes a button to escape (RTTI wld::btl::ui::UIRepeatDly,
// vtable 0x7100ee3118).

#include <stddef.h>

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIRepeatDly : public UIBase {
public:
    using UIBase::UIBase;
    ~UIRepeatDly() override;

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
    // Opens the display when the command starts (0x71007ecc84; ac::RepeatDlyMain).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    UILayer* m_Escape = nullptr;  // 0x1f8: AC_Escape
    UILayer* m_Escape2 = nullptr;  // 0x200: AC_KURS4
    UILayer* m_Key = nullptr;  // 0x208: AC_Parts_Key
    UILayer* m_Mash = nullptr;  // 0x210: AC_Parts_Mash
    UILayer* m_Key2 = nullptr;  // 0x218: AC_Parts_Key
    UILayer* m_Mash2 = nullptr;  // 0x220: AC_Parts_Mash
    UILayer* m_Check = nullptr;  // 0x228: AC_Parts_Check
    math::Vec3 m_CheckPosition = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x230 (provisional names; set by the constructor)
    math::Vec3 m_CheckScale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x240
    // Set at each press and counted down; the button glows while it runs.
    f32 m_PressTimer = 0.0f;  // 0x250
    u8 pad_254[0x258 - 0x254];
    // The sound of the rising gauge.
    snd::Handle m_Sound;  // 0x258
    // REPEAT_DLY_STATE_*
    s32 m_State = 0;  // 0x268
};
static_assert(sizeof(UIRepeatDly) == 0x270, "UIRepeatDly layout");
static_assert(offsetof(UIRepeatDly, m_Base) == 0x1f0, "UIRepeatDly layout");
static_assert(offsetof(UIRepeatDly, m_CheckScale) == 0x240, "UIRepeatDly layout");
static_assert(offsetof(UIRepeatDly, m_State) == 0x268, "UIRepeatDly layout");

// ACWork::m_Params[0] of the two-button game.
const s32 REPEAT_DLY_MODE_TWO_KEYS = 16;

// UIRepeatDly::m_State: off, shown, closing.
const s32 REPEAT_DLY_STATE_NONE = 0;
const s32 REPEAT_DLY_STATE_SHOWN = 1;
const s32 REPEAT_DLY_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
