// gfx::ModelFadeComponent: fades a model in and out for gfx::ModelFadeRenderer.

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/shape.h"

namespace gfx {

ModelFadeComponent::ModelFadeComponent()
    : m_Model(nullptr), m_Time(0.0f), m_Length(0.0f), m_ShowsOriginalOpacity(false) {}

ModelFadeComponent::~ModelFadeComponent() {
    m_Constants.finalize();
}

/**
 * Steps the fade by `frameRate` frames, runs the callbacks at its ends and writes the constants and the
 * shapes' flags (called by the models' update).
 */
void ModelFadeComponent::calcFade(f32 frameRate) {
    s32 type = m_Model->m_FadeType;
    if (type == models::DefaultObj::FADE_LOCKED) {
        return;
    }
    m_ShowsOriginalOpacity = type == models::DefaultObj::FADE_ORIGINAL_OPACITY;
    bool ended = true;
    if (type == models::DefaultObj::FADE_IN) {
        m_Time = frameRate * 0.01666f + m_Time;
    } else if (type == models::DefaultObj::FADE_OUT) {
        m_Time += frameRate * -0.01666f;
        if (m_OnFadeOutEnd) {
            m_OnFadeOutEnd(m_Model);
        }
    } else if (type == models::DefaultObj::FADE_NONE || type == models::DefaultObj::FADE_ORIGINAL_OPACITY) {
        ended = false;
    }
    if (ended) {
        if (m_Time < 0.0f) {
            m_Time = 0.0f;
            m_Model->m_FadeType = models::DefaultObj::FADE_NONE;
        } else if (m_Time >= m_Length) {
            if (m_OnFadeInEnd) {
                m_OnFadeInEnd(m_Model);
            }
            m_Time = m_Length;
            m_Model->m_FadeType = models::DefaultObj::FADE_NONE;
            m_Model->m_DisplayType = models::DefaultObj::DISPLAY_TYPE_DEFAULT;
        }
    }

    f32* constants = m_Constants.map<f32>();
    f32 value;
    s32 now = m_Model->m_FadeType;
    if (now == models::DefaultObj::FADE_NONE) {
        value = m_Model->m_DisplayType != models::DefaultObj::DISPLAY_TYPE_NEAR_HIDE ? 1.0f : 0.0f;
    } else {
        if (m_Length > 1.1920929e-07f) {
            value = std::min(std::max(m_Time / m_Length, 0.0f), 1.0f);
        } else {
            value = 1.0f;
        }
        if (now == models::DefaultObj::FADE_OUT) {
            value = 1.0f - powf(1.0f - value, 2.2f);
        }
    }
    constants[0] = value;
    constants[1] = m_ShowsOriginalOpacity ? 1.0f : 0.0f;
    m_Constants.unmap();

    // The clip parameters tell the shader which shapes are marked "DisableSunShadow".
    u16 count = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount();
    for (size_t i = 0; i < count; i++) {
        Shape* shape = m_Model->m_Shapes[i];
        m_Model->setShapeClipParams(
            i, (shape->m_SpecialMask & Shape::SPECIAL_MASK_DISABLE_SUN_SHADOW) != 0 ? 1.0f : 0.0f, 0.0f, 0.0f,
            0.0f);
    }
}

/** Binds the fade's constants for the draws of a fading model (MODEL_SHADER_MODEL_FADE and _GI). */
void ModelFadeComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (shaderType != MODEL_SHADER_MODEL_FADE && shaderType != MODEL_SHADER_MODEL_FADE_GI) {
        return;
    }
    nn::gfx::GpuAddress address;
    m_Constants.getGpuAddress(&address);
    u64 size = m_Constants.m_Size;
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, size);
}

/** Whether the fade component `fade` belongs to another model than `model`. */
// FAKE: an invented function for Chr::setModelFadeToDefault, in this file so that it is only inlined at the
// link.
bool CheckFadeModelMismatch(const void* fade, models::DefaultObj* model) {
    models::DefaultObj* loaded = *reinterpret_cast<models::DefaultObj* const*>(
        reinterpret_cast<const u8*>(fade) + offsetof(ModelFadeComponent, m_Model));
    return loaded != model;
}

}  // namespace gfx
