// The balloons of the units' statuses.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "math/random.h"
#include "math/interp.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "ui/hud/monosiri.h"
#include "version.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/work.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/res.h"

using wld::btl::g_BattleWork;
using wld::btl::ui::StatusIconDef;
using wld::btl::ui::StatusIconDisp;
using wld::btl::unit::BTLUNIT;

namespace {

/**
 * BattleWork::m_BattleFlags2: the status icons and the shown-status icons are drawn (bits 0 and 1,
 * BATTLE_FLAG2_STATUS_EFFECT) or forced on for this frame (bits 16 and 17, cleared by DispMain).
 */
const u32 STATUS_ICON_FLAG_FORCE = 0x10000;
const u32 STATUS_ICON_FLAG_STATUS = 0x10001;
const u32 STATUS_ICON_FLAG_DISP_STATUS = 0x10002;
/** A turn count that stands for a lasting status: its balloon shows no number. */
const s32 STATUS_TURN_LASTING = 99;
/** BattleWork::m_MajinaiDone: the charm that has taken effect. */
const s32 MAJINAI_DONE_POWERUP = 1;
const s32 MAJINAI_DONE_DEFENSEUP = 2;

/** The value of the battle parameter called `name` (the search has no end: the name must exist). */
inline f32 FindParamValue(const char* name) {
    wld::btl::data::ParamData* param = static_cast<wld::btl::data::ParamData*>(
        wld::btl::data::g_ParamDataRes.getAs<wld::res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    wld::btl::data::g_ParamDataRes.getAs<wld::res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
    while (param->m_Name == nullptr || strcmp(param->m_Name, name) != 0) {
        param++;
    }
    return param->m_Value;
}

/** Whether the unit has the status of `def` (an electrified badge counts for STATUS_BIRIBIRI). */
inline bool HasStatus(BTLUNIT* unit, s32 type) {
    s32 turn;
    s32 power;
    unit->getStatus(type, &turn, &power);
    return turn != 0 || (type == wld::btl::STATUS_BIRIBIRI && unit->m_BadgeBiribiri != 0);
}

/**
 * Fills in `disp` for the status of `def`: its turns and power, a white icon at rest. `rotateZ` is read after
 * the other fields are set (CheckGuruguruIcon's spin).
 */
inline void SetStatusDisp(BTLUNIT* unit, const StatusIconDef* def, StatusIconDisp* disp, s32 type,
                          const f32& rotateZ = 0.0f) {
    s32 turn;
    s32 power;
    unit->getStatus(type, &turn, &power);
    disp->m_Power = abs(power);
    disp->m_Type = type;
    disp->m_Turn = abs(turn);
    disp->m_Frame = def->m_Frame;
    disp->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    disp->m_Translate = math::Vec3(0.0f, 0.0f, 0.0f);
    disp->m_Rotate = math::Vec3(0.0f, 0.0f, rotateZ);
    disp->m_Color = 0xffffffff;
    disp->m_Flags = def->m_Flags;
    disp->m_RotateOffset = math::Vec3(0.0f, 0.0f, 0.0f);
}

/** Fills in `disp` for a command the unit cannot use: `turn` turns, the icon at rest. */
inline void SetDisableDisp(const StatusIconDef* def, StatusIconDisp* disp, const s32& turn, const f32& frame) {
    disp->m_Type = def->m_Type;
    disp->m_Turn = turn;
    disp->m_Frame = frame;
    disp->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    disp->m_Translate = math::Vec3(0.0f, 0.0f, 0.0f);
    disp->m_Rotate = math::Vec3(0.0f, 0.0f, 0.0f);
    disp->m_Flags = def->m_Flags;
    disp->m_RotateOffset = math::Vec3(0.0f, 0.0f, 0.0f);
}

/** Fills in `disp` for a charm's raise: the power is the parameter `param`, for one turn. */
inline void SetCharmDisp(const StatusIconDef* def, StatusIconDisp* disp, const char* param) {
    disp->m_Type = def->m_Type;
    disp->m_Power = static_cast<s32>(FindParamValue(param));
    disp->m_Turn = 1;
    disp->m_Frame = def->m_Frame;
    disp->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    disp->m_Translate = math::Vec3(0.0f, 0.0f, 0.0f);
    disp->m_Rotate = math::Vec3(0.0f, 0.0f, 0.0f);
    disp->m_Flags = def->m_Flags;
    disp->m_RotateOffset = math::Vec3(0.0f, 0.0f, 0.0f);
}

/** The hammer level as an unsigned byte, like getBootsLv. */
static u8 GetHammerLv(pouch::PouchData* pouch) {
    pouch->getHammerLv();
    return pouch->hammerLv;
}

/**
 * Fills in `disp` for Mario's disabled jump (`boots`) or hammer: the turns left and the icon of the
 * equipment's level.
 */
inline void SetEquipDisableDisp(const StatusIconDef* def, StatusIconDisp* disp, bool boots) {
    disp->m_Type = def->m_Type;
    disp->m_Turn = boots ? g_BattleWork->m_MarioJumpDisableTurn : g_BattleWork->m_MarioHammerDisableTurn;
    disp->m_Frame =
        def->m_Frame + (boots ? pouch::g_PouchData->getBootsLv() : GetHammerLv(pouch::g_PouchData)) - 1.0f;
    disp->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    disp->m_Translate = math::Vec3(0.0f, 0.0f, 0.0f);
    disp->m_Rotate = math::Vec3(0.0f, 0.0f, 0.0f);
    disp->m_Flags = def->m_Flags;
    disp->m_RotateOffset = math::Vec3(0.0f, 0.0f, 0.0f);
}

}  // namespace

/** The statuses the turns and the power of the unit's status give. */
static bool CheckStatusIcon(BTLUNIT* unit, const StatusIconDef* def, StatusIconDisp* disp) {
    s32 type = def->m_Type;
    if (!(g_BattleWork->m_BattleFlags2 & STATUS_ICON_FLAG_FORCE)) {
        if (!HasStatus(unit, type)) {
            return false;
        }
    } else {
        if (type != wld::btl::STATUS_SLEEP && !HasStatus(unit, type)) {
            return false;
        }
        switch (unit->m_KindId) {
        case wld::btl::UNITKIND_ENEMY:
        case wld::btl::UNITKIND_MARIO:
        case wld::btl::UNITKIND_MARIO_ETC:
        case wld::btl::UNITKIND_PARTY:
            break;
        default:
            return false;
        }
    }
    SetStatusDisp(unit, def, disp, type);
    return true;
}

/** The dizzy icon spins. */
static bool CheckGuruguruIcon(BTLUNIT* unit, const StatusIconDef* def, StatusIconDisp* disp) {
    s32 type = def->m_Type;
    wld::btl::ui::StatusIconWork* work = unit->m_StatusIconWork;
    if (!HasStatus(unit, type)) {
        work->m_GuruguruAngle = 0.0f;
        return false;
    }
    work->m_GuruguruAngle += 4.0f;
    SetStatusDisp(unit, def, disp, type, work->m_GuruguruAngle);
    disp->m_RotateOffset = math::Vec3(0.0f, 4.0f, 0.0f);
    return true;
}

/** The electrified icon, while the unit has the status. */
static bool CheckBiribiriIcon(BTLUNIT* unit, const StatusIconDef* def, StatusIconDisp* disp) {
    s32 type = def->m_Type;
    if (!HasStatus(unit, type)) {
        return false;
    }
    SetStatusDisp(unit, def, disp, type);
    return true;
}

/** The allergic icon, while the unit has the status. */
static bool CheckAllergyIcon(BTLUNIT* unit, const StatusIconDef* def, StatusIconDisp* disp) {
    s32 type = def->m_Type;
    if (!HasStatus(unit, type)) {
        return false;
    }
    SetStatusDisp(unit, def, disp, type);
    return true;
}

/** The regeneration icons pulse between two colours, a round trip every 60 frames. */
static bool CheckRegenerationIcon(BTLUNIT* unit, const StatusIconDef* def, StatusIconDisp* disp) {
    s32 type = def->m_Type;
    s32* frame;
    f32 b0;
    f32 g0;
    f32 r1;
    f32 g1;
    f32 b1;
    f32 r0;
    wld::btl::ui::StatusIconWork* work = unit->m_StatusIconWork;
    switch (type) {
    case wld::btl::STATUS_REGENERATION_HP:
        frame = &work->m_RegenerationHpFrame;
        b0 = 91.0f;
        g0 = 20.0f;
        r0 = 237.0f;
        g1 = 234.0f;
        b1 = 5.0f;
        r1 = 255.0f;
        break;
    case wld::btl::STATUS_REGENERATION_FP:
        frame = &work->m_RegenerationFpFrame;
        b0 = 9.0f;
        g0 = 209.0f;
        r0 = 61.0f;
        g1 = 233.0f;
        b1 = 231.0f;
        r1 = 97.0f;
        break;
    default:
        return false;
    }
    if (!HasStatus(unit, type)) {
        *frame = 0;
        return false;
    }
    (*frame)++;
    s32 angle = (*frame * 12) % 720;
    if (angle >= 360) {
        angle = 720 - angle;
    }
    s32 turn;
    s32 power;
    unit->getStatus(type, &turn, &power);
    disp->m_Power = abs(power);
    disp->m_Type = type;
    disp->m_Turn = abs(turn);
    disp->m_Frame = def->m_Frame;
    disp->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    disp->m_Translate = math::Vec3(0.0f, 0.0f, 0.0f);
    disp->m_Rotate = math::Vec3(0.0f, 0.0f, 0.0f);
    u8 r = static_cast<u8>(IntplValue(r0, r1, math::MOVE_TYPE_SIN, angle, 360, false));
    u8 g = static_cast<u8>(IntplValue(g0, g1, math::MOVE_TYPE_SIN, angle, 360, false));
    u8 b = static_cast<u8>(IntplValue(b0, b1, math::MOVE_TYPE_SIN, angle, 360, false));
    disp->m_Color = (b << 16) | (g << 8) | r | 0xff000000;
    disp->m_Flags = def->m_Flags;
    disp->m_RotateOffset = math::Vec3(0.0f, 0.0f, 0.0f);
    return true;
}

/** Mario's jump is disabled: the icon of his boots' level. */
static bool CheckNoJumpIcon(BTLUNIT* unit, const StatusIconDef* def, StatusIconDisp* disp) {
    if (unit->m_KindId != wld::btl::UNITKIND_MARIO || g_BattleWork->m_MarioJumpDisableTurn <= 0) {
        return false;
    }
    SetEquipDisableDisp(def, disp, true);
    return true;
}

/** Mario's hammer is disabled: the icon of his hammer's level. */
static bool CheckNoHammerIcon(BTLUNIT* unit, const StatusIconDef* def, StatusIconDisp* disp) {
    if (unit->m_KindId != wld::btl::UNITKIND_MARIO || g_BattleWork->m_MarioHammerDisableTurn <= 0) {
        return false;
    }
    SetEquipDisableDisp(def, disp, false);
    return true;
}

/** The partner's skills are disabled. */
static bool CheckNoWazaIcon(BTLUNIT* unit, const StatusIconDef* def, StatusIconDisp* disp) {
    if (unit->m_KindId != wld::btl::UNITKIND_PARTY || unit->m_SkillDisableTurn == 0) {
        return false;
    }
    SetDisableDisp(def, disp, unit->m_SkillDisableTurn, def->m_Frame);
    return true;
}

/** The charm raised Mario's attack (MAJINAI_UP_POWER), outside the action command lessons. */
static bool CheckMajinaiPowerUpIcon(BTLUNIT* unit, const StatusIconDef* def, StatusIconDisp* disp) {
    if (unit->m_KindId != wld::btl::UNITKIND_MARIO || g_BattleWork->m_MajinaiDone != MAJINAI_DONE_POWERUP ||
        (g_BattleWork->m_BattleFlags & wld::btl::BATTLE_FLAG_AC_MASTER)) {
        return false;
    }
    SetCharmDisp(def, disp, "MAJINAI_UP_POWER");
    return true;
}

/** The charm raised Mario's defence (MAJINAI_UP_DEFENCE). */
static bool CheckMajinaiDefenseUpIcon(BTLUNIT* unit, const StatusIconDef* def, StatusIconDisp* disp) {
    if (unit->m_KindId != wld::btl::UNITKIND_MARIO || g_BattleWork->m_MajinaiDone != MAJINAI_DONE_DEFENSEUP ||
        (g_BattleWork->m_BattleFlags & wld::btl::BATTLE_FLAG_AC_MASTER)) {
        return false;
    }
    SetCharmDisp(def, disp, "MAJINAI_UP_DEFENCE");
    return true;
}

namespace wld {
namespace btl {

namespace ui {

namespace {

/** The status icons in the order they stack, with the frame of each one's icon. */
StatusIconDef s_StatusIconDefs[] = {
    {STATUS_SLEEP, CheckStatusIcon, 7.0f, 1},
    {STATUS_POISON, CheckStatusIcon, 15.0f, 1},
    {STATUS_COUNTER, CheckStatusIcon, 5.0f, 1},
    {STATUS_STAN, CheckStatusIcon, 4.0f, 1},
    {STATUS_FIRE, CheckStatusIcon, 12.0f, 1},
    {STATUS_FREEZE, CheckStatusIcon, 9.0f, 1},
    {STATUS_QUICK, CheckStatusIcon, 13.0f, 1},
    {STATUS_SLOW, CheckStatusIcon, 6.0f, 1},
    {STATUS_HARD, CheckStatusIcon, 11.0f, 1},
    {STATUS_SOFT, CheckStatusIcon, 14.0f, 1},
    {STATUS_DODGE, CheckStatusIcon, 1.0f, 1},
    {STATUS_BIG, CheckStatusIcon, 16.0f, 1},
    {STATUS_SMALL, CheckStatusIcon, 8.0f, 1},
    {STATUS_CONFUSION, CheckStatusIcon, 10.0f, 1},
    {STATUS_TUYOTUYO, CheckStatusIcon, 2.0f, 1},
    {STATUS_YOWAYOWA, CheckStatusIcon, 0.0f, 1},
    {STATUS_TRANS, CheckStatusIcon, 3.0f, 1},
    {STATUS_GURUGURU, CheckGuruguruIcon, 17.0f, 0},
    {STATUS_BIRIBIRI, CheckBiribiriIcon, 20.0f, 0},
    {STATUS_ALLERGY, CheckAllergyIcon, 21.0f, 0},
    {STATUS_REGENERATION_HP, CheckRegenerationIcon, 18.0f, 0},
    {STATUS_REGENERATION_FP, CheckRegenerationIcon, 19.0f, 0},
    {STATUS_NO_JUMP, CheckNoJumpIcon, 25.0f, 0},
    {STATUS_NO_HAMMER, CheckNoHammerIcon, 22.0f, 0},
    {STATUS_NO_WAZA, CheckNoWazaIcon, 28.0f, 0},
    {STATUS_MAJINAI_POWERUP, CheckMajinaiPowerUpIcon, 29.0f, 1},
    {STATUS_MAJINAI_DEFENSEUP, CheckMajinaiDefenseUpIcon, 30.0f, 1},
    {STATUS_BOMB_COUNTER, CheckStatusIcon, 31.0f, 1},
    {STATUS_ICON_TYPE_END, nullptr, 0.0f, 0},
};
/** The entries the loops walk at most (the table and its end). */
const s32 STATUS_ICON_DEF_MAX = sizeof(s_StatusIconDefs) / sizeof(s_StatusIconDefs[0]);

/** The last balloon is never given to an icon: draw reads the locators of its layout. */
const s32 STATUS_ICON_BALLOON_TEMPLATE = STATUS_ICON_BALLOON_MAX - 1;

/** Gives the balloon of `disp` back, hidden. */
inline void ReleaseBalloon(UIStatusIcon* ui, StatusIconDisp* disp) {
    if (disp->m_Balloon >= 0) {
        ui->m_Balloons[disp->m_Balloon].m_Unit = nullptr;
        ui->m_Balloons[disp->m_Balloon].m_Layer->hide();
    }
}

/** The first free balloon, or -1. */
inline s32 FindFreeBalloon(UIStatusIcon* ui) {
    for (s32 i = 0; i < STATUS_ICON_BALLOON_MAX; i++) {
        if (ui->m_Balloons[i].m_Unit == nullptr) {
            return i;
        }
    }
    return -1;
}

/** The place of `world` on the screen (0, 0 when it is off it). */
inline math::Vec3 GetScreenPosition(const math::Vec3& world) {
    math::Vec3 screen(0.0f, 0.0f, 0.0f);
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        return math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
    }
    return math::Vec3(0.0f, 0.0f, 0.0f);
}

/** A tilt for a new balloon: -10 to 10 degrees, never 0. */
inline void DrawTilt(StatusIconDisp* disp) {
    if (disp->m_Tilt == 0.0f) {
        disp->m_Tilt = math::Randf(-10.0f, 10.0f);
        if (disp->m_Tilt == 0.0f) {
            disp->m_Tilt = 1.0f;
        }
    }
}

}  // namespace

namespace {

/** A copy of `v` made by assignment, as the constructors below do it. */
inline math::Vec3 CopyLanes(const math::Vec3& v) {
    math::Vec3 r;
    r = v;
    return r;
}

}  // namespace

// FAKE: noinline: the original calls it as a function.
__attribute__((noinline)) StatusIconDisp::StatusIconDisp()
    : m_Type(0), m_Turn(0), m_PrevTurn(0), m_Power(0), m_Frame(0.0f), m_Scale(CopyLanes(math::Vec3::Zero())), m_Translate(CopyLanes(math::Vec3::Zero())), m_Rotate(CopyLanes(math::Vec3::Zero())), m_RotateOffset(CopyLanes(math::Vec3::Zero())), m_Color(0), m_Flags(0), m_BalloonOffset(0.0f, 0.0f, 0.0f), m_BalloonScale(1.0f, 1.0f, 1.0f), m_Unit(nullptr), m_Index(-1), m_PrevIndex(-1), m_Tilt(0.0f), m_Balloon(-1), m_Serial(0), m_TurnBounce(0.0f) {}

StatusIconWork::StatusIconWork()
    : m_Position(CopyLanes(math::Vec3::Zero())), m_Offset(CopyLanes(math::Vec3::Zero())), m_Flags(0), m_GuruguruAngle(0.0f), reserved_31b4(), m_RegenerationHpFrame(0), m_RegenerationFpFrame(0), m_NoIcons(false) {}

/** Makes the balloons. */
void UIStatusIcon::entry() {
    m_State = UI_STATE_NONE;
    for (s32 i = 0; i < STATUS_ICON_BALLOON_MAX; i++) {
        m_Balloons[i].m_Layer = new UILayer(m_Manager);
        addChild(m_Balloons[i].m_Layer);
        m_Balloons[i].m_Layer->load("base", "ui/battle", "Balloon_Condition");
    }
    if (!m_Entried) {
        m_Entried = true;
    }
}

/**
 * Places the balloons of every unit's icons over it: the statuses first, then the shown statuses, each in the
 * order its balloon was taken; a shown status's balloon spins away.
 */
// FAKE: not static, which gives its counting loops the original's code.
void DrawBalloons(UIStatusIcon* ui) {
    ui->m_Balloons[STATUS_ICON_BALLOON_TEMPLATE].m_Layer->show();
    ui->m_Balloons[STATUS_ICON_BALLOON_TEMPLATE].m_Layer->m_Position = math::Vec3(0.0f, 10000.0f, 0.0f);
    math::Vec3 add = ui->m_Balloons[STATUS_ICON_BALLOON_TEMPLATE].m_Layer->getLocatorLocalPos("Lct_Add");
    math::Vec3 front = ui->m_Balloons[STATUS_ICON_BALLOON_TEMPLATE].m_Layer->getLocatorLocalPos("Lct_Front");
    math::Vec3 back = ui->m_Balloons[STATUS_ICON_BALLOON_TEMPLATE].m_Layer->getLocatorLocalPos("Lct_Back");
    u32 flags = g_BattleWork->m_BattleFlags2;
    u32 showDisp = flags & STATUS_ICON_FLAG_DISP_STATUS;
    u32 showStatus = flags & STATUS_ICON_FLAG_STATUS;
    // A number, not a null text, for the setText overload.
    const s32 noTurn = 0;
    for (s32 id = 0; id < UNIT_MAX; id++) {
        unit::BTLUNIT* owner = BattleGetUnitPtr(g_BattleWork, id);
        if (owner != nullptr) {
            StatusIconWork* work = owner->m_StatusIconWork;
            std::vector<StatusIconDisp*> icons;
            for (s32 i = 0; i < STATUS_ICON_DISP_MAX; i++) {
                StatusIconDisp* status = &work->m_Status[i];
                if (status->m_Index >= 0) {
                    if (showStatus) {
                        icons.push_back(status);
                    } else if (status->m_Balloon >= 0) {
                        ui->m_Balloons[status->m_Balloon].m_Layer->hide();
                    }
                }
                StatusIconDisp* disp = &work->m_DispStatus[i];
                if (disp->m_Index >= 0) {
                    if (showDisp) {
                        icons.push_back(disp);
                    } else if (disp->m_Balloon >= 0) {
                        ui->m_Balloons[disp->m_Balloon].m_Layer->hide();
                    }
                }
            }
            u64 count = icons.size();
            if (count != 0) {
                // The statuses before the shown statuses, each by the order of its balloon.
                for (u64 i = 0; i < count - 1; i++) {
                    for (u64 j = i + 1; j < count; j++) {
                        StatusIconDisp* a = icons[i];
                        StatusIconDisp* b = icons[j];
                        bool swap;
                        if (a->m_Index >= STATUS_ICON_DISP_INDEX) {
                            swap = b->m_Index < STATUS_ICON_DISP_INDEX || a->m_Serial > b->m_Serial;
                        } else {
                            swap = b->m_Index < STATUS_ICON_DISP_INDEX && a->m_Serial > b->m_Serial;
                        }
                        if (swap) {
                            icons[i] = b;
                            icons[j] = a;
                        }
                    }
                }
                for (u64 n = 0; n < count; n++) {
                    StatusIconDisp* entry = icons[n];
                    unit::BTLUNIT* unit = entry->m_Unit;
                    s32 index = entry->m_Index;
                    StatusIconWork* unitWork = unit->m_StatusIconWork;
                    StatusIconDisp* icon = index < STATUS_ICON_DISP_INDEX
                                               ? &unitWork->m_Status[index]
                                               : &unitWork->m_DispStatus[index - STATUS_ICON_DISP_INDEX];
                    math::Vec3 pos = GetScreenPosition(unitWork->m_Position * g_DispScale);
                    // The balloons of Mario's side at the left edge have their tail at the back, all others at the front.
                    f32 type;
                    nn::util::Vector3f tail;
                    if (unit->m_KindId != UNITKIND_ENEMY && unit->m_HomePosition.get_x() < -120.0f) {
                        type = 1.0f;
                        tail = back;
                    } else {
                        type = 0.0f;
                        tail = front;
                    }
                    if (!(icon->m_Frame >= 0.0f)) {
                        continue;
                    }
                    s32 balloonIndex = entry->m_Balloon;
                    if (icon->m_Flags & 2) {
                        if (balloonIndex >= 0) {
                            ui->m_Balloons[balloonIndex].m_Layer->hide();
                        }
                        continue;
                    }
                    if (balloonIndex < 0) {
                        continue;
                    }
                    s32 slot = static_cast<s32>(n);
                    math::Vec3 rel = pos - tail;
                    f32 y = add.get_y() * slot + rel.get_y();
                    // Each further balloon stands higher and nearer.
                    math::Vec3 at((rel + unitWork->m_Offset).get_x(), unitWork->m_Offset.get_y() + y,
                                  unitWork->m_Offset.get_z() - 70.0f + slot);
                    UIStatusIcon::Balloon* balloon = &ui->m_Balloons[balloonIndex];
                    balloon->m_Layer->m_Position = at;
                    balloon->m_Layer->m_Rotate.Set(0.0f, 0.0f, slot == 0 ? 0.0f : entry->m_Tilt);
                    balloon->m_Layer->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
                    balloon->m_Layer->changeAnime("Balloon_Condition_IconChange", 0, 0, 0.0f);
                    balloon->m_Layer->setAnimeFrame(icon->m_Frame, 0);
                    balloon->m_Layer->setAnimeSpeed(0.0f, 0);
                    if (entry->m_PrevIndex == entry->m_Index) {
                        if (index < STATUS_ICON_DISP_INDEX) {
                            balloon->m_Layer->changeAnime("Balloon_Condition_In", 1, 0, 0.0f);
                        }
                    } else {
                        balloon->m_Layer->changeAnime("Balloon_Condition_In", 1, 1, 0.0f);
                        if (abs(icon->m_Turn) == STATUS_TURN_LASTING) {
                            balloon->m_Layer->setAnimeFrame(999.0f, 1);
                        }
                    }
                    // The stacked balloons take the tail-less frame.
                    balloon->m_Layer->setAnimeFrame(slot != 0 ? 2.0f : type, 2);
                    if (!(index < STATUS_ICON_DISP_INDEX)) {
                        balloon->m_Layer->setText("Battle_Condition_Turn", noTurn, balloon->m_Text, 0x100,
                                                  "Txt_Num_Turn", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                        balloon->m_Layer->setText("Battle_Condition_Turn", noTurn, balloon->m_ShadowText, 0x100,
                                                  "Txt_Num_Turn_Shadow", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                        balloon->m_Layer->hideLocator("Txt_Num_Turn");
                        balloon->m_Layer->hideLocator("Txt_Num_Turn_Shadow");
                    } else if (icon->m_Turn >= 1) {
                        balloon->m_Layer->setText("Battle_Condition_Turn", icon->m_Turn, balloon->m_Text, 0x100,
                                                  "Txt_Num_Turn", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                        balloon->m_Layer->setText("Battle_Condition_Turn", icon->m_Turn, balloon->m_ShadowText, 0x100,
                                                  "Txt_Num_Turn_Shadow", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                        balloon->m_Layer->showLocator("Txt_Num_Turn");
                        balloon->m_Layer->showLocator("Txt_Num_Turn_Shadow");
                        if (icon->m_TurnBounce > 0.0f) {
                            f32 bounce =
                                std::max(icon->m_TurnBounce - pouch::g_PouchData->fieldTimeStep * 20.0f, 0.0f);
                            icon->m_TurnBounce = bounce;
                            f32 scale = nn::util::SinEst(
                                            bounce * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180)) *
                                            0.2f +
                                        1.0f;
                            balloon->m_Layer->setLocatorScale("Txt_Num_Turn", math::Vec3(scale, scale, 1.0f));
                        }
                    } else {
                        balloon->m_Layer->setText("Battle_Condition_Turn", noTurn, balloon->m_Text, 0x100,
                                                  "Txt_Num_Turn", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                        balloon->m_Layer->setText("Battle_Condition_Turn", noTurn, balloon->m_ShadowText, 0x100,
                                                  "Txt_Num_Turn_Shadow", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                        balloon->m_Layer->hideLocator("Txt_Num_Turn");
                        balloon->m_Layer->hideLocator("Txt_Num_Turn_Shadow");
                    }
                    // The power of the attack and defence changes.
                    const char* label = nullptr;
                    switch (icon->m_Type) {
                    case STATUS_TUYOTUYO:
                    case STATUS_HARD:
                    case STATUS_MAJINAI_POWERUP:
                    case STATUS_MAJINAI_DEFENSEUP:
                        label = "Battle_Condition_Status_Plus";
                        break;
                    case STATUS_YOWAYOWA:
                    case STATUS_SOFT:
                        label = "Battle_Condition_Status_Minus";
                        break;
                    }
                    if (label != nullptr) {
                        balloon->m_Layer->setText(label, icon->m_Power, balloon->m_Text, 0x100, "Txt_Num_Status",
                                                  TEXT_FLAG_BLACK | TEXT_FLAG_CENTER, 1.0f);
                    }
                    balloon->m_Layer->show();
                    if (index >= STATUS_ICON_DISP_INDEX) {
                        bool next = false;
                        switch (balloon->m_State) {
                        case UIStatusIcon::BALLOON_STATE_IN:
                            if (balloon->m_Layer->isAnimeLooped(1)) {
                                if (abs(icon->m_Turn) != STATUS_TURN_LASTING) {
                                    balloon->m_Timer = 30.0f;
                                }
                                next = true;
                            }
                            break;
                        case UIStatusIcon::BALLOON_STATE_HOLD:
                            balloon->m_Timer -= pouch::g_PouchData->fieldTimeStep;
                            if (balloon->m_Timer <= 0.0f) {
                                balloon->m_Timer = 30.0f;
                                next = true;
                            }
                            break;
                        case UIStatusIcon::BALLOON_STATE_OUT: {
                            balloon->m_Timer -= pouch::g_PouchData->fieldTimeStep;
                            balloon->m_Spin += pouch::g_PouchData->fieldTimeStep * 30.0f;
                            f32 scale = std::max(balloon->m_Timer / 30.0f, 0.0f);
                            balloon->m_Scale = scale;
                            if (balloon->m_Timer <= 0.0f) {
                                unit->clearDispStatus(entry->m_Type);
                                next = true;
                            }
                            break;
                        }
                        }
                        if (next) {
                            balloon->m_State++;
                        }
                        balloon->m_Layer->m_Scale = math::Vec3(balloon->m_Scale, balloon->m_Scale, balloon->m_Scale);
                        balloon->m_Layer->m_Rotate = math::Vec3(0.0f, 0.0f, balloon->m_Spin);
                    }
                }
            }
        }
    }
    // The balloons no icon has taken are hidden.
    for (s32 i = 0; i < STATUS_ICON_BALLOON_TEMPLATE; i++) {
        if (ui->m_Balloons[i].m_Unit == nullptr) {
            ui->m_Balloons[i].m_Layer->hide();
        }
    }
}

/** Draws the balloons while the display is on. */
void UIStatusIcon::draw() {
    UIBase::draw();
    if (m_State != UI_STATE_READY) {
        return;
    }
    DrawBalloons(this);
}

/**
 * Builds the icons of `unit` from its statuses: frees the balloons of the icons that went away and takes
 * balloons for the new ones.
 */
void UIStatusIcon::updateIcons(unit::BTLUNIT* unit) {
    if (!isReady()) {
        return;
    }
    StatusIconWork* work = unit->m_StatusIconWork;
    for (s32 i = 0; i < STATUS_ICON_DEF_MAX; i++) {
        const StatusIconDef* def = &s_StatusIconDefs[i];
        if (def->m_Type == STATUS_ICON_TYPE_END) {
            break;
        }
        StatusIconDisp* icon = &work->m_Status[i];
        if (!def->m_Check(unit, def, icon)) {
            if (icon->m_Balloon >= 0) {
                ReleaseBalloon(this, icon);
                unit->setDispStatus(def->m_Type, true);
            }
            icon->m_Balloon = -1;
            icon->m_Index = -1;
        }
    }
    for (s32 i = 0; i < STATUS_ICON_DEF_MAX; i++) {
        const StatusIconDef* def = &s_StatusIconDefs[i];
        if (def->m_Type == STATUS_ICON_TYPE_END) {
            break;
        }
        StatusIconDisp* icon = &work->m_DispStatus[i];
        if (unit->getDispStatus(def->m_Type) == 0) {
            ReleaseBalloon(this, icon);
            icon->m_Balloon = -1;
            icon->m_Index = -1;
        }
    }
    work->m_Position = unit->m_Position;
    f32 dx = unit->m_StatusIconOffsetX * unit->m_StatusMg;
    f32 x = work->m_Position.get_x();
    // FAKE: hides x, for the original's order of the sum.
    FAKE_VALUE_FP(x);
    work->m_Position.set_x(dx + x);
    f32 dy = unit->m_StatusIconOffsetY * unit->m_StatusMg;
    work->m_Flags = 0;
    work->m_Position.set_y(work->m_Position.get_y() + dy);
    work->m_Offset = math::Vec3(0.0f, 0.0f, 0.0f);

    u32 flags = g_BattleWork->m_BattleFlags2;
    s32 count = 0;
    if (flags & STATUS_ICON_FLAG_STATUS) {
        for (s32 i = 0; i < STATUS_ICON_DEF_MAX; i++) {
            const StatusIconDef* def = &s_StatusIconDefs[i];
            StatusIconDisp* icon = &work->m_Status[i];
            icon->m_Unit = unit;
            if (def->m_Type == STATUS_ICON_TYPE_END) {
                break;
            }
            icon->m_PrevIndex = icon->m_Index;
            icon->m_Index = -1;
            if (work->m_NoIcons) {
                icon->m_Tilt = 0.0f;
            }
            if (icon->m_PrevTurn != icon->m_Turn) {
                icon->m_TurnBounce = 180.0f;
            }
            icon->m_PrevTurn = icon->m_Turn;
            if (!def->m_Check(unit, def, icon)) {
                ReleaseBalloon(this, icon);
                icon->m_Balloon = -1;
                continue;
            }
            icon->m_Index = i;
            if (icon->m_Balloon < 0) {
                for (s32 b = 0; b < STATUS_ICON_BALLOON_MAX; b++) {
                    if (m_Balloons[b].m_Unit == nullptr) {
                        m_Balloons[b].m_Unit = icon->m_Unit;
                        icon->m_Balloon = b;
                        icon->m_Serial = m_Serial++;
                        icon->m_TurnBounce = 0.0f;
                        icon->m_PrevTurn = icon->m_Turn;
                        break;
                    }
                }
            }
            DrawTilt(icon);
            count++;
        }
        flags = g_BattleWork->m_BattleFlags2;
    }
    if (flags & STATUS_ICON_FLAG_DISP_STATUS) {
        for (s32 i = 0; i < STATUS_ICON_DEF_MAX; i++) {
            StatusIconDisp* icon = &work->m_DispStatus[i];
            icon->m_Unit = unit;
            const StatusIconDef* def = &s_StatusIconDefs[i];
            if (def->m_Type == STATUS_ICON_TYPE_END) {
                break;
            }
            icon->m_PrevIndex = icon->m_Index;
            icon->m_Index = -1;
            if (work->m_NoIcons) {
                icon->m_Tilt = 0.0f;
            }
            s32 type = def->m_Type;
            if (unit->getDispStatus(type) == 0) {
                ReleaseBalloon(this, icon);
                icon->m_Balloon = -1;
                continue;
            }
            icon->m_Turn = unit->getDispStatus(type);
            icon->m_Type = def->m_Type;
            icon->m_Frame = def->m_Frame;
            icon->m_Index = i + STATUS_ICON_DISP_INDEX;
            if (icon->m_Balloon < 0) {
                for (s32 b = 0; b < STATUS_ICON_BALLOON_MAX; b++) {
                    if (m_Balloons[b].m_Unit == nullptr) {
                        m_Balloons[b].m_Unit = icon->m_Unit;
                        m_Balloons[b].m_State = BALLOON_STATE_IN;
                        m_Balloons[b].m_Timer = 0.0f;
                        m_Balloons[b].m_Scale = 1.0f;
                        m_Balloons[b].m_Spin = 0.0f;
                        icon->m_Balloon = b;
                        icon->m_Serial = m_Serial++;
                        break;
                    }
                }
            }
            DrawTilt(icon);
            count++;
        }
        work->m_NoIcons = count < 1;
    }
}

/** Takes away all status icons of `unit`. */
// FAKE: noinline: the original calls it as a function.
__attribute__((noinline)) void UIStatusIcon::resetIcons(unit::BTLUNIT* unit) {
    if (!isReady()) {
        return;
    }
    StatusIconWork* work = unit->m_StatusIconWork;
    for (s32 i = 0; i < STATUS_ICON_DEF_MAX; i++) {
        if (s_StatusIconDefs[i].m_Type == STATUS_ICON_TYPE_END) {
            break;
        }
        ReleaseBalloon(this, &work->m_Status[i]);
        work->m_Status[i].m_Balloon = -1;
        work->m_Status[i].m_Index = -1;
    }
    for (s32 i = 0; i < STATUS_ICON_DEF_MAX; i++) {
        if (s_StatusIconDefs[i].m_Type == STATUS_ICON_TYPE_END) {
            break;
        }
        ReleaseBalloon(this, &work->m_DispStatus[i]);
        work->m_DispStatus[i].m_Balloon = -1;
        work->m_DispStatus[i].m_Index = -1;
    }
    work->m_NoIcons = true;
}

/**
 * Once every balloon's layout is loaded: makes their locators, hides them and stops their animations at their
 * first frames.
 */
void UIStatusIcon::setup() {
    for (s32 i = 0; i < STATUS_ICON_BALLOON_MAX; i++) {
        if (!m_Balloons[i].m_Layer->isReady()) {
            return;
        }
    }
    for (s32 i = 0; i < STATUS_ICON_BALLOON_MAX; i++) {
        m_Balloons[i].m_Layer->createLocator("Lct_Add");
        m_Balloons[i].m_Layer->createLocator("Lct_Front");
        m_Balloons[i].m_Layer->createLocator("Lct_Back");
        m_Balloons[i].m_Layer->createLocator("Txt_Num_Turn");
        m_Balloons[i].m_Layer->enableLocator("Txt_Num_Turn");
        m_Balloons[i].m_Layer->createLocator("Txt_Num_Turn_Shadow");
        m_Balloons[i].m_Layer->calcAnimNow();
        m_Balloons[i].m_Layer->hide();
    }
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    for (s32 i = 0; i < STATUS_ICON_BALLOON_MAX; i++) {
        m_Balloons[i].m_Layer->changeAnime("Balloon_Condition_IconChange", 0, 0, 0.0f);
        m_Balloons[i].m_Layer->changeAnime("Balloon_Condition_In", 1, 0, 0.0f);
        m_Balloons[i].m_Layer->changeAnime("Balloon_Condition_Type", 2, 0, 0.0f);
        m_Balloons[i].m_Layer->setAnimeSpeed(0.0f, 0);
        m_Balloons[i].m_Layer->setAnimeFrame(100.0f, 0);
        m_Balloons[i].m_Layer->setAnimeSpeed(0.0f, 2);
        m_Balloons[i].m_Layer->setAnimeFrame(0.0f, 2);
    }
    m_Serial = 0;
    m_State = UI_STATE_READY;
    m_Ready = true;
}

UIStatusIcon::~UIStatusIcon() {}

/** Frees the balloons. */
void UIStatusIcon::release() {
    UIBase::release();
    for (s32 i = 0; i < STATUS_ICON_BALLOON_MAX; i++) {
        m_Balloons[i].m_Layer = nullptr;
#if TTYD_VERSION >= 101
        // 1.0.1 also clears the balloon's unit.
        m_Balloons[i].m_Unit = nullptr;
#endif
    }
}

/** Readies the balloons once they are loaded. */
void UIStatusIcon::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

/** Does nothing: each unit shows its own balloon. */
void UIStatusIcon::show() {}

/** Hides the balloons. */
void UIStatusIcon::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    for (s32 i = 0; i < STATUS_ICON_BALLOON_MAX; i++) {
        m_Balloons[i].m_Layer->hide();
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIStatusIcon::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld

namespace ui {
namespace hud {

namespace {

/** The tattle data of the enemies (s_Data, s_DataNum of the enemy data module). */
inline const MonosiriData* MonosiriTable() {
    return static_cast<const MonosiriData*>(
        wld::btl::data::g_EnemyDataRes.getAs<wld::res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
}
/** The number of enemies in the tattle data. */
inline s32 MonosiriCount() {
    return *static_cast<s32*>(
        wld::btl::data::g_EnemyDataRes.getAs<wld::res::ResElf>()->getSymbol("wld::btl::data::s_DataNum"));
}

/**
 * Whether `data` (with a tattle) is the unit kind called `kind` ("ENEMY_<kind>_BASIC_PARAM" or
 * "UNITKIND_ENEMY_<kind>").
 */
inline bool IsMonosiriKind(const MonosiriData* data, const char* kind) {
    char name[0x100];
    sprintf(name, "ENEMY_%s_BASIC_PARAM", data->kind);
    if (strcmp(name, kind) == 0) {
        return true;
    }
    sprintf(name, "UNITKIND_ENEMY_%s", data->kind);
    return strcmp(name, kind) == 0;
}

/** The Moamoas' kinds all share the basic Moamoa's tattle. */
inline const char* MonosiriKind(const char* kind) {
    if (strstr(kind, "MOAMOA") != nullptr) {
        return "ENEMY_MOAMOA_BASIC_PARAM";
    }
    return kind;
}

/** The area codes of the tattle log's places, in the order of g_MonosiriPlaces from index 1. */
const char* const s_MonosiriAreas[] = {
    "gor",
    "tik",
    "gon",
    "hei",
    "nok",
    "stn",
    "stnroad",
    "win",
    "hou",
    "mri",
    "uro",
    "tou",
    "usu",
    "gra",
    "jin",
    "muj",
    "dou",
    "rsh",
    "hom",
    "eki",
    "pik",
    "sin",
    "bom1",
    "bom",
    "moo",
    "aji",
    "las",
    "jon",
};

/** The maps whose enemies count for another area than their own, and the area each counts for. */
const char* const s_MonosiriMaps[] = {
    "tou_01",
    "hei_02",
    "hei_03",
    "hei_04",
    "hei_05",
    "hei_06",
    "hei_07",
    "hei_08",
    "hei_09",
    "hei_10",
    "hei_11",
    "hei_12",
    "pik_02",
    "pik_03",
    "bom_00",
    "bom_03",
    "bom_04",
};

/**
 * The unit kinds that are tattled together (each list ends with UNITKIND_NULL).
 */
std::string s_MonosiriGroup0[] = {
    "UNITKIND_ENEMY_GESSO",
    "UNITKIND_ENEMY_GESSO_LEFT_ARM",
    "UNITKIND_ENEMY_GESSO_RIGHT_ARM",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup1[] = {
    "UNITKIND_ENEMY_RAMPELL_LAS",
    "UNITKIND_ENEMY_FAKER_MARIO_LAS",
    "UNITKIND_ENEMY_FAKER_CHRISTINE",
    "UNITKIND_ENEMY_FAKER_NOKOTAROU",
    "UNITKIND_ENEMY_FAKER_YOSHI",
    "UNITKIND_ENEMY_FAKER_CLAUDA",
    "UNITKIND_ENEMY_FAKER_VIVIAN",
    "UNITKIND_ENEMY_FAKER_BARREL",
    "UNITKIND_ENEMY_FAKER_CHUCHURINA",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup2[] = {
    "UNITKIND_ENEMY_KAMEC",
    "UNITKIND_ENEMY_KAMEC_BUNSIN",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup3[] = {
    "UNITKIND_ENEMY_BLACK_PEACH",
    "UNITKIND_ENEMY_SHADOW_HAND_BIG1_MUTEKI",
    "UNITKIND_ENEMY_SHADOW_HAND_BIG2_MUTEKI",
    "UNITKIND_ENEMY_SHADOW_HAND_SMALL_MUTEKI",
    "UNITKIND_ENEMY_SHADOW_QUEEN_MUTEKI",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup4[] = {
    "UNITKIND_ENEMY_SHADOW_QUEEN",
    "UNITKIND_ENEMY_SHADOW_HAND_BIG1",
    "UNITKIND_ENEMY_SHADOW_HAND_BIG2",
    "UNITKIND_ENEMY_SHADOW_HAND_SMALL",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup5[] = {
    "UNITKIND_ENEMY_KAMEC_RED",
    "UNITKIND_ENEMY_KAMEC_RED_BUNSIN",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup6[] = {
    "UNITKIND_ENEMY_KAMEC_WHITE",
    "UNITKIND_ENEMY_KAMEC_WHITE_BUNSIN",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup7[] = {
    "UNITKIND_ENEMY_KAMEC_GREEN",
    "UNITKIND_ENEMY_KAMEC_GREEN_BUNSIN",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup8[] = {
    "UNITKIND_ENEMY_SUPER_MAHORN",
    "UNITKIND_ENEMY_SUPER_MAHORN_BUNSIN",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup9[] = {
    "UNITKIND_ENEMY_MAHORN_CUSTOM",
    "UNITKIND_ENEMY_MAHORN_CUSTOM_BUNSIN",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup10[] = {
    "UNITKIND_ENEMY_KURIBOO",
    "UNITKIND_ENEMY_KURIKURI",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup11[] = {
    "UNITKIND_ENEMY_GUNDAN_ZAKO_GROUP1",
    "UNITKIND_ENEMY_GUNDAN_ZAKO_GROUP2",
    "UNITKIND_ENEMY_GUNDAN_ZAKO_GROUP3",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup12[] = {
    "UNITKIND_ENEMY_CORTEZ",
    "UNITKIND_ENEMY_HONEDUKA",
    "UNITKIND_ENEMY_CORTEZ_CLAW",
    "UNITKIND_ENEMY_CORTEZ_RAPIER",
    "UNITKIND_ENEMY_CORTEZ_SWORD",
    "UNITKIND_ENEMY_CORTEZ_SABER",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup13[] = {
    "UNITKIND_ENEMY_MAGNUM_BATTENDER",
    "UNITKIND_ENEMY_ROCKET_PUNCH",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup14[] = {
    "UNITKIND_ENEMY_MAGNUM_BATTENDER_MKII",
    "UNITKIND_ENEMY_ROCKET_PUNCH_MKII",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup15[] = {
    "UNITKIND_ENEMY_MOAMOA",
    "UNITKIND_ENEMY_MOAMOA_TENTACLE_A",
    "UNITKIND_ENEMY_MOAMOA_TENTACLE_B",
    "UNITKIND_ENEMY_MOAMOA_TENTACLE_C",
    "UNITKIND_ENEMY_MOAMOA_MOUTH",
    "UNITKIND_NULL",
};
std::string s_MonosiriGroup16[] = {
    "UNITKIND_ENEMY_PRINCE_MASH",
    "UNITKIND_ENEMY_PRINCE_MASH_BUNSIN",
    "UNITKIND_NULL",
};
std::string* const s_MonosiriGroups[] = {
    s_MonosiriGroup0,
    s_MonosiriGroup1,
    s_MonosiriGroup2,
    s_MonosiriGroup3,
    s_MonosiriGroup4,
    s_MonosiriGroup5,
    s_MonosiriGroup6,
    s_MonosiriGroup7,
    s_MonosiriGroup8,
    s_MonosiriGroup9,
    s_MonosiriGroup10,
    s_MonosiriGroup11,
    s_MonosiriGroup12,
    s_MonosiriGroup13,
    s_MonosiriGroup14,
    s_MonosiriGroup15,
    s_MonosiriGroup16,
    nullptr,
};

/**
 * Marks the unit kind `kind` as tattled: its GSWF, the place it was first met in, and its bit in the battle's
 * tattles. `name` is the caller's 0x100-byte buffer for the GSWF name.
 */
inline void MarkMonosiri(char* name, const std::string& kind) {
    sprintf(name, "GSWF_BTL_MONOSIRI_%s", kind.c_str());
    pouch::g_Switch->setGswf(name, true);
    const char* kindStr = kind.c_str();
    const char* area =
        GetMonosiriMapArea(pouch::g_PouchData->mapName.c_str(), pouch::g_PouchData->courseName.c_str());
    if (GetMonosiriPlaceIndex(kindStr) == 0) {
        SetMonosiriPlaceIndex(kindStr, GetMonosiriAreaIndex(area));
    }
    s32 index = GetMonosiriDataIndex(kind.c_str());
    wld::btl::g_BattleWork->m_MonosiriFlags[index / 32] |= 1 << (index % 32);
}

}  // namespace

/** The tattle data of the unit kind called `kind` ("UNITKIND_ENEMY_..."), or null. */
const MonosiriData* GetMonosiriData(const char* kind) {
    if (kind == nullptr) {
        return nullptr;
    }
    kind = MonosiriKind(kind);
    s32 count = MonosiriCount();
    const MonosiriData* data = MonosiriTable();
    for (s32 i = 0; i < count; i++, data++) {
        if (data->tattle != nullptr && IsMonosiriKind(data, kind)) {
            return data;
        }
    }
    return nullptr;
}

/** The index of the tattle data of unit kind `kind`, or 0. */
// FAKE: noinline: the original calls it as a function.
__attribute__((noinline)) s32 GetMonosiriDataIndex(const char* kind) {
    if (kind == nullptr) {
        return 0;
    }
    kind = MonosiriKind(kind);
    s32 count = MonosiriCount();
    const MonosiriData* data = MonosiriTable();
    for (s32 i = 0; i < count; i++, data++) {
        if (data->tattle != nullptr && IsMonosiriKind(data, kind)) {
            return i;
        }
    }
    return 0;
}

/**
 * The area that map `map` counts for in the tattle log: `area` (the map's own) unless the map is one of
 * s_MonosiriMaps; null for a null map or area.
 */
const char* GetMonosiriMapArea(const char* map, const char* area) {
    if (map == nullptr || area == nullptr) {
        return nullptr;
    }
    for (u32 i = 0; i < sizeof(s_MonosiriMaps) / sizeof(s_MonosiriMaps[0]); i++) {
        if (strcmp(s_MonosiriMaps[i], map) == 0) {
            return g_MonosiriMapAreas[i].code;
        }
    }
    return area;
}

/** The index in g_MonosiriPlaces of area code `area`, or 0. */
s32 GetMonosiriAreaIndex(const char* area) {
    if (area == nullptr) {
        return 0;
    }
    for (u32 i = 0; i < sizeof(s_MonosiriAreas) / sizeof(s_MonosiriAreas[0]); i++) {
        if (strcmp(s_MonosiriAreas[i], area) == 0) {
            return i + 1;
        }
    }
    return 0;
}

/**
 * Whether the unit's kind has been tattled: in this battle, or before (its GSWF). The Shadow Queen's first
 * form in her last battle counts as the Shadow Queen.
 */
bool IsMonosiriDone(wld::btl::unit::BTLUNIT* unit) {
    std::string kind = unit->m_Kind;
    const auto* setData = wld::btl::g_BattleWork->m_FieldBattleInfo->m_SetData;
    if (kind == "UNITKIND_ENEMY_BLACK_PEACH" &&
        std::string(setData->m_Group->m_Id) == "las_29_black_peach_2") {
        kind = "UNITKIND_ENEMY_SHADOW_QUEEN";
    }
    s32 index = GetMonosiriDataIndex(kind.c_str());
    char name[0x100];
    sprintf(name, "GSWF_BTL_MONOSIRI_%s", kind.c_str());
    bool done = pouch::g_Switch->getGswf(name);
    return ((wld::btl::g_BattleWork->m_MonosiriFlags[index / 32] & (1 << (index % 32))) | static_cast<u32>(done)) != 0;
}

/** Marks the unit kind `kind` as tattled, with every kind tattled together with it. */
void SetMonosiriFlag(const std::string& kind) {
    std::string* group;
    for (s32 i = 0; (group = s_MonosiriGroups[i]) != nullptr; i++) {
        for (s32 j = 0; group[j] != "UNITKIND_NULL"; j++) {
            if (kind == group[j]) {
                for (s32 k = 0; group[k] != "UNITKIND_NULL"; k++) {
                    std::string name = group[k];
                    char buf[0x100];
                    MarkMonosiri(buf, name);
                }
                return;
            }
        }
    }
    char buf[0x100];
    MarkMonosiri(buf, kind);
}

/** The index in g_MonosiriPlaces of the place the unit kind was met in, or 0. */
// FAKE: noinline: the original calls it as a function.
__attribute__((noinline)) s32 GetMonosiriPlaceIndex(const char* kind) {
    std::string key = "GSW_BTL_MONOSIRI_PLACE_" + std::string(kind);
    return pouch::g_Switch->getGsw(key.c_str());
}

/** Stores the place index the unit kind was met in (its GSW). */
// FAKE: noinline, so that it stays a call, as in the original.
__attribute__((noinline)) void SetMonosiriPlaceIndex(const char* kind, s32 index) {
    std::string key = "GSW_BTL_MONOSIRI_PLACE_" + std::string(kind);
    pouch::g_Switch->setGsw(key.c_str(), index);
}

}  // namespace hud
}  // namespace ui
