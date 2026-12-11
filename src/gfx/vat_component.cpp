// gfx::VatComponent.

#include "fake.h"
#include "gfx/vat_component.h"

#include <cmath>
#include <cstring>

#include "gfx/models/default_obj.h"
#include "gfx/util/texture.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ResShader.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "sys/time/manager.h"

namespace gfx {

// 0x71009ed214
VatComponent::VatComponent() {
    m_Sampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
            info.SetAddressV(nn::gfx::TextureAddressMode_Repeat);
            info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
        },
        &m_Finalizer);
}

VatComponent::~VatComponent() {
    m_Finalizer.finalize();
}

// 0x71009ed4e8
void VatComponent::calc() {
    f32 speed;
    f32 frame;
    if (!m_IsPlaying) {
        speed = m_Speed;
        frame = m_Frame;
    } else {
        f32 rate = sys::time::g_Manager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        speed = m_Speed;
        m_Time += rate / 60.0f * speed;
        f32 time = m_Time;
        f32 end;
        if (time < 0.0f) {
            frame = m_LastFrame - std::ceil(std::fabs(time) * 30.0f);
            end = 0.0f;
        } else {
            frame = std::ceil(std::fabs(time) * 30.0f);
            end = m_LastFrame;
        }
        m_Frame = frame;
        bool atStart = frame <= 0.0f;
        bool atEnd = frame >= m_LastFrame;
        s32 ended = speed < 0.0f ? atStart : atEnd;
        // FAKE: (docs/FAKES.md) main tests the selected flag with `cmp w8, #1`, which a bool test
        // folds to `tbnz` (as VAT_WaitAnimeEnd).
        FAKE_VALUE(ended);
        if (ended == 1) {
            m_Frame = end;
            m_IsPlaying = false;
            frame = end;
        }
    }
    f32 totalFrame = m_TotalFrame;
    for (s32 i = 0; i < static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount(); i++) {
        m_Model->setShapeEffectParams(i, speed, totalFrame, frame);
    }
}

// 0x71009ed63c
void VatComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    s32 materialIndex = g3dModel->GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    nn::g3d::MaterialObj* materialObj = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetMaterial(materialIndex);
    models::ModelMaterial* material = m_Model->m_Materials[materialIndex];
    Shader* shader = material->m_Shaders[0].get();
    const nn::g3d::ResShadingModel* shadingModel = shader->m_ShadingModel;
    for (s32 i = 0; i < shadingModel->GetSamplerCount(); i++) {
        s32 slot = material->m_SamplerSlots[i];
        if (slot < 0) {
            continue;
        }
        const char* name = shadingModel->GetSamplerName(i);
        nn::gfx::DescriptorSlot texture = materialObj->GetTexture(slot).descriptorSlot;
        if (std::strcmp(name, "_vp0") == 0 || std::strcmp(name, "_vr0") == 0) {
            util::SetTextureAndSampler(&buffer.current(), texture, m_Sampler.m_Slot, shader->m_Program, i);
        }
    }
}

// 0x71009ed78c
void VatComponent::attach(models::DefaultObj* model, s32 shapeIndex) {
    m_ShapeIndex = shapeIndex;
    m_Model = model;
    const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(model->getResFile());
    s32 materialIndex = res->GetShape(shapeIndex)->GetMaterialIndex();
    const nn::g3d::ResMaterial* material =
        static_cast<const nn::g3d::ResModel*>(m_Model->getResFile())->GetMaterial(materialIndex);
    if (const nn::g3d::ResUserData* data = material->FindUserDataInline("TotalFrame")) {
        m_TotalFrame = data->GetInt()[0];
        m_LastFrame = m_TotalFrame - 1.0f;
    }
}

}  // namespace gfx
