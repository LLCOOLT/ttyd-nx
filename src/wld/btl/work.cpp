// The battle's work objects (no RTTI): the command menu (wld::btl::CommandWork), the audience
// (AudienceWork) and the stage (StageData, StageWork). main keeps them in one file: its first
// and last functions reach the same file-local data, and one static initialiser (0x71006f3c40)
// serves the whole range 0x71006cacb0-0x71006f45b0.

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

#include "as/manager.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/data/data.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/event.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/weapon/power.h"

namespace wld {
namespace btl {

using namespace audience;

// Hides the list's cursor and scroll arrows and slides its buttons out.
static inline void PlayCommandListOut(ui::UICommandList* list) {
    ui::UICommandListEntries* entries = list->m_Entries;
    list->m_Cursor->hide();
    list->m_ScrollArrow->hide();
    for (s64 i = 0; i < entries->m_Num && i < ui::COMMAND_LIST_BUTTON_MAX; i++) {
        list->m_Buttons[i].m_Layout->changeAnime("Btn_Sub_Out", 2, 0, 0.0f);
    }
    list->m_State = ui::COMMAND_LIST_STATE_OUT;
}

// Plays the key assignment window's closing if it is shown.
static inline void EndKeyAssign(ui::UIKeyAssign* keyAssign) {
    if (keyAssign->m_State == ui::KEY_ASSIGN_STATE_SHOWN) {
        keyAssign->m_Layout->changeAnime("Command_Layout_KeyAssign_Off", 1, 0, 0.0f);
        keyAssign->m_Layout->changeAnime("Command_Layout_KeyAssign_L", 0, 0, 0.0f);
        keyAssign->m_State = ui::KEY_ASSIGN_STATE_END;
    }
}

// Hides the audience attack button while it is up and gives it the state `state`.
static inline void HideAudienceAttack(ui::UIAudienceAttack* attack, s32 state) {
    if (attack->m_State != 0 && attack->m_State != 3) {
        attack->m_Button->hide();
        attack->m_Button->deleteAnime(0);
        attack->m_State = state;
    }
}

void CommandWork::endRingKeepAttack() {
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
    HideAudienceAttack(g_BattleWork->m_UIManager->getUI<ui::UIAudienceAttack>(), 2);
    EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
    m_Flags &= ~COMMAND_FLAG_RING;
}

void CommandWork::closeRing() {
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->close();
    m_Flags &= ~COMMAND_FLAG_RING;
}

void CommandWork::endRing() {
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
    HideAudienceAttack(g_BattleWork->m_UIManager->getUI<ui::UIAudienceAttack>(), 0);
    EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
    m_Flags &= ~COMMAND_FLAG_RING;
}

void CommandWork::closeSubList() {
    g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
    m_Flags &= ~COMMAND_FLAG_SUB_LIST;
}

void CommandWork::closeSubListAndRing() {
    g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
    m_Flags &= ~COMMAND_FLAG_SUB_LIST;
}

void CommandWork::closeSubListAndKeyAssign() {
    g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
    EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
    m_Flags &= ~COMMAND_FLAG_KEY_ASSIGN_LIST;
}

void CommandWork::cancelSubList() {
    PlayCommandListOut(g_BattleWork->m_UIManager->getUI<ui::UICommandList>());
    m_Flags &= ~COMMAND_FLAG_SUB_LIST;
}

void CommandWork::cancelRingList() {
    PlayCommandListOut(g_BattleWork->m_UIManager->getUI<ui::UICommandList>());
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
    m_Flags &= ~COMMAND_FLAG_RING_LIST;
}

void CommandWork::closeOperationList() {
    g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
    m_Flags &= ~COMMAND_FLAG_OPERATION_LIST;
}

void CommandWork::cancelOperationList() {
    PlayCommandListOut(g_BattleWork->m_UIManager->getUI<ui::UICommandList>());
    m_Flags &= ~COMMAND_FLAG_OPERATION_LIST;
}

void CommandWork::closeOperationListAndRing() {
    g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
    m_Flags &= ~COMMAND_FLAG_OPERATION_LIST;
}

// A random number from 0 to |max| - 1 (0 for 0).
static inline s32 irand(s32 max) {
    if (max == 0) {
        return 0;
    }
    std::uniform_int_distribution<s32> dist(0, std::abs(max) - 1);
    return dist(math::g_RandomEngine);
}

unit::BTLUNIT* AudienceWork::findTargetEnemy() {
    s32 ids[UNIT_MAX];
    u64 i = 0;
    s32 num = 0;
    for (; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr) {
            continue;
        }
        s32 body = -1;
        for (unit::UNITPARTS* parts = unit->m_Parts; parts != nullptr; parts = parts->m_Next) {
            if (parts->m_Attribute & unit::PARTSATTR_Body) {
                body = parts->getId();
                break;
            }
        }
        unit::BTLUNIT* owner = g_BattleWork->getUnit(static_cast<s32>(i));
        unit::UNITPARTS* parts = owner != nullptr ? owner->getParts(body) : nullptr;
        if (unit->m_Belong == unit::BTL_BELONG_MONSTER && unit->m_Hp > 0 &&
            !(parts->m_Attribute & unit::PARTSATTR_NoSelect)) {
            ids[num] = i;
            num++;
        }
    }
    if (num == 0) {
        return nullptr;
    }
    s32 id = ids[irand(num)];
    return g_BattleWork->getUnit(id);
}

void AudienceWork::addTargetNum(f32 num, f32 exNum) {
    m_TargetExtraNum += exNum;
    if (m_TargetExtraNum > 0.0f && num < 0.0f) {
        m_TargetExtraNum += num;
        num = 0.0f;
        if (m_TargetExtraNum < 0.0f) {
            num = m_TargetExtraNum;
            m_TargetExtraNum = 0.0f;
        }
    } else if (m_TargetExtraNum < 0.0f && num > 0.0f) {
        m_TargetExtraNum += num;
        num = 0.0f;
        if (m_TargetExtraNum > 0.0f) {
            num = m_TargetExtraNum;
            m_TargetExtraNum = 0.0f;
        }
    }
    if (num != 0.0f) {
        f32 base = m_BaseNum;
        f32 target = m_TargetNum;
        f32 step = 0.0f;
        do {
            if (num > 0.0f) {
                step = std::fmin(num, 1.0f);
                num -= step;
                if (num < 0.0f) {
                    num = 0.0f;
                }
            }
            if (num < 0.0f) {
                step = std::fmax(num, -1.0f);
                num -= step;
                if (num > 0.0f) {
                    num = 0.0f;
                }
            }
            if (step > 0.0f && static_cast<s32>((target / base - 1.0f) * 4.0f) > 0) {
                target += step / (static_cast<s32>((target / base - 1.0f) * 4.0f) + 1.0f);
            } else if (step < 0.0f && static_cast<s32>((target / base - 1.0f) * 4.0f) < 0) {
                target -= step / (static_cast<s32>((target / base - 1.0f) * 4.0f) - 1.0f);
            } else {
                target += step;
            }
        } while (num != 0.0f);
        m_TargetNum = target;
    }
    if (m_TargetNum < 0.0f) {
        m_TargetNum = 0.0f;
    }
    if (m_TargetNum > m_Max) {
        m_TargetNum = m_Max;
    }
    if (m_TargetExtraNum < -1000.0f) {
        m_TargetExtraNum = -1000.0f;
    } else if (m_TargetExtraNum > 1000.0f) {
        m_TargetExtraNum = 1000.0f;
    }
}

void AudienceWork::changePhase(s32 phase) {
    switch (phase) {
    case seq::BTLSEQ_PHASE_PLAYER:
        if (m_BaseFlags & (BATTLE_AUDIENCEBASE_FLAG_SAC_LECTURE | BATTLE_AUDIENCEBASE_FLAG_AUDIENCE_LECTURE)) {
            break;
        }
        for (s32 i = 0; i < AUDIENCE_MAX; i++) {
            AudienceMember* member = &m_Members[i];
            if ((member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_YAKUTATAZU |
                                    BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                member->m_Status == AUDIENCE_STATUS_ITEMON) {
                if (member->m_ItemOnIndex != -1) {
                    m_Items[member->m_ItemOnIndex].m_Flags = 0;
                }
                member->m_ItemOnIndex = -1;
                changeStatus(i, AUDIENCE_STATUS_WAIT);
            }
        }
        for (s32 i = 0; i < AUDIENCE_ITEM_MAX; i++) {
            if (m_Items[i].m_Seq < 2) {
                m_Items[i].m_Flags = 0;
            }
        }
        break;
    case seq::BTLSEQ_PHASE_MONSTER:
        decideThrowItem();
        m_BaseFlags |= BATTLE_AUDIENCEBASE_FLAG_PHASE_TRG;
        m_MonsterPhaseCount = 0;
        break;
    }
}

void AudienceWork::changeStatus(s32 no, s32 status) {
    AudienceMember* member = &m_Members[no];
    while (member->m_Flags & BATTLE_AUDIENCE_FLAG_ENABLE) {
        if (!(member->m_Flags & BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) {
            member->m_Rotate = math::Vec3(0.0f, 0.0f, 0.0f);
            member->m_Skew = math::Vec3(0.0f, 0.0f, 0.0f);
            member->m_Stretch = math::Vec3(1.0f, 1.0f, 1.0f);
            member->m_AddColor.r = 0;
            member->m_AddColor.g = 0;
            member->m_AddColor.b = 0;
            member->m_AddColor.a = 255;
            member->m_StatusChanged = true;
            member->m_PoseLock = false;
            member->m_OutOfScreenCtrl = false;
            member->m_PolyAnimCount = 0.0f;
            member->m_Move = math::Vec3(0.0f, 0.0f, 0.0f);
            member->m_Seq = 0;
            member->m_Count = 0.0f;
            member->m_Params[0] = 0.0f;
            member->m_Params[1] = 0.0f;
            member->m_Params[2] = 0.0f;
            member->m_Status = status;
            if (member->m_Event.get() != nullptr) {
                as::g_Manager->stopContext(member->m_Event, true);
                member->m_Event.reset();
            }
            return;
        }
        no--;
        if (no < 0) {
            return;
        }
        member = &m_Members[no];
    }
}

// The seats of each row of the audience for each stage set (PouchData::batStageSet), centred in
// the row's AUDIENCE_COLUMNS.
static const s32 s_RowSeats[4][AUDIENCE_ROW_NUM] = {
    {18, 16, 16, 0, 0, 0, 0, 0, 0, 0},
    {18, 18, 18, 16, 16, 14, 0, 0, 0, 0},
    {20, 20, 20, 20, 18, 18, 18, 16, 0, 0},
    {20, 20, 20, 20, 20, 20, 20, 20, 20, 20},
};
// How much an empty seat of each row and of each column weighs when a newcomer picks one: the
// front rows and the middle columns first.
static const s32 s_RowWeight[AUDIENCE_ROW_NUM] = {10000, 1000, 100, 10, 5, 2, 1, 1, 1, 1};
static const s32 s_ColumnWeight[AUDIENCE_COLUMNS] = {1, 1, 2, 2, 4, 4, 8, 8, 16, 16, 16, 16, 8, 8, 4, 4, 2, 2, 1, 1};

bool AudienceWork::entry(s32 no, s32 kind, s32 status) {
    AudienceMember* member = &m_Members[no];
    if (!g_AudienceKindParams[static_cast<u32>(kind)].m_Large) {
        if (member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) {
            return false;
        }
        resetMember(no);
        new (member) AudienceMember();
        member->m_Flags = BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_DRAW;
        f32 x = (no % AUDIENCE_COLUMNS) * 25.0f + -235.0f;
        bool narrow = kind == AUDIENCE_KIND_PAKKUN;
        s32 half = narrow ? 1 : 4;
        s32 shift = irand(narrow ? 3 : 9) - half;
        x += shift;
        m_Members[no].m_Position.set_x(x);
        m_Members[no].m_HomePosition.set_x(x);
        setupMember(no, kind, status);
        return true;
    }
    if (no % 2 == 1) {
        return false;
    }
    if (member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) {
        return false;
    }
    resetMember(no);
    new (member) AudienceMember();
    member->m_Flags = BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_DRAW | BATTLE_AUDIENCE_FLAG_L_SIZE;
    f32 x = (no % AUDIENCE_COLUMNS) * 25.0f + -235.0f + 12.5f;
    bool narrow = kind == AUDIENCE_KIND_HEAVY_BOMB;
    s32 half = narrow ? 1 : 4;
    s32 shift = irand(narrow ? 3 : 9) - half;
    x += shift;
    m_Members[no].m_Position.set_x(x);
    m_Members[no].m_HomePosition.set_x(x);
    setupMember(no, kind, status);
    AudienceMember* second = member + 1;
    resetMember(no + 1);
    new (second) AudienceMember();
    second->m_Flags = BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED;
    return true;
}

s32 AudienceWork::pickEmptySeat() {
    s32 seats[AUDIENCE_MAX];
    s32 weights[AUDIENCE_MAX];
    s32 num = 0;
    s32 total = 0;
    s16 stageSet = pouch::g_PouchData->batStageSet;
    for (s32 row = 0; row < AUDIENCE_ROW_NUM; row++) {
        s32 count = s_RowSeats[stageSet][row];
        if (count < 1) {
            continue;
        }
        s32 start = (AUDIENCE_COLUMNS - count) / 2;
        for (s32 i = 0, column = start; i < count; i++, column++) {
            s32 no = row * AUDIENCE_COLUMNS + column;
            if (!(m_Members[no].m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED))) {
                s32 weight = s_RowWeight[row] * s_ColumnWeight[column] + 1;
                seats[num] = no;
                weights[num] = num == 0 ? weight : weights[num - 1] + weight;
                num++;
                total += weight;
            }
        }
    }
    f32 rate = irand(0x8000);
    s32 pick = static_cast<s32>(total * rate / 32767.0f);
    for (s32 i = 0; i < num; i++) {
        if (weights[i] > pick) {
            return seats[i];
        }
    }
    return -1;
}

// Whether member `m` is free and waiting, as joy needs it.
static inline bool IsJoyMember(const AudienceMember* m) {
    return (m->m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE && m->m_ItemOnIndex == -1 &&
           static_cast<u32>(m->m_Status) <= AUDIENCE_STATUS_WAIT_JUMP;
}

void AudienceWork::declareACBad(data::WEAPON* weapon) {
    s32 num = 0;
    s64 i = 0;
    AudienceMember* member = m_Members;
    while (i < AUDIENCE_MAX) {
        num += IsJoyMember(member);
        i++;
        member++;
    }
    if (num != 0) {
        joy(100, 0, 0, 0);
        if (data::GetDamageFunction(weapon->m_DamageFunction) == weapon::weaponGetPowerFromMarioHammerLv) {
            requestEvent(AUDIENCE_EVENT_HAMMER, -1);
        }
    }
    m_BaseFlags |= BATTLE_AUDIENCEBASE_FLAG_ATTACK_AC_BAD;
}

void AudienceWork::leaveBooing() {
    addTargetNum(m_BaseNum * -0.25f, 0.0f);
    soundBooing();
}

void AudienceWork::leaveWithEvent() {
    addTargetNum(m_BaseNum * -0.099999994f, 0.0f);
    requestEvent(AUDIENCE_EVENT_LEAVE, -1);
}

void AudienceWork::enterFew() {
    addTargetNum(m_BaseNum * 0.02f, 0.0f);
}

s32 AudienceWork::detectPakkunEatTarget(s32 no) {
    s32 side = irand(2);
    s32 column = no % AUDIENCE_COLUMNS;
    s32 left;
    s32 right;
    if (side == 0) {
        left = static_cast<u32>(column - 1) < AUDIENCE_COLUMNS ? getFreeMember(no - 1) : -1;
        right = static_cast<u32>(column + 1) < AUDIENCE_COLUMNS ? getFreeMember(no + 1) : -1;
        if (left != -1) {
            return left;
        }
        return right;
    } else {
        right = static_cast<u32>(column + 1) < AUDIENCE_COLUMNS ? getFreeMember(no + 1) : -1;
        left = static_cast<u32>(column - 1) < AUDIENCE_COLUMNS ? getFreeMember(no - 1) : -1;
        if (right == -1) {
            return left;
        }
        return right;
    }
}

void AudienceWork::joyEnding(s32 kind) {
    switch (kind) {
    case 0:
        joy(100, 0, 0, 0);
        break;
    case 1:
        joy(0, 100, 0, 1);
        break;
    case 2:
        joy(70, 30, 0, 2);
        break;
    case 3:
        switch (m_JoyEndingCount) {
        case 0:
            joy(50, 40, 10, 3);
            break;
        default:
            joy(50, 40, 10, 3);
            break;
        case 1:
            joy(40, 40, 20, 3);
            break;
        case 2:
            joy(30, 40, 30, 3);
            break;
        case 3:
            joy(20, 40, 40, 3);
            break;
        case 4:
            joy(10, 40, 50, 3);
            break;
        }
        m_JoyEndingCount = m_JoyEndingCount < 4 ? m_JoyEndingCount + 1 : 4;
        break;
    }
}

inline void AudienceWork::joyMember(s32 no, s32 raiseRate, s32 jumpRate, s32 jump2Rate, f32 time) {
    AudienceMember* member = &m_Members[no];
    if ((member->m_Flags & AUDIENCE_FLAG_FREE_MASK) != BATTLE_AUDIENCE_FLAG_ENABLE ||
        member->m_ItemOnIndex != -1 ||
        static_cast<u32>(member->m_Status) > AUDIENCE_STATUS_WAIT_JUMP) {
        return;
    }
    if (member->m_Kind != AUDIENCE_KIND_PAKKUN) {
        s32 rate = irand(raiseRate + jumpRate + jump2Rate);
        if (rate >= raiseRate) {
            if (rate < raiseRate + jumpRate) {
                changeStatus(no, AUDIENCE_STATUS_JOY_JUMP);
            } else if (rate < raiseRate + jumpRate + jump2Rate) {
                changeStatus(no, AUDIENCE_STATUS_JOY_JUMP2);
            }
            return;
        }
    }
    changeStatus(no, AUDIENCE_STATUS_JOY_RAISE_ARM);
    member->m_Params[0] = time;
}

void AudienceWork::joy(s32 raiseRate, s32 jumpRate, s32 jump2Rate, s32 kind) {
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        if (kind == 3) {
            joyMember(i, raiseRate, jumpRate, jump2Rate, 3.0f);
        } else {
            joyMember(i, raiseRate, jumpRate, jump2Rate, 2.0f);
        }
    }
}

// The suffix of the audience's voices for each stage set (PouchData::batStageSet).
// FAKE: `used` keeps the table one of pointers (docs/FAKES.md).
__attribute__((used)) static const char* const s_StageVoiceSuffix[] = {
    "_Gymnasium",
    "_SmallTheater",
    "_LargeTheater",
    "_OperaHouse",
};

// The name of one of the audience's voices: `name` with the suffix of the stage set, and
// "_NoVoice" when 70% of the audience or more are Piranha Plants.
static std::string MakeAudienceVoiceName(const char* name) {
    s64 stageSet = pouch::g_PouchData->batStageSet;
    std::string result(name);
    result += s_StageVoiceSuffix[stageSet];
    s32 num = 0;
    s32 pakkun = 0;
    AudienceWork* audience = g_BattleWork->m_Audience;
    s64 i = 0;
    AudienceMember* member = audience->m_Members;
    while (i < AUDIENCE_MAX) {
        if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE) {
            num++;
            if (member->m_Kind == AUDIENCE_KIND_PAKKUN) {
                pakkun++;
            }
        }
        i++;
        member++;
    }
    if (num > 0 && pakkun * 100 / num >= 70) {
        result += "_NoVoice";
    }
    return result;
}

// The name of one of the audience's voices, made by MakeAudienceVoiceName (0x71006d78a0).
class AudienceVoiceName {
public:
    explicit AudienceVoiceName(const char* name);

