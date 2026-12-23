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

namespace gfx {

static_assert(sizeof(DecalComponent::Decal) == 0xe0, "");
static_assert(offsetof(DecalComponent::Decal, m_ShaderParams) == 0x30, "");
static_assert(offsetof(DecalComponent::Decal, m_Tags) == 0x98, "");
static_assert(offsetof(DecalComponent::Decal, m_Samplers) == 0x68, "");
static_assert(offsetof(DecalComponent::Decal, m_LightParam) == 0x80, "");

DecalComponent::DecalComponent() = default;
DecalComponent::~DecalComponent() {}

/** The user data `name` of `bone`, or null (the SDK's ResBone::FindUserData). */
static inline const nn::g3d::ResUserData* FindBoneUserData(const nn::g3d::ResBone* bone, const char* name) {
    if (bone->GetUserDataDic() == nullptr) {
        return nullptr;
    }
    int index = bone->GetUserDataDic()->FindIndex(name);
    return index == -1 ? nullptr : bone->GetUserData(index);
}

/** An integer user data of the bone, 0 without one. */
// FAKE: always_inline, so that all six calls are inlined.
static inline __attribute__((always_inline)) s32 FindFlag(const nn::g3d::ResBone* bone, const char* name) {
    const nn::g3d::ResUserData* data = FindBoneUserData(bone, name);
    if (data == nullptr) {
        return 0;
    }
    s32 count = data->GetCount();
    if (data->GetType() != nn::g3d::ResUserData::Type_Int || count <= 0) {
        return 0;
    }
    return data->GetInt()[0];
}

/**
 * The kind name of a decal: the shading model of the shape's material resource, empty without an alpha
 * sampler.
 */
static inline std::string GetKindName(const DecalComponent* component, const DecalComponent::Decal& decal) {
    std::string name;
    if (decal.m_Samplers[DecalComponent::Decal::SAMPLER_ALPHA] >= 0) {
        s32 materialIndex = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())
                                ->GetShape(decal.m_ShapeIndex)
                                ->GetResource()
                                ->GetMaterialIndex();
        name = static_cast<const nn::g3d::ResModel*>(component->m_Model->getResFile())
                   ->GetMaterial(materialIndex)
                   ->GetShaderAssign()
                   ->GetShadingModelName();
    }
    return name;
}

/** The name of a sampler of the material, null without names. */
static inline const char* GetSamplerName(const nn::g3d::MaterialObj* material, s32 index) {
    const nn::g3d::ResMaterial* resource = material->GetResource();
    return resource->GetSamplerDic() != nullptr ? resource->GetSamplerName(index) : nullptr;
}

