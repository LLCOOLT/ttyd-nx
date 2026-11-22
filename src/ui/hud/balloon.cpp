// The HUD's access balloon (0x71006a0658 onward, inside the code the unit list calls
// wld/btl/ui/ui_layer).

#include "ui/hud/balloon.h"

#include "gfx/anim/anim_set.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"

namespace ui {
namespace hud {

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
