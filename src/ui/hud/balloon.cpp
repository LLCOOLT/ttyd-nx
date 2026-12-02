// The HUD's access balloon (0x71006a0658 onward, inside the code the unit list calls
// wld/btl/ui/ui_layer).

#include "ui/hud/balloon.h"

#include <cstring>

#include "fs/file.h"
#include "fs/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/camera.h"
#include "gfx/scene_obj.h"
#include "gfx/shapes/text_pane.h"
#include "msg/text_writer.h"
#include "ui/ui.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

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
    wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
    if (party == nullptr || mario == nullptr) {
        return "Info_Access_Type_X_R";
    }
    gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d();
    math::Vec3 screen(0.0f, 0.0f, 0.0f);
    math::Vec3 partyPos(1920.0f, 1080.0f, 0.0f);
    if (camera->calcScreenPos(&screen, party->m_Position)) {
        partyPos = math::Vec3(screen.get_x() * 960.0f + 960.0f, 540.0f - screen.get_y() * 540.0f, 0.0f);
    }
    math::Vec3 marioPos(1920.0f, 1080.0f, 0.0f);
    if (camera->calcScreenPos(&screen, mario->m_Position)) {
        marioPos = math::Vec3(screen.get_x() * 960.0f + 960.0f, 540.0f - screen.get_y() * 540.0f, 0.0f);
    }
    if (!(partyPos.get_x() <= marioPos.get_x())) {
        return "Info_Access_Type_X_R";
    }
    return "Info_Access_Type_X_L";
}

// Finds the UI locator named `name` on `node` for `model`, or null.
inline UI* FindBalloonUI(SceneNode* node, gfx::models::DefaultObj* model, const char* name) {
    UI* ui = node->m_UIs;
    if (model == nullptr) {
        while (ui != nullptr) {
            if (strcmp(ui->m_Name, name) == 0) {
                return ui;
            }
            ui = ui->m_Next;
        }
    } else {
        while (ui != nullptr) {
            if (ui->m_Owner == model && strcmp(ui->m_Name, name) == 0) {
                return ui;
            }
            ui = ui->m_Next;
        }
    }
    return nullptr;
}

// 0x71006a0660
void Balloon::build() {
    if (m_Prepared || !m_File->isFlag(fs::File::FLAG_READY)) {
        return;
    }
    gfx::models::DefaultObj::CreateArg arg;
    arg.m_Name = "access";
    arg.m_File = m_File;
    arg.m_Option = nullptr;
    arg.m_Flags = 0;
    arg.m_MemoryPoolSet = nullptr;
    gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    gfx::models::DefaultObj* model = new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
    scene->addModel(model);
    m_Model = model;
    m_Model->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    m_Node = g_SceneNodes->addNode("balloon");
    m_Node->addUIs(m_Model);
    m_ActionUI = FindBalloonUI(m_Node, m_Model, "Txt_Action");
    m_KeyUI = FindBalloonUI(m_Node, m_Model, "Txt_Key");
    m_ActionUI->m_TextPane.get()->m_Clip = false;
    m_ActionUI->m_TextPane.get()->m_Writer->GetDispStringBuffer()->m_Visible = false;
    m_ActionUI->m_TextPane.get()->m_NarrowStyle = true;
    m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    m_Prepared = true;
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

inline void RemoveBalloonUI(SceneNode* node, UI* ui) {
    if (node != nullptr && ui != nullptr) {
        node->removeUI(ui);
    }
}

// 0x71006a10a4
Balloon::~Balloon() {
    RemoveBalloonUI(m_Node, m_ActionUI);
    RemoveBalloonUI(m_Node, m_KeyUI);
    if (m_Node != nullptr) {
        g_SceneNodes->removeNode(m_Node);
    }
    delete m_Model;
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
    }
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