/**
 * Adds the decals of shape `shapeIndex` of `model`, from its material's user data; the first call binds the
 * component to the model.
 */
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
    decal.m_Size._v[0] = params->GetFloat()[1];
    decal.m_Size._v[2] = params->GetFloat()[2];
    decal.m_Size._v[3] = 0.0f;
    decal.m_Size._v[1] = params->GetFloat()[3];
    decal.m_TexRange._v[0] = params->GetFloat()[4];
    decal.m_TexRange._v[1] = params->GetFloat()[5];
    decal.m_TexRange._v[2] = params->GetFloat()[6];
    decal.m_TexRange._v[3] = params->GetFloat()[7];
    if (params->GetCount() > 11) {
        decal.m_Kind = static_cast<s32>(params->GetFloat()[11]);
    }
    decal.m_ShaderParams = nn::util::Vector4f::ConstantZero;
    if (params->GetCount() >= 11) {
        decal.m_ShaderParams._v[0] = params->GetFloat()[9];
        decal.m_ShaderParams._v[1] = params->GetFloat()[10];
    }
    if (params->GetCount() >= 9) {
        decal.m_Param8 = static_cast<s32>(params->GetFloat()[8]);
        if (params->GetCount() >= 13) {
            decal.m_ShaderParams._v[2] = params->GetFloat()[12];
            if (params->GetCount() >= 14) {
                decal.m_ShaderParams._v[3] = params->GetFloat()[13];
            }
        }
    }

    if (decal.m_Kind == Decal::KIND_EXCLUSIVE) {
        decal.m_ExcludesMap = FindFlag(bone, "Decal_Exclude_Map") != 0;
        decal.m_ExcludesObj = FindFlag(bone, "Decal_Exclude_Obj") != 0;
        decal.m_ExcludesChara = FindFlag(bone, "Decal_Exclude_Chara") != 0;
        decal.m_TargetsReceiver = FindFlag(bone, "Decal_Target_Receiver") != 0;
        decal.m_TargetsReceiverOnForward = FindFlag(bone, "Decal_Target_ReceiverOnForward") != 0;
    }
    decal.m_Pass = FindFlag(bone, "Decal_DrawPass");

    // The tags and shields are string user data (type 2).
    const nn::g3d::ResUserData* tags = bone->FindUserData("Decal_Tag");
    if (tags != nullptr && tags->GetType() == 2 && tags->GetCount() > 0) {
        s32 count = tags->GetCount();
        decal.m_Tags.reserve(count);
        for (s32 i = 0; i < count; i++) {
            decal.m_Tags.emplace_back(tags->GetString()[i]->chars);
        }
    }
    const nn::g3d::ResUserData* shields = bone->FindUserData("Decal_Shield");
    // Kept (possibly original): the branch hint only orders the blocks: the original lays out the blocks of reserve() before the
    // read of "Decal_DrawPass".
    if (shields != nullptr && shields->GetType() == 2 && __builtin_expect(shields->GetCount() > 0, 1)) {
        s32 count = shields->GetCount();
        decal.m_Shields.reserve(count);
        for (s32 i = 0; i < count; i++) {
            decal.m_Shields.emplace_back(shields->GetString()[i]->chars);
        }
    }
    if (modelName == "light" && params->GetCount() >= 15) {
        decal.m_LightParam = static_cast<s32>(params->GetFloat()[14]);
    }

    // The material's samplers of the names the decal shaders read.
    for (s32 i = 0; i < Decal::SAMPLER_COUNT; i++) {
        decal.m_Samplers[i] = -1;
    }
    const nn::g3d::MaterialObj* material = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())
                                               ->GetMaterial(shape->GetResource()->GetMaterialIndex());
    for (s32 i = 0; i < material->GetResource()->GetSamplerCount(); i++) {
        if (std::strcmp(GetSamplerName(material, i), "_a0") == 0) {
            decal.m_Samplers[Decal::SAMPLER_ALPHA] = i;
        } else if (std::strcmp(GetSamplerName(material, i), "_n0") == 0) {
            decal.m_Samplers[Decal::SAMPLER_NORMAL] = i;
        } else if (std::strcmp(GetSamplerName(material, i), "_d0") == 0) {
            decal.m_Samplers[Decal::SAMPLER_DETAIL] = i;
        } else if (std::strcmp(GetSamplerName(material, i), "_m0") == 0) {
            decal.m_Samplers[Decal::SAMPLER_MATERIAL] = i;
        } else if (std::strcmp(GetSamplerName(material, i), "_p0") == 0) {
            decal.m_Samplers[Decal::SAMPLER_P0] = i;
        }
    }

    // The shader options: "1" turns one on.
    auto hasOption = [shader](const char* name) {
        const char* value = shader->FindShaderOption(name);
        return value != nullptr && value[0] == '1';
    };
    if (archiveName == "decal") {
        decal.m_UsesDistanceAtten = hasOption("use_distance_atten");
        if (modelName == "base" || modelName == "occlusion" || modelName == "dark_flame") {
            decal.m_ShaderParams._v[0] = 1.0f;
        }
    }
    if (archiveName == "decal" && modelName == "detail") {
        decal.m_UsesAlbedo = hasOption("use_albedo");
        decal.m_UsesNormal = hasOption("use_normal");
        decal.m_UsesDetail = hasOption("use_detail");
        decal.m_AppliesEmission = hasOption("apply_emission");
    }
    // A light decal reads only the alpha and "_p0" textures.
    if (modelName == "light") {
        decal.m_Samplers[Decal::SAMPLER_NORMAL] = -1;
        decal.m_Samplers[Decal::SAMPLER_DETAIL] = -1;
        decal.m_Samplers[Decal::SAMPLER_MATERIAL] = -1;
    }

    // The kind name.
    decal.m_Name = GetKindName(this, decal);

    // The decal's name is its bone's.
    m_DecalIndices[static_cast<const nn::g3d::ResModel*>(m_Model->getResFile())->GetSkeleton()->GetBone(boneIndex)->GetName()] =
        m_Decals.size();
    m_Decals.emplace_back(decal);
}

/**
 * Sets how much of `index` applies to the decals tagged `tag`; `filter`, if set, picks the decal kinds the
 * rate is for.
 */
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

/** Moves the decals to the pass called `pass` (chr::ChangeDecalPass). */
void DecalComponent::changePass(std::string_view pass) {
    s32 value = Decal::PASS_DEFAULT;
    // "通常" (normal) is the default pass, as is every name that is not known.
    // FAKE: the lengths are tested first and the results annotated, so that the compare with that name is
    // kept.
    size_t len = pass.size();
    // FAKE: the annotation hides `len` from the optimiser.
    size_t cmpLen = __builtin_annotation(len, "fake");
    switch (len) {
        case 0:
            break;
        case 6:
            if (std::memcmp(pass.data(), "\xe9\x80\x9a\xe5\xb8\xb8", cmpLen) == 0) {
                // FAKE: the annotation hides `Decal::PASS_DEFAULT` from the optimiser.
                value = __builtin_annotation(Decal::PASS_DEFAULT, "fake");
            } else {
                value = Decal::PASS_DEFAULT;
            }
            break;
        case 10:
            if (std::memcmp(pass.data(), "AfterGrass", cmpLen) == 0) {
                // FAKE: the annotation hides `Decal::PASS_AFTER_GRASS` from the optimiser.
                value = __builtin_annotation(Decal::PASS_AFTER_GRASS, "fake");
            } else {
                value = Decal::PASS_DEFAULT;
            }
            break;
        case 14:
            if (std::memcmp(pass.data(), "PostReflection", cmpLen) == 0) {
                // FAKE: the annotation hides `Decal::PASS_POST_REFLECTION` from the optimiser.
                value = __builtin_annotation(Decal::PASS_POST_REFLECTION, "fake");
            } else {
                value = Decal::PASS_DEFAULT;
            }
            break;
        default:
            // FAKE: the annotation hides `Decal::PASS_DEFAULT` from the optimiser.
            value = __builtin_annotation(Decal::PASS_DEFAULT, "fake2");
            break;
    }
    for (size_t i = 0; m_Decals.size() > i; i++) {
        m_Decals[i].m_Pass = value;
    }
}

}  // namespace gfx
