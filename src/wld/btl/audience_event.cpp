// The audience's event queue, the Punies it lets in and its target number.
// A unit of their own: main inlines these into AudienceWork::perAct only at link time (it weighs the call sites
// after perAct's branches are threaded, and leaves entryPuni's loop rolled), so the compiler did not see the bodies.

#include <cmath>

#include "pouch/pouch.h"
#include "wld/btl/audience.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/audience/target_num.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"

namespace wld {
namespace btl {

using namespace audience;

void StepTargetNum(AudienceWork& audience, f32 num) {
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
        if (step > 0.0f && audience.getOverRate() > 0) {
            audience.m_TargetNum += step / (audience.getOverRate() + 1.0f);
        } else if (step < 0.0f && audience.getOverRate() < 0) {
            audience.m_TargetNum -= step / (audience.getOverRate() - 1.0f);
        } else {
            audience.m_TargetNum += step;
        }
    } while (num != 0.0f);
}

void AudienceWork::addTargetNum(f32 num, f32 exNum) {
    AddTargetNum(*this, num, exNum);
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

void AudienceWork::entryPuni(s32 num) {
    if (pouch::g_PouchData->starStones == 0 || m_PuniNum < 1 || num < 1) {
        return;
    }
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) {
        return;
    }
    for (s32 i = 0; i < num; i++) {
        s32 no = pickEmptySeat();
        if (no == -1) {
            return;
        }
        if (entry(no, AUDIENCE_KIND_PUNI, AUDIENCE_STATUS_ENTER_SIDE)) {
            m_TargetExtraNum += 1.0f;
        }
    }
}

}  // namespace btl
}  // namespace wld
