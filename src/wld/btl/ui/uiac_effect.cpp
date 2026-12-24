// The effects of the action commands.

#include "wld/btl/ui/ui.h"

#include "sys/time/manager.h"
#include "wld/btl/constants.h"

namespace wld {
namespace btl {
namespace ui {

UIACEffect::~UIACEffect() {}

/** Loads the effects. */
void UIACEffect::entry() {
    m_State = UI_STATE_NONE;
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < AC_EFFECT_MAX; i++) {
        Effect& effect = m_Effects[i];
        effect.m_Layer = nullptr;
        effect.m_State = AC_EFFECT_STATE_NONE;
        effect.m_Timer = 0.0f;
        effect.m_Kind = AC_EFFECT_KIND_NONE;
        effect.m_Layer = new UILayer(m_Manager);
        addChild(effect.m_Layer);
        effect.m_Layer->load("prize", "ui/battle", "Effect_AC");
    }
    UIBase::entry();
}

/** Plays each effect in, keeps it for its time and plays it out. */
void UIACEffect::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State != UI_STATE_READY) {
        return;
    }
    for (s32 i = 0; i < AC_EFFECT_MAX; i++) {
        Effect& effect = m_Effects[i];
        if (static_cast<u32>(effect.m_Kind) >= AC_EFFECT_KIND_NONE) {
            continue;
        }
        if (effect.m_State == AC_EFFECT_STATE_IN) {
            if (effect.m_Layer->isAnimeLooped(1)) {
                effect.m_Layer->changeAnime("Effect_AC_Loop", 1, 0, 0.0f);
                effect.m_State = AC_EFFECT_STATE_LOOP;
            }
        } else if (effect.m_State == AC_EFFECT_STATE_LOOP) {
            effect.m_Timer -= sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate;
            if (effect.m_Timer <= 0.0f) {
                effect.m_Layer->changeAnime("Effect_AC_Out", 1, 0, 0.0f);
                effect.m_State = AC_EFFECT_STATE_OUT;
            }
        } else if (effect.m_State == AC_EFFECT_STATE_OUT) {
            if (effect.m_Layer->isAnimeLooped(1)) {
                effect.m_Layer->hide();
                effect.m_State = AC_EFFECT_STATE_NONE;
                effect.m_Kind = AC_EFFECT_KIND_NONE;
            }
        }
    }
}

/** Draws the effects. */
void UIACEffect::draw() {
    UIBase::draw();
}

/** Plays the effect of an input judged `type` (BTL_PRIZELV_*), for the btl::ac native InputSuccessEffect. */
void UIACEffect::playInput(s32 type) {
    s32 kind;
    s32 slot;
    switch (type) {
    case BTL_PRIZELV_QUARTER_NICE:
    case BTL_PRIZELV_HALF_NICE:
    case BTL_PRIZELV_NICE: {
        s32 shown = 0;
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
        for (s32 i = 0; i < AC_EFFECT_MAX; i++) {
            if (m_Effects[i].m_Kind != AC_EFFECT_KIND_NONE) {
                shown++;
            }
        }
        m_Depth = 20.0f - shown;
        if (m_Effects[0].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 0;
        } else if (m_Effects[1].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 1;
        } else if (m_Effects[2].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 2;
        } else if (m_Effects[3].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 3;
        } else if (m_Effects[4].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 4;
        } else {
            return;
        }
        kind = AC_EFFECT_KIND_NICE;
        break;
    }
    case BTL_PRIZELV_GOOD: {
        s32 shown = 0;
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
        for (s32 i = 0; i < AC_EFFECT_MAX; i++) {
            if (m_Effects[i].m_Kind != AC_EFFECT_KIND_NONE) {
                shown++;
            }
        }
        m_Depth = 20.0f - shown;
        if (m_Effects[0].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 0;
        } else if (m_Effects[1].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 1;
        } else if (m_Effects[2].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 2;
        } else if (m_Effects[3].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 3;
        } else if (m_Effects[4].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 4;
        } else {
            return;
        }
        kind = AC_EFFECT_KIND_GOOD;
        break;
    }
    case BTL_PRIZELV_GREAT: {
        s32 shown = 0;
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
        for (s32 i = 0; i < AC_EFFECT_MAX; i++) {
            if (m_Effects[i].m_Kind != AC_EFFECT_KIND_NONE) {
                shown++;
            }
        }
        m_Depth = 20.0f - shown;
        if (m_Effects[0].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 0;
        } else if (m_Effects[1].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 1;
        } else if (m_Effects[2].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 2;
        } else if (m_Effects[3].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 3;
        } else if (m_Effects[4].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 4;
        } else {
            return;
        }
        kind = AC_EFFECT_KIND_GREAT;
        break;
    }
    case BTL_PRIZELV_WONDERFUL: {
        s32 shown = 0;
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
        for (s32 i = 0; i < AC_EFFECT_MAX; i++) {
            if (m_Effects[i].m_Kind != AC_EFFECT_KIND_NONE) {
                shown++;
            }
        }
        m_Depth = 20.0f - shown;
        if (m_Effects[0].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 0;
        } else if (m_Effects[1].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 1;
        } else if (m_Effects[2].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 2;
        } else if (m_Effects[3].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 3;
        } else if (m_Effects[4].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 4;
        } else {
            return;
        }
        kind = AC_EFFECT_KIND_WONDERFUL;
        break;
    }
    case BTL_PRIZELV_EXCELLENT: {
        s32 shown = 0;
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
        for (s32 i = 0; i < AC_EFFECT_MAX; i++) {
            if (m_Effects[i].m_Kind != AC_EFFECT_KIND_NONE) {
                shown++;
            }
        }
        m_Depth = 20.0f - shown;
        if (m_Effects[0].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 0;
        } else if (m_Effects[1].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 1;
        } else if (m_Effects[2].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 2;
        } else if (m_Effects[3].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 3;
        } else if (m_Effects[4].m_Kind == AC_EFFECT_KIND_NONE) {
            slot = 4;
        } else {
            return;
        }
        kind = AC_EFFECT_KIND_EXCELLENT;
        break;
    }
    default:
        return;
    }
    Effect& effect = m_Effects[slot];
    effect.m_Kind = kind;
    effect.m_Layer->changeAnime("Effect_AC_In", 1, 0, 0.0f);
    effect.m_Timer = 60.0f;
    effect.m_Layer->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    effect.m_Layer->show();
    effect.m_State = AC_EFFECT_STATE_IN;
}

/** Frees the effects. */
void UIACEffect::release() {
    UIBase::release();
    for (s32 i = 0; i < AC_EFFECT_MAX; i++) {
        m_Effects[i].m_Layer = nullptr;
    }
}

/** Lets the effects be seen. */
void UIACEffect::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
}

/** Moves the effects out of sight. */
void UIACEffect::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
}

/** Once the layouts are loaded, readies the object. */
void UIACEffect::setup() {
    for (s32 i = 0; i < AC_EFFECT_MAX; i++) {
        if (!m_Effects[i].m_Layer->isReady()) {
            return;
        }
    }
    for (s32 i = 0; i < AC_EFFECT_MAX; i++) {
        m_Effects[i].m_Layer->hide();
    }
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Ready = true;
    m_State = UI_STATE_READY;
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIACEffect::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
