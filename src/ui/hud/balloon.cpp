// The HUD's access balloon (0x71006a0658 onward, inside the code the unit list calls
// wld/btl/ui/ui_layer).

#include "ui/hud/balloon.h"

#include <cstring>

#include "gfx/anim/anim_set.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"

namespace ui {
namespace hud {

// 0x71006a0e60
// The balloon animation of the button `name` shows: A and Y as they are, X pointing at the side
// of the screen the partner is not on.
static const char* ButtonAnimeName(const char* name) {
    if (strcmp(name, "Balloon_A") == 0) {
        return "Info_Access_Type_A_S";
    }
    if (strcmp(name, "Balloon_Y") == 0) {
        return "Info_Access_Type_Y_S";
    }
    if (strcmp(name, "Balloon_X") != 0) {
        return "Info_Access_Type_A_S";
    }
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    // FIXME: the partner (field manager + 0x28, + 0x68) and the screen projection of the world's
    // camera (GfxObj + 0x18, or + 0xb8 in a battle) are not mapped.
    void* party = nullptr;
    if (party == nullptr || mario == nullptr) {
        return "Info_Access_Type_X_R";
    }
    f32 partyX = 1920.0f;
    f32 marioX = 1920.0f;
    // TODO: partyX and marioX are the screen x (pixels) of the partner and Mario
    // (gfx::cam::Viewproj::calcScreenPos, x * 960 + 960).
    if (!(partyX <= marioX)) {
        return "Info_Access_Type_X_R";
    }
    return "Info_Access_Type_X_L";
}

// 0x71006a0660
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
// optnone also keeps link-time optimisation from inferring that the cut body does nothing and deleting its calls.
__attribute__((noinline, optnone)) void Balloon::build() {
    // TODO: 748 bytes not drafted: once the file Info_Access.bfres has loaded, creates the model
    // "access" in the HUD's scene, hides it and sets m_Prepared.
}

// 0x71006a094c
// Shows the balloon of `button` with the message `label` over `player`; the size animation
// (Info_Access_Size_Default or _Far) follows the distance to the camera.
void Balloon::open(const char* button, const char* label, wld::fld::player::Player* player,
                   const math::Vec3* offset) {
    // TODO: 1300 bytes not drafted: plays ButtonAnimeName(button) and the size animation, writes
    // `label` in the balloon's text pane and puts it over `player` (updatePosition).
    m_Model->m_AnimSet->play(ButtonAnimeName(button), 0, 0);
    m_State = BALLOON_STATE_OPEN;
}

// 0x71006a10a4
Balloon::~Balloon() {
    // TODO: 824 bytes not drafted: releases the model and the file Info_Access.bfres.
}

// 0x71006a1420
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
// optnone also keeps link-time optimisation from inferring that the cut body does nothing and deleting its calls.
__attribute__((noinline, optnone)) void Balloon::updatePosition(wld::fld::player::Player* player, const math::Vec3& offset, f32 top, f32 bottom) {
    // TODO: 1200 bytes not drafted: projects the player's head plus `offset` to the screen, keeps
    // it between `top` and `bottom`, and places the model there; runs the open, wait and close
    // states.
}

// 0x71006a1994
void MonosiriBalloon::update() {
    // TODO: 768 bytes not drafted: as Balloon::update, over the unit Goombella is examining.
    if (!prepare()) {
        build();
    }
}

bool Balloon::prepare() {
    return m_Prepared;
}

void Balloon::close() {
    if (prepare()) {
        if (m_State == BALLOON_STATE_WAITING || m_State == BALLOON_STATE_OPEN) {
            m_Model->m_AnimSet->play("Info_Access_Out", 2, 0);
            m_State = BALLOON_STATE_CLOSING;
        } else if (prepare()) {
            m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        }
    }
}

void Balloon::update() {
    if (prepare()) {
        updatePosition(wld::fld::g_Manager->m_PlayerManager->find("mario"), math::Vec3(), 0.0f, 0.0f);
        return;
    }
    build();
}

}  // namespace hud
}  // namespace ui
