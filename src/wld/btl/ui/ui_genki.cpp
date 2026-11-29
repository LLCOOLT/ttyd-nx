// The display of Sweet Treat (Genki Genki): the healing icons of Mario, his partner and the FP,
// the targets and the stick.

#include "wld/btl/ui/ui_genki.h"

#include <cstring>

#include "pouch/pouch.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

// The partner's unit (the first that is not a stand-in), or null.
static inline unit::BTLUNIT* FindGenkiParty() {
    for (s32 i = 0; i < 64; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && !(unit->m_UnitFlags & unit::UNITFLAG_NoPartyCharactor) &&
            unit->m_KindId == unit::KIND_ID_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
            return unit;
        }
    }
    return nullptr;
}

// Mario's unit, or null.
static inline unit::BTLUNIT* FindGenkiMario() {
    for (s32 i = 0; i < 64; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && unit->m_KindId == unit::KIND_ID_MARIO && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
            return unit;
        }
    }
    return nullptr;
}

// Makes a layer of the display and adds it to the children.
static inline UILayer* NewGenkiLayer(UIBase* parent, Manager* manager) {
    UILayer* layer = new UILayer(manager);
    parent->addChild(layer);
    return layer;
}

// 0x71007f1f9c
UIGenki::~UIGenki() {}

// 0x71007f1fe4
void UIGenki::entry() {
    m_State = GENKI_STATE_NONE;
    m_Base = NewGenkiLayer(this, m_Manager);
    m_Base->load("base", "ui/battle", "AC_SpSkill1_6_Layout");
    for (s32 i = 0; i < TARGET_MAX; i++) {
        m_Targets[i].m_Icon = NewGenkiLayer(this, m_Manager);
        m_Targets[i].m_Icon->loadModel("icon", "ui/battle", "AC_SpSkill1_6_TargetIcon");
    }
    m_Arrow = NewGenkiLayer(this, m_Manager);
    m_Arrow->load("base", "ui/battle", "AC_SpSkill1_6_Arrow");
    m_HealIcons[0] = NewGenkiLayer(this, m_Manager);
    m_HealIcons[0]->load("hp", "ui/battle", "AC_SpSkill1_6_HealIcon");
    m_HealIcons[1] = NewGenkiLayer(this, m_Manager);
    m_HealIcons[1]->load("fp", "ui/battle", "AC_SpSkill1_6_HealIcon");
    m_HealIcons[2] = NewGenkiLayer(this, m_Manager);
    m_HealIcons[2]->load("php", "ui/battle", "AC_SpSkill1_6_HealIcon");
    m_Stick = NewGenkiLayer(this, m_Manager);
    m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    if (!m_Entried) {
        m_Entried = true;
    }
}

// 0x71007f3394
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

// 0x71007f3488
void UIGenki::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == GENKI_STATE_END) {
        // Closed once the icons have gone out.
        if (m_HealIcons[0]->isAnimeLooped(3) && m_HealIcons[1]->isAnimeLooped(3) &&
            (!m_HasParty || m_HealIcons[2]->isAnimeLooped(3))) {
            hide();
            m_State = GENKI_STATE_CLOSED;
            if (isDeleteRequested()) {
                release();
            }
        }
    } else if (m_State == GENKI_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        if ((ac->m_GenkiPhase & ~1u) != 2) {
            return;
        }
        f32 step = pouch::g_PouchData->fieldTimeStep;
        f32 time = m_StickTime - step;
        if (time <= 0.0f) {
            time = 0.0f;
        }
        m_StickTime = time;
        if (ac->m_GenkiMode == 0) {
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
            m_StartTime -= step;
            if (g_BtlPads[0].m_Hold[0] & BTLPAD_STICK_LEFT) {
                m_StickTime = 12.0f;
                m_StartTime = 0.0f;
            } else {
                m_StickTime = 0.0f;
            }
        }
    }
}

