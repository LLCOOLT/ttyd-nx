#pragma once

// The display of Clock Out (RTTI wld::btl::ui::UIBakugame, vtable).

#include <stddef.h>

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

/** A button of the display and the layer that goes with it. */
struct UIBakugameKey {
    UILayer* m_Button;  // AC_Parts_Key
    UILayer* m_Mash;  // AC_Parts_Mash
};

class UIBakugame : public UIBase {
public:
    using UIBase::UIBase;
    ~UIBakugame() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    // The part of draw that follows the game: the gauge, the buttons and the bomb.
    void drawAC();
    void show() override;
    void hide() override;
    // Once the layouts are loaded, creates their locators and hides them.
    virtual void setup();
    // Opens the display when the game starts.
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_SpSkill3_Layout
    UILayer* m_Gauge = nullptr;  // 0x1f8: AC_Gauge_Meter
    // By SAC_BAKU_SIDE_*: for the partner's side, the enemy and the audience.
    UIBakugameKey m_Keys[3] = {};  // 0x200
    UIModel* m_Bomb = nullptr;  // 0x230: Mobj_StarBomb_btl
    // How far the bomb has grown (0 to 4, update), and the frames the press glow has left.
    s32 m_BombStage = 0;   // 0x238
    f32 m_PressTimer = 0.0f;  // 0x23c
    // The sound of the gauge.
    snd::Handle m_Sound;  // 0x240
    // The gauge's fill last frame (draw plays the level sounds as it passes a mark).
    f32 m_LastRate = 0.0f;  // 0x250
    // BAKUGAME_STATE_*
    s32 m_State = 0;  // 0x254
};
static_assert(sizeof(UIBakugame) == 0x260, "UIBakugame layout");
static_assert(offsetof(UIBakugame, m_Base) == 0x1f0, "UIBakugame layout");
static_assert(offsetof(UIBakugame, m_State) == 0x254, "UIBakugame layout");

/** UIBakugame::m_State: off, shown, closing, closed. */
const s32 BAKUGAME_STATE_NONE = 0;
const s32 BAKUGAME_STATE_SHOWN = 1;
const s32 BAKUGAME_STATE_END = 2;
const s32 BAKUGAME_STATE_CLOSED = 3;

}  // namespace ui
}  // namespace btl
}  // namespace wld
