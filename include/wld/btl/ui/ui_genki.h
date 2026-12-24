#pragma once

// The display of Sweet Treat (RTTI wld::btl::ui::UIGenki; src/wld/btl/ui/ui_genki.cpp).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

/** The display of Sweet Treat and Sweet Feast. */
class UIGenki : public UIBase {
public:
    using UIBase::UIBase;
    ~UIGenki() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Once the layouts are loaded, creates their locators and hides them.
    virtual void setup();
    // Opens the display at the start of the game.
    void open();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // A target the shots are thrown at.
    struct Target {
        UILayer* m_Icon = nullptr;  // AC_SpSkill1_6_TargetIcon
        u8 pad_8[0x10 - 0x8];
        math::Vec3 m_Position = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x10
        math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x20
    };
    static const s32 TARGET_MAX = 10;

    UILayer* m_Base = nullptr;   // 0x1f0: AC_SpSkill1_6_Layout
    UILayer* m_Arrow = nullptr;  // 0x1f8: AC_SpSkill1_6_Arrow
    // The HP icons of Mario and the FP, then the partner's (shown when m_HasParty).
    UILayer* m_HealIcons[3] = {};  // 0x200
    UILayer* m_Stick = nullptr;  // 0x218: AC_Parts_Stick
    // The frames the stick is drawn pushed, and the frames before the game's first push
    // (30 at the start).
    f32 m_StickTime = 0.0f;   // 0x220
    f32 m_StartTime = 0.0f;   // 0x224
    // The stick was pushed this frame.
    bool m_StickPushed = false;  // 0x228
    u8 pad_229[0x22a - 0x229];
    // The texts of the numbers of Mario's HP, the partner's HP and the FP.
    char16_t m_HpText[0x100] = {};   // 0x22a
    char16_t m_PhpText[0x100] = {};  // 0x42a
    char16_t m_FpText[0x100] = {};   // 0x62a
    u8 pad_82a[0x830 - 0x82a];
    Target m_Targets[TARGET_MAX];  // 0x830
    bool m_HasParty = false;  // 0xa10
    u8 pad_a11[0xa14 - 0xa11];
    // GENKI_STATE_*
    s32 m_State = 0;  // 0xa14
};
static_assert(sizeof(UIGenki) == 0xa20, "UIGenki layout");
static_assert(offsetof(UIGenki, m_Base) == 0x1f0, "UIGenki layout");
static_assert(offsetof(UIGenki, m_PhpText) == 0x42a, "UIGenki layout");
static_assert(offsetof(UIGenki, m_State) == 0xa14, "UIGenki layout");
static_assert(sizeof(UIGenki::Target) == 0x30, "UIGenki::Target layout");
static_assert(offsetof(UIGenki::Target, m_Scale) == 0x20, "UIGenki::Target layout");

/** UIGenki::m_State: off, shown, closing (GenkiEnd plays the icons' "AC_SpSkill1_6_HealIcon_Out"), closed. */
const s32 GENKI_STATE_NONE = 0;
const s32 GENKI_STATE_SHOWN = 1;
const s32 GENKI_STATE_END = 2;
const s32 GENKI_STATE_CLOSED = 3;

}  // namespace ui
}  // namespace btl
}  // namespace wld