    const char* c_str() const { return m_Name.c_str(); }

    std::string m_Name;
};

AudienceVoiceName::AudienceVoiceName(const char* name) : m_Name(MakeAudienceVoiceName(name)) {}

void AudienceWork::soundEnter() {
    AudienceSound* sound = m_Sound;
    s32 num = 0;
    s64 i = 0;
    AudienceMember* member = m_Members;
    while (i < AUDIENCE_MAX) {
        if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
            !(member->m_Status >= AUDIENCE_STATUS_ESCAPE && member->m_Status <= AUDIENCE_STATUS_DAMAGE_ESCAPE)) {
            num++;
        }
        i++;
        member++;
    }
    const char* name;
    if (num == 0) {
        return;
    } else if (num == 1) {
        name = "V_BTL_Audience_BattleStart_In1";
    } else if (num < 6) {
        name = "V_BTL_Audience_BattleStart_In2";
    } else if (num < 16) {
        name = "V_BTL_Audience_BattleStart_In3";
    } else if (num < 31) {
        name = "V_BTL_Audience_BattleStart_In4";
    } else if (num < 51) {
        name = "V_BTL_Audience_BattleStart_In5";
    } else if (num < 76) {
        name = "V_BTL_Audience_BattleStart_In6";
    } else if (num < 101) {
        name = "V_BTL_Audience_BattleStart_In7";
    } else if (num < 151) {
        name = "V_BTL_Audience_BattleStart_In8";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_BattleStart_In9";
    } else {
        return;
    }
    sound->m_Enter =
        snd::se::Play("audience_enter", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
}

// Whether `member` is in the audience and awake: a sleeping member counts from its second turn
// of sleep.
static inline bool IsAwakeMember(const AudienceMember* member) {
    return (member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
           (member->m_Status != AUDIENCE_STATUS_SLEEP || member->m_Seq >= 2);
}

// The number of members in the audience that are awake.
static inline s32 GetAwakeNum() {
    s32 num = 0;
    s64 i = 0;
    AudienceMember* member = g_BattleWork->m_Audience->m_Members;
    while (i < AUDIENCE_MAX) {
        if (IsAwakeMember(member)) {
            num++;
        }
        i++;
        member++;
    }
    return num;
}

// The step of the audience's voices for `num` members: 1 for one, up to 9 for 151 to 200, 0 for
// none or more.
static inline s32 GetVoiceStep(s32 num) {
    if (num == 0) {
        return 0;
    }
    if (num < 2) {
        return 1;
    }
    if (num < 6) {
        return 2;
    }
    if (num < 16) {
        return 3;
    }
    if (num < 31) {
        return 4;
    }
    if (num < 51) {
        return 5;
    }
    if (num < 76) {
        return 6;
    }
    if (num < 101) {
        return 7;
    }
    if (num < 151) {
        return 8;
    }
    if (num <= AUDIENCE_MAX) {
        return 9;
    }
    return 0;
}

// The number of the voices of each kind (AUDIENCE_KIND_*) out of a number, shared by the number
// of awake members of each kind that are not entering (0x71006d8120). Luigi gets one voice at most.
class AudienceVoiceNum {
public:
    explicit AudienceVoiceNum(s32 num);

    std::vector<s32> m_Num;
};

// Whether `member` is in the audience, has finished entering and is awake.
static inline bool IsVoiceMember(const AudienceMember* member) {
    return (member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
           member->m_Status != AUDIENCE_STATUS_ENTER && member->m_Status != AUDIENCE_STATUS_ENTER_SIDE &&
           (member->m_Status != AUDIENCE_STATUS_SLEEP || member->m_Seq >= 2);
}

// The body of AudienceVoiceNum's constructor.
static inline std::vector<s32> CalcVoiceNum(s32 num) {
    std::vector<s32> kindNum(AUDIENCE_KIND_NUM);
    std::vector<s32> voiceNum(AUDIENCE_KIND_NUM);
    for (s32 kind = 0; kind < AUDIENCE_KIND_NUM; kind++) {
        kindNum[kind] = 0;
        voiceNum[kind] = 0;
    }
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        AudienceMember* member = GetAudienceMember(i);
        if (IsVoiceMember(member)) {
            // main indexes with the kind zero-extended.
            kindNum[static_cast<u32>(member->m_Kind)]++;
        }
    }
    s32 total = 0;
    for (s32 kind = 0; kind <= AUDIENCE_KIND_LUIGI; kind++) {
        total += kindNum[kind];
    }
    s32 rest = num;
    for (s32 kind = AUDIENCE_KIND_LUIGI; kind >= 0; kind--) {
        f32 rate = static_cast<f32>(kindNum[kind]) / total;
        s32 n = static_cast<s32>(rate * num);
        if (kind == AUDIENCE_KIND_LUIGI && rate > 0.0f) {
            n = 1;
        }
        voiceNum[kind] = n;
        rest -= n;
        if (rest <= 0) {
            return voiceNum;
        }
    }
    for (s32 i = 0; i < 1000; i++) {
        s32 kind = math::Randi(AUDIENCE_KIND_LUIGI);
        if (static_cast<f32>(kindNum[kind]) / total > 0.0f) {
            voiceNum[kind]++;
            rest--;
            if (rest <= 0) {
                break;
            }
        }
    }
    return voiceNum;
}

AudienceVoiceNum::AudienceVoiceNum(s32 num) : m_Num(CalcVoiceNum(num)) {}

// Swaps two members of `seats` picked at random.
static inline void SwapRandomSeats(std::vector<AudienceMember*>& seats) {
    s32 size = seats.size();
    if (size != 0) {
        s32 a = irand(size);
        s32 b = irand(size);
        AudienceMember* member = seats[a];
        seats[a] = seats[b];
        seats[b] = member;
    }
}

// Sorts the members in the front rows into `groups` by where they sit, `num`
// (AudienceVoiceNum) of each kind; Luigi goes first in his group. With `noEscaping` the members
// that are escaping are not counted for the middle seats (0x71006d85a0).
void SortVoiceMembers(std::vector<s32> num, std::vector<std::vector<AudienceMember*>>* groups, bool noEscaping) {
    s32 count = 0;
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        AudienceMember* member = GetAudienceMember(i);
        if (IsAwakeMember(member)) {
            if (!noEscaping) {
                count++;
            } else if (!(member->m_Status >= AUDIENCE_STATUS_ESCAPE &&
                         member->m_Status <= AUDIENCE_STATUS_DAMAGE_ESCAPE)) {
                count++;
            }
        }
    }
    std::vector<AudienceMember*> seats[AUDIENCE_VOICE_GROUP_NUM];
    s32 stageSet = pouch::g_PouchData->batStageSet;
    for (s32 no = 0; no < AUDIENCE_VOICE_ROW_NUM * AUDIENCE_COLUMNS; no++) {
        if (!IsAudienceSeated(no)) {
            continue;
        }
        AudienceMember* member = GetAudienceMember(no);
        if (member->m_Status == AUDIENCE_STATUS_ENTER || member->m_Status == AUDIENCE_STATUS_ENTER_SIDE) {
            continue;
        }
        if (member->m_Status == AUDIENCE_STATUS_SLEEP && member->m_Seq < 2) {
            continue;
        }
        f32 x = member->m_Position.get_x() * ui::g_DispScale;
        if (x < -20.0f) {
            if (stageSet >= 3) {
                seats[3].push_back(member);
            }
        } else if (x < -16.25f) {
            if (stageSet >= 2) {
                seats[7].push_back(member);
            }
        } else if (x < -10.5f) {
            if (stageSet >= 1) {
                seats[5].push_back(member);
            }
        } else if (x < -3.75f) {
            seats[1].push_back(member);
        } else if (x < 3.75f) {
            if (count < 15 || member->m_Kind == AUDIENCE_KIND_LUIGI) {
                seats[9].push_back(member);
            }
        } else if (x < 10.5f) {
            seats[2].push_back(member);
        } else if (x < 16.25f) {
            if (stageSet >= 1) {
                seats[6].push_back(member);
            }
        } else if (x < 20.0f) {
            if (stageSet >= 2) {
                seats[8].push_back(member);
            }
        } else {
            if (stageSet >= 3) {
                seats[4].push_back(member);
            }
        }
    }
    for (s32 g = 1; g < AUDIENCE_VOICE_GROUP_NUM; g++) {
        SwapRandomSeats(seats[g]);
    }
    for (s32 kind = 0; kind < AUDIENCE_KIND_LUIGI; kind++) {
        s32 rest = num[kind];
        while (rest > 0) {
            s32 prev = rest;
            for (s32 g = 1; g < AUDIENCE_VOICE_GROUP_NUM; g++) {
                s32 size = seats[g].size();
                if (size == 0) {
                    continue;
                }
                if ((*groups)[g].size() == 0) {
                    for (s32 j = 0; j < size; j++) {
                        AudienceMember* member = seats[g][j];
                        if (member->m_Kind == kind) {
                            (*groups)[g].push_back(member);
                            rest--;
                            break;
                        }
                    }
                }
                if (prev != rest) {
                    break;
                }
            }
            if (prev == rest) {
                for (s32 g = 1; g < AUDIENCE_VOICE_GROUP_NUM; g++) {
                    s32 size = seats[g].size();
                    if (size == 0) {
                        continue;
                    }
                    for (s32 j = 0; j < size; j++) {
                        AudienceMember* member = seats[g][j];
                        if (member->m_Kind == kind) {
                            (*groups)[g].push_back(member);
                            rest--;
                            break;
                        }
                    }
                    if (prev != rest) {
                        break;
                    }
                }
                if (prev == rest) {
                    rest--;
                }
            }
        }
    }
    if (num[AUDIENCE_KIND_LUIGI] != 0) {
        for (s32 g = 1; g < AUDIENCE_VOICE_GROUP_NUM; g++) {
            s32 size = seats[g].size();
            for (s32 j = 0; j < size; j++) {
                AudienceMember* luigi = seats[g][j];
                if (luigi->m_Kind == AUDIENCE_KIND_LUIGI) {
                    std::vector<AudienceMember*>& group = (*groups)[g];
                    if (group.size() == 0) {
                        group.push_back(luigi);
                    } else {
                        AudienceMember* first = group[0];
                        group[0] = luigi;
                        (*groups)[g].push_back(first);
                    }
                    return;
                }
            }
        }
    }
}

// Stops `voice` if it is still playing.
static inline void StopVoice(snd::VoiceHandle& voice, f32 fade) {
    if (voice.isValid()) {
        snd::se::Stop(voice, snd::Fade(fade));
    }
}

void StopCrisisVoices() {
    AudienceSound* sound = g_BattleWork->m_Audience->m_Sound;
    if (sound->m_Crisis) {
        for (s64 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
            std::vector<AudienceMember*>& group = sound->m_CrisisGroups[i];
            s32 num = group.size();
            for (s32 j = 0; j < num; j++) {
                AudienceMember* member = group[j];
                if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                    member->m_CrisisVoice.isValid()) {
                    StopVoice(member->m_CrisisVoice, 0.0f);
                }
            }
        }
    }
    snd::se::Stop(sound->m_ReactionVoice, snd::Fade(500.0f));
    snd::se::Stop(sound->m_SubVoice, snd::Fade(500.0f));
    snd::se::Stop(sound->m_Enter, snd::Fade(500.0f));
    sound->m_Crisis = false;
}

