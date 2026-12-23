// gfx::UseCombineAlbedoComponent.

#include "gfx/use_combine_albedo_component.h"

#include <string.h>

#include "gfx/chara_env_obj.h"
#include "gfx/combine_albedo_scene.h"
#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "gfx/texture.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

UseCombineAlbedoComponent::~UseCombineAlbedoComponent() {}

/** Follows the combined albedo named by each shape. */
void UseCombineAlbedoComponent::calc() {
    if (m_Model->isHidden()) {
        return;
    }
    CombineAlbedoScene* scene = g_Manager->m_Renderer->find<CombineAlbedoScene>("combineAlbedoScene");
    for (Shape& shape : m_Shapes) {
        if (scene == nullptr) {
            return;
        }
        const CombineAlbedoComponent* component = scene->findComponent(std::string_view(shape.m_Name));
        if (component == nullptr || component->m_Model->isHidden()) {
            continue;
        }
        CombineAlbedoCore* core = component->m_Core.get();
        u32 drawn = core->m_IsDrawn;
        u32 shading = core->m_IsDrawnShading;
        // FAKE: empty asm, as in beginShape: the or reads (drawn, shading).
        FAKE_VALUE(shading);
        FAKE_VALUE(drawn);
        if (!(drawn | shading)) {
            continue;
        }
        // The material's "_a0" samplers show the core's target.
        nn::g3d::TextureRef ref;
        ref.descriptorSlot = core->m_Target.m_TextureSlot;
        ref.pTextureView = core->m_Target.m_Texture->m_Views.get();
        nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
        nn::g3d::MaterialObj* material = g3dModel->GetMaterial(shape.m_ShapeIndex);
        s32 count = material->GetResource()->GetSamplerCount();
        for (s32 i = 0; i < count; i++) {
            if (strcmp(material->GetResource()->GetSamplerName(i), "_a0") == 0) {
                material->SetTexture(i, ref);
            }
        }
    }
}

/** Binds the combined texture of the shape's name at slot 7 of the pixel stage. */
void UseCombineAlbedoComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType,
                                           s32 shapeIndex) {
    if (shaderType != 0) {
        return;
    }
    nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    if (m_Shapes.empty()) {
        return;
    }
    s32 materialIndex = g3dModel->GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    for (Shape& shape : m_Shapes) {
        if (shape.m_SubName.empty()) {
            continue;
        }
        if (shape.m_ShapeIndex != materialIndex) {
            continue;
        }
        CombineAlbedoScene* scene = g_Manager->m_Renderer->find<CombineAlbedoScene>("combineAlbedoScene");
        if (scene == nullptr) {
            return;
        }
        std::string_view subName = shape.m_SubName;
        for (ModelObj* model : scene->m_Models) {
            if (model->isHidden()) {
                continue;
            }
            const CombineAlbedoComponent* component = FindComponent<CombineAlbedoComponent>(model);
            if (component == nullptr || std::string_view(component->m_Name) != subName) {
                continue;
            }
            if (component->m_Model->isHidden()) {
                return;
            }
            CombineAlbedoCore* core = component->m_Core.get();
            u32 drawn = core->m_IsDrawn;
            u32 shading = core->m_IsDrawnShading;
            // FAKE: empty asm: Reassociate puts the later of two equal-rank operands first, so the or would
            // read (shading, drawn) whichever flag is loaded first; the asm results take the loads' places
            // and drawn's comes later.
            FAKE_VALUE(shading);
            FAKE_VALUE(drawn);
            if (!(drawn | shading)) {
                return;
            }
            CharaEnvObj* env = dynamic_cast<CharaEnvObj*>(g_Manager->m_Renderer->findObj("CharaEnv"));
            if (env == nullptr) {
                return;
            }
            nn::gfx::DescriptorSlot slot = env->m_RainbowSampler.m_Slot;
            buffer.current().SetTextureAndSampler(7, nn::gfx::ShaderStage_Pixel, core->m_Target.m_TextureSlot,
                                                  slot);
            return;
        }
        return;
    }
}

/**
 * Binds the component to `model` and adds the shape `shapeIndex` combining the albedo `name`
 * (DefaultObj::_createComponents, from the material's options).
 */
void UseCombineAlbedoComponent::addShape(models::DefaultObj* model, s32 shapeIndex, std::string_view name,
                                         std::string_view sub) {
    m_Model = model;
    Shape shape;
    shape.m_ShapeIndex = shapeIndex;
    shape.m_Name.assign(name.data(), name.size());
    shape.m_SubName.assign(sub.data(), sub.size());
    m_Shapes.emplace_back(shape);
}

/** Replaces the first `from` in each shape's first name by `to` (wld::chr::SlitModelCtrl::useDotTexture). */
void UseCombineAlbedoComponent::replaceName(const std::string& from, const std::string& to) {
    for (Shape& shape : m_Shapes) {
        std::string& name = shape.m_Name;
        size_t at = name.find(from);
        if (at == std::string::npos) {
            continue;
        }
        name.erase(at, from.size());
        name.insert(at, to);
    }
}

}  // namespace gfx
