#pragma once

// gfx::DarknessEventComponent (RTTI: derives from gfx::ModelComponent): marks the shapes of a
// model for gfx::DarknessFilter. Only the mask type is declared; the class is not decompiled yet.
// The enumerator names follow the chr natives that set them (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "types.h"

namespace gfx {

class DarknessEventComponent : public ModelComponent {
public:
    // How a shape takes part in the darkness filter's stencil mask (RTTI
    // gfx::DarknessEventComponent::MaskType: the draw elements point to the shape's value).
    enum MaskType : s32 {
        MASK_TYPE_FORCE_FAR = 1,               // SetDarknessFilter_ForceFar
        MASK_TYPE_NEAR_FILTER_RECEIVER = 2,    // SetDarknessFilter_NearFilterReceiver
    };

    static const u16 KIND = 0x3c;

    DarknessEventComponent();
    ~DarknessEventComponent() override;  // 0x71009f38d0

    // Gives every shape of the model a mask type (inlined into DefaultObj::getComponent).
    inline void attach(models::DefaultObj* model);

    // The mask type of shape `shapeIndex`, or null while the component is attached to no model.
    // Only the copy inlined into DefaultObj::collect at link time exists (provisional name).
    MaskType* getMaskType(s32 shapeIndex);

    models::DefaultObj* m_Model = nullptr;  // 0x08
    // One per shape of the g3d model; 0 for none.
    std::vector<MaskType> m_MaskTypes;  // 0x10
};
static_assert(sizeof(DarknessEventComponent) == 0x28, "DarknessEventComponent layout");
static_assert(offsetof(DarknessEventComponent, m_Model) == 0x8, "DarknessEventComponent layout");
static_assert(offsetof(DarknessEventComponent, m_MaskTypes) == 0x10, "DarknessEventComponent layout");

inline void DarknessEventComponent::attach(models::DefaultObj* model) {
    s32 count = static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetShapeCount();
    m_MaskTypes.resize(count);
}

}  // namespace gfx
