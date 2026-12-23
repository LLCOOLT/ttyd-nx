// gfx::models::PeraChara.

#include "gfx/models/pera_chara.h"

#include <cstring>

#include "fake.h"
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

/**
 * The frame update of a paper character: its animation, what is attached to it, and the shader parameters of
 * its materials (the paper effects, the white-back value, the size). Its shapes get its position as their
 * effect parameters.
 */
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
        if (m_ParamIndices[i][PARAM_YFLIP] < 0) {
            continue;
        }
        f32* yflip = static_cast<f32*>(material->EditShaderParam(m_ParamIndices[i][PARAM_YFLIP]));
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
        f32* param0f = static_cast<f32*>(material->EditShaderParam(m_ParamIndices[i][PARAM_PARAM_0F]));
        *param0f = m_Param0f;
        if (m_ParamIndices[i][PARAM_WHITE_BACK] >= 0) {
            f32 value = m_WhiteBackValue;
            if (value <= 0.0f) {
                value = 0.5f;
            }
            f32* whiteBack = static_cast<f32*>(material->EditShaderParam(m_ParamIndices[i][PARAM_WHITE_BACK]));
            *whiteBack = m_UsesWhiteBackValue ? -value : (m_ShowsWhiteBack ? 1.0f : 0.0f);
        }
    }

    m_FirstCalcFlags[0] = false;
    m_FirstCalcFlags[1] = false;
    m_FirstCalcFlags[2] = false;

    // resolution: (0, 0, height / width, 0) from the material's "PeraSize" user data.
    s32 materialCount = m_G3dModel.GetMaterialCount();
    for (s32 i = 0; i < materialCount; i++) {
        const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(m_ResFile);
        nn::g3d::MaterialObj* material = m_G3dModel.GetMaterial(i);
        const nn::g3d::ResUserData* size = resModel->GetMaterial(i)->FindUserDataInline("PeraSize");
        if (size == nullptr || size->GetType() != nn::g3d::ResUserData::Type_Float || size->GetCount() <= 2) {
            continue;
        }
        const f32* values = size->GetFloat();
        f32 ratio = values[2];
        if (values[0] > 0.001f) {
            ratio = values[2] / values[0];
        }
        if (ratio > 0.0f && m_ParamIndices[i][PARAM_RESOLUTION] >= 0) {
            SetResolutionRatio(material, m_ParamIndices[i][PARAM_RESOLUTION], ratio);
        }
    }

    // Every shape's effect parameters are the model's position.
    float32x4_t position = m_Srt->m_WorldMatrix._m.val[3];
    // FAKE: keeps the original's ldr q + lane moves.
    FAKE_KEEP_VECTOR(position);
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        setShapeEffectParams(i, vgetq_lane_f32(position, 0), vgetq_lane_f32(position, 1), vgetq_lane_f32(position, 2));
    }
}

/**
 * Whether every start-up archive is loaded (and there is one): the flag of the first archive not loaded ends
 * the walk.
 */
static bool IsStartupLoaded(const TextureLibrary& library) {
    if (library.m_Entries.empty()) {
        return false;
    }
    bool loaded = true;
    for (const TextureLibrary::Entry& entry : library.m_Entries) {
        loaded = entry.m_IsLoaded;
        if (!loaded) {
            break;
        }
    }
    return loaded;
}

/**
 * The first texture of the default archive (group 8) once the start-up archives are loaded, else an invalid
 * slot.
 */
static nn::gfx::DescriptorSlot DefaultTextureSlot(const TextureLibrary* library) {
    if (!IsStartupLoaded(*library)) {
        return nn::gfx::DescriptorSlot();
    }
    auto defaults = library->m_Entries.begin();
    for (; defaults != library->m_Entries.end(); ++defaults) {
        if (defaults->m_Group == 8) {
            break;
        }
    }
    return defaults->m_Archive->GetResTexture(0)->GetUserDescriptorSlot();
}

