// gfx::ReflectionCoatingComponent.

#include "gfx/reflection_coating_component.h"

#include <string>

#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/reflection_obj.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"

namespace gfx {

ReflectionCoatingComponent::ReflectionCoatingComponent() {
    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
    });
}

ReflectionCoatingComponent::~ReflectionCoatingComponent() {
    m_Sampler.finalize();
}

/** The user data `name` of `mat`, or null. */
// FAKE: unit-local ResMaterial::FindUserData without the m_pUserDataArray null check in
// ResMaterial::FindUserDataInline (include/nn/g3d/g3d_MaterialObj.h), which the original's inlined
// FindUserData omits.
static inline const nn::g3d::ResUserData* FindMaterialUserData(const nn::g3d::ResMaterial* mat, const char* name) {
    const auto* dic = *reinterpret_cast<const nn::g3d::ResDic* const*>(reinterpret_cast<const u8*>(mat) + 0x70);
    if (dic == nullptr) {
        return nullptr;
    }
    int index = dic->FindIndex(name);
    if (index == -1) {
        return nullptr;
    }
    const auto* arr = *reinterpret_cast<const nn::g3d::ResUserData* const*>(reinterpret_cast<const u8*>(mat) + 0x68);
    return &arr[index];
}

/** Splits a "key=value" text at the equals sign. */
static inline void SplitValue(const std::string& entry, std::string& key, std::string& value) {
    std::string* part = &key;
    size_t size = entry.size();
    const char* data = entry.data();
    for (size_t i = 0; i < size; i++) {
        char c = data[i];
        if (c == '=') {
            part = &value;
        } else {
            part->push_back(c);
        }
    }
}

/**
 * Adds a coating for shape `shapeIndex` of `model` with the "DM" texture of its material's "Coating" value.
 */
void ReflectionCoatingComponent::addCoating(models::DefaultObj* model, s32 shapeIndex, s32 subIndex) {
    if (m_Model == nullptr) {
        m_Model = model;
    }
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    u16 materialIndex = g3d->GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    const nn::g3d::ResUserData* data = FindMaterialUserData(model->m_Materials[materialIndex]->m_Res, "Coating");

    // The values are "key=value" strings; "DM" names the texture.
    nn::gfx::DescriptorSlot texture;
    for (s32 i = 0; i < data->GetCount(); i++) {
        std::string entry(data->GetString()[i]->chars);
        std::string key;
        std::string value;
        SplitValue(entry, key, value);
        if (key == "DM") {
            texture = g_Manager->m_TextureLibrary->findTexture(0, value.c_str());
        }
    }

    Coating coating;
    coating.m_ShapeIndex = shapeIndex;
    coating.m_SubIndex = subIndex;
    coating.m_TextureSlot = texture;
    m_Coatings.emplace_back(coating);
}

/** Binds the shape's coating texture at slot 2 of the pixel stage. */
void ReflectionCoatingComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType,
                                            s32 shapeIndex) {
    if (shaderType != 0x10) {
        return;
    }
    // Nothing is bound while the reflection's map does not use the detail texture.
    ReflectionObj* reflection = g_Manager->m_Renderer->find<ReflectionObj>("ReflectionObj");
    if (reflection != nullptr && !reflection->m_RmapUsesDetailTex) {
        return;
    }
    for (const Coating& coating : m_Coatings) {
        if (coating.m_ShapeIndex == shapeIndex) {
            if (!coating.m_TextureSlot.IsValid()) {
                return;
            }
            const auto& sampler = m_Sampler.m_Slot;
            buffer.current().SetTextureAndSampler(2, nn::gfx::ShaderStage_Pixel, coating.m_TextureSlot, sampler);
            return;
        }
    }
}

}  // namespace gfx
