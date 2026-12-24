// gfx::LasStarPlaneComponent: the star planes of a model playing animation "C1". initialize samples the
// "emission" of each plane's material over every frame of the animation into a table the shader reads with
// the frame; the planes draw the "Cmn_las_StarTileA1_FM" texture.

#include "gfx/las_star_plane_component.h"

#include <algorithm>
#include <cfloat>
#include <cstring>
#include <string>

#include "fake.h"

#include "gfx/anim/anim_set.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/util/shader_param.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"

namespace gfx {

static_assert(offsetof(LasStarPlaneComponent, m_Uniforms) == 0x38, "");
static_assert(offsetof(LasStarPlaneComponent, m_Sampler) == 0x540, "");
static_assert(sizeof(LasStarPlaneComponent::Constants) == 0x414, "");

LasStarPlaneComponent::LasStarPlaneComponent() : m_MinEmission(FLT_MAX), m_MaxEmission(-FLT_MAX) {
    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
        info.SetAddressV(nn::gfx::TextureAddressMode_Repeat);
    });
}

LasStarPlaneComponent::~LasStarPlaneComponent() {
    m_Sampler.finalize();
    for (s32 i = 0; i < m_UniformCount; i++) {
        m_Uniforms[i].finalize();
    }
}

/** Writes the emission table and the frame of every plane while "C1" plays. */
void LasStarPlaneComponent::calc() {
    anim::Anim* anim = m_Model->m_AnimSet != nullptr ? m_Model->m_AnimSet->m_Anims[0].get() : nullptr;
    bool playsC1 = false;
    if (anim != nullptr) {
        playsC1 = std::string(anim->m_Name) == "C1";
    }
    m_IsActive = m_IsReady && playsC1;
    if (m_IsActive) {
        m_FrameCount = anim->m_FrameCtrl != nullptr ? anim->m_FrameCtrl->m_EndFrame + 1.0f : 1.0f;
        f32 frame = anim->m_FrameCtrl != nullptr ? anim->m_FrameCtrl->m_Frame : 0.0f;
        for (s32 shapeIndex : m_Shapes) {
            UniformBuffer& uniform = m_Uniforms[m_Planes[shapeIndex].m_UniformIndex];
            Constants* constants = uniform.map<Constants>();
            for (s32 i = 0; i < FRAME_COUNT / 4; i++) {
                for (s32 j = 0; j < 4; j++) {
                    constants->m_Emission[i][j] = m_Planes[shapeIndex].m_Emission[i * 4 + j];
                }
            }
            f32 frameCount = m_FrameCount;
            f32 minEmission = m_MinEmission;
            f32 maxEmission = m_MaxEmission;
            constants->m_IsEnabled = 1.0f;
            constants->m_Frame = frame;
            constants->m_FrameCount = frameCount;
            constants->m_MinEmission = minEmission;
            constants->m_MaxEmission = maxEmission;
            // UniformBuffer::unmap written out.
            nn::gfx::Buffer& mapped = uniform.m_Buffers[uniform.m_Current].m_Buffer;
            mapped.FlushMappedRange(0, uniform.m_Size);
            mapped.Unmap();
            m_Model->setShapeEffectParams(shapeIndex, 0.0f, 0.0f, 0.0f);
        }
    } else {
        Constants* constants = m_Uniforms[0].map<Constants>();
        constants->m_IsEnabled = 0.0f;
        m_Uniforms[0].unmap();
    }
}

/**
 * Binds the plane's texture and constants for the draws with the material's own shader (MODEL_SHADER_BASE).
 */
void LasStarPlaneComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (shaderType != MODEL_SHADER_BASE) {
        return;
    }
    s32 uniformIndex = 0;
    if (m_IsActive) {
        std::map<s32, Plane>::iterator it = m_Planes.find(shapeIndex);
        if (it == m_Planes.end() || !it->second.m_Texture.IsValid()) {
            return;
        }
        uniformIndex = it->second.m_UniformIndex;
        buffer.current().SetTextureAndSampler(6, nn::gfx::ShaderStage_Pixel, it->second.m_Texture, m_Sampler.m_Slot);
    }
    const UniformBuffer& uniforms = m_Uniforms[uniformIndex];
    s32 current = buffer.m_Current;
    s32 index = uniforms.m_Current;
    nn::gfx::GpuAddress address;
    uniforms.m_Buffers[index].m_Buffer.GetGpuAddress(&address);
    buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, address, sizeof(Constants));
    buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, sizeof(Constants));
}

