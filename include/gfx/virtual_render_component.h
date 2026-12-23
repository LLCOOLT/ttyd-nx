#pragma once

// gfx::VirtualRenderComponent (RTTI name): draws a model's "pera", "mario" and "base" materials
// with the "virtual" shaders. Member names are invented (NAME_PROVENANCE.md).

#include <memory>
#include <string>

#include "gfx/model_component.h"
#include "gfx/shader.h"
#include "nn/g3d/g3d_Bounding.h"
#include "types.h"

namespace gfx {

class VirtualRenderComponent : public ModelComponent {
public:
    VirtualRenderComponent();              // 0x71009dda34
    ~VirtualRenderComponent() override;    // 0x71009ddc54
    void calc() override;                  // 0x71009dddbc (empty)
    // For type 0x14 while m_Enable is set: loads the "virtual" shader for the shape's material,
    // picked by its shading model ("pera" and "mario" by their "thickness" option) and archive
    // ("base") (0x71009dddc0).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;
    // Merges the submesh boxes of the model's rigid shapes, moved by each shape's offset, into
    // m_Bounds and returns it (0x71009de134; called by gfx::VirtualScene).
    const nn::g3d::Aabb& calcBounds();

    // Key 0x25 (chr::EntryVirtualScene, ui::model::SetTargetMonitorID).
    static const u16 KIND = 0x25;

    std::string m_Name;                         // 0x08: not read by the component's functions
    std::shared_ptr<Shader> m_PeraShaders[2];   // 0x20: "virtual"/"pera" by its thickness option, 0 and 1
    std::shared_ptr<Shader> m_BaseShader;       // 0x40: "virtual"/"base"
    models::DefaultObj* m_Model = nullptr;      // 0x50
    // The model stays in the other scenes too, not only in the virtual ones.
    bool isInOtherScenes() const { return m_VisibleFldScene || m_VisibleOtherScene; }

    bool m_VisibleFldScene = false;    // 0x58: the model stays in the field's scene too (chr::EntryVirtualScene)
    bool m_VisibleOtherScene = false;  // 0x59: as the field's scene; no function that sets it is known
    bool m_Enable = true;                       // 0x5a
    u8 pad_5b[0x60 - 0x5b];
    nn::g3d::Aabb m_Bounds;                     // 0x60: calcBounds'
    // FIXME: one member under two names (ui::model::SetTargetMonitorID sets it).
    union {
        s32 m_Count = 0;           // 0x80: not read by the component's functions
        s32 m_TargetMonitorId;     // 0x80
    };
};
static_assert(sizeof(VirtualRenderComponent) == 0x90, "VirtualRenderComponent layout");
static_assert(offsetof(VirtualRenderComponent, m_Name) == 0x8, "VirtualRenderComponent layout");
static_assert(offsetof(VirtualRenderComponent, m_Model) == 0x50, "VirtualRenderComponent layout");
static_assert(offsetof(VirtualRenderComponent, m_TargetMonitorId) == 0x80, "VirtualRenderComponent layout");

}  // namespace gfx