/** Binds the textures of the shape's material, and the rainbow and gold textures the paper effects need. */
void PeraChara::bindTextures(CommandBuffer& buffer, CollectType type, s32 shapeIndex) {
    s32 materialIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    nn::g3d::MaterialObj* materialObj = m_G3dModel.GetMaterial(materialIndex);
    // The material is read from its element at each use.
    const auto& material = m_Materials.begin()[materialIndex];
    Shader* shader = material->m_Shaders[0].get();
    const nn::g3d::ResShadingModel* shadingModel = shader->m_ShadingModel;
    nn::g3d::ResShaderProgram* program = shader->m_Program;
    s32 samplerCount = shadingModel->GetSamplerCount();

    // The rainbow and gold textures of the paper characters.
    nn::gfx::DescriptorSlot rainbowSampler;
    CharaEnvObj* env = m_Renderer->find<CharaEnvObj>("CharaEnv");
    if (env != nullptr) {
        rainbowSampler = env->m_RainbowSampler.m_Slot;
    }

    for (s32 i = 0; i < samplerCount; i++) {
        s32 slot = material->m_SamplerSlots[i];
        if (slot < 0) {
            continue;
        }
        const char* name = shadingModel->GetSamplerDic() != nullptr ? shadingModel->GetSamplerName(i) : nullptr;
        // FAKE: the original keeps the null name of a missing dictionary into strcmp; the libcall's nonnull
        // arguments let SimplifyCFG drop that path here (as VatComponent::bindTextures).
        FAKE_VALUE(name);
        nn::g3d::TextureRef texture = materialObj->GetTexture(slot);
        nn::gfx::DescriptorSlot textureSlot = texture.descriptorSlot;
        nn::gfx::DescriptorSlot samplerSlot = materialObj->GetResource()->GetSamplerSlot(slot);
        if (std::strcmp(name, "_a0") != 0) {
            if (std::strcmp(name, "_behaind") != 0) {
                util::SetTextureAndSampler(&buffer.current(), nn::gfx::DescriptorSlot(textureSlot),
                                           nn::gfx::DescriptorSlot(samplerSlot), program, i);
            }
        } else {
            // The front texture with the rainbow sampler, and the texture "<name>_Back" for the
            // back side.
            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, nn::gfx::DescriptorSlot(textureSlot),
                                                  rainbowSampler);
            if (m_TextureFiles[0] != nullptr || m_TextureFiles[1] != nullptr || m_TextureFiles[2] != nullptr ||
                m_TextureFiles[3] != nullptr) {
                const nn::gfx::ResTexture* resTex =
                    static_cast<const nn::gfx::ResTexture*>(texture.pTextureView->GetUserPtr());
                if (resTex != nullptr && resTex->GetUserDataDic() != nullptr &&
                    resTex->GetUserDataDic()->FindIndex("both") != -1) {
                    char backName[64];
                    std::strcpy(backName, resTex->GetName());
                    std::strcat(backName, "_Back");
                    nn::g3d::TextureRef backRef = findTexture(backName);
                    if (backRef.pTextureView != nullptr && backRef.descriptorSlot.IsValid()) {
                        // The buffer's index is read before the slot is stored, its address formed after it.
                        s32 current = buffer.m_Current;
                        nn::gfx::DescriptorSlot backSlot = backRef.descriptorSlot;
                        buffer.m_Buffers[current].SetTextureAndSampler(7, nn::gfx::ShaderStage_Pixel, backSlot,
                                                                       rainbowSampler);
                    } else {
                        nn::gfx::DescriptorSlot defaultSlot = DefaultTextureSlot(m_Manager->m_TextureLibrary);
                        s32 current = buffer.m_Current;
                        nn::gfx::DescriptorSlot backSlot = defaultSlot;
                        buffer.m_Buffers[current].SetTextureAndSampler(7, nn::gfx::ShaderStage_Pixel, backSlot,
                                                                       rainbowSampler);
                    }
                    continue;
                }
            }
            buffer.current().SetTextureAndSampler(7, nn::gfx::ShaderStage_Pixel, nn::gfx::DescriptorSlot(textureSlot),
                                                  rainbowSampler);
        }
    }

    // FAKE: the flag is written again in both arms: the original keeps the null test of the first condition
    // apart and carries its result into the second one, where a plain `env != nullptr` is shared.
    bool hasEnv = env != nullptr;
    if (m_YFlipBits[2]) {
        if (env != nullptr) {
            hasEnv = true;
            if (env->m_RainbowTexture.IsValid()) {
        buffer.current().SetTextureAndSampler(5, nn::gfx::ShaderStage_Pixel, env->m_RainbowTexture,
                                              env->m_GoldSampler.m_Slot);
            }
        } else {
            hasEnv = false;
        }
    }
    if (m_YFlipBits[6] && hasEnv && env->m_GoldTexture.IsValid()) {
        buffer.current().SetTextureAndSampler(6, nn::gfx::ShaderStage_Pixel, env->m_GoldTexture,
                                              env->m_RainbowSampler.m_Slot);
    }
}

/**
 * Once the model's components are added: its translucent pass, if any, draws it at half opacity while it is
 * shown with yflip bit 5 set.
 */
void PeraChara::postAddComponent() {
    auto it = m_Components.find(ModelTranslucentComponent::KIND);
    if (it != m_Components.end() && it->second != nullptr) {
        std::function<void(f32*)> modifier = [this](f32* alpha) {
            if (!isHidden() && m_YFlipBits[5]) {
                *alpha = 0.5f;
            }
        };
        static_cast<ModelTranslucentComponent*>(it->second)->m_Ctrl->addAlphaModifier(modifier);
    }
}

}  // namespace models
}  // namespace gfx
