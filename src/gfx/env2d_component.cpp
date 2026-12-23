// gfx::Env2dComponent.

#include "gfx/env2d_component.h"

#include "gfx/env2d_obj.h"
#include "gfx/manager.h"

namespace gfx {

// FAKE: defined here and not in the header: inlined into DefaultObj::_createComponents at link time.
Env2dComponent::Env2dComponent() = default;

Env2dComponent::~Env2dComponent() {}

/** Gives shape `shapeIndex` the Env2dObj slot `slot`, unless it has one. */
void Env2dComponent::addShape(s32 shapeIndex, s32 slot) {
    if (m_ShapeSlots.find(shapeIndex) != m_ShapeSlots.end()) {
        return;
    }
    m_ShapeSlots[shapeIndex] = slot;
}

namespace {

/** The renderer's Env2dObj (its event target). */
Env2dObj* GetEnv2dObj() {
    return static_cast<Env2dObj*>(g_Manager->m_Renderer->m_EventTarget.get());
}

}  // namespace

/**
 * For variants 0 and 0x12, binds the constants and textures of the Env2dObj slot of the shape being drawn,
 * and the first slot's again after it.
 */
void Env2dComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (shaderType != 0x12 && shaderType != 0) {
        return;
    }
    std::map<s32, s32>::iterator it = m_ShapeSlots.find(shapeIndex);
    if (it == m_ShapeSlots.end()) {
        return;
    }
    Env2dObj* obj = GetEnv2dObj();
    if (obj == nullptr) {
        return;
    }
    obj->bindConstants(buffer, it->second);
    obj->setTextures(buffer, obj->m_Envs[it->second]);
}

/** After the shape: binds the first 2D environment's textures and constants again. */
void Env2dComponent::endShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (shaderType != 0x12 && shaderType != 0) {
        return;
    }
    if (m_ShapeSlots.find(shapeIndex) == m_ShapeSlots.end()) {
        return;
    }
    Env2dObj* obj = GetEnv2dObj();
    if (obj == nullptr) {
        return;
    }
    obj->setTextures(buffer, obj->m_Envs[0]);
    obj->bindConstants(buffer, 0);
}

}  // namespace gfx
