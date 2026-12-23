// gfx::LodChangeComponent.

#include "gfx/lod_change_component.h"

#include <arm_neon.h>

#include <algorithm>

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "sys/time/manager.h"

namespace gfx {

LodChangeComponent::LodChangeComponent() : m_Model(nullptr), m_Time(0.0f), m_Duration(0.1f), m_Enable(false) {}

// 0x7100965b60
LodChangeComponent::~LodChangeComponent() {
    m_Constants.finalize();
    m_SecondConstants.finalize();
}

// 0x7100965d58
void LodChangeComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (shaderType != 0x15 || !m_Enable) {
        return;
    }
    const nn::gfx::Buffer& constants = collectType != 0x12 ? m_Constants.m_Buffers[m_Constants.m_Current].m_Buffer
                                                    : m_SecondConstants.m_Buffers[m_SecondConstants.m_Current].m_Buffer;
    nn::gfx::GpuAddress address;
    constants.GetGpuAddress(&address);
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, CONSTANTS_SIZE);
}

// 0x7100965de0
void LodChangeComponent::attach(models::DefaultObj* model) {
    m_Model = model;
    MemoryPoolSet* memory = model->m_BufferMemory;
    m_Constants.initialize(memory, CONSTANTS_SIZE);
    m_Constants.zero();
    m_SecondConstants.initialize(memory, CONSTANTS_SIZE);
    m_SecondConstants.zero();
    const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile());
    u16 count = res->GetMaterialCount();
    m_Lods.reserve(count);
    for (s32 i = 0; i < count; i++) {
        if (m_Model->m_Materials[i]->m_Shaders[SHADER_TYPE] != nullptr) {
            m_Lods.emplace_back(i);
        }
    }
}

// 0x71009660c0
bool LodChangeComponent::isChanging(s32 shapeIndex) const {
    // The range is taken before the model is asked for its resource.
    return std::find(m_Lods.begin(), m_Lods.end(),
                     static_cast<const nn::g3d::ResModel*>(m_Model->getResFile())
                         ->GetShape(shapeIndex)
                         ->GetMaterialIndex()) != m_Lods.end();
}

// 0x710096613c
void LodChangeComponent::calc() {
    m_Constants.m_Current ^= 1;
    m_SecondConstants.m_Current ^= 1;
    if (!m_Enable) {
        return;
    }
    m_Time += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate / 60.0f;
    f32 rate = m_Time / m_Duration;

    // The fade and its complement, with 0 then 1 in the third lane for the second buffer.
    float32x4_t value = vdupq_n_f32(0.0f);
    value = vsetq_lane_f32(rate, value, 0);
    value = vsetq_lane_f32(1.0f - rate, value, 1);
    *static_cast<float32x4_t*>(m_Constants.m_Buffers[m_Constants.m_Current].m_Buffer.Map()) = value;
    m_Constants.unmap();

    value = vsetq_lane_f32(1.0f, value, 2);
    *static_cast<float32x4_t*>(m_SecondConstants.m_Buffers[m_SecondConstants.m_Current].m_Buffer.Map()) = value;
    m_SecondConstants.unmap();

    if (m_Time > m_Duration) {
        m_Time = m_Duration;
        m_Enable = false;
        nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
        u16 count = g3d->GetShapeCount();
        for (s32 i = 0; i < count; i++) {
            m_Model->m_Shapes[i]->m_UsesSceneShader = true;
        }
        m_Model->m_DisplayType = 0;
    }
}

}  // namespace gfx