void StopBingoVoice() {
    snd::se::Stop(g_BattleWork->m_Audience->m_Sound->m_BingoVoice, snd::Fade(500.0f));
    StopCrisisVoices();
}

// Plays `voice` (one of the voices of `member`'s kind) for the stage set at the member.
static inline snd::VoiceHandle PlayMemberVoice(const AudienceMember* member, const char* voice, f32 wait, f32 vol) {
    s64 stageSet = pouch::g_PouchData->batStageSet;
    std::string name(voice);
    name += s_StageVoiceSuffix[stageSet];
    return snd::se::Play("", name.c_str(), member->m_SoundHandle, snd::Fade(0.0f), wait, vol);
}

snd::VoiceHandle AudienceWork::playVoice(AudienceMember* member, s32 type, f32 wait) {
    const char* voice = member->m_KindData->m_Voices[type];
    s64 stageSet = pouch::g_PouchData->batStageSet;
    std::string name(voice);
    name += s_StageVoiceSuffix[stageSet];
    return snd::se::Play("", name.c_str(), member->m_SoundHandle, snd::Fade(0.0f), wait, 1.0f);
}

snd::VoiceHandle AudienceWork::playVoice(AudienceMember* member, const char* name, f32 wait) {
    s64 stageSet = pouch::g_PouchData->batStageSet;
    std::string voice(name);
    voice += s_StageVoiceSuffix[stageSet];
    return snd::se::Play("", voice.c_str(), member->m_SoundHandle, snd::Fade(0.0f), wait, 1.0f);
}

