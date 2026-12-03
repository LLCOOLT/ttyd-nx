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
    std::shared_ptr<Shader> m_PeraShader;       // 0x20: "virtual"/"pera", thickness 0
    std::shared_ptr<Shader> m_ThickPeraShader;  // 0x30: "virtual"/"pera", thickness 1
    std::shared_ptr<Shader> m_BaseShader;       // 0x40: "virtual"/"base"
    models::DefaultObj* m_Model = nullptr;      // 0x50
    // FIXME: one member under two names (chr::EntryVirtualScene sets the byte).
    union {
        u16 m_State = 0;          // 0x58: not read by the component's functions
        bool m_VisibleFldScene;   // 0x58: the model stays in the field's scene too
    };
    bool m_Enable = true;                       // 0x5a
    u8 pad_5b[0x60 - 0x5b];
    nn::g3d::Aabb m_Bounds;                     // 0x60: calcBounds'
    // FIXME: one member under two names (ui::model::SetTargetMonitorID sets it).
    union {
        s32 m_Count = 0;           // 0x80: not read by the component's functions
        s32 m_TargetMonitorId;     // 0x80
    };
};

}  // namespace gfx
