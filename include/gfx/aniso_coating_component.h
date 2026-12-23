#pragma once

// gfx::AnisoCoatingComponent (RTTI name): writes per-material settings of the anisotropic coating
// to the shapes' effect and clip parameters. Member names are invented (NAME_PROVENANCE.md).

#include <unordered_map>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class AnisoCoatingComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components (DefaultObj::_createComponents).
    static const u16 KIND = 0x29;
    // The settings of one material (0x20 bytes), from its user data: the effect is "LoopTime"
    // (1.5), "HighLightTime" (1.5) and "ChangeIntensity" (0), the clip "StartAngle" (0),
    // "EndAngle" (360), "DirectSpecularIntensity" (1) and "FakeViewIntensity" (0).
    struct MaterialParams {
        // Written to the effect parameters in the order 0, 2, 1.
        f32 m_Effect[3] = {1.5f, 1.5f, 0.0f};  // 0x00
        f32 m_Clip[4] = {0.0f, 360.0f, 1.0f, 0.0f};  // 0x0c
        f32 m_Reserved = 0.0f;  // 0x1c: 0
    };

    // Only inlined in main (DefaultObj::_createComponents builds it); declared so that the
    // vtable stays its own unit's.
    AnisoCoatingComponent();
    ~AnisoCoatingComponent() override;  // 0x71009e12cc
    // Writes the settings of each shape's material, if it has some (0x71009e1414).
    void calc() override;
    // Binds the component to `model` and reads the settings of shape `shapeIndex`'s material,
    // once per material (0x71009e1bf0; DefaultObj::_createComponents).
    void addShape(models::DefaultObj* model, s32 shapeIndex);

    models::DefaultObj* m_Model = nullptr;                 // 0x08
    std::unordered_map<s32, MaterialParams> m_Materials;  // 0x10: by material index
    s32 m_MaterialIndex = -1;                             // 0x38: the material addShape read last
};
static_assert(sizeof(AnisoCoatingComponent) == 0x40, "AnisoCoatingComponent layout");
static_assert(offsetof(AnisoCoatingComponent, m_Model) == 0x8, "AnisoCoatingComponent layout");
static_assert(offsetof(AnisoCoatingComponent, m_MaterialIndex) == 0x38, "AnisoCoatingComponent layout");
static_assert(sizeof(AnisoCoatingComponent::MaterialParams) == 0x20, "AnisoCoatingComponent::MaterialParams layout");
static_assert(offsetof(AnisoCoatingComponent::MaterialParams, m_Clip) == 0xc,
              "AnisoCoatingComponent::MaterialParams layout");

}  // namespace gfx
