// ui::hud::PartySelect, the window that changes the partner (unit ui/hud/party_select,
// 0x71009afb04).

#include "ui/hud/items.h"

#include <algorithm>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/string.h"
#include "gfx/anim/anim_set.h"
#include "gfx/script_targets.h"
#include "gfx/lct/locator.h"
#include "math/interp.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "ui/ui.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace ui {
namespace hud {

// 0x71009afb04
PartySelect::PartySelect(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("PartySelect");
    m_Layer.setup("Info_PartyChange", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Layer.setOnLoaded([this] {
        m_Layer.playAnim("Info_PartyChange_In", 0, false, false, false);
        m_Layer.hide();
        m_Layer.findLocator("Lct_Top");
        m_Layer.findLocator("Lct_Bottom");
        m_Layer.findLocator("Lct_Left");
        m_Layer.findLocator("Lct_Right");
        m_Layer.findLocator("Lct_KURS")->m_IsEnabled = true;
        m_Layer.findLocator("Lct_NOKT")->m_IsEnabled = true;
        m_Layer.findLocator("Lct_BOMB")->m_IsEnabled = true;
        m_Layer.findLocator("Lct_YOSB")->m_IsEnabled = true;
        m_Layer.findLocator("Lct_CLDA")->m_IsEnabled = true;
        m_Layer.findLocator("Lct_VVA")->m_IsEnabled = true;
        m_Layer.findLocator("Lct_TYUR")->m_IsEnabled = true;
    });
    m_Fade.setup("Fade", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Fade.setOnLoaded([this] { m_Fade.hide(); });
}

// 0x71009afee8
// 0x71009b0078: the deleting destructor
PartySelect::~PartySelect() {
    m_Fade.finalize();
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

// 0x71009b0214
void PartySelect::close() { m_Destroy = true; }

// 0x71009b0220
void PartySelect::open() {
    collectParty();
    if (m_Count < 2) {
        return;
    }
    m_State = 2;
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr) {
        return;
    }
    sys::SetSystemFlag(0x10, true);
    mario->m_StopWait->silhouette = true;
    gfx::filters::Silhouette* silhouette = g_Wld->m_GfxObj->m_PlayerSilhouette;
    if (silhouette->isHidden()) {
        silhouette->m_FadeAlpha = 1.0f;
        silhouette->m_FadeTime = 0.0f;
        silhouette->m_FadeElapsed = 0.0f;
        silhouette->m_FadeState = 2;
    }
    silhouette->setHiddenByScript(false);
    mario->m_StopWait->requestStop(mario, "Menu", as::ContextHandle(), true, true, 0x400, true, true, true, true);
}

static bool InParty(const pouch::PouchParty& member) { return member.joined && !member.away; }

// 0x71009b0320
void PartySelect::collectParty() {
    // The wheel's order of the partners.
    static const s32 ORDER[] = {1, 2, 5, 4, 6, 3, 7};
    m_Count = 0;
    pouch::PouchData* pouch = pouch::g_PouchData;
    for (s32 i = 0; i < 7; i++) {
        const pouch::PouchParty& party = pouch->party[ORDER[i]];
        if (InParty(party)) {
            m_Party[m_Count] = ORDER[i];
            m_Count++;
        }
    }
}

// 0x71009b0460
bool PartySelect::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.m_Parts.empty() && !m_Fade.m_Parts.empty()) {
        m_Prepared = true;
        return true;
    }
    return false;
}

namespace {

// The wheel's locator of each party id.
const char* const PARTY_LOCATORS[pouch::PARTY_COUNT] = {
    "Lct_KURS", "Lct_KURS", "Lct_NOKT", "Lct_BOMB", "Lct_YOSB", "Lct_CLDA", "Lct_VVA", "Lct_TYUR",
};

// Whether the animation on channel `channel` of `layer` (or of its part on `part`) is still playing.
inline bool IsAnimPlaying(Layer& layer, s32 channel) {
    if (layer.m_Parts.empty()) {
        return false;
    }
    gfx::ModelAnim* anim = layer.m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
    return anim != nullptr && !anim->isEnd();
}

}  // namespace

// 0x71009b04a4
void PartySelect::update() {
    switch (m_State) {
    case 0:
        if (!prepare()) {
            break;
        }
        m_State++;
        break;
    case 2: {
        // Opens the wheel around Mario.
        // TODO: snd::GogoS::PauseMenuIn(0, SND_VOLUME_MENU_BGM) on the sound manager.
        collectParty();
        m_Fade.show();
        m_Layer.show();
        // TODO: main places the layout at Mario's screen position (his position + 5 in y through
        // gfx::cam::Viewproj::calcScreenPos of the field camera, clamped to +-710, +-440).
        m_Layer.hideLocator("Lct_KURS");
        m_Layer.hideLocator("Lct_NOKT");
        m_Layer.hideLocator("Lct_BOMB");
        m_Layer.hideLocator("Lct_YOSB");
        m_Layer.hideLocator("Lct_CLDA");
        m_Layer.hideLocator("Lct_VVA");
        m_Layer.hideLocator("Lct_TYUR");
        for (s32 i = 0; i < m_Count; i++) {
            s32 cursor = m_Cursor;
            const char* lct = PARTY_LOCATORS[m_Party[i]];
            m_Layer.playPartAnim(lct, "Info_PartyChange_Icon_Type", 0, false, false, false);
            // The Yoshi's icon follows its colour.
            s32 id = m_Party[i];
            u8 color = pouch::g_PouchData->party[id].color;
            s32 frame = color != 0 && id == pouch::PARTY_YOSHI ? color + 6 : id - 1;
            m_Layer.setPartAnimFrame(lct, 0, frame);
            if (BindModel* model = m_Layer.findPartModel(lct)) {
                if (gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[0].get()) {
                    anim->m_Speed = 0.0f;
                }
            }
            m_Layer.playPartAnim(lct, i == cursor ? "Info_PartyChange_Icon_Select" : "Info_PartyChange_Icon_Default", 1,
                                 false, false, false);
            m_Layer.removeAnime(lct, 3);
            m_Layer.playPartAnim(lct, "Info_PartyChange_Icon_In", 2, false, false, false);
            m_Layer.showLocator(lct);
        }
        // The wheel starts turned to the partner following Mario.
        for (s32 i = 0; i < m_Count; i++) {
            if (m_Party[i] == pouch::g_PouchData->followingParty) {
                s32 step = m_Count != 0 ? 360 / m_Count : 0;
                m_Cursor = i;
                f32 angle = step * i;
                if (m_TurnTo != angle) {
                    m_TurnFrame = 0.0f;
                    m_TurnFrames = 0.0f;
                    m_TurnFrom = m_Angle;
                    m_TurnTo = angle;
                    m_TurnInterp = 4;
                }
            }
        }
        m_Layer.playAnim("Info_PartyChange_Wait", 1, false, false, false);
        m_Layer.playAnim("Info_PartyChange_In", 0, true, false, false);
        m_Fade.playAnim("Fade_Thin_Black_In", 0, false, false, false);
        snd::se::Play("", "SE_SYS_PartyChange_Open", snd::Fade(0.0f), 0.0f, 1.0f);
        m_State = 3;
        break;
    }
    case 3:
        // TODO: the choice. The stick (or, once used, the shoulder buttons) turns the wheel one
        // partner on (SE_SYS_PartyChange_Slide), easing m_Angle to the partner's place over six
        // frames, wrapping through 360; A decides (m_State 4, or 6 when the partner chosen
        // already follows Mario); B closes (m_State 6).
        break;
    case 4:
        m_Layer.playPartAnim(PARTY_LOCATORS[m_Party[m_Cursor]], "Info_PartyChange_Icon_Decide", 3, true, false, false);
        snd::se::Play("", "SE_SYS_PartyChange_Deside", snd::Fade(0.0f), 0.0f, 1.0f);
        m_State = 5;
        break;
    case 5: {
        // Waits for the decision animation of the partner's icon.
        BindModel* model = m_Layer.findPartModel(PARTY_LOCATORS[m_Party[m_Cursor]]);
        if (model != nullptr) {
            gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[3].get();
            if (anim != nullptr && !anim->isEnd()) {
                break;
            }
        }
        m_State = 6;
        break;
    }
    case 6:
        for (s32 i = 0; i < m_Count; i++) {
            m_Layer.playPartAnim(PARTY_LOCATORS[m_Party[i]], "Info_PartyChange_Icon_Out", 2, false, false, false);
        }
        m_Layer.playAnim("Info_PartyChange_Out", 0, true, false, false);
        m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        snd::se::Play("", "SE_SYS_PartyChange_Close", snd::Fade(0.0f), 0.0f, 1.0f);
        m_State = 7;
        break;
    case 7:
        if (IsAnimPlaying(m_Layer, 0)) {
            break;
        }
        m_State = 8;
        break;
    case 8: {
        u32 id = m_Party[m_Cursor];
        if (static_cast<u32>(pouch::g_PouchData->followingParty) != id) {
            // Swaps the partner in a script context.
            as::ContextHandle context = as::g_Manager->createNamedContext(
                "ui_party_change", as::ScriptHandle(), "void party::ui_party_change()", 0, 0x40, 2);
            as::string name(id < pouch::PARTY_COUNT ? wld::fld::party::g_PartyNames[id] : "");
            // TODO: main sets the context's first argument to `name` (as a string, type 4) and
            // starts the context (0x71002f5dcc when its state is 1, then 0x71002fd674).
            (void)context;
        }
        // TODO: snd::GogoS::ResumeMenuOut(SND_FADE_MENU_OUT) on the sound manager.
        m_Fade.hide();
        m_Layer.hide();
        wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
        if (mario != nullptr) {
            mario->m_StopWait->restart(mario, "Menu", false);
        }
        // TODO: main sets bit 4 of the system flags word at 0x7102520818.
        m_State = 1;
        break;
    }
    default:
        break;
    }
    // The wheel turns towards m_TurnTo.
    if (m_TurnFrame < m_TurnFrames) {
        m_TurnFrame = std::min(m_TurnFrame + 1.0f, m_TurnFrames);
        m_Angle = intplGetValue(m_TurnInterp, m_TurnFrom, m_TurnTo, m_TurnFrame, m_TurnFrames);
    } else {
        m_Angle = m_TurnTo;
    }
    // TODO: the icons are placed on the ellipse between the Lct_Top/Lct_Bottom and
    // Lct_Left/Lct_Right locators, partner i at angle -90 - m_Angle + 360 * i / m_Count (the
    // chosen one 20 higher once the wheel stopped, with Info_PartyChange_Icon_Select), through
    // the parts' node translations.
    m_Fade.update();
    m_Layer.update();
}
}  // namespace hud
}  // namespace ui