// 0x71007f3630
void UIGenki::draw() {
    if (m_State == GENKI_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        unit::BTLUNIT* party = FindGenkiParty();
        UILayer* hp = m_HealIcons[0];
        UILayer* fp = m_HealIcons[1];
        UILayer* php = m_HealIcons[2];
        if (ac->m_GenkiStep == 0) {
            fp->hide();
            hp->hide();
            php->hide();
        } else {
            if (ac->m_GenkiStep != 3) {
                if (std::strcmp(fp->getAnimeName(3), "AC_SpSkill1_6_HealIcon_In") != 0) {
                    fp->changeAnime("AC_SpSkill1_6_HealIcon_In", 3, 0, 0.0f);
                }
                if (std::strcmp(hp->getAnimeName(3), "AC_SpSkill1_6_HealIcon_In") != 0) {
                    hp->changeAnime("AC_SpSkill1_6_HealIcon_In", 3, 0, 0.0f);
                }
            }
            fp->show();
            hp->show();
            fp->setText("AC_SpSkill1_6_Heal", static_cast<s32>(ac->m_GenkiFpDisp), m_FpText, 0x100,
                        "Txt_HealNum", 0x10004, 1.0f);
            fp->setText("AC_SpSkill1_6_Heal", static_cast<s32>(ac->m_GenkiFpDisp), m_FpText, 0x100,
                        "Txt_HealNum_Sdw", 0x10004, 1.0f);
            hp->setText("AC_SpSkill1_6_Heal", static_cast<s32>(ac->m_GenkiHpDisp), m_HpText, 0x100,
                        "Txt_HealNum", 0x10004, 1.0f);
            hp->setText("AC_SpSkill1_6_Heal", static_cast<s32>(ac->m_GenkiHpDisp), m_HpText, 0x100,
                        "Txt_HealNum_Sdw", 0x10004, 1.0f);
            if (m_HasParty) {
                if (ac->m_GenkiStep != 3 &&
                    std::strcmp(php->getAnimeName(3), "AC_SpSkill1_6_HealIcon_In") != 0) {
                    php->changeAnime("AC_SpSkill1_6_HealIcon_In", 3, 0, 0.0f);
                }
                // TODO: the partner's icon frame by its kind (Goombella 1, Koops 2, Flurrie 3,
                // Yoshi by his colour from the table at 0x7100d35280 or 9, Vivian 11, Bobbery and
                // Ms. Mowz after them), set with setAnimeFrame; then its number from
                // m_GenkiPhpDisp into m_PhpText ("Txt_HealNum", "Txt_HealNum_Sdw").
                (void)party;
                php->show();
                php->setText("AC_SpSkill1_6_Heal", static_cast<s32>(ac->m_GenkiPhpDisp), m_PhpText, 0x100,
                             "Txt_HealNum", 0x10004, 1.0f);
                php->setText("AC_SpSkill1_6_Heal", static_cast<s32>(ac->m_GenkiPhpDisp), m_PhpText, 0x100,
                             "Txt_HealNum_Sdw", 0x10004, 1.0f);
            }
        }
        // TODO: the rest of main's draw (about 2 KB): the targets ("AC_SpSkill1_6_TargetIcon_Type",
        // "AC_SpSkill1_6_TargetIcon_Big", placed at their stars through the "Export" locator),
        // the arrow at "Stick_Base", and the stick's animations by m_StickTime and the game's
        // phase ("AC_Parts_Stick_Left_Repeat", "_Left", "_Default", "_Dark", "_Glow",
        // "_Glow_Off").
    }
    UIBase::draw();
}

// 0x71007f423c
void UIGenki::show() {}

// 0x71007f4240
void UIGenki::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    for (s32 i = 0; i < TARGET_MAX; i++) {
        m_Targets[i].m_Icon->hide();
    }
    m_Arrow->hide();
    m_Stick->hide();
}

// 0x71007f4334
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
    if (!m_HasParty) {
        m_Base->changeAnime("AC_SpSkill1_6_Layout_1chara", 0, 0, 0.0f);
        m_Base->setFollow("Lct_FP", m_HealIcons[1], false);
        m_Base->setFollow("Lct_HP_3", m_HealIcons[0], false);
        m_HealIcons[1]->show();
        m_HealIcons[0]->show();
    } else {
        m_Base->changeAnime("AC_SpSkill1_6_Layout_2chara", 0, 0, 0.0f);
        m_Base->setFollow("Lct_FP", m_HealIcons[1], false);
        // The one standing further left takes the first place.
        UILayer* second;
        if (party->m_Position.get_x() <= mario->m_Position.get_x()) {
            m_Base->setFollow("Lct_HP_1", m_HealIcons[0], false);
            second = m_HealIcons[2];
        } else {
            m_Base->setFollow("Lct_HP_1", m_HealIcons[2], false);
            second = m_HealIcons[0];
        }
        m_Base->setFollow("Lct_HP_2", second, false);
        m_HealIcons[1]->show();
        m_HealIcons[0]->show();
        m_HealIcons[2]->show();
    }
    m_Base->setFollow("Lct_Arrow", m_Arrow, false);
    m_Base->setFollow("Lct_Stick", m_Stick, false);
    m_Stick->changeAnime("AC_Parts_Stick_Default", 0, 0, 0.0f);
    m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
    m_StickPushed = false;
    m_State = GENKI_STATE_SHOWN;
    m_StickTime = 0.0f;
    m_StartTime = 30.0f;
}

// 0x71007f45ec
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
        for (s32 i = 0; i < TARGET_MAX; i++) {
            UILayer* icon = m_Targets[i].m_Icon;
            icon->hide();
            icon->changeAnime("AC_SpSkill1_6_TargetIcon_Type", 0, 0, 0.0f);
            icon->setAnimeFrame(0.0f, 0);
            icon->setAnimeSpeed(0.0f, 0);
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

// 0x71007f4a08
const UIType* UIGenki::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
