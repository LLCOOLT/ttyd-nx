// The names of the targets, the fingers over them and the chosen command.

#include <cstring>
#include <string>

#include "fs/gfx_file.h"
#include "gfx/cam/viewproj.h"
#include "nn/gfx/gfx_Texture.h"
#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/command.h"
#include "wld/btl/command/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/target.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/parts.h"
#include "wld/manager.h"
#include "wld/gfx_obj.h"

namespace ui {
namespace hud {
/** The index of the icon called `name` in the HUD's icon archive. */
s32 IconGetIndex(const char* name, bool is3d);
}  // namespace hud
}  // namespace ui

namespace wld {
namespace btl {
namespace ui {

/** The battle's icon textures (defined in src/wld/btl/ui/ui_model.cpp). */
extern fs::BntxFile* g_BattleIconFile;

UIEnemyName::UIEnemyName(Manager* manager) : UIBase(manager), m_Names{} {}

UIEnemyName::~UIEnemyName() {}

/** Loads the name plates and cursors. */
void UIEnemyName::entry() {
    m_State = ENEMY_NAME_STATE_NONE;
    createLayouts();
    UIBase::entry();
}

/** Creates and loads the layouts. */
void UIEnemyName::createLayouts() {
    m_Layout = new UILayer(m_Manager);
    addChild(m_Layout);
    m_Layout->load("Command_Layout", "ui/battle", "Command_Layout");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("Btn_Sub", "ui/battle", "Btn_Sub");
    // Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        m_Names[i].m_Layer = new UILayer(m_Manager);
        addChild(m_Names[i].m_Layer);
        m_Names[i].m_Layer->load("base", "ui/battle", "TargetName");
    }
    // Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        m_Cursors[i].m_Layer = new UILayer(m_Manager);
        addChild(m_Cursors[i].m_Layer);
        m_Cursors[i].m_Layer->load("base", "ui/cmn", "Cursor_Finger1");
    }
}

/** Frees the name plates and cursors. */
void UIEnemyName::release() {
    UIBase::release();
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        m_Names[i].m_Layer = nullptr;
    }
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        m_Cursors[i].m_Layer = nullptr;
    }
    m_Layout = nullptr;
    m_Button = nullptr;
}

/**
 * Brings in the chosen command once the command list has gone, and hides everything when the closing
 * animation is over.
 */
void UIEnemyName::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == ENEMY_NAME_STATE_SHOWN) {
        if (!g_BattleWork->m_UIManager->getUI<UICommandList>()->isShow()) {
            m_Layout->changeAnime("Command_Layout_SelectSkill_In", 0, 0, 0.0f);
            m_Layout->show();
            m_Button->show();
        }
    } else if (m_State == ENEMY_NAME_STATE_END) {
        if (m_Layout->isAnimeLooped(0)) {
            hide();
            m_State = ENEMY_NAME_STATE_NONE;
        }
    }
}

/**
 * The cursor of the menu the command chosen came from, by CommandWork::m_ActKind; null for the kinds without
 * one.
 */
static CommandCursor* GetActCursor(CommandWork* command, s32 kind, unit::BTLUNIT* actor) {
    switch (kind) {
    case ACTKIND_SELECT_ACT_CLASS:
        if (actor->m_KindId == UNITKIND_MARIO) {
            return &command->m_MarioActClass;
        }
        return &command->m_PartyActClass;
    case btl::command::ACTCLASS_JUMP:
        return &command->m_JumpCursor;
    case btl::command::ACTCLASS_HAMMER:
        return &command->m_HammerCursor;
    case btl::command::ACTCLASS_ITEM:
        return &command->m_ItemCursor;
    case btl::command::ACTCLASS_MULTI_ITEM:
        return &command->m_MultiItemCursor;
    case btl::command::ACTCLASS_SUPER_ACTION:
        return &command->m_SuperActionCursor;
    case btl::command::ACTCLASS_OPERATION:
        if (actor->m_KindId == UNITKIND_MARIO) {
            return &command->m_MarioOperation;
        }
        return &command->m_PartyOperation;
    case btl::command::ACTCLASS_PARTY_TECH:
        return &command->m_PartyTechCursor;
    case btl::command::ACTCLASS_CHANGE_PARTY:
        return &command->m_ChangePartyCursor;
    case ACTKIND_SPECIAL:
        return &command->m_SpecialCursor;
    default:
        return nullptr;
    }
}

