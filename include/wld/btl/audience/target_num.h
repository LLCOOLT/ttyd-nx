// The audience's target number: AudienceWork::addTargetNum in parts (src/wld/btl/audience_event.cpp).
#pragma once

#include "types.h"
#include "wld/btl/audience.h"

namespace wld {
namespace btl {

/** Adds `num` to the audience's target number step by step, as AudienceWork::stepTargetNum does. */
// FAKE: a second copy for the callers the original inlines it into; stepTargetNum itself is noinline.
void StepTargetNum(AudienceWork& audience, f32 num);

/**
 * Adds `num` to the audience's target number and `exNum` to the extra number beside it, which is used up
 * first by a `num` of the other sign; both are kept in their range.
 */
// FAKE: always_inline: the original inlines addTargetNum into AudienceWork::perAct and calls it
// everywhere else in the audience's code.
static inline __attribute__((always_inline)) void AddTargetNum(AudienceWork& audience, f32 num, f32 exNum) {
    audience.m_TargetExtraNum += exNum;
    if (audience.m_TargetExtraNum > 0.0f && num < 0.0f) {
        audience.m_TargetExtraNum += num;
        num = 0.0f;
        if (audience.m_TargetExtraNum < 0.0f) {
            num = audience.m_TargetExtraNum;
            audience.m_TargetExtraNum = 0.0f;
        }
    } else if (audience.m_TargetExtraNum < 0.0f && num > 0.0f) {
        audience.m_TargetExtraNum += num;
        num = 0.0f;
        if (audience.m_TargetExtraNum > 0.0f) {
            num = audience.m_TargetExtraNum;
            audience.m_TargetExtraNum = 0.0f;
        }
    }
    StepTargetNum(audience, num);
    if (audience.m_TargetNum < 0.0f) {
        audience.m_TargetNum = 0.0f;
    }
    if (audience.m_TargetNum > audience.m_Max) {
        audience.m_TargetNum = audience.m_Max;
    }
    if (audience.m_TargetExtraNum < -1000.0f) {
        audience.m_TargetExtraNum = -1000.0f;
    } else if (audience.m_TargetExtraNum > 1000.0f) {
        audience.m_TargetExtraNum = 1000.0f;
    }
}

}  // namespace btl
}  // namespace wld
