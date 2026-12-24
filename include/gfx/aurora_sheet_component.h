#pragma once

// gfx::AuroraSheetComponent: sets the constants of the shapes of a model whose material uses the
// "aurora_sheet" shader archive. The model's component factory makes it. Member names are invented.

#include <string>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

/** Gives the aurora sheet shapes of a model their shader constants. */
class AuroraSheetComponent : public ModelComponent {
public:
    static const u16 KIND = 0x1e;

    AuroraSheetComponent();
    ~AuroraSheetComponent() override;
    /** Writes the settings to the clip and effect parameters of every "aurora_sheet" shape. */
    void calc() override;
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;  // (empty)

    std::string m_Name;                     // 0x08: not read by the component's functions
    s32 m_Index[2] = {-1, -1};              // 0x20: not read by the component's functions
    models::DefaultObj* m_Model = nullptr;  // 0x28
    bool m_Enable = false;                  // 0x30: clip parameter w, 1 or 0
    f32 m_ClipZ = 1.0f;                     // 0x34
    f32 m_EffectZ = 0.5f;                   // 0x38
    f32 m_EffectY = 0.0f;                   // 0x3c
    f32 m_ClipX = 0.0f;                     // 0x40
    f32 m_ClipY = 0.0f;                     // 0x44
    s32 m_EffectX = 0;                      // 0x48: written as a float
};
static_assert(sizeof(AuroraSheetComponent) == 0x50, "AuroraSheetComponent layout");
static_assert(offsetof(AuroraSheetComponent, m_Name) == 0x8, "AuroraSheetComponent layout");
static_assert(offsetof(AuroraSheetComponent, m_Model) == 0x28, "AuroraSheetComponent layout");
static_assert(offsetof(AuroraSheetComponent, m_EffectX) == 0x48, "AuroraSheetComponent layout");

}  // namespace gfx