/** The screen position of the world position `world`, zero when it is behind the camera. */
static math::Vec3 GetScreenPos(const math::Vec3& world) {
    math::Vec3 screen(0.0f, 0.0f, 0.0f);
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        pos = math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
    }
    return math::Vec3(pos.get_x(), pos.get_y(), 50.0f);
}

/** The name shown for `unit`'s part `parts`: the Yoshi's own name for him. */
static const char* GetTargetName(unit::BTLUNIT* unit, unit::UNITPARTS* parts) {
    if (unit->m_Kind == "UNITKIND_PARTY_YOSHI") {
        return pouch::g_PouchData->getYoshiName();
    }
    return parts->m_Name;
}

/**
 * Draws the choice of a target: the finger over each target (or over the chosen one), the names with their
 * number, and the chosen command.
 */
void UIEnemyName::draw() {
    if (m_State == ENEMY_NAME_STATE_SHOWN) {
        CommandWork* command = g_BattleWork->m_Command;
        s32 kind = command->m_ActKind;
        unit::BTLUNIT* actor = g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId);
        CommandCursor* cursor = GetActCursor(command, kind, actor);
        if (cursor != nullptr) {
            WeaponTargetWork& targets = g_WeaponTargetWork;
            s32 num = 0;
            if (!(command->m_Weapons[cursor->m_Index].m_Weapon->m_TargetFlags & data::WEAPON_TARGET_FLAG_SINGLE)) {
                // Every target gets a cursor; the names of targets of the same kind are counted.
                // FAKE: this test repeats the loop's own; its branch weight gives the loop the original's code.
                if (__builtin_expect_with_probability(targets.m_TargetCount > 0, 1, 0.645)) {
                    for (s32 i = 0; i < targets.m_TargetCount; i++) {
                        const WeaponTarget& target = targets.m_Targets[targets.m_Order[i]];
                        unit::BTLUNIT* unit = g_BattleWork->m_Units[static_cast<u32>(target.m_UnitId)];
                        unit::UNITPARTS* parts = unit->getParts(target.m_PartsId);
                        m_Cursors[i].m_Layer->m_Position = GetScreenPos(math::Vec3(target.m_Position) * g_DispScale);
                        if (!m_Cursors[i].m_Layer->isShow()) {
                            if ((unit->m_Attribute & unit::UNITATTR_Ceil)) {
                                m_Cursors[i].m_Layer->changeAnime("Cursor_Finger3_Loop", 0, 1, 0.0f);
                            } else {
                                m_Cursors[i].m_Layer->changeAnime("Cursor_Finger2_Loop", 0, 1, 0.0f);
                            }
                        }
                        m_Cursors[i].m_Layer->show();
                        const char* name = GetTargetName(unit, parts);
                        bool found = false;
                        for (s32 j = 0; j < num; j++) {
                            if (m_Names[j].m_Name == name) {
                                m_Names[j].m_Count++;
                                found = true;
                                break;
                            }
                        }
                        if (found) {
                            continue;
                        }
                        Name& entry = m_Names[num++];
                        entry.m_Name = name;
                        entry.m_Count = 1;
                        if (unit->m_Belong == unit::BTL_BELONG_MONSTER) {
                            entry.m_IsEnemy = true;
                        } else if (unit->m_Belong == unit::BTL_BELONG_PLAYER) {
                            entry.m_IsEnemy = false;
                        }
                    }
                }
            } else {
                // One target at a time: the cursor starts on the first one that is not a corpse.
                if (m_FirstSelect) {
                    m_FirstSelect = false;
                    s32 start = targets.m_Current;
                    while (g_BattleWork->getUnit(targets.m_Targets[targets.m_Order[targets.m_Current]].m_UnitId)
                               ->m_Attribute &
                           unit::UNITATTR_Corpse) {
                        targets.m_Current++;
                        if (targets.m_Current >= targets.m_TargetCount) {
                            targets.m_Current = start;
                            break;
                        }
                    }
                }
                const WeaponTarget& target = targets.m_Targets[targets.m_Order[targets.m_Current]];
                unit::BTLUNIT* unit = g_BattleWork->m_Units[static_cast<u32>(target.m_UnitId)];
                unit::UNITPARTS* parts = unit->getParts(target.m_PartsId);
                m_Cursors[0].m_Layer->m_Position = GetScreenPos(math::Vec3(target.m_Position) * g_DispScale);
                if ((unit->m_Attribute & unit::UNITATTR_Ceil)) {
                    m_Cursors[0].m_Layer->changeAnime("Cursor_Finger3_Loop", 0, 0, 0.0f);
                } else {
                    m_Cursors[0].m_Layer->changeAnime("Cursor_Finger2_Loop", 0, 0, 0.0f);
                }
                m_Cursors[0].m_Layer->show();
                m_Names[0].m_Name = GetTargetName(unit, parts);
                m_Names[0].m_Count = 1;
                num = 1;
                if (unit->m_Belong == unit::BTL_BELONG_MONSTER) {
                    m_Names[0].m_IsEnemy = true;
                } else if (unit->m_Belong == unit::BTL_BELONG_PLAYER) {
                    m_Names[0].m_IsEnemy = false;
                }
            }

            // The camera goes back to its default mode.
            g_BattleWork->m_Camera->setMode(0, 0);

            // The name plates go down from Lct_TargetName_1 by the distance to Lct_TargetName_2.
            math::Vec3 first = m_Layout->getLocatorWorldPos("Lct_TargetName_1");
            math::Vec3 second = m_Layout->getLocatorWorldPos("Lct_TargetName_2");
            f32 step = first.get_y() - second.get_y();
            if (step != 0.0f) {
                for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
                    Name& plate = m_Names[i];
                    if (i >= num) {
                        plate.m_Layer->hide();
                        continue;
                    }
                    math::Vec3 pos;
                    pos.set_x(first.get_x());
                    pos.set_y(first.get_y() - step * static_cast<f32>(i));
                    plate.m_Layer->show();
                    pos.set_z(70.0f);
                    plate.m_Layer->m_Position.Set(pos.get_x(), pos.get_y(), pos.get_z());
                    if (plate.m_Count < 2) {
                        plate.m_Layer->setText("Battle_TargetName", plate.m_Name, plate.m_Text, 0x100,
                                               "Txt_TargetName", TEXT_FLAG_BLACK | TEXT_FLAG_CENTER, 1.0f);
                    } else {
                        plate.m_Layer->setText("Battle_TargetName_Multiple", plate.m_Name, plate.m_Count, plate.m_Text,
                                               0x100, "Txt_TargetName", TEXT_FLAG_BLACK | TEXT_FLAG_CENTER, 1.0f);
                    }
                    if (plate.m_IsEnemy) {
                        plate.m_Layer->changeAnime("TargetName_Type_Enemy", 0, 0, 0.0f);
                    } else {
                        plate.m_Layer->changeAnime("TargetName_Type_Party", 0, 0, 0.0f);
                    }
                }
            } else {
                for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
                    m_Names[i].m_Layer->hide();
                }
            }

            // The button shows the command chosen and its cost.
            UICommandList* list = g_BattleWork->m_UIManager->getUI<UICommandList>();
            const char* skill = list->m_SelectName.c_str();
            const char* icon = g_BattleWork->m_UIManager->getUI<UICommandList>()->m_SelectIcon.c_str();
            s32 costType = g_BattleWork->m_UIManager->getUI<UICommandList>()->m_SelectCostType;
            s32 cost = g_BattleWork->m_UIManager->getUI<UICommandList>()->m_SelectCost;
            nn::gfx::ResTextureFile* file = nn::gfx::ResTextureFile::ResCast(g_BattleIconFile->getData());
            if (file != nullptr) {
                s32 index = ::ui::hud::IconGetIndex(icon, false);
                m_Button->changeMaterialTexture("Mt_Icon", file, file->GetResTexture(index < 0 ? 0 : index)->GetName());
            }
            m_Button->setText("Battle_Btn_Sub_Skill", skill, m_SkillText[0], 0x100, "Txt_Skill",
                              TEXT_FLAG_BLACK | TEXT_FLAG_LEFT, 1.0f);
            m_Button->setText("Battle_Btn_Sub_Skill", skill, m_SkillText[1], 0x100, "Txt_Skill_Shadow",
                              TEXT_FLAG_BLACK | TEXT_FLAG_LEFT, 1.0f);
            m_Button->setText("Battle_Btn_Sub_Skill", skill, m_SkillText[2], 0x100, "Txt_Skill_Disable",
                              TEXT_FLAG_BLACK | TEXT_FLAG_LEFT, 1.0f);
            // The action command master mode shows the cost as nothing.
            auto setNull = [&](const char* label) {
                m_Button->setText(label, "Txt_Point", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                m_Button->setText(label, "Txt_Point_Shadow", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                m_Button->setText(label, "Txt_Point_Disable", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                m_Button->setText(label, "Txt_Point_Select", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
            };
            auto setCost = [&](const char* label) {
                m_Button->setText(label, cost, m_PointText[0], 0x100, "Txt_Point", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT,
                                  1.0f);
                m_Button->setText(label, cost, m_PointText[1], 0x100, "Txt_Point_Shadow",
                                  TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                m_Button->setText(label, cost, m_PointText[3], 0x100, "Txt_Point_Disable",
                                  TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                m_Button->setText(label, cost, m_PointText[2], 0x100, "Txt_Point_Select",
                                  TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
            };
            if (costType == COMMAND_COST_TYPE_STAR_POWER) {
                if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
                    setNull("Battle_Btn_Sub_Point02_Null");
                } else {
                    setCost("Battle_Btn_Sub_Point02");
                }
            } else if (costType == COMMAND_COST_TYPE_FP) {
                if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
                    setNull("Battle_Btn_Sub_Point01_Null");
                } else {
                    setCost("Battle_Btn_Sub_Point01");
                }
            }
            m_Button->changeAnime("Btn_Sub_Type", 0, 0, 0.0f);
            m_Button->setAnimeFrame(costType, 0);
            m_Button->setAnimeSpeed(0.0f, 0);
        }
    }
    UIBase::draw();
}

/** Shows the window. */
void UIEnemyName::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
}

/** Hides the names, cursors and the chosen command. */
void UIEnemyName::hide() {
    m_Layout->hide();
    m_Button->hide();
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        m_Names[i].m_Layer->hide();
    }
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        m_Cursors[i].m_Layer->hide();
    }
}

