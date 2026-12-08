// gfx::models::PeraChara.

#include "gfx/models/pera_chara.h"

#include <cstring>

#include "gfx/chara_env_obj.h"
#include "gfx/manager.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/shape.h"
#include "gfx/util/texture.h"

namespace gfx {
namespace models {

static_assert(offsetof(PeraChara, m_Flag) == 0x934, "");
static_assert(offsetof(PeraChara, m_KeepsYFlipBits) == 0x946, "");
static_assert(offsetof(PeraChara, m_ParamIndices) == 0x950, "");
static_assert(sizeof(PeraChara) == 0x970, "");

PeraChara::PeraChara(Manager& manager, SceneObj* scene, const CreateArg& arg) : DefaultObj(manager, scene, arg) {
    m_ParamIndices.resize(m_G3dModel.GetMaterialCount());
    for (s32 i = 0; i < m_G3dModel.GetMaterialCount(); i++) {
        m_ParamIndices[i].resize(PARAM_COUNT, -1);
        nn::g3d::MaterialObj* material = m_G3dModel.GetMaterial(i);
        if (material != nullptr) {
            m_ParamIndices[i][PARAM_YFLIP] = material->FindShaderParamIndex("yflip");
            m_ParamIndices[i][PARAM_WHITE_BACK] = material->FindShaderParamIndex("white_back");
            m_ParamIndices[i][PARAM_RESOLUTION] = material->FindShaderParamIndex("resolution");
            m_ParamIndices[i][PARAM_PARAM_0F] = material->FindShaderParamIndex("param_0f");
        }
    }
    m_FirstCalcFlags[0] = true;
    m_FirstCalcFlags[1] = true;
    m_FirstCalcFlags[2] = true;
    if (!m_KeepsYFlipBits) {
        for (bool& bit : m_YFlipBits) {
            bit = false;
        }
    }
    m_Param0f = -1.0f;
    for (const std::unique_ptr<Shape>& shape : m_Shapes) {
        shape->m_PlaneReflectionCount = -1;
    }
}

PeraChara::~PeraChara() {}

// 0x710036ff40
// TODO: 1284 bytes against 1456. Main re-reads the material count and array after every parameter
// write (the loops here keep the count in a register), builds the yflip mask with an immediate
// and tests bit 4 with the component lookup inlined as here, and does the PeraSize look-up through
// an inlined user data dictionary search.
void PeraChara::calc() {
    m_CollectCount = 0;
    if (!m_SkipsAnim) {
        calcAnim();
    }
    m_SkipsAnim = false;
    calcAttachments();
    m_IsWorldCalculated = false;

    for (s32 i = 0; i < m_G3dModel.GetMaterialCount(); i++) {
        nn::g3d::MaterialObj* material = m_G3dModel.GetMaterial(i);
        if (material == nullptr) {
            continue;
        }
        const std::vector<s32>& indices = m_ParamIndices[i];
        if (indices[PARAM_YFLIP] < 0) {
            continue;
        }
        f32* yflip = static_cast<f32*>(material->EditShaderParam(indices[PARAM_YFLIP]));
        u32 bits = 0;
        for (s32 bit = 0; bit < 10; bit++) {
            bits |= m_YFlipBits[bit] << bit;
        }
        *yflip = static_cast<f32>(bits);
        // A model with the component of kind 0x34 never shows bit 4.
        auto it = m_Components.find(COMPONENT_KIND_HIDES_YFLIP_BIT4);
        if (it != m_Components.end() && it->second != nullptr) {
            *yflip = static_cast<f32>(static_cast<u32>(*yflip) & ~(1u << 4));
        }
        *static_cast<f32*>(material->EditShaderParam(indices[PARAM_PARAM_0F])) = m_Param0f;
        if (indices[PARAM_WHITE_BACK] >= 0) {
            f32 value = m_WhiteBackValue;
            if (value <= 0.0f) {
                value = 0.5f;
            }
            f32* whiteBack = static_cast<f32*>(material->EditShaderParam(indices[PARAM_WHITE_BACK]));
            f32 whiteBackValue = 0.0f;
            if (m_ShowsWhiteBack) {
                whiteBackValue = 1.0f;
            }
            if (m_UsesWhiteBackValue) {
                whiteBackValue = -value;
            }
            *whiteBack = whiteBackValue;
        }
    }

    m_FirstCalcFlags[0] = false;
    m_FirstCalcFlags[1] = false;
    m_FirstCalcFlags[2] = false;

    // resolution: (0, 0, height / width, 0) from the material's "PeraSize" user data.
    const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(m_ResFile);
    for (s32 i = 0; i < m_G3dModel.GetMaterialCount(); i++) {
        const nn::g3d::ResUserData* size = resModel->GetMaterial(i)->FindUserData("PeraSize");
        if (size == nullptr || size->GetType() != nn::g3d::ResUserData::Type_Float || size->GetCount() <= 2) {
            continue;
        }
        const f32* values = size->GetFloat();
        f32 ratio = values[2];
        if (values[0] > 0.001f) {
            ratio = values[2] / values[0];
        }
        if (ratio > 0.0f && m_ParamIndices[i][PARAM_RESOLUTION] >= 0) {
            nn::g3d::MaterialObj* material = m_G3dModel.GetMaterial(i);
            f32* resolution = static_cast<f32*>(material->EditShaderParam(m_ParamIndices[i][PARAM_RESOLUTION]));
            resolution[0] = 0.0f;
            resolution[1] = 0.0f;
            resolution[2] = ratio;
            resolution[3] = 0.0f;
        }
    }

    // Every shape's effect parameters are the model's position.
    const nn::util::MatrixRowMajor4x3fType& world = m_Srt->m_WorldMatrix;
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        setShapeEffectParams(i, vgetq_lane_f32(world._m.val[3], 0), vgetq_lane_f32(world._m.val[3], 1),
                             vgetq_lane_f32(world._m.val[3], 2));
    }
}

// 0x71003704f8
void PeraChara::bindTextures(CommandBuffer& buffer, CollectType type, s32 shapeIndex) {
    s32 materialIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    ModelMaterial* material = m_Materials[materialIndex];
    Shader* shader = material->m_Shaders[0].get();
    const nn::g3d::ResShadingModel* shadingModel = shader->m_ShadingModel;
    nn::g3d::MaterialObj* materialObj = m_G3dModel.GetMaterial(materialIndex);

    // The rainbow and gold textures of the paper characters.
    nn::gfx::DescriptorSlot rainbowSampler;
    CharaEnvObj* env = m_Renderer->find<CharaEnvObj>("CharaEnv");
    if (env != nullptr) {
        rainbowSampler = env->m_RainbowSampler.m_Slot;
    }

    for (s32 i = 0; i < shadingModel->GetSamplerCount(); i++) {
        s32 slot = material->m_SamplerSlots[i];
        if (slot < 0) {
            continue;
        }
        const char* name = shadingModel->GetSamplerName(i);
        nn::gfx::DescriptorSlot samplerSlot = materialObj->GetResource()->GetSamplerSlot(slot);
        nn::gfx::DescriptorSlot textureSlot = materialObj->GetTexture(slot).descriptorSlot;
        if (std::strcmp(name, "_a0") == 0) {
            // The front texture with the rainbow sampler, and the texture "<name>_Back" for the
            // back side (slot 7).
            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, textureSlot, rainbowSampler);
            nn::gfx::DescriptorSlot backSlot = textureSlot;
            if (m_TextureFiles[0] != nullptr || m_TextureFiles[1] != nullptr || m_TextureFiles[2] != nullptr ||
                m_TextureFiles[3] != nullptr) {
                const nn::gfx::ResTexture* resTex =
                    static_cast<const nn::gfx::ResTexture*>(materialObj->GetTexture(slot).pTextureView->GetUserPtr());
                if (resTex != nullptr && resTex->GetUserDataDic() != nullptr &&
                    resTex->GetUserDataDic()->FindIndex("both") != -1) {
                    char backName[64];
                    std::strcpy(backName, resTex->GetName());
                    std::strcat(backName, "_Back");
                    nn::g3d::TextureRef backRef = findTexture(backName);
                    if (backRef.pTextureView != nullptr && backRef.descriptorSlot.IsValid()) {
                        backSlot = backRef.descriptorSlot;
                    } else {
                        backSlot = nn::gfx::DescriptorSlot();
                        for (const TextureLibrary::Entry& entry : m_Manager->m_TextureLibrary->m_Entries) {
                            if (entry.m_IsLoaded && entry.m_Group == 8) {
                                backSlot = entry.m_Archive->GetResTexture(0)->GetUserDescriptorSlot();
                                break;
                            }
                        }
                    }
                }
            }
            buffer.current().SetTextureAndSampler(7, nn::gfx::ShaderStage_Pixel, backSlot, rainbowSampler);
        } else if (std::strcmp(name, "_behaind") != 0) {
            util::SetTextureAndSampler(&buffer.current(), textureSlot, samplerSlot, shader->m_Program, i);
        }
    }

    if (env == nullptr) {
        return;
    }
    // YFlip bit 2: the rainbow texture (slot 5); bit 6: the gold texture (slot 6).
    if (m_YFlipBits[2] && env->m_RainbowTexture.IsValid()) {
        buffer.current().SetTextureAndSampler(5, nn::gfx::ShaderStage_Pixel, env->m_RainbowTexture,
                                              env->m_GoldSampler.m_Slot);
    }
    if (m_YFlipBits[6] && env->m_GoldTexture.IsValid()) {
        buffer.current().SetTextureAndSampler(6, nn::gfx::ShaderStage_Pixel, env->m_GoldTexture,
                                              env->m_RainbowSampler.m_Slot);
    }
}

void PeraChara::postAddComponent() {
    auto it = m_Components.find(ModelTranslucentComponent::KIND);
    if (it != m_Components.end() && it->second != nullptr) {
        static_cast<ModelTranslucentComponent*>(it->second)->m_Ctrl->addAlphaModifier([this](f32* alpha) {
            if (!isHidden() && m_YFlipBits[5]) {
                *alpha = 0.5f;
            }
        });
    }
}

}  // namespace models
}  // namespace gfx
