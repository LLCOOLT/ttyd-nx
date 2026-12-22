// ui::hud::PartySelect, the window that changes the partner (unit ui/hud/party_select,
// 0x71009afb04).

#include "ui/hud/items.h"

#include <algorithm>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/string.h"
#include "gfx/anim/anim_set.h"
#include "gfx/camera.h"
#include "gfx/script_targets.h"
#include "gfx/lct/locator.h"
#include "math/interp.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/data/data.h"
#include "snd/fade.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "sys/system.h"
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
    memset(m_Party, 0, sizeof(m_Party));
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
        snd::g_GogoS->PauseMenuIn(0.0f, snd::data::GetDefineData("SND_VOLUME_MENU_BGM")->value.f);
        collectParty();
        m_Fade.show();
        m_Layer.show();
        if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
            if (m_Layer.m_Model != nullptr) {
                math::Vec3 world = mario->m_Position + math::Vec3(0.0f, 5.0f, 0.0f);
                math::Vec3 screen;
                gfx::Camera* cam = wld::g_GfxObj->m_Scenes[wld::g_GfxObj->m_SceneIndex ? 1 : 0].m_Camera3d;
                f32 x = 0.0f;
                f32 y = 0.0f;
                if (cam->calcScreenPos(&screen, world)) {
                    x = screen.get_x() * 960.0f;
                    y = screen.get_y() * 540.0f;
                }
                x = std::clamp(x, -710.0f, 710.0f);
                y = std::clamp(y, -440.0f, 240.0f);
                m_Layer.m_Model->m_Translate = float32x4_t{x, y, 0.0f, 0.0f};
            }
        }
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
    case 3: {
        if ((hid::g_Manager->m_PadHold & hid::PAD_L) == 0) {
            if (m_Party[m_Cursor] == pouch::g_PouchData->followingParty) {
                m_State = 6;
            } else {
                m_State = 4;
            }
            break;
        }
        u32 repeat = hid::g_Manager->m_PadRepeat;
        if (!m_HadInput) {
            if ((repeat & (hid::PAD_RS_LEFT | hid::PAD_RS_RIGHT | hid::PAD_LS_LEFT | hid::PAD_LS_RIGHT |
                           hid::PAD_LEFT | hid::PAD_RIGHT)) == 0) {
                break;
            }
            m_HadInput = true;
        }
        bool moveLeft = false;
        bool moveRight = false;
        if ((repeat & (hid::PAD_RS_LEFT | hid::PAD_RS_RIGHT)) != 0) {
            m_HoldLeft = true;
            m_HoldRight = false;
            m_UseShoulder = false;
            moveLeft = (repeat & hid::PAD_RS_LEFT) != 0;
            moveRight = (repeat & hid::PAD_RS_RIGHT) != 0;
        } else if ((repeat & (hid::PAD_LS_LEFT | hid::PAD_LS_RIGHT)) != 0) {
            m_HoldLeft = false;
            m_HoldRight = true;
            m_UseShoulder = false;
            moveLeft = (repeat & hid::PAD_LS_LEFT) != 0;
            moveRight = (repeat & hid::PAD_LS_RIGHT) != 0;
        } else if ((repeat & (hid::PAD_LEFT | hid::PAD_RIGHT)) != 0) {
            m_HoldLeft = false;
            m_HoldRight = false;
            m_UseShoulder = true;
            moveLeft = (repeat & hid::PAD_LEFT) != 0;
            moveRight = (repeat & hid::PAD_RIGHT) != 0;
        } else if (m_UseShoulder) {
            moveLeft = (repeat & hid::PAD_LEFT) != 0;
            moveRight = (repeat & hid::PAD_RIGHT) != 0;
        } else if (m_HoldRight) {
            moveLeft = (repeat & hid::PAD_LS_LEFT) != 0;
            moveRight = (repeat & hid::PAD_LS_RIGHT) != 0;
        } else if (m_HoldLeft) {
            moveLeft = (repeat & hid::PAD_RS_LEFT) != 0;
            moveRight = (repeat & hid::PAD_RS_RIGHT) != 0;
        }
        if (moveLeft) {
            s32 prev = m_Cursor;
            s32 next = m_Cursor < 1 ? m_Count - 1 : m_Cursor - 1;
            m_Cursor = next;
            if (prev != next) {
                snd::se::Play("", "SE_SYS_PartyChange_Slide", snd::Fade(0.0f), 0.0f, 1.0f);
            }
            if (m_Count >= 1) {
                s32 targetParty = m_Party[m_Cursor];
                for (s32 i = 0; i < m_Count; i++) {
                    if (m_Party[i] == targetParty) {
                        m_Cursor = i;
                        f32 targetAngle = static_cast<f32>((360 / m_Count) * i);
                        if (m_Angle >= targetAngle) {
                            f32 shifted = m_Angle - 360.0f;
                            m_TurnFrame = 0.0f;
                            m_TurnFrom = shifted;
                            m_TurnTo = shifted;
                            m_Angle = shifted;
                            m_TurnInterp = 4;
                            if (shifted != targetAngle) {
                                m_TurnFrames = 6.0f;
                                m_TurnFrom = shifted;
                                m_TurnTo = targetAngle;
                                m_TurnInterp = 4;
                            }
                        } else if (m_TurnTo != targetAngle) {
                            m_TurnFrame = 0.0f;
                            m_TurnFrames = 6.0f;
                            m_TurnFrom = m_Angle;
                            m_TurnTo = targetAngle;
                            m_TurnInterp = 4;
                        }
                    }
                }
            }
        } else if (moveRight) {
            s32 prev = m_Cursor;
            s32 next = m_Cursor + 1 >= m_Count ? 0 : m_Cursor + 1;
            m_Cursor = next;
            if (prev != next) {
                snd::se::Play("", "SE_SYS_PartyChange_Slide", snd::Fade(0.0f), 0.0f, 1.0f);
            }
            if (m_Count >= 1) {
                s32 targetParty = m_Party[m_Cursor];
                for (s32 i = 0; i < m_Count; i++) {
                    if (m_Party[i] == targetParty) {
                        m_Cursor = i;
                        f32 targetAngle = static_cast<f32>((360 / m_Count) * i);
                        if (m_Angle < targetAngle) {
                            f32 shifted = m_Angle + 360.0f;
                            m_TurnFrame = 0.0f;
                            m_TurnFrom = shifted;
                            m_TurnTo = shifted;
                            m_Angle = shifted;
                            m_TurnInterp = 4;
                            if (shifted != targetAngle) {
                                m_TurnFrames = 6.0f;
                                m_TurnFrom = shifted;
                                m_TurnTo = targetAngle;
                                m_TurnInterp = 4;
                            }
                        } else if (m_TurnTo != targetAngle) {
                            m_TurnFrame = 0.0f;
                            m_TurnFrames = 6.0f;
                            m_TurnFrom = m_Angle;
                            m_TurnTo = targetAngle;
                            m_TurnInterp = 4;
                        }
                    }
                }
            }
        }
        break;
    }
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
            if (as::Context* ctx = context.get()) {
                ctx->m_LocalWork[0] = name;
                if (context.get()->m_State == as::Context::STATE_RUNNING) {
                    as::g_Manager->executeContext(context.get(), false, std::function<void(as::Context*)>(), false);
                    as::g_Manager->executeInherited();
                }
            }
        }
        snd::g_GogoS->ResumeMenuOut(snd::data::GetDefineData("SND_FADE_MENU_OUT")->value.f);
        m_Fade.hide();
        m_Layer.hide();
        wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
        if (mario != nullptr) {
            mario->m_StopWait->restart(mario, "Menu", true);
        }
        sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_MENU;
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
    gfx::lct::Locator* top = m_Layer.findLocator("Lct_Top");
    gfx::lct::Locator* bottom = m_Layer.findLocator("Lct_Bottom");
    gfx::lct::Locator* right = m_Layer.findLocator("Lct_Right");
    gfx::lct::Locator* left = m_Layer.findLocator("Lct_Left");
    if (m_Count >= 1) {
        const nn::util::Vector3f& zero = nn::util::Vector3f::ConstantZero;
        f32 topY = (top != nullptr ? static_cast<const nn::util::Vector3f&>(top->m_LocalPos) : zero).GetY();
        f32 bottomY = (bottom != nullptr ? static_cast<const nn::util::Vector3f&>(bottom->m_LocalPos) : zero).GetY();
        f32 rightX = (right != nullptr ? static_cast<const nn::util::Vector3f&>(right->m_LocalPos) : zero).GetX();
        f32 leftX = (left != nullptr ? static_cast<const nn::util::Vector3f&>(left->m_LocalPos) : zero).GetX();
        s32 ry = static_cast<s32>((topY - bottomY) * 0.5f);
        s32 rx = static_cast<s32>((rightX - leftX) * 0.5f);
        for (s32 i = 0; i < m_Count; i++) {
            s32 deg = static_cast<s32>(-90.0f - m_Angle + static_cast<f32>((360 * i) / m_Count));
            f32 rad = nn::util::DegreeToRadian(static_cast<f32>(deg));
            f32 c = nn::util::CosEst(rad);
            f32 s = nn::util::SinEst(rad);
            if (!m_Layer.m_Parts.empty()) {
                const char* lct = PARTY_LOCATORS[m_Party[i]];
                gfx::lct::Locator* loc = m_Layer.findLocator(lct);
                bool selected = (i == m_Cursor && m_TurnFrame >= m_TurnFrames);
                f32 yOffset = selected ? -20.0f : 0.0f;
                const char* anim = selected ? "Info_PartyChange_Icon_Select" : "Info_PartyChange_Icon_Default";
                f32 x = static_cast<f32>(static_cast<s32>(c * rx));
                f32 y = static_cast<f32>(static_cast<s32>(s * ry)) + yOffset;
                loc->m_Translate->setX(x);
                loc->m_Translate->setY(y);
                loc->m_Translate->setZ(0.0f);
                m_Layer.playPartAnim(lct, anim, 1, false, false, false);
            }
        }
    }
    m_Fade.update();
    m_Layer.update();
}

// UseItem's party table (ui/hud/items.h). Its owner is not known: main reaches it through the GOT
// from UseItem::update, so it is defined outside ui/hud/use_item.
UseItemParty g_UseItemParties[7] = {
    {1, "name_party0", {}},
    {2, "name_party1", {}},
    {5, "name_party4", {}},
    {4, "name_party3_naming", {}},
    {6, "name_party5", {}},
    {3, "name_party2", {}},
    {7, "name_party6", {}},
};

}  // namespace hud
}  // namespace ui
