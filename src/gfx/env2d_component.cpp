// gfx::Env2dComponent.

#include "gfx/env2d_component.h"

#include "gfx/env2d_obj.h"
#include "gfx/manager.h"

namespace gfx {

// Out of line (docs/FAKES.md, the components' destructors): inlined into
// DefaultObj::_createComponents at link time.
Env2dComponent::Env2dComponent() = default;

Env2dComponent::~Env2dComponent() {}

void Env2dComponent::addShape(s32 shapeIndex, s32 slot) {
    if (m_ShapeSlots.find(shapeIndex) != m_ShapeSlots.end()) {
        return;
    }
    m_ShapeSlots[shapeIndex] = slot;
}

namespace {

// The renderer's Env2dObj (its event target).
Env2dObj* GetEnv2dObj() {
    return static_cast<Env2dObj*>(g_Manager->m_Renderer->m_EventTarget);
}

// Binds the constants of environment `index` of `obj` at slot 0 of every stage.
void BindEnvConstants(CommandBuffer& buffer, const Env2dObj* obj, s32 index) {
    nn::gfx::GpuAddress address;
    obj->m_Uniforms[index].getGpuAddress(&address);
    buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Vertex, address, sizeof(Env2dObj::Constants));
    buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Pixel, address, sizeof(Env2dObj::Constants));
    buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Compute, address, sizeof(Env2dObj::Constants));
    buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Domain, address, sizeof(Env2dObj::Constants));
}

}  // namespace

// 0x71009f3b8c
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
    BindEnvConstants(buffer, obj, it->second);
    obj->setTextures(buffer, obj->m_Envs[it->second]);
}

// 0x71009f3cec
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
    BindEnvConstants(buffer, obj, 0);
}

}  // namespace gfx
