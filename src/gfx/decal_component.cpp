// gfx::DecalComponent: the model component that holds the decals of a model's shapes.

#include "gfx/decal_component.h"

#include <cstring>

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ResUserData.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/util/util_Vector.h"

namespace nn {
namespace g3d {

inline const ResUserData* ResBone::FindUserDataInline(const char* name) const {
    if (m_pUserDataDic == nullptr) {
        return nullptr;
    }
    int index = m_pUserDataDic->FindIndex(name);
    if (index < 0 || m_pUserDataArray == nullptr) {
        return nullptr;
    }
    return &m_pUserDataArray[index];
}

}  // namespace g3d
}  // namespace nn

namespace gfx {

static_assert(sizeof(DecalComponent::Decal) == 0xe0, "");
static_assert(offsetof(DecalComponent::Decal, m_ApplyRates) == 0x88, "");
static_assert(offsetof(DecalComponent::Decal, m_Name) == 0xc8, "");
static_assert(offsetof(DecalComponent::Decal, m_Samplers) == 0x68, "");
static_assert(offsetof(DecalComponent::Decal, m_UsesAlbedo) == 0x7c, "");
static_assert(offsetof(DecalComponent::Decal, m_LightParam) == 0x80, "");
static_assert(offsetof(DecalComponent::Decal, m_UsesDistanceAtten) == 0x84, "");

// 0x71003a7b28
DecalComponent::DecalComponent() = default;
DecalComponent::~DecalComponent() {}

// TODO: stays U. Main inlines ResBone::FindUserData into the six flag lookups (not into the
// DecalParams, Decal_Tag and Decal_Shield ones), and builds DecalParams 1-7 and 9-13 as three
// 16-byte vectors (lane inserts into the members at 0x10, 0x20 and 0x30, the last one starting
// from nn::util::Vector4f::ConstantZero) in a decal that is only partly zeroed (0x04-0x0f and
// 0x40-0x57 are left as they are: default member initialisers, not `= {}`).
// 0x71003a7c8c
void DecalComponent::addShape(models::DefaultObj* model, s32 shapeIndex) {
    if (m_Model == nullptr) {
        m_Model = model;
    }
    // The decal's values are the user data of the shape's bone; its kind is the shading model of
    // the shape's material.
    const nn::g3d::ShapeObj* shape = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShape(shapeIndex);
    s32 boneIndex = shape->GetResource()->GetBoneIndex();
    const nn::g3d::ResBone* bone =
        static_cast<const nn::g3d::ResModel*>(m_Model->getResFile())->GetSkeleton()->GetBone(boneIndex);
    const nn::g3d::ResUserData* params = bone->FindUserData("DecalParams");
    const nn::g3d::ResShaderAssign* shader =
        m_Model->m_Materials[shape->GetResource()->GetMaterialIndex()]->m_ShaderAssign;
    std::string_view archiveName = shader->GetShaderArchiveName();
    std::string_view modelName = shader->GetShadingModelName();

    Decal decal;
    decal.m_ShapeIndex = shapeIndex;
    // The box's size (DecalParams 1-3, the second and third swapped) and DecalParams 4-7.
    decal.m_Params[0] = params->GetFloat()[1];
    decal.m_Params[2] = params->GetFloat()[2];
    decal.m_Params[3] = 0.0f;
    decal.m_Params[1] = params->GetFloat()[3];
    decal.m_Params[4] = params->GetFloat()[4];
    decal.m_Params[5] = params->GetFloat()[5];
    decal.m_Params[6] = params->GetFloat()[6];
    decal.m_Params[7] = params->GetFloat()[7];
    if (params->GetCount() > 11) {
        decal.m_Kind = static_cast<s32>(params->GetFloat()[11]);
    }
    if (params->GetCount() >= 11) {
        decal.m_Intensity = params->GetFloat()[9];
        decal.m_Params2[0] = params->GetFloat()[10];
    }
    if (params->GetCount() >= 9) {
        decal.m_Param8 = static_cast<s32>(params->GetFloat()[8]);
        if (params->GetCount() >= 13) {
            decal.m_Params2[1] = params->GetFloat()[12];
            if (params->GetCount() >= 14) {
                decal.m_Params2[2] = params->GetFloat()[13];
            }
        }
    }

    // An integer user data of the bone, 0 without one.
    auto findFlag = [bone](const char* name) {
        const nn::g3d::ResUserData* data = bone->FindUserDataInline(name);
        if (data != nullptr && data->GetType() == nn::g3d::ResUserData::Type_Int && data->GetCount() > 0) {
            return data->GetInt()[0];
        }
        return 0;
    };
    if (decal.m_Kind == Decal::KIND_EXCLUSIVE) {
        decal.m_ExcludesMap = findFlag("Decal_Exclude_Map") != 0;
        decal.m_ExcludesObj = findFlag("Decal_Exclude_Obj") != 0;
        decal.m_ExcludesChara = findFlag("Decal_Exclude_Chara") != 0;
        decal.m_TargetsReceiver = findFlag("Decal_Target_Receiver") != 0;
        decal.m_TargetsReceiverOnForward = findFlag("Decal_Target_ReceiverOnForward") != 0;
    }
    decal.m_Pass = findFlag("Decal_DrawPass");

    // The tags and shields are string user data (type 2).
    const nn::g3d::ResUserData* tags = bone->FindUserData("Decal_Tag");
    if (tags != nullptr && tags->GetType() == 2 && tags->GetCount() > 0) {
        decal.m_Tags.reserve(tags->GetCount());
        for (s32 i = 0; i < tags->GetCount(); i++) {
            decal.m_Tags.emplace_back(tags->GetString()[i]->chars);
        }
    }
    const nn::g3d::ResUserData* shields = bone->FindUserData("Decal_Shield");
    if (shields != nullptr && shields->GetType() == 2 && shields->GetCount() > 0) {
        decal.m_Shields.reserve(shields->GetCount());
        for (s32 i = 0; i < shields->GetCount(); i++) {
            decal.m_Shields.emplace_back(shields->GetString()[i]->chars);
        }
    }
    if (modelName == "light" && params->GetCount() >= 15) {
        decal.m_LightParam = static_cast<s32>(params->GetFloat()[14]);
    }

    // The material's samplers of the names the decal shaders read.
    for (s32 i = 0; i < DecalData::SAMPLER_COUNT; i++) {
        decal.m_Samplers[i] = -1;
    }
    const nn::g3d::ResMaterial* material = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())
                                               ->GetMaterial(shape->GetResource()->GetMaterialIndex())
                                               ->GetResource();
    for (s32 i = 0; i < material->GetSamplerCount(); i++) {
        const char* name = material->GetSamplerDic() != nullptr ? material->GetSamplerName(i) : nullptr;
        if (std::strcmp(name, "_a0") == 0) {
            decal.m_Samplers[DecalData::SAMPLER_ALPHA] = i;
        } else if (std::strcmp(name, "_n0") == 0) {
            decal.m_Samplers[DecalData::SAMPLER_NORMAL] = i;
        } else if (std::strcmp(name, "_d0") == 0) {
            decal.m_Samplers[DecalData::SAMPLER_DETAIL] = i;
        } else if (std::strcmp(name, "_m0") == 0) {
            decal.m_Samplers[DecalData::SAMPLER_MATERIAL] = i;
        } else if (std::strcmp(name, "_p0") == 0) {
            decal.m_Samplers[DecalData::SAMPLER_P0] = i;
        }
    }

