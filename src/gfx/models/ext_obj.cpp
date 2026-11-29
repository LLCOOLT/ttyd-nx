// gfx::models::ExtObj.

#include "gfx/models/ext_obj.h"

#include "gfx/command_buffer.h"
#include "gfx/decal_component.h"
#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/scene_obj.h"

namespace gfx {
namespace models {

static_assert(offsetof(ExtObj, m_InstanceSets) == 0xa28, "");

// Incomplete: only the elements and their draw functions are written, without the visibility
// tests, the instances' depths and the shadow conditions. TODO: the rest.
// 0x7100941844
bool ExtObj::collect(element::Manager& manager, CollectType type) const {
    if (type == 9) {
        {
            element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<ExtObj*>(this)->draw(buffer);
            };
            element::ElementArg arg;
            arg.m_Name = m_Name;
            arg.m_CollectType = 1;
            arg.m_Depth = m_ElementDepth;
            manager.add(std::move(draw), arg);
        }
        for (const InstanceSet& set : m_InstanceSets) {
            const InstanceSet* instances = &set;
            for (s32 shapeIndex = 0; shapeIndex < m_G3dModel.GetShapeCount(); shapeIndex++) {
                for (s32 index = 0; index < set.m_Count; index++) {
                    element::DrawFunc draw = [this, type, shapeIndex, instances, index](CommandBuffer& buffer,
                                                                                       ModelShaderType shaderType) {
                        // FAKE: the copy loads the set's capture before the shape index, as main does.
                        const InstanceSet* set = instances;
                        drawInstance(buffer, shapeIndex, set, index);
                    };
                    element::ElementArg arg;
                    arg.m_Name = m_Name;
                    arg.m_CollectType = 1;
                    manager.add(std::move(draw), arg);
                }
            }
        }
        for (const InstanceSet& set : m_InstanceSets) {
            const InstanceSet* instances = &set;
            for (s32 shapeIndex = 0; shapeIndex < m_G3dModel.GetShapeCount(); shapeIndex++) {
                for (s32 index = 0; index < set.m_Count; index++) {
                    element::DrawFunc draw = [this, type, shapeIndex, instances, index](CommandBuffer& buffer,
                                                                                       ModelShaderType shaderType) {
                        drawInstance(buffer, shapeIndex, instances, instances->m_First + index);
                    };
                    element::ElementArg arg;
                    arg.m_Name = m_Name;
                    arg.m_CollectType = 2;
                    manager.add(std::move(draw), arg);
                }
            }
        }
    } else if (type <= 2) {
        element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
            drawShapes(buffer, static_cast<ModelShaderType>(0x25));
        };
        element::ElementArg arg;
        arg.m_Name = m_Name;
        arg.m_Depth = m_ElementDepth;
        manager.add(std::move(draw), arg);
    } else if (type == 0x15) {
        element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
            drawShapes(buffer, static_cast<ModelShaderType>(0x17));
        };
        element::ElementArg arg;
        arg.m_Name = m_Name;
        arg.m_Depth = m_ElementDepth;
        manager.add(std::move(draw), arg);
    }
    return true;
}
// 0x7100940828
void ExtObj::calc() {
    DecalComponent* decal = FindComponent<DecalComponent>(this);
    if (decal != nullptr) {
        decal->m_NeedsUpdate = true;
    }
}

// 0x7100941fd4
void ExtObj::calcView(const void* view) {
    const CalcViewArg* arg = static_cast<const CalcViewArg*>(view);
    s32 type = arg->m_Type;
    if (type != 0xc) {
        if (type != 1 && (type < 7 || type > 9)) {
            return;
        }
        // A paper shadow that casts is drawn by its own pass.
        if (g_Manager->m_Renderer->m_HasPeraShadow) {
            PeraShadowComponent* shadow = FindComponent<PeraShadowComponent>(this);
            if (shadow != nullptr && shadow->m_CastShadow) {
                return;
            }
        }
        if (!m_CastShadow) {
            return;
        }
    }
    for (s32 i = 0; i < m_InstanceCount; i++) {
        const Instance& instance = m_Instances[i];
        if (!instance.m_Visible) {
            continue;
        }
        nn::g3d::Sphere sphere;
        sphere.Transform(m_InstanceSets[instance.m_Set].m_Bounds,
                         reinterpret_cast<const nn::util::MatrixRowMajor4x3fType&>(instance.m_Mtx));
        f32 r = sphere.radius;
        nn::g3d::Aabb box;
        box.min._v = float32x4_t{sphere.center._v[0] - r, sphere.center._v[1] - r, sphere.center._v[2] - r, 0.0f};
        box.max._v = float32x4_t{sphere.center._v[0] + r, sphere.center._v[1] + r, sphere.center._v[2] + r, 0.0f};
        if (box.min._v[1] >= -500.0f) {
            const_cast<CalcViewArg*>(arg)->addBox(box);
        }
    }
}