/** Starts showing the names of the targets as the target selection starts. */
void UIEnemyName::startSelect() {
    if (m_State == ENEMY_NAME_STATE_SHOWN) {
        return;
    }
    m_State = ENEMY_NAME_STATE_SHOWN;
    m_Layout->hide();
    m_Layout->hideLocator("Num_Audience");
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        m_Names[i].m_Layer->hide();
    }
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        m_Cursors[i].m_Layer->hide();
    }
    m_Layout->setFollow("Lct_SelectSkill", m_Button, false);
    m_Button->changeAnime("Btn_Sub_Default", 1, 0, 0.0f);
    m_Button->hide();
    m_State = ENEMY_NAME_STATE_SHOWN;
    m_FirstSelect = true;
}

/** Hides the names and lets the chosen command go out, as the choice of the target ends. */
void UIEnemyName::end() {
    if (m_State != ENEMY_NAME_STATE_SHOWN) {
        return;
    }
    m_Layout->changeAnime("Command_Layout_SelectSkill_Out", 0, 0, 0.0f);
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        m_Names[i].m_Layer->hide();
    }
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        m_Cursors[i].m_Layer->hide();
    }
    m_State = ENEMY_NAME_STATE_END;
}

/** Once the layouts are loaded, readies the object. */
void UIEnemyName::setup() {
    if (!m_Layout->isReady() || !m_Button->isReady()) {
        return;
    }
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        if (!m_Names[i].m_Layer->isReady()) {
            return;
        }
    }
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        if (!m_Cursors[i].m_Layer->isReady()) {
            return;
        }
    }
    m_Layout->createLocator("Lct_TargetName_1");
    m_Layout->createLocator("Lct_TargetName_2");
    m_Layout->createLocator("Lct_TargetName_3");
    m_Layout->createLocator("Lct_SelectSkill");
    m_Layout->createLocator("Num_Audience");
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        m_Names[i].m_Layer->hide();
    }
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        m_Cursors[i].m_Layer->hide();
    }
    m_State = ENEMY_NAME_STATE_NONE;
    m_Ready = true;
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIEnemyName::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