    // The shader options: "1" turns one on.
    auto hasOption = [shader](const char* name) {
        const char* value = shader->FindShaderOption(name);
        return value != nullptr && value[0] == '1';
    };
    if (archiveName == "decal") {
        decal.m_UsesDistanceAtten = hasOption("use_distance_atten");
        if (modelName == "dark_flame" || modelName == "occlusion" || modelName == "base") {
            decal.m_Intensity = 1.0f;
        }
        if (modelName == "detail") {
            decal.m_UsesAlbedo = hasOption("use_albedo");
            decal.m_UsesNormal = hasOption("use_normal");
            decal.m_UsesDetail = hasOption("use_detail");
            decal.m_AppliesEmission = hasOption("apply_emission");
        }
    }
    // A light decal reads only the alpha and "_p0" textures.
    if (modelName == "light") {
        decal.m_Samplers[DecalData::SAMPLER_NORMAL] = -1;
        decal.m_Samplers[DecalData::SAMPLER_DETAIL] = -1;
        decal.m_Samplers[DecalData::SAMPLER_MATERIAL] = -1;
    }

    // The kind name: the shading model of the shape's material resource, when it has an alpha
    // sampler.
    std::string kindName;
    if (decal.m_Samplers[DecalData::SAMPLER_ALPHA] >= 0) {
        s32 materialIndex = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())
                                ->GetShape(decal.m_ShapeIndex)
                                ->GetResource()
                                ->GetMaterialIndex();
        kindName = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile())
                       ->GetMaterial(materialIndex)
                       ->GetShaderAssign()
                       ->GetShadingModelName();
    }
    decal.m_Name = std::move(kindName);

    // The decal's name is its bone's.
    m_DecalIndices[static_cast<const nn::g3d::ResModel*>(m_Model->getResFile())->GetSkeleton()->GetBone(boneIndex)->GetName()] =
        m_Decals.size();
    m_Decals.push_back(decal);
}

// 0x71003a93f4
void DecalComponent::setApplyRateWithTag(s32 index, std::string tag, std::function<bool(const std::string&)> filter,
                                         f32 rate) {
    for (Decal& decal : m_Decals) {
        for (const std::string& decalTag : decal.m_Tags) {
            std::string name = decalTag;
            bool accepted = filter == nullptr || filter(decal.m_Name);
            if (name == tag && accepted) {
                decal.m_ApplyRates[index] = rate;
                break;
            }
        }
    }
}

// 0x71003a95e4
void DecalComponent::changePass(std::string_view pass) {
    s32 value = Decal::PASS_DEFAULT;
    // TODO: main also compares the name with "éå¸¸" (the Japanese for "normal",
    // the default pass) with the same result as no match; written out, the compare is dropped.
    size_t len = pass.size();
    size_t cmpLen = __builtin_annotation(len, "fake");
    switch (len) {
        case 0:
            break;
        case 6:
            if (std::memcmp(pass.data(), "\xe9\x80\x9a\xe5\xb8\xb8", cmpLen) == 0) {
                value = __builtin_annotation(Decal::PASS_DEFAULT, "fake");
            } else {
                value = Decal::PASS_DEFAULT;
            }
            break;
        case 10:
            if (std::memcmp(pass.data(), "AfterGrass", cmpLen) == 0) {
                value = __builtin_annotation(Decal::PASS_AFTER_GRASS, "fake");
            } else {
                value = Decal::PASS_DEFAULT;
            }
            break;
        case 14:
            if (std::memcmp(pass.data(), "PostReflection", cmpLen) == 0) {
                value = __builtin_annotation(Decal::PASS_POST_REFLECTION, "fake");
            } else {
                value = Decal::PASS_DEFAULT;
            }
            break;
        default:
            value = __builtin_annotation(Decal::PASS_DEFAULT, "fake2");
            break;
    }
    for (size_t i = 0; m_Decals.size() > i; i++) {
        m_Decals[i].m_Pass = value;
    }
}

}  // namespace gfx
