// ui::hud::PartySelect, the window that changes the partner.

#include "ui/hud/items.h"
#include "math/math.h"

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

PartySelect::PartySelect(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("PartySelect");
    m_Layer.setup("Info_PartyChange", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Layer.setOnLoaded([this] {
        m_Layer.playAnim("Info_PartyChange_In", 0, false, false, false);
        m_Layer.hideOutOfLine();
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
    m_Fade.setOnLoaded([this] { m_Fade.hideOutOfLine(); });
    memset(m_Party, 0, sizeof(m_Party));
}

PartySelect::~PartySelect() {
    m_Fade.finalize();
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Asks the HUD manager to delete the window. */
void PartySelect::close() {
    m_Destroy = true;
}

/** Opens the window when two partners or more can be chosen, stopping Mario for it. */
void PartySelect::open() {
    collectParty();
    if (m_Count < 2) {
        return;
    }
    m_State = PARTY_SELECT_STATE_OPEN;
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr) {
        return;
    }
    sys::SetSystemFlag(sys::SYSTEM_FLAG_MENU, true);
    mario->m_StopWait->silhouette = true;
    gfx::filters::Silhouette* silhouette = g_Wld->m_GfxObj->m_PlayerSilhouette;
    if (silhouette->isHidden()) {
        silhouette->m_FadeAlpha = 1.0f;
        silhouette->m_FadeTime = 0.0f;
        silhouette->m_FadeElapsed = 0.0f;
        silhouette->m_FadeState = 2;  // any state from 1 on: at full strength at once
    }
    silhouette->setHiddenByScript(false);
    mario->m_StopWait->requestStop(mario, "Menu", as::ContextHandle(), true, true, 0x400, true, true, true, true);
}

/** Whether the partner has joined Mario and is not away at the moment. */
static bool InParty(const pouch::PouchParty& member) {
    return member.joined && !member.away;
}

/** Lists the partners that joined and are not away, in the window's order. */
void PartySelect::collectParty() {
    // The wheel's order of the partners.
    static const s32 ORDER[] = {pouch::PARTY_CHRISTINE, pouch::PARTY_NOKOTARO, pouch::PARTY_CLOUD, pouch::PARTY_YOSHI,
                                pouch::PARTY_VIVIAN, pouch::PARTY_BARREL, pouch::PARTY_CHUCHULINA};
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

/** Whether the wheel and the fade have been built. */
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

/** The wheel's locator of each party id. */
const char* const PARTY_LOCATORS[pouch::PARTY_COUNT] = {
    "Lct_KURS",
    "Lct_KURS",
    "Lct_NOKT",
    "Lct_BOMB",
    "Lct_YOSB",
    "Lct_CLDA",
    "Lct_VVA",
    "Lct_TYUR",
};

/** Whether the animation on channel `channel` of `layer` (or of its part on `part`) is still playing. */
inline bool IsAnimPlaying(Layer& layer, s32 channel) {
    if (layer.m_Parts.empty()) {
        return false;
    }
    gfx::ModelAnim* anim = layer.m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
    return anim != nullptr && !anim->isEnd();
}

/** The place of locator `name` of `layer`, zero when there is none. */
inline const nn::util::Vector3f& LocatorPlace(Layer& layer, const char* name) {
    gfx::lct::Locator* locator = layer.findLocator(name);
    return locator != nullptr ? locator->m_WorldPos
                              : nn::util::Vector3f::ConstantZero;
}

}  // namespace

/** Moves the cursor to the partner before and turns the wheel to it. */
void TurnLeft(PartySelect& p) {
    s32 prev = p.m_Cursor;
    s32 next = (prev < 1 ? p.m_Count : prev) - 1;
    p.m_Cursor = next;
    if (prev != next) {
        snd::se::Play("", "SE_SYS_PartyChange_Slide", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    s32 targetParty = p.m_Party[p.m_Cursor];
    if (p.m_Count >= 1) {
        for (s32 i = 0; i < p.m_Count; i++) {
            if (p.m_Party[i] == targetParty) {
                p.m_Cursor = i;
                f32 targetAngle = static_cast<f32>((360 / p.m_Count) * i);
                if (p.m_Angle < targetAngle) {
                    f32 shifted = p.m_Angle + 360.0f;
                    p.m_TurnFrame = 0.0f;
                    p.m_TurnFrames = 0.0f;
                    p.m_TurnFrom = shifted;
                    p.m_TurnTo = shifted;
                    p.m_Angle = shifted;
                    p.m_TurnInterp = math::MOVE_TYPE_DECEL;
                }
                if (p.m_TurnTo != targetAngle) {
                    p.m_TurnFrame = 0.0f;
                    p.m_TurnFrames = 6.0f;
                    p.m_TurnFrom = p.m_Angle;
                    p.m_TurnTo = targetAngle;
                    p.m_TurnInterp = math::MOVE_TYPE_DECEL;
                }
            }
        }
    }
}

/** Moves the cursor to the partner after and turns the wheel to it. */
void TurnRight(PartySelect& p) {
    s32 prev = p.m_Cursor;
    s32 next = prev + 1 >= p.m_Count ? 0 : prev + 1;
    p.m_Cursor = next;
    if (prev != next) {
        snd::se::Play("", "SE_SYS_PartyChange_Slide", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    s32 targetParty = p.m_Party[p.m_Cursor];
    if (p.m_Count >= 1) {
        for (s32 i = 0; i < p.m_Count; i++) {
            if (p.m_Party[i] == targetParty) {
                p.m_Cursor = i;
                f32 targetAngle = static_cast<f32>((360 / p.m_Count) * i);
                if (p.m_Angle > targetAngle) {
                    f32 shifted = p.m_Angle - 360.0f;
                    p.m_TurnFrame = 0.0f;
                    p.m_TurnFrames = 0.0f;
                    p.m_TurnFrom = shifted;
                    p.m_TurnTo = shifted;
                    p.m_Angle = shifted;
                    p.m_TurnInterp = math::MOVE_TYPE_DECEL;
                }
                if (p.m_TurnTo != targetAngle) {
                    p.m_TurnFrame = 0.0f;
                    p.m_TurnFrames = 6.0f;
                    p.m_TurnFrom = p.m_Angle;
                    p.m_TurnTo = targetAngle;
                    p.m_TurnInterp = math::MOVE_TYPE_DECEL;
                }
            }
        }
    }
}

/** Moves the cursor with the sticks or the buttons while L is held, or closes the wheel. */
void UpdateCursor(PartySelect& p) {
    if ((hid::g_Manager->m_PadHold & hid::PAD_L) == 0) {
        if (p.m_Party[p.m_Cursor] == pouch::g_PouchData->followingParty) {
            p.m_State = PARTY_SELECT_STATE_CLOSE;
        } else {
            p.m_State = PARTY_SELECT_STATE_DECIDE;
        }
        return;
    }
    u32 trigger = hid::g_Manager->m_PadTrigger;
    if (!p.m_HadInput) {
        if ((trigger & (hid::PAD_RS_LEFT | hid::PAD_RS_RIGHT | hid::PAD_LS_LEFT | hid::PAD_LS_RIGHT |
                        hid::PAD_LEFT | hid::PAD_RIGHT)) == 0) {
            return;
        }
        p.m_HadInput = true;
    }
    if ((trigger & (hid::PAD_RS_LEFT | hid::PAD_RS_RIGHT)) != 0) {
        p.m_UseRightStick = true;
        p.m_UseLeftStick = false;
        p.m_UseButtons = false;
    } else if ((trigger & (hid::PAD_LS_LEFT | hid::PAD_LS_RIGHT)) != 0) {
        p.m_UseRightStick = false;
        p.m_UseLeftStick = true;
        p.m_UseButtons = false;
    } else if ((trigger & (hid::PAD_LEFT | hid::PAD_RIGHT)) != 0) {
        p.m_UseLeftStick = false;
        p.m_UseRightStick = false;
        p.m_UseButtons = true;
    }
    bool moveLeft = false;
    bool moveRight = false;
    if (p.m_UseButtons) {
        moveLeft = (hid::g_Manager->m_PadTrigger & hid::PAD_LEFT) != 0;
        moveRight = (hid::g_Manager->m_PadTrigger & hid::PAD_RIGHT) != 0;
    } else if (p.m_UseRightStick) {
        moveLeft = (hid::g_Manager->m_PadTrigger & hid::PAD_RS_LEFT) != 0;
        moveRight = (hid::g_Manager->m_PadTrigger & hid::PAD_RS_RIGHT) != 0;
    } else if (p.m_UseLeftStick) {
        moveLeft = (hid::g_Manager->m_PadTrigger & hid::PAD_LS_LEFT) != 0;
        moveRight = (hid::g_Manager->m_PadTrigger & hid::PAD_LS_RIGHT) != 0;
    }
    if (moveLeft) {
        TurnLeft(p);
    } else if (moveRight) {
        TurnRight(p);
    }
}

/** Opens the wheel around Mario with an icon for each partner, turned to the one following him. */
void OpenWheel(PartySelect& p) {
    f32 volume = snd::data::GetDefineData("SND_VOLUME_MENU_BGM")->value.f;
    snd::g_GogoS->PauseMenuIn(0.0f, volume);
    p.collectParty();
    p.m_Fade.show();
    p.m_Layer.show();
    if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
        gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d();
        nn::util::Vector3fType screen;
        math::Vec3 world = mario->m_Position;
        world += math::Vec3(0.0f, 5.0f, 0.0f);
        math::Vec3 pixel = camera->calcScreenPos(static_cast<math::Vec3*>(&screen), world)
                               ? math::Vec3(screen._v[0] * 960.0f + 960.0f, 540.0f - screen._v[1] * 540.0f, 0.0f)
                               : math::Vec3(1920.0f, 1080.0f, 1.0f);
        if (p.m_Layer.m_Model != nullptr) {
            f32 x = pixel.get_x() - 960.0f;
            f32 y = 540.0f - pixel.get_y();
            x = std::max(x, -710.0f);
            y = std::max(y, -440.0f);
            x = std::min(x, 710.0f);
            y = std::min(y, 240.0f);
            p.m_Layer.m_Model->m_Translate = float32x4_t{x, y, 0.0f, 0.0f};
        }
    }
    p.m_Layer.hideLocator("Lct_KURS");
    p.m_Layer.hideLocator("Lct_NOKT");
    p.m_Layer.hideLocator("Lct_BOMB");
    p.m_Layer.hideLocator("Lct_YOSB");
    p.m_Layer.hideLocator("Lct_CLDA");
    p.m_Layer.hideLocator("Lct_VVA");
    p.m_Layer.hideLocator("Lct_TYUR");
    for (s32 i = 0; i < p.m_Count; i++) {
        s32 cursor = p.m_Cursor;
        const char* lct = PARTY_LOCATORS[p.m_Party[i]];
        p.m_Layer.playPartAnim(lct, "Info_PartyChange_Icon_Type", 0, false, false, false);
        // The Yoshi's icon follows its colour.
        s64 id = p.m_Party[i];
        u8 color = pouch::g_PouchData->party[id].color;
        s32 frame = ((id == pouch::PARTY_YOSHI) & (color != 0)) ? color + 6 : static_cast<s32>(id) - 1;
        p.m_Layer.setPartAnimFrame(lct, 0, frame);
        if (BindModel* model = p.m_Layer.findPartModel(lct)) {
            if (gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[0].get()) {
                anim->m_Speed = 0.0f;
            }
        }
        p.m_Layer.playPartAnim(lct, i == cursor ? "Info_PartyChange_Icon_Select" : "Info_PartyChange_Icon_Default", 1,
                               false, false, false);
        p.m_Layer.removeAnime(lct, 3);
        p.m_Layer.playPartAnim(lct, "Info_PartyChange_Icon_In", 2, false, false, false);
        p.m_Layer.showLocator(lct);
    }
    // The wheel starts turned to the partner following Mario.
    s32 following = pouch::g_PouchData->followingParty;
    for (s32 i = 0; i < p.m_Count; i++) {
        if (p.m_Party[i] == following) {
            s32 step = p.m_Count != 0 ? 360 / p.m_Count : 0;
            p.m_Cursor = i;
            f32 angle = step * i;
            if (p.m_TurnTo != angle) {
                p.m_TurnFrame = 0.0f;
                p.m_TurnFrames = 0.0f;
                p.m_TurnFrom = p.m_Angle;
                p.m_TurnTo = angle;
                p.m_TurnInterp = math::MOVE_TYPE_DECEL;
            }
        }
    }
    p.m_Layer.playAnim("Info_PartyChange_Wait", 1, false, false, false);
    p.m_Layer.playAnim("Info_PartyChange_In", 0, true, false, false);
    p.m_Fade.playAnim("Fade_Thin_Black_In", 0, false, false, false);
    snd::se::Play("", "SE_SYS_PartyChange_Open", snd::Fade(0.0f), 0.0f, 1.0f);
    p.m_State = PARTY_SELECT_STATE_CHOOSE;
    p.m_UseLeftStick = false;
    p.m_UseRightStick = false;
    p.m_UseButtons = false;
    p.m_HadInput = false;
}

/** Plays the decision of the partner chosen. */
void DecidePartner(PartySelect& p) {
    p.m_Layer.playPartAnim(PARTY_LOCATORS[p.m_Party[p.m_Cursor]], "Info_PartyChange_Icon_Decide", 3, true, false,
                           false);
    snd::se::Play("", "SE_SYS_PartyChange_Deside", snd::Fade(0.0f), 0.0f, 1.0f);
    p.m_State = PARTY_SELECT_STATE_DECIDED;
}

/** Closes the wheel. */
void CloseWheel(PartySelect& p) {
    for (s32 i = 0; i < p.m_Count; i++) {
        p.m_Layer.playPartAnim(PARTY_LOCATORS[p.m_Party[i]], "Info_PartyChange_Icon_Out", 2, false, false, false);
    }
    p.m_Layer.playAnim("Info_PartyChange_Out", 0, true, false, false);
    p.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
    snd::se::Play("", "SE_SYS_PartyChange_Close", snd::Fade(0.0f), 0.0f, 1.0f);
    p.m_State = PARTY_SELECT_STATE_CLOSING;
}

/**
 * The place at angle `deg` of the wheel, `w` by `h` and `h` below the middle, in whole units: the cosine's
 * part, then the sine's.
 */
static math::Vec2 WheelPos(f32 deg, s32 w, s32 h) {
    f32 rad = nn::util::DegreeToRadian(deg);
    f32 fw = w;
    f32 c = nn::util::CosEst(rad);
    s32 x = fw * c;
    f32 fh = h;
    s32 y = fh * nn::util::SinEst(rad);
    y += h;
    return math::Vec2(x, y);
}

/** Turns the wheel and places the icons around it. */
void UpdateWheel(PartySelect& p) {
    // The wheel turns towards p.m_TurnTo.
    if (p.m_TurnFrame < p.m_TurnFrames) {
        p.m_TurnFrame = std::min(p.m_TurnFrame + 1.0f, p.m_TurnFrames);
        p.m_Angle = intplGetValue(p.m_TurnInterp, p.m_TurnFrom, p.m_TurnTo, p.m_TurnFrame, p.m_TurnFrames);
    } else {
        p.m_Angle = p.m_TurnTo;
    }
    const nn::util::Vector3f& top = LocatorPlace(p.m_Layer, "Lct_Top");
    const nn::util::Vector3f& bottom = LocatorPlace(p.m_Layer, "Lct_Bottom");
    s32 ry = static_cast<s32>((top.GetY() - bottom.GetY()) * 0.5f);
    const nn::util::Vector3f& right = LocatorPlace(p.m_Layer, "Lct_Right");
    const nn::util::Vector3f& left = LocatorPlace(p.m_Layer, "Lct_Left");
    f32 width = (right.GetX() - left.GetX()) * 0.5f;
    if (p.m_Count >= 1) {
        for (s32 i = 0; i < p.m_Count; i++) {
            s32 deg = static_cast<s32>(-90.0f - p.m_Angle + static_cast<f32>((360 * i) / p.m_Count));
            math::Vec2 q = WheelPos(deg, static_cast<s32>(width), ry);
            f32 x = q.x;
            f32 y = q.y;
            if (!p.m_Layer.m_Parts.empty()) {
                const char* lct = PARTY_LOCATORS[p.m_Party[i]];
                gfx::lct::Locator* loc = p.m_Layer.findLocator(lct);
                const char* anim = "Info_PartyChange_Icon_Default";
                f32 lift = 0.0f;
                if (i == p.m_Cursor && !(p.m_TurnFrame < p.m_TurnFrames)) {
                    anim = "Info_PartyChange_Icon_Select";
                    lift = -20.0f;
                }
                math::Vec3 pos(x, y, 0.0f);
                loc->m_Translate->set(pos + math::Vec3(0.0f, lift, 0.0f));
                p.m_Layer.playPartAnim(lct, anim, 1, false, false, false);
            }
        }
    }
    p.m_Fade.update();
    p.m_Layer.update();
}

/** Changes the partner to the one with party id `id`, by the script function party::ui_party_change. */
void ChangeParty(u32 id) {
    as::ContextHandle context = as::g_Manager->createNamedContext(
        "ui_party_change", as::ScriptHandle(), "void party::ui_party_change()",
        0, wld::fld::RUN_CTRL_MENU, as::CONTEXT_MAIN_THREAD);
    as::string name(id >= pouch::PARTY_COUNT ? "不明" : wld::fld::party::g_PartyNames[id]);
    if (as::Context* ctx = context.get()) {
        ctx->m_LocalWork[0] = name;
        as::g_Manager->executeContext(context);
    }
}

/** Runs the step the wheel is at. */
void UpdateStep(PartySelect& p) {
    switch (p.m_State) {
    case PARTY_SELECT_STATE_LOAD:
        if (!p.prepare()) {
            break;
        }
        p.m_State++;
        break;
    case PARTY_SELECT_STATE_OPEN: {
        OpenWheel(p);
        break;
    }
    case PARTY_SELECT_STATE_CHOOSE: {
        UpdateCursor(p);
        break;
    }
    case PARTY_SELECT_STATE_DECIDE:
        DecidePartner(p);
        break;
    case PARTY_SELECT_STATE_DECIDED: {
        // Waits for the decision animation of the partner's icon.
        BindModel* model = p.m_Layer.findPartModel(PARTY_LOCATORS[p.m_Party[p.m_Cursor]]);
        if (model != nullptr) {
            gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[3].get();
            if (anim != nullptr && !anim->isEnd()) {
                break;
            }
        }
        p.m_State = PARTY_SELECT_STATE_CLOSE;
        break;
    }
    case PARTY_SELECT_STATE_CLOSE:
        CloseWheel(p);
        break;
    case PARTY_SELECT_STATE_CLOSING:
        if (IsAnimPlaying(p.m_Layer, 0)) {
            break;
        }
        p.m_State = PARTY_SELECT_STATE_CHANGE;
        break;
    case PARTY_SELECT_STATE_CHANGE: {
        u32 id = p.m_Party[p.m_Cursor];
        if (static_cast<u32>(pouch::g_PouchData->followingParty) != id) {
            ChangeParty(id);
        }
        f32 fade = snd::data::GetDefineData("SND_FADE_MENU_OUT")->value.f;
        snd::g_GogoS->ResumeMenuOut(fade);
        p.m_Fade.hideOutOfLine();
        p.m_Layer.hideOutOfLine();
        wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
        if (mario != nullptr) {
            mario->m_StopWait->restart(mario, "Menu", true);
        }
        sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_MENU;
        p.m_State = PARTY_SELECT_STATE_CLOSED;
        break;
    }
    default:
        break;
    }
}

/** One frame of the window: its step, then the wheel's turn. */
void PartySelect::update() {
    UpdateStep(*this);
    UpdateWheel(*this);
}
}  // namespace hud
}  // namespace ui
