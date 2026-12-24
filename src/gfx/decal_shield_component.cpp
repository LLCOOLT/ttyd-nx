// gfx::DecalShieldComponent: the shapes of a model that keep the decals off.

#include "gfx/decal_shield_component.h"

#include <cstring>
#include <string>

#include "gfx/models/default_obj.h"
#include "gfx/util/shader_param.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ResUserData.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"

namespace gfx {

DecalShieldComponent::DecalShieldComponent() = default;

DecalShieldComponent::~DecalShieldComponent() {}

/** The user data `name` of `bone`, or null (the SDK's ResBone::FindUserData). */
static inline const nn::g3d::ResUserData* FindBoneUserData(const nn::g3d::ResBone* bone, const char* name) {
    if (bone->GetUserDataDic() == nullptr) {
        return nullptr;
    }
    int index = bone->GetUserDataDic()->FindIndex(name);
    return index == -1 ? nullptr : bone->GetUserData(index);
}

/** The value after "key=" in `entry`, split as the bone's "DecalShield" user data values are. */
static inline void SplitValue(const std::string& entry, std::string& key, std::string& value) {
    std::string* part = &key;
    size_t length = entry.size();
    const char* text = entry.data();
    for (size_t i = 0; i < length; i++) {
        char c = text[i];
        if (c == '=') {
            part = &value;
        } else {
            part->push_back(c);
        }
    }
}

/** Adds shape `shapeIndex` of `model` with the tags of its bone (called by DefaultObj::_createComponents). */
void DecalShieldComponent::addShape(models::DefaultObj* model, s32 shapeIndex) {
    if (m_Model == nullptr) {
        m_Model = model;
    }
    const nn::g3d::ShapeObj* shape = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShape(shapeIndex);
    const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile());
    const nn::g3d::ResBone* bone = res->GetSkeleton()->GetBone(shape->GetResource()->GetBoneIndex());

    // The bone's "DecalShield" user data (a shield shape always has one): "Type=Plane" and
    // "Tag=<tag>,<tag>,..." entries.
    const nn::g3d::ResUserData* data = FindBoneUserData(bone, "DecalShield");
    Entry shield;
    shield.m_ShapeIndex = shapeIndex;
    for (s32 i = 0; i < data->GetCount(); i++) {
        std::string entry(data->GetString()[i]->chars);
        std::string key;
        std::string value;
        SplitValue(entry, key, value);
        if (key == "Type") {
            // Plane is the only type.
            if (value == "Plane") {
                shield.m_Type = Entry::TYPE_PLANE;
            }
        } else if (key == "Tag") {
            std::string separator = ",";
            size_t start = 0;
            while (true) {
                size_t end = value.find(separator, start);
                if (end == std::string::npos) {
                    shield.m_Names.push_back(value.substr(start, end - start));
                    break;
                }
                shield.m_Names.emplace_back(value.substr(start, end - start));
                start = end + 1;
            }
            if (shield.m_Names.empty()) {
                shield.m_Names.push_back("");
            }
        }
    }

    // The material's "_a0" sampler (the last one of that name).
    const nn::g3d::ResMaterial* material =
        static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetMaterial(shape->GetResource()->GetMaterialIndex())->GetResource();
    s32 samplerCount = material->GetSamplerCount();
    for (s32 i = 0; i < samplerCount; i++) {
        if (std::strcmp(material->GetSamplerName(i), "_a0") == 0) {
            shield.m_AlphaSampler = i;
        }
    }
    m_Entries.emplace_back(shield);
}

/** The "opacity" shader parameter of the entry's material, 1 without one (called by DecalRenderer::calc). */
f32 DecalShieldComponent::getOpacity(const Entry& entry) const {
    nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    s32 materialIndex = g3dModel->GetShape(entry.m_ShapeIndex)->GetResource()->GetMaterialIndex();
    nn::g3d::MaterialObj* material = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetMaterial(materialIndex);
    const nn::g3d::ResDic* dic = material->GetResource()->GetShaderParamDic();
    f32 opacity = 1.0f;
    if (dic != nullptr) {
        s32 param = dic->FindIndex("opacity");
        if (param >= 0) {
            opacity = util::GetSourceParam<f32>(material, param);
        }
    }
    return opacity;
}

}  // namespace gfx
