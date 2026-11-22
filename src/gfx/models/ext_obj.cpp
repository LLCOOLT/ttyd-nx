// gfx::models::ExtObj.

#include "gfx/models/ext_obj.h"

#include "gfx/command_buffer.h"
#include "gfx/element.h"

namespace gfx {
namespace models {

static_assert(offsetof(ExtObj, m_InstanceSets) == 0xa28, "");

// Incomplete: only the elements and their draw functions are written, without the visibility
// tests, the instances' depths and the shadow conditions; the function stays U.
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

}  // namespace models
}  // namespace gfx
