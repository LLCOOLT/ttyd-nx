// gfx::DecalShieldComponent.

#include "gfx/decal_shield_component.h"

#include <cstring>

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"

namespace gfx {

DecalShieldComponent::DecalShieldComponent() = default;

// 0x71009f0d68
DecalShieldComponent::~DecalShieldComponent() {}

// TODO: stays U. Main inlines ResBone::FindUserData (with a 32-bit minimum length in the name
// compare and a 64-bit trie bit index) where this build calls it; written out locally through new
// ResBone accessors it inlines, but ResDic::FindIndex's 64-bit string_view compare still differs.
// 0x71009f1004
void DecalShieldComponent::addShape(models::DefaultObj* model, s32 shapeIndex) {
    if (m_Model == nullptr) {
        m_Model = model;
    }
    const nn::g3d::ShapeObj* shape = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShape(shapeIndex);
    const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile());
    const nn::g3d::ResBone* bone = res->GetSkeleton()->GetBone(shape->GetResource()->GetBoneIndex());

    // The bone's "DecalShield" user data (a shield shape always has one): "Type=Plane" and
    // "Tag=<tag>,<tag>,..." entries.
    const nn::g3d::ResUserData* data = bone->FindUserData("DecalShield");
    s32 type = Entry::TYPE_PLANE;
    std::vector<std::string> tags;
    for (s32 i = 0; i < data->GetCount(); i++) {
        std::string entry = data->GetString()[i]->chars;
        std::string key;
        std::string value;
        std::string* target = &key;
        for (char c : entry) {
            if (c == '=') {
                target = &value;
            } else {
                target->push_back(c);
            }
        }
        if (key == "Type") {
            // Plane is the only type.
            if (value == "Plane") {
                type = Entry::TYPE_PLANE;
            }
        } else if (key == "Tag") {
            std::string separator = ",";
            size_t start = 0;
            size_t end;
            do {
                end = value.find(separator, start);
                tags.push_back(value.substr(start, end - start));
                start = end + 1;
            } while (end != std::string::npos);
            if (tags.empty()) {
                tags.emplace_back();
            }
        }
    }

    // The material's "_a0" sampler (the last one of that name).
    const nn::g3d::ResMaterial* material =
        static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetMaterial(shape->GetResource()->GetMaterialIndex())->GetResource();
    s32 alphaSampler = -1;
    for (s32 i = 0; i < material->GetSamplerCount(); i++) {
        if (std::strcmp(material->GetSamplerName(i), "_a0") == 0) {
            alphaSampler = i;
        }
    }

    Entry entry;
    entry.m_ShapeIndex = shapeIndex;
    entry.m_Type = type;
    entry.m_AlphaSampler = alphaSampler;
    entry.m_Names = tags;
    m_Entries.push_back(std::move(entry));
}

// 0x71009f1e2c
f32 DecalShieldComponent::getOpacity(const Entry& entry) const {
    nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    s32 materialIndex = g3dModel->GetShape(entry.m_ShapeIndex)->GetResource()->GetMaterialIndex();
    nn::g3d::MaterialObj* material = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetMaterial(materialIndex);
    // The lookup is inline here (main inlines the dictionary search).
    const nn::g3d::ResDic* dic = material->GetResource()->GetShaderParamDic();
    f32 opacity = 1.0f;
    if (dic != nullptr) {
        s32 param = dic->FindIndex("opacity");
        if (param >= 0) {
            // Load the shader parameter table before the source buffer so register allocation matches main.
            const nn::g3d::ResShaderParam* params = material->GetResource()->GetShaderParam(0);
            const u8* src = static_cast<const u8*>(const_cast<nn::g3d::MaterialObj*>(material)->GetSrcParam());
            opacity = *reinterpret_cast<const f32*>(src + params[param].GetSrcOffset());
        }
    }
    return opacity;
}

}  // namespace gfx
