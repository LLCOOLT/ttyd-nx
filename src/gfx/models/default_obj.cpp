// gfx::models::DefaultObj, the model object most of the game shows. Only some members are
// written so far.

#include "gfx/models/default_obj.h"

#include <algorithm>

#include "nn/util/util_MathTypes.h"

// NintendoWare g3d's name lookups, which main has out of line in this unit.
namespace nn {
namespace g3d {

int MaterialObj::FindShaderParamIndex(const char* name) const {
    const ResDic* dic = GetResource()->GetShaderParamDic();
    if (dic == nullptr) {
        return -1;
    }
    return dic->FindIndex(name);
}

}  // namespace g3d
}  // namespace nn

namespace gfx {

// The light handles' destructors are emitted with DefaultObj, which keeps lights of both kinds.
PointLight::~PointLight() {}

SpotLight::~SpotLight() {}

namespace models {

void DefaultObj::calc() {
    m_CollectCount = 0;
    if (!m_SkipsAnim) {
        calcAnim();
    }
    m_SkipsAnim = false;
    calcAttachments();
    m_IsWorldCalculated = false;
}

void DefaultObj::calcWorld() {
    calcModelWorld();
    updateQueryResults();
    m_IsWorldCalculated = true;
}

void DefaultObj::draw(CommandBuffer& buffer) {}

bool DefaultObj::isShapeVisible(s32 shapeIndex) const {
    if (shapeIndex < 0 && shapeIndex >= m_G3dModel.GetShapeCount()) {
        return false;
    }
    return m_G3dModel.IsBoneVisible(m_G3dModel.GetShape(shapeIndex)->GetResource()->GetBoneIndex());
}

nn::util::MatrixRowMajor4x3fType DefaultObj::getShapeMatrix(s32 shapeIndex) const {
    if (shapeIndex < 0 && shapeIndex >= m_G3dModel.GetShapeCount()) {
        return nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    }
    s32 boneIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetBoneIndex();
    return m_G3dModel.GetSkeleton()->GetWorldMtxArray()[boneIndex];
}

const char* DefaultObj::getShapeBoneName(s32 shapeIndex) const {
    if (shapeIndex < 0 && shapeIndex >= m_G3dModel.GetShapeCount()) {
        return nullptr;
    }
    const nn::g3d::ResDic* dic = m_G3dModel.GetSkeleton()->GetResource()->GetBoneDic();
    if (dic == nullptr) {
        return nullptr;
    }
    return dic->GetKeyString(m_G3dModel.GetShape(shapeIndex)->GetResource()->GetBoneIndex());
}

bool DefaultObj::isOpaque() const {
    return m_IsOpaque;
}

u32 DefaultObj::getDrawFlags() const {
    return m_DrawFlags;
}

s32 DefaultObj::getShapeCount() const {
    return m_G3dModel.GetShapeCount();
}

void* DefaultObj::getResFile() const {
    return m_ResFile;
}

void* DefaultObj::getG3dModel() {
    return &m_G3dModel;
}

void DefaultObj::forEachLight(const std::function<void(const std::string&, LightInfo&)>& func) {
    for (ModelLight& light : m_Lights) {
        if (light.m_Light.lock()) {
            func(light.m_Name, *light.m_Info);
        } else {
            func(light.m_Name, *light.m_DefaultInfo);
        }
    }
}

nn::g3d::MaterialObj* DefaultObj::findMaterial(const char* name) {
    s32 index = m_G3dModel.GetResource()->FindMaterialIndex(name);
    if (index < 0) {
        return nullptr;
    }
    return m_G3dModel.GetMaterial(index);
}

void DefaultObj::setEmission(const char* name, f32 emission) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("emission");
    if (index < 0) {
        return;
    }
    nn::util::Vector3fType value = {
        nn::util::neon::VectorSet(std::min(std::max(emission, 0.0f), 10.0f), 0.0f, 0.0f)};
    nn::util::VectorStore(static_cast<nn::util::Float3*>(material->EditShaderParam(index)), value);
}

void DefaultObj::setEmissionAllMaterial(f32 emission) {
    s32 count = m_G3dModel.GetMaterialCount();
    nn::util::Vector3fType value = {
        nn::util::neon::VectorSet(std::min(std::max(emission, 0.0f), 10.0f), 0.0f, 0.0f)};
    for (s32 i = 0; i < count; i++) {
        nn::g3d::MaterialObj* material = m_G3dModel.GetMaterial(i);
        s32 index = material->FindShaderParamIndex("emission");
        if (index >= 0) {
            nn::util::VectorStore(static_cast<nn::util::Float3*>(material->EditShaderParam(index)), value);
        }
    }
}

void DefaultObj::setOpacity(const char* name, f32 opacity) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("opacity");
    if (index < 0) {
        return;
    }
    nn::util::Vector3fType value = {
        nn::util::neon::VectorSet(std::min(std::max(opacity, 0.0f), 1.0f), 0.0f, 0.0f)};
    nn::util::VectorStore(static_cast<nn::util::Float3*>(material->EditShaderParam(index)), value);
}

void DefaultObj::setBakeFade(const char* name, f32 bake_fade) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("param_0f");
    if (index < 0) {
        return;
    }
    *static_cast<f32*>(material->EditShaderParam(index)) = bake_fade;
}

void DefaultObj::setParam0f(const char* name, f32 param) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("param_0f");
    if (index < 0) {
        return;
    }
    *static_cast<f32*>(material->EditShaderParam(index)) = param;
}

void DefaultObj::setFakeHighlightAnisoSpin(const char* name, f32 rate) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("param_0f");
    if (index < 0) {
        return;
    }
    *static_cast<f32*>(material->EditShaderParam(index)) = rate;
}

}  // namespace models
}  // namespace gfx

namespace nn {
namespace g3d {

int ResModel::FindMaterialIndex(const char* name) const {
    const ResDic* dic = GetMaterialDic();
    if (dic == nullptr) {
        return -1;
    }
    return dic->FindIndex(name);
}

}  // namespace g3d
}  // namespace nn
