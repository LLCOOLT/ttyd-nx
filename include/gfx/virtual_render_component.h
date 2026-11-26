#pragma once

// gfx::VirtualRenderComponent (RTTI name): draws a model's "pera", "mario" and "base" materials
// with the "virtual" shaders. Member names are invented (NAME_PROVENANCE.md).

#include <memory>
#include <string>

#include "gfx/model_component.h"
#include "gfx/shader.h"
#include "types.h"

namespace gfx {

class VirtualRenderComponent : public ModelComponent {
public:
    VirtualRenderComponent();              // 0x71009dda34
    ~VirtualRenderComponent() override;    // 0x71009ddc54
    void calc() override;                  // 0x71009dddbc (empty)
    // Slot 3 (0x71009dddc0) picks the shader for the shape's material by its name for type 0x14
    // while m_Enable is set; not written yet.

    std::string m_Name;                         // 0x08: not read by the component's functions
    std::shared_ptr<Shader> m_PeraShader;       // 0x20: "virtual"/"pera", thickness 0
    std::shared_ptr<Shader> m_ThickPeraShader;  // 0x30: "virtual"/"pera", thickness 1
    std::shared_ptr<Shader> m_BaseShader;       // 0x40: "virtual"/"base"
    models::DefaultObj* m_Model = nullptr;      // 0x50
    u16 m_State = 0;                            // 0x58: not read by the component's functions
    bool m_Enable = true;                       // 0x5a
    u8 pad_5b[0x80 - 0x5b];
    s32 m_Count = 0;                            // 0x80: not read by the component's functions
};

}  // namespace gfx