void AudienceWork::soundCheer() {
    AudienceSound* sound = m_Sound;
    s32 num = GetAwakeNum();
    const char* name = nullptr;
    if (num == 1) {
        name = "V_BTL_Audience_Cheers1";
    } else if (num == 0) {
    } else if (num < 6) {
        name = "V_BTL_Audience_Cheers2";
    } else if (num < 16) {
        name = "V_BTL_Audience_Cheers3";
    } else if (num < 31) {
        name = "V_BTL_Audience_Cheers4";
    } else if (num < 51) {
        name = "V_BTL_Audience_Cheers5";
    } else if (num < 76) {
        name = "V_BTL_Audience_Cheers6";
    } else if (num < 101) {
        name = "V_BTL_Audience_Cheers7";
    } else if (num < 151) {
        name = "V_BTL_Audience_Cheers8";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Cheers9";
    }
    if (name != nullptr) {
        sound->m_ReactionVoice =
            snd::se::Play("audience_cheers", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            PlayMemberVoice(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_Cheers], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

void AudienceWork::soundGreatCheersEx() {
    AudienceSound* sound = m_Sound;
    if (sound->m_BurstVoice.isValid()) {
        snd::se::Stop(sound->m_BurstVoice, snd::Fade(0.0f));
        sound->m_BurstVoice.clear();
    }
    if (!sound->m_BurstVoice.isValid()) {
        s32 num = GetAwakeNum();
        const char* name = nullptr;
        if (num == 0) {
        } else if (num == 1) {
            name = "V_BTL_Audience_GreatCheers1";
        } else if (num < 6) {
            name = "V_BTL_Audience_GreatCheers2";
        } else if (num < 16) {
            name = "V_BTL_Audience_GreatCheers3";
        } else if (num < 31) {
            name = "V_BTL_Audience_GreatCheers4";
        } else if (num < 51) {
            name = "V_BTL_Audience_GreatCheers5";
        } else if (num < 76) {
            name = "V_BTL_Audience_GreatCheers6";
        } else if (num < 101) {
            name = "V_BTL_Audience_GreatCheers7";
        } else if (num < 151) {
            name = "V_BTL_Audience_GreatCheers8";
        } else if (num <= AUDIENCE_MAX) {
            name = "V_BTL_Audience_GreatCheers9";
        }
        if (name != nullptr) {
            sound->m_BurstVoice =
                snd::se::Play("audience_cheers", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            member->m_GreatCheers = PlayMemberVoice(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_GreatCheers], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

void AudienceWork::soundSurprise() {
    AudienceSound* sound = m_Sound;
    if (!sound->m_BurstVoice.isValid()) {
        s32 num = GetAwakeNum();
        const char* name = nullptr;
        if (num == 0) {
        } else if (num == 1) {
            name = "V_BTL_Audience_Surprise1";
        } else if (num < 6) {
            name = "V_BTL_Audience_Surprise2";
        } else if (num < 16) {
            name = "V_BTL_Audience_Surprise3";
        } else if (num < 31) {
            name = "V_BTL_Audience_Surprise4";
        } else if (num < 51) {
            name = "V_BTL_Audience_Surprise5";
        } else if (num < 76) {
            name = "V_BTL_Audience_Surprise6";
        } else if (num < 101) {
            name = "V_BTL_Audience_Surprise7";
        } else if (num < 151) {
            name = "V_BTL_Audience_Surprise8";
        } else if (num <= AUDIENCE_MAX) {
            name = "V_BTL_Audience_Surprise9";
        }
        if (name != nullptr) {
            sound->m_BurstVoice =
                snd::se::Play("audience_cheers", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            PlayMemberVoice(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_Surprise], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

void AudienceWork::soundCrisis() {
    AudienceSound* sound = m_Sound;
    sound->m_Crisis = true;
    sound->m_CrisisType = AUDIENCE_SOUND_TYPE_Surprise;
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            member->m_CrisisVoice = PlayMemberVoice(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_Surprise], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

void AudienceWork::soundBooing() {
    AudienceSound* sound = m_Sound;
    s32 num = GetAwakeNum();
    const char* name = nullptr;
    if (num == 1) {
        name = "V_BTL_Audience_Booing1";
    } else if (num == 0) {
    } else if (num < 6) {
        name = "V_BTL_Audience_Booing2";
    } else if (num < 16) {
        name = "V_BTL_Audience_Booing3";
    } else if (num < 31) {
        name = "V_BTL_Audience_Booing4";
    } else if (num < 51) {
        name = "V_BTL_Audience_Booing5";
    } else if (num < 76) {
        name = "V_BTL_Audience_Booing6";
    } else if (num < 101) {
        name = "V_BTL_Audience_Booing7";
    } else if (num < 151) {
        name = "V_BTL_Audience_Booing8";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Booing9";
    }
    if (name != nullptr) {
        sound->m_ReactionVoice =
            snd::se::Play("audience_booing", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            PlayMemberVoice(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_Booing], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

void AudienceWork::soundEscape() {
    AudienceSound* sound = m_Sound;
    s32 num = GetAwakeNum();
    const char* name = nullptr;
    if (num == 1) {
        name = "V_BTL_Audience_Escape1";
    } else if (num == 0) {
    } else if (num < 6) {
        name = "V_BTL_Audience_Escape2";
    } else if (num < 16) {
        name = "V_BTL_Audience_Escape3";
    } else if (num < 31) {
        name = "V_BTL_Audience_Escape4";
    } else if (num < 51) {
        name = "V_BTL_Audience_Escape5";
    } else if (num < 76) {
        name = "V_BTL_Audience_Escape6";
    } else if (num < 101) {
        name = "V_BTL_Audience_Escape7";
    } else if (num < 151) {
        name = "V_BTL_Audience_Escape8";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Escape9";
    }
    if (name != nullptr) {
        sound->m_ReactionVoice =
            snd::se::Play("audience_escape", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            PlayMemberVoice(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_Booing], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

void AudienceWork::soundSpecial() {
    AudienceSound* sound = m_Sound;
    s32 num = GetAwakeNum();
    const char* name = nullptr;
    if (num == 1) {
        name = "V_BTL_Audience_Special1";
    } else if (num == 0) {
    } else if (num < 6) {
        name = "V_BTL_Audience_Special2";
    } else if (num < 16) {
        name = "V_BTL_Audience_Special3";
    } else if (num < 31) {
        name = "V_BTL_Audience_Special4";
    } else if (num < 51) {
        name = "V_BTL_Audience_Special5";
    } else if (num < 76) {
        name = "V_BTL_Audience_Special6";
    } else if (num < 101) {
        name = "V_BTL_Audience_Special7";
    } else if (num < 151) {
        name = "V_BTL_Audience_Special8";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Special9";
    }
    if (name != nullptr) {
        sound->m_ReactionVoice =
            snd::se::Play("audience_cheers", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            PlayMemberVoice(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_Special], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

// Stops the crisis voices and the voices of the audience's reactions.
static inline void StopReactionVoices(f32 fade) {
    AudienceSound* sound = g_BattleWork->m_Audience->m_Sound;
    if (sound->m_Crisis) {
        for (s64 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
            std::vector<AudienceMember*>& group = sound->m_CrisisGroups[i];
            s32 num = group.size();
            for (s32 j = 0; j < num; j++) {
                AudienceMember* member = group[j];
                if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                    member->m_CrisisVoice.isValid()) {
                    StopVoice(member->m_CrisisVoice, fade);
                }
            }
        }
    }
    snd::se::Stop(sound->m_ReactionVoice, snd::Fade(fade));
    snd::se::Stop(sound->m_SubVoice, snd::Fade(500.0f));
    snd::se::Stop(sound->m_Enter, snd::Fade(fade));
    sound->m_Crisis = false;
}

void AudienceWork::soundNoizeStop(f32 fade) {
    AudienceSound* sound = m_Sound;
    sound->m_Noize = false;
    sound->m_NoizeCount = 0;
    if (sound->m_NoizeVoice.isValid()) {
        snd::se::Stop(sound->m_NoizeVoice, snd::Fade(fade));
    }
    StopReactionVoices(fade);
}

void AudienceWork::soundBingoIn(f32 num) {
    AudienceSound* sound = m_Sound;
    if (sound->m_BingoVoice.isValid()) {
        snd::se::Stop(sound->m_BingoVoice, snd::Fade(500.0f));
    }
    s32 n = static_cast<s32>(num);
    s32 stageSet = pouch::g_PouchData->batStageSet;
    if (stageSet == 0) {
        if (n > 50) {
            n = 50;
        }
    } else if (stageSet == 1) {
        if (n > 100) {
            n = 100;
        }
    } else if (stageSet == 2) {
        if (n > 150) {
            n = 150;
        }
    } else if (stageSet == 3) {
        if (n > AUDIENCE_MAX) {
            n = AUDIENCE_MAX;
        }
    }
    const char* name;
    if (n == 0) {
        return;
    } else if (n == 1) {
        name = "V_BTL_Audience_Bingo_In1";
    } else if (n < 6) {
        name = "V_BTL_Audience_Bingo_In2";
    } else if (n < 16) {
        name = "V_BTL_Audience_Bingo_In3";
    } else if (n < 31) {
        name = "V_BTL_Audience_Bingo_In4";
    } else if (n < 51) {
        name = "V_BTL_Audience_Bingo_In5";
    } else if (n < 76) {
        name = "V_BTL_Audience_Bingo_In6";
    } else if (n < 101) {
        name = "V_BTL_Audience_Bingo_In7";
    } else if (n < 151) {
        name = "V_BTL_Audience_Bingo_In8";
    } else if (n <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Bingo_In9";
    } else {
        return;
    }
    sound->m_BingoVoice =
        snd::se::Play("audience_bingo_in", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
}

// Stops `voice` over `fade`.
static inline void StopVoiceNow(snd::Voice* voice, snd::Fade fade) {
    voice->Stop(fade, false);
}

void AudienceWork::soundBingoOut(f32 num, bool onlyPuni) {
    AudienceSound* sound = m_Sound;
    if (sound->m_Crisis) {
        StopCrisisVoices();
    }
    s32 n = static_cast<s32>(num);
    const char* name;
    if (n == 0) {
        goto members;
    } else if (n == 1) {
        name = "V_BTL_Audience_Bingo_Out1";
    } else if (n < 6) {
        name = "V_BTL_Audience_Bingo_Out2";
    } else if (n < 16) {
        name = "V_BTL_Audience_Bingo_Out3";
    } else if (n < 31) {
        name = "V_BTL_Audience_Bingo_Out4";
    } else if (n < 51) {
        name = "V_BTL_Audience_Bingo_Out5";
    } else if (n < 76) {
        name = "V_BTL_Audience_Bingo_Out6";
    } else if (n < 101) {
        name = "V_BTL_Audience_Bingo_Out7";
    } else if (n < 151) {
        name = "V_BTL_Audience_Bingo_Out8";
    } else if (n <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Bingo_Out9";
    } else {
        goto members;
    }
    sound->m_SubVoice =
        snd::se::Play("audience_bingo_out", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
members:
    if (GetAwakeNum() < 1) {
        if (sound->m_NoizeVoice.isValid()) {
            StopVoiceNow(sound->m_NoizeVoice.Get<snd::Voice>(), snd::Fade(500));
            sound->m_NoizeName = nullptr;
        }
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        sound->m_CrisisGroups[i] = groups[i];
    }
    sound->m_Crisis = true;
    sound->m_CrisisType = AUDIENCE_SOUND_TYPE_Bingo_Out;
    f32 wait = 0.0f;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = sound->m_CrisisGroups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = sound->m_CrisisGroups[i][j];
            if (!onlyPuni || member->m_Kind == AUDIENCE_KIND_PUNI) {
                member->m_CrisisVoice = playVoice(member, sound->m_CrisisType, wait);
                wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE_LONG")->value.f;
            }
        }
    }
}

void StopFeverVoice() {
    AudienceSound* sound = g_BattleWork->m_Audience->m_Sound;
    snd::se::Stop(sound->m_FeverVoice, snd::Fade(500.0f));
    // FAKE: Invalidate stores the index before the serial (docs/FAKES.md).
    sound->m_FeverVoice.Invalidate();
    snd::slot::SetVolume("SE_Voice_Audience_Fever", 1.0f, 500.0f);
}

void AudienceWork::soundFever(bool keepVolume) {
    AudienceSound* sound = m_Sound;
    f32 vol;
    if (!keepVolume) {
        vol = 1.0f;
    } else {
        vol = snd::slot::GetVolume("SE_Voice_Audience_Fever");
    }
    if (sound->m_FeverVoice.isValid()) {
        StopFeverVoice();
    }
    if (sound->m_ReactionVoice.isValid()) {
        if (strcmp(sound->m_ReactionVoice.Get<snd::Voice>()->GetName(), "audience_bingo") != 0) {
            AudienceSound* noize = m_Sound;
            noize->m_Noize = false;
            noize->m_NoizeCount = 0;
            if (noize->m_NoizeVoice.isValid()) {
                snd::se::SetVolumeEx(noize->m_NoizeVoice, 0.0f, snd::SND_FADE_NORMAL);
            }
            StopCrisisVoices();
        }
    }
    if (!sound->m_FeverVoice.isValid()) {
        s32 num = GetAwakeNum();
        const char* name = nullptr;
        if (num == 0) {
        } else if (num == 1) {
            name = "V_BTL_Audience_Fever1";
        } else if (num < 6) {
            name = "V_BTL_Audience_Fever2";
        } else if (num < 16) {
            name = "V_BTL_Audience_Fever3";
        } else if (num < 31) {
            name = "V_BTL_Audience_Fever4";
        } else if (num < 51) {
            name = "V_BTL_Audience_Fever5";
        } else if (num < 76) {
            name = "V_BTL_Audience_Fever6";
        } else if (num < 101) {
            name = "V_BTL_Audience_Fever7";
        } else if (num < 151) {
            name = "V_BTL_Audience_Fever8";
        } else if (num <= AUDIENCE_MAX) {
            name = "V_BTL_Audience_Fever9";
        }
        if (name != nullptr) {
            if (vol == 1.0f) {
                sound->m_FeverVoice =
                    snd::se::Play("audience_fever", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
            } else {
                sound->m_FeverVoice =
                    snd::se::Play("audience_fever", AudienceVoiceName(name).c_str(), snd::Fade(5000.0f), 0.0f, 1.0f);
            }
            sound->m_FeverName = name;
        }
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 voiceVol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0,
                                      no, step - 1, false);
            no++;
            member->m_GreatCheers = PlayMemberVoice(
                member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_GreatCheers], wait, voiceVol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
    if (vol == 1.0f) {
        snd::slot::SetVolume("SE_Voice_Audience_Fever", 1.0f, 100.0f);
        sound->m_FeverFullVolume = true;
    } else {
        snd::slot::SetVolume("SE_Voice_Audience_Fever", 0.3f, std::max((vol - 0.3f) * 2000.0f, 0.0f));
        sound->m_FeverFullVolume = false;
    }
}

void AudienceWork::refreshVoiceLoops() {
    AudienceSound* sound = m_Sound;
    if (sound->m_FeverVoice.isValid()) {
        AudienceSound* fever = m_Sound;
        if (!fever->m_FeverVoice.isValid()) {
            return;
        }
        s32 num = GetAwakeNum();
        const char* name;
        if (num == 0) {
            return;
        } else if (num == 1) {
            name = "V_BTL_Audience_Fever1";
        } else if (num < 6) {
            name = "V_BTL_Audience_Fever2";
        } else if (num < 16) {
            name = "V_BTL_Audience_Fever3";
        } else if (num < 31) {
            name = "V_BTL_Audience_Fever4";
        } else if (num < 51) {
            name = "V_BTL_Audience_Fever5";
        } else if (num < 76) {
            name = "V_BTL_Audience_Fever6";
        } else if (num < 101) {
            name = "V_BTL_Audience_Fever7";
        } else if (num < 151) {
            name = "V_BTL_Audience_Fever8";
        } else if (num <= AUDIENCE_MAX) {
            name = "V_BTL_Audience_Fever9";
        } else {
            return;
        }
        if (fever->m_FeverName != nullptr && strcmp(fever->m_FeverName, name) == 0) {
            return;
        }
        if (fever->m_FeverVoice.isValid()) {
            StopVoiceNow(fever->m_FeverVoice.Get<snd::Voice>(), snd::Fade(500));
        }
        fever->m_FeverVoice =
            snd::se::Play("audience_fever", AudienceVoiceName(name).c_str(), snd::Fade(500.0f), 0.0f, 1.0f);
        fever->m_FeverName = name;
        return;
    }
    f32 vol;
    if (sound->m_NoizeVoice.isValid()) {
        vol = sound->m_NoizeVoice.Get<snd::Voice>()->GetVolumeEx();
    } else {
        vol = 1.0f;
    }
    s32 num = GetAwakeNum();
    const char* name = nullptr;
    if (num == 0) {
    } else if (num == 1) {
        name = "V_BTL_Audience_Noisy1_lp";
    } else if (num < 6) {
        name = "V_BTL_Audience_Noisy2_lp";
    } else if (num < 16) {
        name = "V_BTL_Audience_Noisy3_lp";
    } else if (num < 31) {
        name = "V_BTL_Audience_Noisy4_lp";
    } else if (num < 51) {
        name = "V_BTL_Audience_Noisy5_lp";
    } else if (num < 76) {
        name = "V_BTL_Audience_Noisy6_lp";
    } else if (num < 101) {
        name = "V_BTL_Audience_Noisy7_lp";
    } else if (num < 151) {
        name = "V_BTL_Audience_Noisy8_lp";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Noisy9_lp";
    }
    if (name != nullptr) {
        if (sound->m_NoizeName == nullptr || strcmp(sound->m_NoizeName, name) != 0) {
            if (sound->m_NoizeVoice.isValid()) {
                StopVoiceNow(sound->m_NoizeVoice.Get<snd::Voice>(), snd::Fade(500));
            }
            sound->m_NoizeVoice =
                snd::se::Play("audience_booing", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
            sound->m_NoizeName = name;
        }
    } else if (sound->m_NoizeVoice.isValid()) {
        StopVoiceNow(sound->m_NoizeVoice.Get<snd::Voice>(), snd::Fade(500));
        sound->m_NoizeName = nullptr;
    }
    sound->m_Noize = false;
    sound->m_NoizeVolume = 0.5f;
    if (sound->m_NoizeVoice.isValid()) {
        snd::se::SetVolume(sound->m_NoizeVoice, sound->m_NoizeVolume, snd::Fade(0.0f));
        snd::se::SetVolumeEx(sound->m_NoizeVoice, vol, 500.0f);
    }
}

void AudienceWork::requestEvent(s32 kind, s32 param) {
    for (s32 i = 0; i < m_EventNum; i++) {
        if (m_EventKinds[i] == kind) {
            if (param < 0) {
                m_EventParams[i] = param;
            }
            return;
        }
    }
    m_EventKinds[m_EventNum] = kind;
    m_EventParams[m_EventNum] = param;
    m_EventNum++;
}

void AudienceWork::stepTargetNum(f32 num) {
    if (num == 0.0f) {
        return;
    }
    f32 step = 0.0f;
    do {
        if (num > 0.0f) {
            step = std::fmin(num, 1.0f);
            num -= step;
            if (num < 0.0f) {
                num = 0.0f;
            }
        }
        if (num < 0.0f) {
            step = std::fmax(num, -1.0f);
            num -= step;
            if (num > 0.0f) {
                num = 0.0f;
            }
        }
        if (step > 0.0f && getOverRate() > 0) {
            m_TargetNum += step / (getOverRate() + 1.0f);
        } else if (step < 0.0f && getOverRate() < 0) {
            m_TargetNum -= step / (getOverRate() - 1.0f);
        } else {
            m_TargetNum += step;
        }
    } while (num != 0.0f);
}

s32 StageWork::findObject(const char* name) {
    for (s32 i = 0; i < STAGE_OBJECT_MAX; i++) {
        if (m_Objects[i].m_Id != 0 && std::strcmp(m_Objects[i].m_FixData->m_Name, name) == 0) {
            return i;
        }
    }
    return -1;
}

// The stage's script module (0x7102573b28).
static res::ResHandle s_StageScript;

// The part of a battle map object (wld::btl::mobj::Mobj, not mapped yet) the stage uses.
class StageMobj : public wld::HandlePtr {
public:
    // Takes the object out of the battle.
    virtual void remove();
};

// Stops the context `handle` names if it is registered and runs, and empties the handle.
static inline void StopRunningEvent(as::ContextHandle& handle) {
    as::Context* context = handle.get();
    if (context != nullptr && context->m_HandleIndex != as::HandlePtr::INVALID_INDEX &&
        as::g_HandleTable[context->m_HandleIndex].ptr == context &&
        context->m_State == as::Context::STATE_RUNNING) {
        as::ContextHandle running(context);
        as::g_Manager->stopContext(running, true);
        handle.m_Index = as::HandlePtr::INVALID_INDEX;
        handle.m_Serial = 0;
        handle.m_Ptr = nullptr;
    }
}

void StageWork::end() {
    for (s32 i = 0; i < STAGE_OBJECT_MAX; i++) {
        StageObject* object = &m_Objects[i];
        if (object->m_Id > 0) {
            StageMobj* mobj = static_cast<StageMobj*>(object->m_Mobj.util::HandleBase::get());
            if (mobj != nullptr) {
                mobj->remove();
                object->m_Mobj.reset();
            }
        }
    }
    StopRunningEvent(m_Events[0]);
    StopRunningEvent(m_Events[1]);
    StopRunningEvent(m_Events[2]);
    StopRunningEvent(m_Events[3]);
    StopRunningEvent(m_Events[4]);
    StopRunningEvent(m_Events[5]);
    StopRunningEvent(m_Events[6]);
    StopRunningEvent(m_Events[7]);
    StopRunningEvent(m_Events[8]);
    StopRunningEvent(m_Events[9]);
    StopRunningEvent(m_Events[10]);
    StopRunningEvent(m_NozzleTurnEvent[0]);
    StopRunningEvent(m_NozzleTurnEvent[1]);
    StopRunningEvent(m_NozzleTurnEvent[2]);
    StopRunningEvent(m_FogEvent);
    StopRunningEvent(m_FallFrameEvent);
    StopRunningEvent(m_ObjectFallEvent);
    StopRunningEvent(m_AftereffectEvent);
}

// True while the context `handle` names runs.
static inline bool IsBusy(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

// Runs the function `func` of the stage's script as the event of nozzle `nozzle` and sets the
// nozzle's turn state to `turn`, unless the nozzle's event still runs (`busy`: what IsBusy
// said of it).
__attribute__((always_inline)) static inline void RunNozzleEvent(StageWork* stage, u32 nozzle, bool busy,
                                                                 s32 turn, const char* func) {
    as::ContextHandle& event = stage->m_NozzleTurnEvent[nozzle];
    if (busy && !unit::IsRunningEvent(event)) {
        event.reset();
    } else if (unit::IsEventBusy(event)) {
        return;
    }
    stage->m_NozzleTurn[nozzle] = turn;
    as::ContextHandle handle = unit::RunEvent(s_StageScript.getAs<res::ResScript>(), func, nozzle, func, 0);
    event = handle;
    as::Context* context = handle.get();
    if (context != nullptr) {
        context->m_BattleUnitId = nozzle;
    }
}

// Starts turning nozzle `nozzle` unless it turns already (0x71006f0630).
void StartNozzleTurn(u32 nozzle) {
    StageWork* stage = g_BattleWork->m_StageWork;
    if (stage->m_NozzleDir[nozzle] == 1) {
        return;
    }
    RunNozzleEvent(stage, nozzle, IsBusy(stage->m_NozzleTurnEvent[nozzle]), 1, "_nozzle_turn_event");
}

void StageNozzleTurn(s32 nozzle) {
    StageWork* stage = g_BattleWork->m_StageWork;
    s32 dir = stage->m_NozzleDir[static_cast<u32>(nozzle)];
    bool busy = IsBusy(stage->m_NozzleTurnEvent[static_cast<u32>(nozzle)]);
    if (dir != 1) {
        RunNozzleEvent(stage, nozzle, busy, 1, "_nozzle_turn_event");
    } else {
        RunNozzleEvent(stage, nozzle, busy, 0, "_nozzle_return_event");
    }
}

void StageWork::dispellFogFromBomb(const math::Vec3& pos) {
    f32 width = data::GetParamData("BARREL_DISPEL_FOG_WIDTH", 0)->m_Value;
    if (pos.get_x() < -width) {
        if (m_FogTurnCountP > 0) {
            m_FogTurnCountP = 0;
            unit::RunEvent(s_StageScript.getAs<res::ResScript>(), "fog_p_end", 0, "_fog_work_end_p", 0);
        }
    } else {
        if (!(pos.get_x() > width) && m_FogTurnCountP > 0) {
            m_FogTurnCountP = 0;
            unit::RunEvent(s_StageScript.getAs<res::ResScript>(), "fog_p_end", 0, "_fog_work_end_p", 0);
        }
        if (m_FogTurnCountE > 0) {
            m_FogTurnCountE = 0;
            unit::RunEvent(s_StageScript.getAs<res::ResScript>(), "fog_e_end", 0, "_fog_work_end_e", 0);
        }
    }
}

void StageWork::closeWall() {
    if (m_Flags & STAGE_FLAG_WALL_CLOSED) {
        return;
    }
    m_Flags |= STAGE_FLAG_WALL_CLOSED;
    m_CloseWallEvent = unit::RunEvent(s_StageScript.getAs<res::ResScript>(), "_close_wall_event", 0,
                                      "_close_wall_event", 0);
}

bool StageWork::turnFog() {
    bool result;
    if (m_FogTurnCountP > 0) {
        m_FogTurnCountP--;
        if (m_FogTurnCountE > 0) {
            m_FogTurnCountE--;
            result = m_FogTurnCountP != 0 || m_FogTurnCountE != 0;
            if (m_FogTurnCountP == 0 && m_FogTurnCountE == 0) {
                unit::RunEvent(s_StageScript.getAs<res::ResScript>(), "fog_pe_end", 0, "_fog_work_end_pe", 0);
                return result;
            }
            if (m_FogTurnCountP != 0) {
                if (m_FogTurnCountE != 0) {
                    return result;
                }
                unit::RunEvent(s_StageScript.getAs<res::ResScript>(), "fog_e_end", 0, "_fog_work_end_e", 0);
                return result;
            }
        } else {
            if (m_FogTurnCountP != 0) {
                return true;
            }
            result = false;
        }
        unit::RunEvent(s_StageScript.getAs<res::ResScript>(), "fog_p_end", 0, "_fog_work_end_p", 0);
        return result;
    }
    if (m_FogTurnCountE > 0) {
        m_FogTurnCountE--;
        if (m_FogTurnCountE == 0) {
            unit::RunEvent(s_StageScript.getAs<res::ResScript>(), "fog_e_end", 0, "_fog_work_end_e", 0);
            return false;
        }
    }
    return true;
}

s32 StageWork::endFog() {
    if (m_FogTurnCountP > 0) {
        m_FogTurnCountP = 0;
        unit::RunEvent(s_StageScript.getAs<res::ResScript>(), "fog_p_end", 0, "_fog_work_end_p", 0);
    }
    if (m_FogTurnCountE > 0) {
        m_FogTurnCountE = 0;
        unit::RunEvent(s_StageScript.getAs<res::ResScript>(), "fog_e_end", 0, "_fog_work_end_e", 0);
    }
    return 0;
}

as::ContextHandle StageWork::objectFallCheck() {
    if (g_BattleWork->m_BattleFlags & 0x400) {
        return as::ContextHandle();
    }
    if (g_BattleWork->m_BattleFlags & 0x200000) {
        return as::ContextHandle();
    }
    if (unit::IsRunningEvent(m_ObjectFallEvent)) {
        return as::ContextHandle();
    }
    as::ContextHandle event = unit::RunEvent(s_StageScript.getAs<res::ResScript>(), "_object_fall_event", 0,
                                             "_object_fall_event", 0);
    m_ObjectFallEvent = event;
    as::ContextHandle result;
    result = event;
    return result;
}

}  // namespace btl
}  // namespace wld
