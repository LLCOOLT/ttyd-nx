// gfx::ChangeIblComponent: shapes of a model drawn with image-based lighting textures of their own.

#include "gfx/change_ibl_component.h"

#include "gfx/command_buffer.h"
#include "gfx/env_obj.h"
#include "gfx/manager.h"

namespace gfx {

ChangeIblComponent::ChangeIblComponent() {}

ChangeIblComponent::~ChangeIblComponent() {}

/**
 * Binds the texture `name` of the environment's manager at `slot` of the pixel and compute stages, with the
 * environment's sampler.
 */
static inline void BindIblTexture(CommandBuffer& buffer, EnvObj* env, s32 slot, const char* name) {
    if (name == nullptr || name[0] == '\0') {
        return;
    }
    nn::gfx::DescriptorSlot texture = env->m_Manager->m_TextureLibrary->findTexture(1, name);
    if (!texture.IsValid()) {
        return;
    }
    const nn::gfx::DescriptorSlot& sampler = env->m_Sampler.m_Slot;
    buffer.current().SetTextureAndSampler(slot, nn::gfx::ShaderStage_Pixel, texture, sampler);
    buffer.current().SetTextureAndSampler(slot, nn::gfx::ShaderStage_Compute, texture, sampler);
}

/** Binds the shape's textures in place of the environment's, and the environment's again after it. */
void ChangeIblComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (m_IsDisabled || m_Environment == nullptr) {
        return;
    }
    for (Shape& shape : m_Shapes) {
        if (shape.m_ShapeIndex != shapeIndex) {
            continue;
        }
        BindIblTexture(buffer, m_Environment, 0xd, shape.m_SpecularName.c_str());
        BindIblTexture(buffer, m_Environment, 0x1e, shape.m_DiffuseName.c_str());
        BindIblTexture(buffer, m_Environment, 0x1c, shape.m_MetalSpecularName.c_str());
        return;
    }
}

/** After the shape: binds the environment's own textures again. */
void ChangeIblComponent::endShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (m_IsDisabled) {
        return;
    }
    if (m_Environment != nullptr) {
        m_Environment->setTextures(buffer);
    }
}

/** Gives shape `shapeIndex` the three textures, an empty name for each null one. */
void ChangeIblComponent::addShape(s32 shapeIndex, const char* specular, const char* diffuse,
                                  const char* metalSpecular) {
    for (Shape& shape : m_Shapes) {
        if (shape.m_ShapeIndex == shapeIndex) {
            shape.m_SpecularName = specular != nullptr ? specular : "";
            shape.m_DiffuseName = diffuse != nullptr ? diffuse : "";
            shape.m_MetalSpecularName = metalSpecular != nullptr ? metalSpecular : "";
            return;
        }
    }
    Shape shape;
    shape.m_ShapeIndex = shapeIndex;
    shape.m_SpecularName = specular != nullptr ? specular : "";
    shape.m_DiffuseName = diffuse != nullptr ? diffuse : "";
    shape.m_MetalSpecularName = metalSpecular != nullptr ? metalSpecular : "";
    m_Shapes.emplace_back(shape);
}

}  // namespace gfx
