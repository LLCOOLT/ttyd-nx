// gfx::ReplaceAlbedoComponent (its empty destructor is in model_component.cpp).

#include <cstring>

#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

namespace {

// Binds `texture` to every sampler of shape `shapeIndex`'s material called "_a0".
// GetSamplerCount (the u8 at ResMaterial+0x9c) and GetSamplerName (the key of the sampler
// dictionary at +0x48) are not declared in g3d_MaterialObj.h yet.
void SetAlbedo(models::DefaultObj* model, s32 shapeIndex, const nn::g3d::TextureRef& texture) {
    const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(model->getResFile());
    s32 materialIndex = res->GetShape(shapeIndex)->GetMaterialIndex();
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
    nn::g3d::MaterialObj* material = g3d->GetMaterial(materialIndex);
    s32 count = material->GetResource()->GetSamplerCount();
    for (s32 i = 0; i < count; i++) {
        if (strcmp(material->GetResource()->GetSamplerName(i), "_a0") == 0) {
            material->SetTexture(i, texture);
        }
    }
}

}  // namespace

// 0x71003aa4a4
void ReplaceAlbedoComponent::setTexture(const nn::g3d::TextureRef& texture) {
    SetAlbedo(m_Model, m_ShapeIndex, texture);
}

// 0x71003aa5ec
void ReplaceAlbedoComponent::restoreTexture() {
    SetAlbedo(m_Model, m_ShapeIndex, m_Original);
}

}  // namespace gfx
