// gfx::ReplaceAlbedoComponent: shows a shape with another texture (its empty destructor is in
// model_component.cpp).

#include <cstring>

#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

ReplaceAlbedoComponent::~ReplaceAlbedoComponent() {}

namespace {

/**
 * Binds `texture` to every sampler of the material of shape m_ShapeIndex called "_a0".
 */
inline void SetAlbedo(ReplaceAlbedoComponent* self, const nn::g3d::TextureRef& texture) {
    const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(self->m_Model->getResFile());
    s32 materialIndex = res->GetShape(self->m_ShapeIndex)->GetMaterialIndex();
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(self->m_Model->getG3dModel());
    nn::g3d::MaterialObj* material = g3d->GetMaterial(materialIndex);
    s32 count = material->GetResource()->GetSamplerCount();
    for (s32 i = 0; i < count; i++) {
        if (strcmp(material->GetResource()->GetSamplerName(i), "_a0") == 0) {
            material->SetTexture(i, texture);
        }
    }
}

}  // namespace

/**
 * Binds `texture` to the "_a0" (albedo) samplers of shape m_ShapeIndex's material (wld::GfxObj's virtual
 * scenes).
 */
void ReplaceAlbedoComponent::setTexture(const nn::g3d::TextureRef& texture) {
    SetAlbedo(this, texture);
}

/** Binds m_Original back (EndVirtualScene). */
void ReplaceAlbedoComponent::restoreTexture() {
    SetAlbedo(this, m_Original);
}

}  // namespace gfx
