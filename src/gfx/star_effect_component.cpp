// gfx::StarEffectComponent: the star shine of a model's materials.

#include "gfx/model_component.h"

#include <cmath>
#include <memory>

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/util/util_MathEst.h"
#include "sys/time/manager.h"

namespace gfx {

StarEffectComponent::~StarEffectComponent() {}

/**
 * Advances the effect and writes its cosine pulse to the first clip parameter of every shape; stops it at the
 * end.
 */
void StarEffectComponent::calc() {
    if (m_State == STATE_NONE) {
        return;
    }
    if (!m_IsPaused) {
        m_Time += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate / 60.0f;
    }
    if (m_Time >= m_Duration) {
        m_Time = m_Duration;
        if (m_State == STATE_RUN_RESET) {
            m_Model->m_DisplayType = models::DefaultObj::DISPLAY_TYPE_DEFAULT;
        }
        m_State = STATE_NONE;
        return;
    }
    f32 pulse = cosf(((m_Time / m_Duration) * (nn::util::FloatPi + nn::util::FloatPi)) * m_Cycles + m_Phase);
    pulse = pulse * 0.5f + 0.5f;
    if (m_IsOff) {
        pulse = 0.0f;
    }
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    u16 count = g3d->GetShapeCount();
    for (s32 i = 0; i < count; i++) {
        models::ShapeDraw* draw = m_Model->m_ShapeDraws[i].get();
        draw->m_Params->m_ClipParams[0] = pulse;
        draw->m_Params->m_ClipParams[1] = 0.0f;
        draw->m_Params->m_ClipParams[2] = 0.0f;
        draw->m_Params->m_ClipParams[3] = 0.0f;
        draw->m_ParamsWriteCount = 2;
    }
}

}  // namespace gfx
