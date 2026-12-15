// The HUD's access balloon (0x71006a0658 onward, inside the code the unit list calls
// wld/btl/ui/ui_layer).

#include "ui/hud/balloon.h"

#include <cmath>
#include <cstring>

#include "fs/file.h"
#include "fs/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/camera.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/shapes/text_pane.h"
#include "msg/manager.h"
#include "msg/text_writer.h"
#include "pouch/pouch.h"
#include "ui/manager.h"
#include "ui/ui.h"
#include "wld/cam/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include <cmath>

namespace ui {
namespace hud {

// 0x71006a0e60
// The balloon animation of the button `name` shows: A and Y as they are, X pointing at the side
// of the screen the partner is not on.
// FAKE: noinline (docs/FAKES.md): main calls it out of line from Balloon::open.
__attribute__((noinline)) static const char* ButtonAnimeName(const char* name) {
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
    nn::util::Vector3fType screen;
    math::Vec3 partyPos(1920.0f, 1080.0f, 1.0f);
    if (camera->calcScreenPos(static_cast<math::Vec3*>(&screen), math::Vec3(party->m_Position))) {
        partyPos = math::Vec3(screen._v[0] * 960.0f + 960.0f, 540.0f - screen._v[1] * 540.0f, 0.0f);
    }
    math::Vec3 marioPos(1920.0f, 1080.0f, 1.0f);
    if (camera->calcScreenPos(static_cast<math::Vec3*>(&screen), math::Vec3(mario->m_Position))) {
        marioPos = math::Vec3(screen._v[0] * 960.0f + 960.0f, 540.0f - screen._v[1] * 540.0f, 0.0f);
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

// FindBalloonUI for the second search in build().
// FAKE: memory clobber in the owner loop (docs/FAKES.md): main reloads m_ActionUI after this
// search (ldr before the m_KeyUI store), as if the loop could write memory; without it the
// stored m_ActionUI is forwarded and the reload/store order differs (127 lines, 744 bytes).
inline UI* FindBalloonUIClobber(SceneNode* node, gfx::models::DefaultObj* model, const char* name) {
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
            FAKE_CLOBBER();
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
    arg.m_MemoryPoolSet = nullptr;
    arg.m_File = m_File;
    arg.m_Option = nullptr;
    arg.m_Flags = 0;
    arg.m_Name = "access";
    gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    gfx::models::DefaultObj* model = new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
    scene->addModel(model);
    m_Model = model;
    m_Model->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    m_Node = g_SceneNodes->addNode("balloon");
    m_Node->addUIs(m_Model);
    m_ActionUI = FindBalloonUI(m_Node, m_Model, "Txt_Action");
    m_KeyUI = FindBalloonUIClobber(m_Node, m_Model, "Txt_Key");
    m_ActionUI->m_TextPane.get()->m_Clip = false;
    m_ActionUI->m_TextPane.get()->m_Writer->GetDispStringBuffer()->m_Visible = false;
    m_ActionUI->m_TextPane.get()->m_NarrowStyle = true;
    m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    m_Prepared = true;
}

// Prints message `label` once on the text of `ui` to measure it, in the message's colour.
inline void MeasureLabel(UI* ui, const char* label) {
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
    writer->SetDrawFlag(0x111);
    writer->resetCursor();
    writer->StartPrint();
    writer->SetTextColor(msg::g_Manager->getTextColor(label));
    msg::CalcLabelWidth(writer, label);
    writer->EndPrint();
}

// 0x71006a094c
// Shows the balloon of `button` with the message `label`; the size animation (Info_Access_Size_Default
// or _Far) follows the player's mode. A balloon already showing the same texts stays as it is,
// else it waits to show anew.
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Balloon::open(const char* button, const char* label, const math::Vec3* pos0, const math::Vec3* pos1) {
    m_Pos0 = *pos0;
    m_Pos1 = *pos1;
    m_Flag90 = false;
    if (button != nullptr) {
        MeasureLabel(m_KeyUI, button);
    }
    MeasureLabel(m_ActionUI, label);
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    const char* size = "Info_Access_Size_Default";
    if (mario != nullptr) {
        s32 type = mario->m_Pera->m_Type;
        bool koopa2D = mario->m_Koopa2D;
        // main tests the 2D flag first: either a background pera or the flag picks the far size.
        size = (type == wld::chr::PERA_BACKGROUND || koopa2D) ? "Info_Access_Size_Far" : "Info_Access_Size_Default";
    }
    m_Model->m_AnimSet->play(size, 0, 0);
    m_Model->m_AnimSet->play(ButtonAnimeName(button), 1, 0);
    m_Model->m_AnimSet->play("Info_Access_In", 2, 0);
    if (prepare()) {
        m_Model->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    m_KeepFirstPos = true;
    bool same = m_ActionText == std::string(button) && m_KeyText == std::string(label);
    m_ActionText.assign(button);
    m_KeyText.assign(label);
    if (same || m_State != BALLOON_STATE_OPEN) {
        m_State = BALLOON_STATE_OPEN;
    } else {
        if (prepare()) {
            m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        }
        m_Unk910 = 4;
        m_State = BALLOON_STATE_WAITING;
    }
}

inline void RemoveBalloonUI(SceneNode* node, UI* ui) {
    if (node != nullptr) {
        if (ui != nullptr) {
            node->removeUI(ui);
        }
    }
}

// The constructor (inlined into Manager::loadFiles).
Balloon::Balloon(Manager* manager)
    : Item(manager),
      m_File(nullptr),
      m_Model(nullptr),
      m_Pos0(nn::util::Vector3f::ConstantZero),
      m_Pos1(nn::util::Vector3f::ConstantZero),
      m_Flag90(false),
      m_Node(nullptr),
      m_ActionUI(nullptr),
      m_KeyUI(nullptr),
      m_TagProcessor(),
      m_Unk8f4(0.0f),
      m_Unk900(0),
      m_Unk908(0),
      m_Unk910(0),
      m_State(0) {
    m_FirstY = 0.0f;
    m_FirstX = 0.0f;
    m_KeepFirstPos = false;
    m_File = fs::g_Manager->open<fs::ResFile>("contents:/ui/cmn/Info_Access.bfres", &fs::g_Memory);
}

// 0x71006a10a4
Balloon::~Balloon() {
    if (ui::SceneNode* node = m_Node) {
        if (m_ActionUI != nullptr) {
            node->removeUI(m_ActionUI);
            node = m_Node;
        }
        if (node != nullptr) {
            if (m_KeyUI != nullptr) {
                node->removeUI(m_KeyUI);
                node = m_Node;
            }
            if (node != nullptr) {
                g_SceneNodes->removeNode(node);
            }
        }
    }
    if (m_Model != nullptr) {
        m_Model->destroy();
    }
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
    }
}

// 0x71006a1420
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Balloon::updatePosition(wld::fld::player::Player* player, math::Vec3 offset, f32 top, f32 bottom) {
    if (wld::fld::g_Manager->isBattle()) {
        m_Model->setTranslate(math::Vec3(0.0f, -1000.0f, 0.0f));
        return;
    }
    if (player == nullptr) {
        return;
    }
    gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d();
    static math::Vec3 s_Pos(nn::util::Vector3f::ConstantZero);
    nn::util::Vector3fType screen;
    math::Vec3 worldPos = s_Pos;
    if (!m_Flag90) {
        worldPos = player->m_Position;
        worldPos.set_y(worldPos.get_y() + *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(player) + 0x124));
    }
    worldPos = worldPos + m_Pos1;
    worldPos += offset;
    math::Vec3 screenPos = camera->calcScreenPos(static_cast<math::Vec3*>(&screen), worldPos)
        ? math::Vec3(screen._v[0] * 960.0f + 960.0f, 540.0f - screen._v[1] * 540.0f, 0.0f)
        : math::Vec3(1920.0f, 1080.0f, 1.0f);
    f32 x = screenPos.get_x() - 960.0f;
    f32 y = 540.0f - screenPos.get_y();
    x += m_Pos0.GetX();
    y += m_Pos0.GetY();
    x = std::min(std::max(x, -850.0f), 850.0f);
    if (m_KeepFirstPos) {
        m_FirstX = x;
        m_FirstY = y;
        m_KeepFirstPos = false;
    }
    f32 z = m_Unk8f4;
    m_Model->m_AnimSet->play(ButtonAnimeName(m_ActionText.c_str()), 1, 0);
    if (m_State == BALLOON_STATE_WAITING) {
        if (m_Unk910 > 0) {
            m_Unk910--;
        } else {
            m_State = BALLOON_STATE_OPEN;
            if (prepare()) {
                m_Model->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
            }
        }
    }
    f32 scale = *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(msg::g_Manager) + 0x80);
    math::Mtx43 mtx = math::Mtx43::MakeScale(math::Vec3(scale, scale, 1.0f));
    math::Vec3 pos(x, y, z);
    if (top != bottom && y > top && y < bottom) {
        pos.set_y(std::fabs(top - y) < std::fabs(bottom - y) ? top : bottom);
    }
    *reinterpret_cast<nn::util::Vector3fType*>(reinterpret_cast<u8*>(this) + 0x900) = pos;
    mtx.SetTranslate(pos);
    gfx::models::DefaultObj* model = m_Model;
    auto* matrix = model->m_Matrix;
    matrix->m_Mtx._m = mtx._m;
    *matrix->m_OwnerDirty = true;
    bool wasDirty = model->m_Srt->m_IsDirty;
    model->m_Srt->m_IsDirty = false;
    model->m_Translate->set(pos);
    if (!model->m_LocatorChanged && model->m_Srt->m_IsDirty) {
        model->m_LocatorChanged = true;
    }
    model->m_Srt->m_IsDirty |= wasDirty;
}

// A follower's or Mario's position on the 1920x1080 screen, (1920, 1080, 1) when off camera. Inlined twice into
// MonosiriBalloon::update: its locals give main's two merged 16-byte slots (screen, world position).
static math::Vec3 GetBalloonScreenPos(gfx::Camera* camera, const math::Vec3& pos) {
    nn::util::Vector3fType screen;
    math::Vec3 screenPos(1920.0f, 1080.0f, 1.0f);
    math::Vec3 worldPos = pos;
    if (camera->calcScreenPos(static_cast<math::Vec3*>(&screen), worldPos)) {
        screenPos = math::Vec3(screen._v[0] * 960.0f + 960.0f, 540.0f - screen._v[1] * 540.0f, 0.0f);
    }
    return screenPos;
}

// 0x71006a1994
// updatePosition takes the offset by value: the two argument copies have no lifetime markers in clang 13, so they keep
// their own slots (main's frame 0xd0); the balloon arm comes first so its copy is allocated before the zero one's.
void MonosiriBalloon::update() {
    if (!prepare()) {
        build();
        return;
    }
    wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
    if (party == nullptr) {
        return;
    }
    Balloon* balloon = ui::g_Manager->m_Balloon;
    if (balloon != nullptr) {
        math::Vec3 targetPos = balloon->m_TargetPos;
        f32 offsetX = msg::g_Manager->m_MonosiriBalloonOffsetX;
        f32 offsetZ = msg::g_Manager->m_MonosiriBalloonOffsetZ;
        wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
        wld::fld::party::Party* curParty = wld::fld::g_Manager->m_PartyManager->m_Following;
        math::Vec3 offset;
        if (curParty != nullptr && mario != nullptr) {
            gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d();
            math::Vec3 partyPos = GetBalloonScreenPos(camera, curParty->m_Position);
            math::Vec3 marioPos = GetBalloonScreenPos(camera, mario->m_Position);
            if (partyPos.get_x() <= marioPos.get_x()) {
                offsetX = -offsetX;
            }
        }
        f32 angle = party->m_ModelLoads.m_Model->getCamAngle();
        f32 rad = angle * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        f32 s = sinf(rad);
        f32 c = cosf(rad);
        f32 z = 0.0f;
        offset = math::Vec3(offsetX * c - z * s, offsetZ, offsetX * s + z * c);
        f32 bottom = targetPos.get_y() + 35.0f;
        f32 top = targetPos.get_y() - 105.0f;
        if (balloon->m_State == BALLOON_STATE_CLOSING) {
            top = 0.0f;
            bottom = 0.0f;
        }
        updatePosition(reinterpret_cast<wld::fld::player::Player*>(party), offset, top, bottom);
    } else {
        updatePosition(reinterpret_cast<wld::fld::player::Player*>(party), math::Vec3(0.0f, 0.0f, 0.0f), 0.0f, 0.0f);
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

// Item's out-of-line members, after the balloon's in main's unit: ~Balloon stores Item's vtable
// directly (adrp/add), so the vtable is defined here.
// 0x71006a2574
s32 Item::isBusy() { return 0; }

// 0x71006a257c
void Item::draw() {}

// 0x71006a2580
Item::~Item() {}

// 0x71006a25c8
bool Item::prepare() { return true; }

}  // namespace hud
}  // namespace ui