// 0x7100943414
void ExtObj::setupShape(CommandBuffer& buffer, CollectType type, s32 shapeIndex) {}

// 0x7100943418
void ExtObj::bindMaterial(CommandBuffer& buffer, CollectType type, s32 shapeIndex) {}

// Takes the model's file, makes the instance sets with their matrix buffers and animations, and
// the rasterizer states of the extra passes.
// 0x710093df7c
ExtObj::ExtObj(void* sceneData, SceneObj* scene, const InitArg& arg) : DefaultObj(*scene->m_Manager, scene, DefaultObj::CreateArg()) {
    // TODO: the whole body (7708 bytes): the instance sets (m_InstanceSets, one per
    // arg.m_SetCount), their matrix buffers of arg.m_InstanceMax matrices, m_Instances, the
    // bounds of a set and the rasterizer states.
}

// Finalizes the rasterizer states and buffers, frees the instances and the sets.
// 0x7100940260
ExtObj::~ExtObj() {
    // TODO: the rasterizer states (nn::gfx::RasterizerState::Finalize), the constant buffers
    // (nn::gfx::Buffer::Finalize) and their GpuMemory; m_InstanceSets is destroyed with the
    // object.
}

// 0x71009408c8
void ExtObj::calcWorld() {
    // TODO: the whole body (3964 bytes): each set's animation is updated, the visible
    // instances' matrices are written to the set's m_Matrices from m_Instances and the
    // "emission" render info is read for the materials.
}

// 0x710094216c
void ExtObj::draw(CommandBuffer& buffer) {
    // TODO: picks the shader of the pass being drawn and draws the instances with it
    // (drawInstances).
}

// 0x710094265c
void ExtObj::drawInstances(CommandBuffer& buffer, ModelShaderType shaderType) {
    // TODO: for each visible shape: its rasterizer state, the shape's constant buffers, the
    // set's textures (bindInstanceTextures) and an instanced draw of the set's instances.
}

// 0x7100942ab4
void ExtObj::bindInstanceTextures(CommandBuffer& buffer, s32 shapeIndex, const InstanceSet* set) const {
    // TODO: for each sampler of the shape's material whose slot the program uses, the set's
    // texture and sampler descriptors are bound (gfx::util::SetTextureAndSampler).
}

// 0x7100942cc4
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void ExtObj::drawShapes(CommandBuffer& buffer, ModelShaderType shaderType) const {
    // FAKE: keep the call (docs/FAKES.md): an empty draft has no effect and reads no argument, so
    // the optimiser would drop the calls main makes to it, or their arguments.
    asm volatile("" : : "r"(this), "r"(&buffer), "r"(shaderType) : "memory");
    // TODO: like drawInstances, for every shape of every set.
}

// 0x7100943074
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void ExtObj::drawInstance(CommandBuffer& buffer, s32 shapeIndex, const InstanceSet* set, s32 index) const {
    // FAKE: keep the call (docs/FAKES.md): an empty draft has no effect and reads no argument, so
    // the optimiser would drop the calls main makes to it, or their arguments.
    asm volatile("" : : "r"(this), "r"(&buffer), "r"(shapeIndex), "r"(set), "r"(index) : "memory");
    // TODO: the shape's rasterizer state and constant buffers, the instance's matrix (the
    // set's m_Matrices at m_First + index), the set's textures (bindInstanceTextures) and one
    // draw.
}

}  // namespace models
}  // namespace gfx
