#pragma once

// The caption that opens a battle (the first strike's banner, layout Trans_Battle_Firstmove; RTTI
// wld::btl::ui::UICaption, vtable 0x7100ee34d8).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UICaption : public UIBase {
public:
    using UIBase::UIBase;
    ~UICaption() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layout is loaded, hides it and shows the caption.
    virtual void setup();

    // Brings in the caption of an enemy's first strike, "Battle_Trans_02" (0x7100801230;
    // fld::StateBattle::update calls it for the enemy's first attack).
    void startReceived();
    // The same for the player's first strike, "Battle_Trans_01". Main has no copy of it: it is inlined at
    // the link into fld::StateBattle::update (name invented after its animation).
    // Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
    __attribute__((visibility("hidden"))) void startSuccess();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Layer = nullptr;  // 0x1f0: Trans_Battle_Firstmove
    // CAPTION_STEP_*
    s32 m_Step = 0;  // 0x1f8
    // How long the caption stays (CAPTION_STEP_WAIT).
    f32 m_Timer = 0.0f;  // 0x1fc
    // The animation played once the caption has come in.
    const char* m_WaitAnime = nullptr;  // 0x200
    // The caption's text.
    const char* m_Text = nullptr;  // 0x208
    // CAPTION_STATE_*
    s32 m_State = 0;  // 0x210
};
static_assert(sizeof(UICaption) == 0x220, "UICaption layout");
static_assert(offsetof(UICaption, m_Layer) == 0x1f0, "UICaption layout");
static_assert(offsetof(UICaption, m_State) == 0x210, "UICaption layout");

// UICaption::m_State: not loaded yet, ready.
const s32 CAPTION_STATE_NONE = 0;
const s32 CAPTION_STATE_READY = 1;

// UICaption::m_Step: off, coming in, waiting, going out.
const s32 CAPTION_STEP_NONE = 0;
const s32 CAPTION_STEP_IN = 1;
const s32 CAPTION_STEP_WAIT = 2;
const s32 CAPTION_STEP_OUT = 3;

}  // namespace ui
}  // namespace btl
}  // namespace wld