/** Plays "C1" and samples the planes' emission over its frames (called by DefaultObj::_createComponents). */
void LasStarPlaneComponent::initialize(models::DefaultObj* model) {
    m_Model = model;
    m_IsReady = true;
    ModelAnimSet* animSet = model->m_AnimSet;
    animSet->play("C1", 0, 0);
    anim::Anim* anim = animSet->m_Anims[0].get();
    if (anim == nullptr) {
        m_IsReady = false;
    }
    TextureLibrary* library = g_Manager->m_TextureLibrary;
    std::string textureName = "Cmn_las_StarTileA1_FM";
    nn::gfx::DescriptorSlot texture = library->findTexture(0, textureName.c_str());
    if (!texture.IsValid()) {
        m_IsReady = false;
    }
    if (m_Shapes.empty()) {
        m_IsReady = false;
    }
    if (!m_IsReady) {
        // One cleared buffer, so that beginShape has constants to bind.
        m_Uniforms[0].initialize(m_Model->m_BufferMemory, sizeof(Constants));
        m_Uniforms[0].zero();
        m_UniformCount = 1;
        return;
    }

    m_UniformCount = m_Shapes.size();
    for (s32 i = 0; i < m_UniformCount; i++) {
        m_Uniforms[i].initialize(m_Model->m_BufferMemory, sizeof(Constants));
        m_Uniforms[i].zero();
    }
    m_IsReady = true;
    s32 uniformIndex = 0;
    for (s32 shapeIndex : m_Shapes) {
        if (uniformIndex >= PLANE_COUNT) {
            break;
        }
        if (m_Planes.find(shapeIndex) != m_Planes.end()) {
            continue;
        }
        Plane plane;
        m_Planes[shapeIndex] = plane;
        std::fill_n(m_Planes[shapeIndex].m_Emission, static_cast<size_t>(FRAME_COUNT), -1.0f);
        m_Planes[shapeIndex].m_UniformIndex = uniformIndex++;
        m_Planes[shapeIndex].m_Texture = texture;
    }

    // Samples the materials' emission at every frame of the animation.
    s32 endFrame = anim->m_FrameCtrl != nullptr ? static_cast<s32>(anim->m_FrameCtrl->m_EndFrame) : 0;
    // FAKE: FAKE_VALUE has no effect; it decides how endFrame + 1 is computed below.
    FAKE_VALUE(endFrame);
    m_FrameCount = endFrame + 1;
    for (s32 frame = 0; frame < m_FrameCount; frame++) {
        if (anim->m_FrameCtrl != nullptr) {
            anim->setFrame(frame);
        }
        anim->calc();
        anim->applyModelAnims();
        size_t count = m_Shapes.size();
        for (size_t i = 0; i < count; i++) {
            s32 shapeIndex = m_Shapes[i];
            nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
            s32 materialIndex = g3dModel->GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
            nn::g3d::MaterialObj* material =
                static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetMaterial(materialIndex);
            const nn::g3d::ResDic* dic = material->GetResource()->GetShaderParamDic();
            if (dic != nullptr) {
                s32 param = dic->FindIndex("emission");
                if (param >= 0) {
                    f32 emission = util::GetSourceParam<f32>(material, param);
                    m_Planes[shapeIndex].m_Emission[frame] = emission;
                    m_MaxEmission = m_MaxEmission < emission ? emission : m_MaxEmission;
                    m_MinEmission = emission < m_MinEmission ? emission : m_MinEmission;
                }
            }
        }
    }
}

/** Adds shape `shapeIndex` as a plane. */
void LasStarPlaneComponent::addShape(s32 shapeIndex) {
    m_Shapes.push_back(shapeIndex);
}

}  // namespace gfx
