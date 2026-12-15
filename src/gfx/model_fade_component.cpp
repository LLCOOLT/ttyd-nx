// gfx::ModelFadeComponent.

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/shape.h"

namespace gfx {

ModelFadeComponent::ModelFadeComponent() : m_Model(nullptr), m_Rate(0.0f), m_Step(0.0f), m_IsFadeType4(false) {}

// 0x71003a9f80 (the deleting destructor is 0x71003aa06c)
ModelFadeComponent::~ModelFadeComponent() {
    m_Constants.finalize();
}

// 0x71003aa180
void ModelFadeComponent::calcFade(f32 frameRate) {
    s32 type = m_Model->m_FadeType;
    if (type == 3) {
        return;
    }
    m_IsFadeType4 = type == 4;
    bool ended = true;
    if (type == 1) {
        m_Rate = frameRate * 0.01666f + m_Rate;
    } else if (type == 2) {
        m_Rate += frameRate * -0.01666f;
        if (m_OnFadeOutEnd) {
            m_OnFadeOutEnd(m_Model);
        }
    } else if (type == 0 || type == 4) {
        ended = false;
    }
    if (ended) {
        if (m_Rate < 0.0f) {
            m_Rate = 0.0f;
            m_Model->m_FadeType = 0;
        } else if (m_Rate >= m_Step) {
            if (m_OnFadeInEnd) {
                m_OnFadeInEnd(m_Model);
            }
            m_Rate = m_Step;
            m_Model->m_FadeType = 0;
            m_Model->m_DisplayType = models::DefaultObj::DISPLAY_TYPE_DEFAULT;
        }
    }

    f32* constants = m_Constants.map<f32>();
    f32 value;
    s32 now = m_Model->m_FadeType;
    if (now == 0) {
        value = m_Model->m_DisplayType != models::DefaultObj::DISPLAY_TYPE_NEAR_HIDE ? 1.0f : 0.0f;
    } else {
        if (m_Step > 1.1920929e-07f) {
            value = std::min(std::max(m_Rate / m_Step, 0.0f), 1.0f);
        } else {
            value = 1.0f;
        }
        if (now == 2) {
            value = 1.0f - powf(1.0f - value, 2.2f);
        }
    }
    constants[0] = value;
    constants[1] = m_IsFadeType4 ? 1.0f : 0.0f;
    m_Constants.unmap();

    // Bit 15 of a shape's special mask keeps it out of the fade.
    u16 count = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount();
    for (size_t i = 0; i < count; i++) {
        Shape* shape = m_Model->m_Shapes[i];
        m_Model->setShapeClipParams(i, (shape->m_SpecialMask & 0x8000) != 0 ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f);
    }
}

// 0x71003aa404
void ModelFadeComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (shaderType != 0xb && shaderType != 0xc) {
        return;
    }
    nn::gfx::GpuAddress address;
    m_Constants.getGpuAddress(&address);
    u64 size = m_Constants.m_Size;
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, size);
}

// FAKE (docs/FAKES.md): cross-TU pointer check for Chr::setModelFadeToDefault. Inlined only at
// ThinLTO time; its byte-offset read delays folding past EarlyCSE/JumpThreading/CVP until GVN
// iteration 0, letting the loop-carried guard fold in GVN iteration 1 and place `undef` on the
// dead latch edge so performScalarPRE does not hoist the index zext into a pre-phi.
bool CheckFadeModelMismatch(const void* fade, models::DefaultObj* model) {
    models::DefaultObj* loaded = *reinterpret_cast<models::DefaultObj* const*>(
        reinterpret_cast<const u8*>(fade) + offsetof(ModelFadeComponent, m_Model));
    return loaded != model;
}

}  // namespace gfx
