// The display of Sweet Treat (Genki Genki): the healing icons of Mario, his partner and the FP,
// the targets and the stick.

#include "wld/btl/ui/ui_genki.h"

#include <algorithm>
#include <cstring>

#include "pouch/pouch.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/sac/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

/** The partner's unit (the first that is not a stand-in), or null. */
static inline unit::BTLUNIT* FindGenkiParty() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && !(unit->m_UnitFlags & unit::UNITFLAG_NoPartyCharactor) &&
            unit->m_KindId == UNITKIND_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
            return unit;
        }
    }
    return nullptr;
}

/** Mario's unit, or null. */
static inline unit::BTLUNIT* FindGenkiMario() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && unit->m_KindId == UNITKIND_MARIO && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
            return unit;
        }
    }
    return nullptr;
}

UIGenki::~UIGenki() {}

/** Loads the recovery icons, the falling items, the arrow and the stick. */
void UIGenki::entry() {
    if (isEntried()) {
        return;
    }
    m_State = GENKI_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_SpSkill1_6_Layout");
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < TARGET_MAX; i++) {
        m_Targets[i].m_Icon = new UILayer(m_Manager);
        addChild(m_Targets[i].m_Icon);
        m_Targets[i].m_Icon->loadModel("icon", "ui/battle", "AC_SpSkill1_6_TargetIcon");
    }
    m_Arrow = new UILayer(m_Manager);
    addChild(m_Arrow);
    m_Arrow->load("base", "ui/battle", "AC_SpSkill1_6_Arrow");
    m_HealIcons[0] = new UILayer(m_Manager);
    addChild(m_HealIcons[0]);
    m_HealIcons[0]->load("hp", "ui/battle", "AC_SpSkill1_6_HealIcon");
    m_HealIcons[1] = new UILayer(m_Manager);
    addChild(m_HealIcons[1]);
    m_HealIcons[1]->load("fp", "ui/battle", "AC_SpSkill1_6_HealIcon");
    m_HealIcons[2] = new UILayer(m_Manager);
    addChild(m_HealIcons[2]);
    m_HealIcons[2]->load("php", "ui/battle", "AC_SpSkill1_6_HealIcon");
    m_Stick = new UILayer(m_Manager);
    addChild(m_Stick);
    m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    UIBase::entry();
}

/** Frees the display. */
void UIGenki::release() {
    if (!isEntried()) {
        return;
    }
    UIBase::release();
    for (s32 i = 0; i < TARGET_MAX; i++) {
        m_Targets[i].m_Icon = nullptr;
    }
    m_HealIcons[0] = nullptr;
    m_HealIcons[1] = nullptr;
    m_HealIcons[2] = nullptr;
    m_Stick = nullptr;
    m_Base = nullptr;
    m_Arrow = nullptr;
}

/**
 * Follows the pushes of the stick for the picture of it, and hides the display once the recovery icons have
 * gone out.
 */
void UIGenki::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == GENKI_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        if ((ac->m_GenkiPhase & ~1u) != SAC_GENKI_ARROW_UP) {
            return;
        }
        f32 dt = pouch::g_PouchData->fieldTimeStep;
        m_StickTime = std::max(m_StickTime - dt, 0.0f);
        if (ac->m_GenkiMode == sac::GENKI_TYPE_GenkiGenki) {
            // The stick is drawn pushed for 12 frames after each push.
            if (g_BtlPads[0].m_Trigger[0] & BTLPAD_STICK_LEFT) {
                m_StickTime = 12.0f;
                m_StickPushed = true;
            } else if (!(g_BtlPads[0].m_Hold[0] & BTLPAD_STICK_LEFT)) {
                if (m_StickPushed) {
                    m_StickTime = 12.0f;
                }
                m_StickPushed = false;
            }
        } else {
            f32 step = pouch::g_PouchData->fieldTimeStep;
            m_StartTime = std::max(m_StartTime - step, 0.0f);
            if (g_BtlPads[0].m_Hold[0] & BTLPAD_STICK_LEFT) {
                m_StickTime = 12.0f;
                m_StartTime = 0.0f;
            } else {
                m_StickTime = 0.0f;
            }
        }
    } else if (m_State == GENKI_STATE_END) {
        // Closed once the icons have gone out.
        if (m_HealIcons[0]->isAnimeLooped(3) && m_HealIcons[1]->isAnimeLooped(3) &&
            (!m_HasParty || m_HealIcons[2]->isAnimeLooped(3))) {
            hide();
            m_State = GENKI_STATE_CLOSED;
            if (isDeleteRequested()) {
                release();
            }
        }
    }
}

