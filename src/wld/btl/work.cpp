// The battle's work objects (no RTTI): the command menu (wld::btl::CommandWork), the audience
// (AudienceWork) and the stage (StageData, StageWork). main keeps them in one file: its first
// and last functions reach the same file-local data, and one static initialiser (0x71006f3c40)
// serves the whole range 0x71006cacb0-0x71006f45b0.

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <random>

#include "as/manager.h"
#include "math/random.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/seq/constants.h"

namespace wld {
namespace btl {

using namespace audience;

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

}  // namespace btl
}  // namespace wld