/**
 * The heal icons: Mario's HP and FP and the partner's HP (its frame by the partner's kind, Yoshi by colour),
 * with the amounts.
 */
static inline void DrawHealIcons(UIGenki* genki, ACWork* ac, unit::BTLUNIT* party) {
    if (ac->m_GenkiStep != SAC_GENKI_STEP_NONE) {
        if (ac->m_GenkiStep != SAC_GENKI_STEP_END) {
            if (std::strcmp(genki->m_HealIcons[1]->getAnimeName(3), "AC_SpSkill1_6_HealIcon_In") != 0) {
                genki->m_HealIcons[1]->changeAnime("AC_SpSkill1_6_HealIcon_In", 3, 0, 0.0f);
            }
            if (std::strcmp(genki->m_HealIcons[0]->getAnimeName(3), "AC_SpSkill1_6_HealIcon_In") != 0) {
                genki->m_HealIcons[0]->changeAnime("AC_SpSkill1_6_HealIcon_In", 3, 0, 0.0f);
            }
        }
        genki->m_HealIcons[1]->show();
        genki->m_HealIcons[0]->show();
        genki->m_HealIcons[1]->setText("AC_SpSkill1_6_Heal", static_cast<s32>(ac->m_GenkiFpDisp), genki->m_FpText,
                                       0x100, "Txt_HealNum", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        genki->m_HealIcons[1]->setText("AC_SpSkill1_6_Heal", static_cast<s32>(ac->m_GenkiFpDisp), genki->m_FpText,
                                       0x100, "Txt_HealNum_Sdw", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        genki->m_HealIcons[0]->setText("AC_SpSkill1_6_Heal", static_cast<s32>(ac->m_GenkiHpDisp), genki->m_HpText,
                                       0x100, "Txt_HealNum", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        genki->m_HealIcons[0]->setText("AC_SpSkill1_6_Heal", static_cast<s32>(ac->m_GenkiHpDisp), genki->m_HpText,
                                       0x100, "Txt_HealNum_Sdw", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        if (genki->m_HasParty) {
            if (ac->m_GenkiStep != SAC_GENKI_STEP_END &&
                std::strcmp(genki->m_HealIcons[2]->getAnimeName(3), "AC_SpSkill1_6_HealIcon_In") != 0) {
                genki->m_HealIcons[2]->changeAnime("AC_SpSkill1_6_HealIcon_In", 3, 0, 0.0f);
            }
            f32 frame = 0.0f;
            if (party->m_Kind == "UNITKIND_PARTY_CHRISTINE") {
                frame = 1.0f;
            } else if (party->m_Kind == "UNITKIND_PARTY_NOKOTAROU") {
                frame = 2.0f;
            } else if (party->m_Kind == "UNITKIND_PARTY_CLAUDA") {
                frame = 3.0f;
            } else if (party->m_Kind == "UNITKIND_PARTY_YOSHI") {
                // Green, red, blue, orange, pink, black, white.
                switch (pouch::g_PouchData->party[pouch::PARTY_YOSHI].color) {
                case pouch::PARTY_COLOR_GREEN:
                    frame = 4.0f;
                    break;
                case pouch::PARTY_COLOR_RED:
                    frame = 9.0f;
                    break;
                case pouch::PARTY_COLOR_BLUE:
                    frame = 10.0f;
                    break;
                case pouch::PARTY_COLOR_ORANGE:
                    frame = 6.0f;
                    break;
                case pouch::PARTY_COLOR_PINK:
                    frame = 5.0f;
                    break;
                case pouch::PARTY_COLOR_BLACK:
                    frame = 7.0f;
                    break;
                case pouch::PARTY_COLOR_WHITE:
                    frame = 8.0f;
                    break;
                default:
                    frame = 9.0f;
                    break;
                }
            } else if (party->m_Kind == "UNITKIND_PARTY_VIVIAN") {
                frame = 11.0f;
            } else if (party->m_Kind == "UNITKIND_PARTY_BARREL") {
                frame = 12.0f;
            } else if (party->m_Kind == "UNITKIND_PARTY_CHUCHURINA") {
                frame = 13.0f;
            }
            genki->m_HealIcons[2]->setAnimeFrame(frame, 0);
            genki->m_HealIcons[2]->show();
            genki->m_HealIcons[2]->setText("AC_SpSkill1_6_Heal", static_cast<s32>(ac->m_GenkiPhpDisp),
                                           genki->m_PhpText, 0x100, "Txt_HealNum", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER,
                                           1.0f);
            genki->m_HealIcons[2]->setText("AC_SpSkill1_6_Heal", static_cast<s32>(ac->m_GenkiPhpDisp),
                                           genki->m_PhpText, 0x100, "Txt_HealNum_Sdw",
                                           TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        }
    } else {
        genki->m_HealIcons[1]->hide();
        genki->m_HealIcons[0]->hide();
        genki->m_HealIcons[2]->hide();
    }
}

/**
 * Draws the recovery totals, each falling item (heart, partner's face, flower or poison mushroom), the arrow
 * Mario aims with and the stick.
 */
void UIGenki::draw() {
    if (m_State == GENKI_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        unit::BTLUNIT* party = FindGenkiParty();
        DrawHealIcons(this, ac, party);
        // Not initialised: a type or Yoshi colour without a frame would keep the previous target's.
        u16 frame;
        for (s32 i = 0; i < TARGET_MAX; i++) {
            const SacGenkiObject& obj = ac->m_GenkiObjects[i];
            UILayer*& icon = m_Targets[i].m_Icon;
            if (obj.m_State == SAC_GENKI_OBJECT_FALL) {
                bool big = false;
                switch (obj.m_Type) {
                case SAC_GENKI_KIND_MARIO_HEART:
                case SAC_GENKI_KIND_MARIO_HEART_LARGE:
                    big = obj.m_Type == SAC_GENKI_KIND_MARIO_HEART_LARGE;
                    frame = 0;
                    break;
                case SAC_GENKI_KIND_PARTY_HEART:
                case SAC_GENKI_KIND_PARTY_HEART_LARGE:
                    if (party->m_Kind == "UNITKIND_PARTY_CHRISTINE") {
                        frame = 1;
                    } else if (party->m_Kind == "UNITKIND_PARTY_NOKOTAROU") {
                        frame = 2;
                    } else if (party->m_Kind == "UNITKIND_PARTY_CLAUDA") {
                        frame = 3;
                    } else if (party->m_Kind == "UNITKIND_PARTY_YOSHI") {
                        switch (pouch::g_PouchData->party[pouch::PARTY_YOSHI].color) {
                        case pouch::PARTY_COLOR_GREEN:
                            frame = 4;
                            break;
                        case pouch::PARTY_COLOR_RED:
                            frame = 9;
                            break;
                        case pouch::PARTY_COLOR_BLUE:
                            frame = 10;
                            break;
                        case pouch::PARTY_COLOR_ORANGE:
                            frame = 6;
                            break;
                        case pouch::PARTY_COLOR_PINK:
                            frame = 5;
                            break;
                        case pouch::PARTY_COLOR_BLACK:
                            frame = 7;
                            break;
                        case pouch::PARTY_COLOR_WHITE:
                            frame = 8;
                            break;
                        }
                    } else if (party->m_Kind == "UNITKIND_PARTY_VIVIAN") {
                        frame = 11;
                    } else if (party->m_Kind == "UNITKIND_PARTY_BARREL") {
                        frame = 12;
                    } else if (party->m_Kind == "UNITKIND_PARTY_CHUCHURINA") {
                        frame = 13;
                    } else {
                        frame = 0;
                    }
                    big = obj.m_Type == SAC_GENKI_KIND_PARTY_HEART_LARGE;
                    break;
                case SAC_GENKI_KIND_FLOWER:
                case SAC_GENKI_KIND_FLOWER_LARGE:
                    big = obj.m_Type == SAC_GENKI_KIND_FLOWER_LARGE;
                    frame = 14;
                    break;
                case SAC_GENKI_KIND_POISON:
                    frame = 15;
                    break;
                }
                icon->changeAnime("AC_SpSkill1_6_TargetIcon_Type", 0, 0, 0.0f);
                icon->deleteAnime(1);
                if (big) {
                    icon->changeAnime("AC_SpSkill1_6_TargetIcon_Big", 1, 0, 0.0f);
                }
                icon->setAnimeFrame(static_cast<f32>(frame), 0);
                icon->m_Position = math::Vec3(obj.m_Pos.get_x() * g_DispScale, obj.m_Pos.get_y() * g_DispScale,
                                              g_DispScale * obj.m_Pos.get_z());
                icon->m_Scale = math::Vec3(0.025f, 0.025f, 1.0f);
                icon->show();
            } else {
                icon->hide();
            }
        }
        if ((ac->m_GenkiPhase & ~1u) == SAC_GENKI_ARROW_UP && ac->m_GenkiMarioState != SAC_GENKI_MARIO_POISON) {
            m_Arrow->show();
            m_Arrow->setLocatorRotate("Export", 0.0f, 0.0f, ac->m_GenkiArrowAngle);
        } else {
            m_Arrow->hide();
        }
        if ((ac->m_GenkiPhase & ~1u) == SAC_GENKI_ARROW_UP) {
            m_Base->showLocator("Stick_Base");
            m_Stick->show();
        } else {
            m_Base->hideLocator("Stick_Base");
            m_Stick->hide();
        }
        if (ac->m_GenkiMode == sac::GENKI_TYPE_GenkiGenki) {
            if (static_cast<u32>(ac->m_GenkiMarioState - SAC_GENKI_MARIO_POISON_START) < 2) {
                m_Stick->changeAnime("AC_Parts_Stick_Default", 0, 0, 0.0f);
                m_Stick->changeAnime("AC_Parts_Stick_Dark", 2, 0, 0.0f);
            } else {
                m_Stick->changeAnime("AC_Parts_Stick_Left_Repeat", 0, 0, 0.0f);
                if (!(m_StickTime > 0.0f)) {
                    m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
                } else {
                    m_Stick->changeAnime("AC_Parts_Stick_Glow", 2, 0, 0.0f);
                }
            }
        } else {
            if (ac->m_GenkiMarioState == SAC_GENKI_MARIO_AIM) {
                m_Stick->changeAnime("AC_Parts_Stick_Left", 0, 0, 0.0f);
                m_Stick->changeAnime("AC_Parts_Stick_Glow", 2, 0, 0.0f);
            }
            if (static_cast<u32>(ac->m_GenkiMarioState - SAC_GENKI_MARIO_POISON_START) < 2) {
                m_Stick->changeAnime("AC_Parts_Stick_Default", 0, 0, 0.0f);
                m_Stick->changeAnime("AC_Parts_Stick_Dark", 2, 0, 0.0f);
            } else {
                if (m_StartTime <= 0.0f) {
                    m_Stick->changeAnime("AC_Parts_Stick_Left", 0, 0, 0.0f);
                } else {
                    m_Stick->changeAnime("AC_Parts_Stick_Default", 0, 0, 0.0f);
                }
                if (!(m_StickTime > 0.0f)) {
                    m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
                } else {
                    m_Stick->changeAnime("AC_Parts_Stick_Glow", 2, 0, 0.0f);
                }
            }
        }
    }
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIGenki::show() {}

/** Hides the display. */
void UIGenki::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    for (s32 i = 0; i < TARGET_MAX; i++) {
        m_Targets[i].m_Icon->hide();
    }
    m_Arrow->hide();
    m_Stick->hide();
}

/** Opens the display at the start of the game. */
void UIGenki::open() {
    unit::BTLUNIT* party = FindGenkiParty();
    unit::BTLUNIT* mario = FindGenkiMario();
    // The partner's icon shows unless it is gone or knocked out.
    m_HasParty = true;
    if (party == nullptr) {
        m_HasParty = false;
    } else {
        s32 turn;
        s32 power;
        party->getStatus(STATUS_DEAD, &turn, &power);
        if (turn != 0) {
            m_HasParty = false;
        }
    }
    m_Position = math::Vec3();
    m_Base->m_Position = math::Vec3();
    m_Base->show();
    // FAKE: a second view of this object that has m_HealIcons as three members of their own: the original loads each
    // icon again between the setFollow calls.
    struct Split {
        u8 pad_0[sizeof(UIBase)];
        UILayer* m_Base;
        UILayer* m_Arrow;
        UILayer* m_HpIcon;
        UILayer* m_FpIcon;
        UILayer* m_PhpIcon;
        UILayer* m_Stick;
        f32 m_StickTime;
        f32 m_StartTime;
        bool m_StickPushed;
        u8 pad_229[0xa10 - 0x229];
        bool m_HasParty;
        u8 pad_a11[0xa14 - 0xa11];
        s32 m_State;
    };
    Split* s = reinterpret_cast<Split*>(this);
    // FAKE: an empty asm: the compiler forgets that `s` is `this`.
    FAKE_VALUE(s);
    if (!s->m_HasParty) {
        s->m_Base->changeAnime("AC_SpSkill1_6_Layout_1chara", 0, 0, 0.0f);
        s->m_Base->setFollow("Lct_FP", s->m_FpIcon, false);
        s->m_Base->setFollow("Lct_HP_3", s->m_HpIcon, false);
        s->m_FpIcon->show();
        // FAKE: m_HpIcon in a variable of its own, so that only the last show call is shared.
        UILayer* icon0 = s->m_HpIcon;
        FAKE_VALUE(icon0);
        icon0->show();
    } else {
        s->m_Base->changeAnime("AC_SpSkill1_6_Layout_2chara", 0, 0, 0.0f);
        s->m_Base->setFollow("Lct_FP", s->m_FpIcon, false);
        // The one standing further left takes the first place.
        UILayer** second;
        if (mario->m_Position.get_x() >= party->m_Position.get_x()) {
            s->m_Base->setFollow("Lct_HP_1", s->m_HpIcon, false);
            second = &s->m_PhpIcon;
        } else {
            s->m_Base->setFollow("Lct_HP_1", s->m_PhpIcon, false);
            second = &s->m_HpIcon;
        }
        s->m_Base->setFollow("Lct_HP_2", *second, false);
        s->m_FpIcon->show();
        s->m_HpIcon->show();
        s->m_PhpIcon->show();
    }
    s->m_Base->setFollow("Lct_Arrow", s->m_Arrow, false);
    s->m_Base->setFollow("Lct_Stick", s->m_Stick, false);
    s->m_Stick->changeAnime("AC_Parts_Stick_Default", 0, 0, 0.0f);
    s->m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
    s->m_StickPushed = false;
    s->m_State = GENKI_STATE_SHOWN;
    s->m_StickTime = 0.0f;
    s->m_StartTime = 30.0f;
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIGenki::setup() {
    if (!m_Base->isReady()) {
        return;
    }
    for (s32 i = 0; i < TARGET_MAX; i++) {
        if (!m_Targets[i].m_Icon->isReady()) {
            return;
        }
    }
    if (m_Arrow->isReady() && m_HealIcons[0]->isReady() && m_HealIcons[1]->isReady() &&
        m_HealIcons[2]->isReady() && m_Stick->isReady()) {
        m_Base->createLocator("Lct_FP");
        m_Base->createLocator("Lct_HP_1");
        m_Base->createLocator("Lct_HP_2");
        m_Base->createLocator("Lct_HP_3");
        m_Base->createLocator("Lct_Arrow");
        m_Base->createLocator("Lct_Stick");
        m_Base->createLocator("Stick_Base");
        m_Arrow->createLocator("Export");
        m_Arrow->enableLocator("Export");
        m_Base->hide();
// Kept (possibly original): the loop stays rolled, as in the original.
#pragma clang loop unroll(disable)
        for (s32 i = 0; i < TARGET_MAX; i++) {
            m_Targets[i].m_Icon->hide();
            m_Targets[i].m_Icon->changeAnime("AC_SpSkill1_6_TargetIcon_Type", 0, 0, 0.0f);
            m_Targets[i].m_Icon->setAnimeFrame(0.0f, 0);
            m_Targets[i].m_Icon->setAnimeSpeed(0.0f, 0);
        }
        m_Arrow->hide();
        m_HealIcons[0]->hide();
        m_HealIcons[1]->hide();
        m_HealIcons[2]->hide();
        m_Stick->hide();
        m_HealIcons[0]->changeAnime("AC_SpSkill1_6_HealIcon_Type_HP", 0, 0, 0.0f);
        m_HealIcons[0]->setAnimeFrame(0.0f, 0);
        m_HealIcons[0]->setAnimeSpeed(0.0f, 0);
        m_HealIcons[2]->changeAnime("AC_SpSkill1_6_HealIcon_Type_HP", 0, 0, 0.0f);
        m_HealIcons[2]->setAnimeFrame(0.0f, 0);
        m_HealIcons[2]->setAnimeSpeed(0.0f, 0);
        m_HealIcons[1]->changeAnime("AC_SpSkill1_6_HealIcon_Type_FP", 0, 0, 0.0f);
        m_HealIcons[1]->setAnimeFrame(1.0f, 0);
        m_HealIcons[1]->setAnimeSpeed(0.0f, 0);
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIGenki::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
