// gfx::util helpers that work on a model's nodes.

#include "gfx/util/model.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "fake.h"

#include "gfx/charge_component.h"
#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "wld/btl/battle.h"
#include "wld/btl/battle_set_data.h"

// NintendoWare g3d's bone lookup.
namespace nn {
namespace g3d {

/** The index of the bone called `name`, -1 when the skeleton has none. */
int ResSkeleton::FindBoneIndex(const char* name) const {
    const ResDic* dic = GetBoneDic();
    if (dic == nullptr) {
        return -1;
    }
    return dic->FindIndex(name);
}

/** The material called `name`, null when the model has none. */
MaterialObj* ModelObj::FindMaterial(const char* name) {
    const ResDic* dic = m_pRes->GetMaterialDic();
    int index;
    if (dic == nullptr) {
        return nullptr;
    }
    index = dic->FindIndex(name);
    if (index < 0) {
        return nullptr;
    }
    return &m_pMaterialArray[index];
}

}  // namespace g3d
}  // namespace nn

namespace gfx {
namespace util {

/**
 * Has every shown model of `models` add its elements to `manager`; one that adds none is added as a single
 * element. `clear` empties the manager first.
 */
// FAKE: empty asm: lifts the inline cost at PeraObjShadow::prepareDraw's call from 220 to the 225 threshold,
// so it stays a call there while remaining importable.
void Collect(const std::vector<ModelObj*>& models, element::Manager* manager, CollectType type, bool clear) {
    FAKE_BARRIER_VOLATILE();
    if (clear) {
        manager->m_ElementCount = 0;
    }
    for (std::vector<ModelObj*>::const_iterator it = models.begin(), end = models.end(); it != end; ++it) {
        if ((*it)->isHidden()) {
            continue;
        }
        if ((*it)->collect(*manager, type)) {
            continue;
        }
        ModelObj* model = *it;
        element::DrawFunc draw = [model](CommandBuffer& buffer, ModelShaderType shaderType) { model->draw(buffer); };
        element::ElementArg arg;
        arg.m_Name = (*it)->m_Name;
        arg.m_Depth = (*it)->m_ElementDepth;
        manager->add(std::move(draw), arg);
    }
}

/** Whether a shape on bone `bone` follows node `nodeIndex`: the bone is the node or one of its children. */
static inline bool FollowsNode(const nn::g3d::ResSkeleton* skeleton, u16 bone, s32 nodeIndex) {
    while (bone != nn::g3d::ResBone::InvalidIndex) {
        if (bone == nodeIndex) {
            return true;
        }
        const nn::g3d::ResBone* res = skeleton->GetBone(bone);
        if (res == nullptr) {
            break;
        }
        bone = res->GetParentIndex();
    }
    return false;
}

/**
 * Calls `func` with each shape of `model` that follows the node called `name` (every shape for an empty name
 * or the root).
 */
void ForEachNodeShape(models::DefaultObj* model, const std::string& name, const std::function<void(Shape*)>& func) {
    if (model == nullptr) {
        return;
    }
    const nn::g3d::ResSkeleton* skeleton = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetSkeleton();
    s32 nodeIndex = 0;
    if (!name.empty()) {
        nodeIndex = skeleton->FindBoneIndex(name.c_str());
        if (nodeIndex == -1) {
            return;
        }
    }
    s32 shapeCount = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShapeCount();
    for (s32 i = 0; i < shapeCount; i++) {
        const nn::g3d::ResShape* shape = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShape(i);
        bool follows = true;
        if (nodeIndex > 0) {
            follows = FollowsNode(skeleton, shape->GetBoneIndex(), nodeIndex);
        }
        if (follows) {
            func(model->m_Shapes[i]);
        }
    }
}

/** Calls `func` with `model` and the index of each of those shapes. */
void ForEachNodeShapeIndex(models::DefaultObj* model, const std::string& name,
                           const std::function<void(models::DefaultObj*, s32)>& func) {
    if (model == nullptr) {
        return;
    }
    const nn::g3d::ResSkeleton* skeleton = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetSkeleton();
    s32 nodeIndex = 0;
    if (!name.empty()) {
        nodeIndex = skeleton->FindBoneIndex(name.c_str());
        if (nodeIndex == -1) {
            return;
        }
    }
    s32 shapeCount = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShapeCount();
    for (s32 i = 0; i < shapeCount; i++) {
        const nn::g3d::ResShape* shape = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShape(i);
        bool follows = true;
        if (nodeIndex > 0) {
            follows = FollowsNode(skeleton, shape->GetBoneIndex(), nodeIndex);
        }
        if (follows) {
            func(model, i);
        }
    }
}

/** The index of the first of those shapes, or -1. */
s32 FindNodeShapeIndex(models::DefaultObj* model, const std::string& name) {
    if (model == nullptr) {
        return -1;
    }
    const nn::g3d::ResSkeleton* skeleton = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetSkeleton();
    s32 nodeIndex = 0;
    if (!name.empty()) {
        nodeIndex = skeleton->FindBoneIndex(name.c_str());
        if (nodeIndex == -1) {
            return -1;
        }
    }
    s32 shapeCount = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShapeCount();
    if (shapeCount == 0) {
        return -1;
    }
    if (nodeIndex <= 0) {
        static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShape(0);
        return 0;
    }
    // FAKE: FAKE_VALUE + FAKE_BARRIER: keeps the original's loop-carried `i < shapeCount` flag (`cset w25,
    // lo`) and `tbnz w25, #0` return guard instead of folding it to true on break.
    s32 valid = 1;
    for (s32 i = 0; i < shapeCount; i++) {
        const nn::g3d::ResShape* shape = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShape(i);
        if (FollowsNode(skeleton, shape->GetBoneIndex(), nodeIndex)) {
            FAKE_VALUE(valid);
            if ((valid & 1) == 0) {
                // FAKE: an empty asm, so that the code before and after it is not merged or moved.
                FAKE_BARRIER();
                return -1;
            }
            return i;
        }
        valid = (i + 1 < shapeCount);
        // FAKE: an empty asm hides `valid` from the optimiser.
        FAKE_VALUE(valid);
    }
    return -1;
}

/**
 * Sets (`enable`) or clears `mask` in the special mask of the shapes of node `name` that `filter`, when
 * given, accepts.
 */
void SetSpecialMaskBit(models::DefaultObj* model, const std::string& name, u32 mask, bool enable,
                       std::function<bool(Shape*)> filter) {
    ForEachNodeShape(model, name, [enable, mask, filter](Shape* shape) {
        bool accepted = true;
        if (filter) {
            accepted = filter(shape);
        }
        if (enable) {
            if (accepted) {
                shape->m_SpecialMask |= mask;
            }
        } else {
            if (accepted) {
                shape->m_SpecialMask &= ~mask;
            }
        }
    });
}

/**
 * Puts the shapes of `model` that follow the node called `name` (all of them for an empty name or the root)
 * in render category `category` (a models::NodeCategory). Does nothing without a model or when the model has
 * no such node.
 */
void SetNodeCategory(models::DefaultObj* model, const std::string& name, u32 category) {
    if (model == nullptr) {
        return;
    }
    const nn::g3d::ResSkeleton* skeleton = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetSkeleton();
    s32 nodeIndex = 0;
    if (!name.empty()) {
        nodeIndex = skeleton->FindBoneIndex(name.c_str());
        if (nodeIndex == -1) {
            return;
        }
    }
    s32 shapeCount = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShapeCount();
    for (s32 i = 0; i < shapeCount; i++) {
        const nn::g3d::ResShape* shape = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShape(i);
        bool follows = true;
        if (nodeIndex > 0) {
            follows = FollowsNode(skeleton, shape->GetBoneIndex(), nodeIndex);
        }
        if (follows) {
            model->m_Shapes[i]->m_Category = category;
        }
    }
}

/** Gives `model` a new ChargeComponent (btl::unit::Model::setup). */
void AddChargeComponent(models::DefaultObj* model) {
    ChargeComponent* component = new ChargeComponent();
    model->m_Components.emplace(ChargeComponent::KIND, component);
    component->m_Model = model;
}

namespace {

/** Library texture `prefix + name` of group `group` as g3d binds it. */
inline nn::g3d::TextureRef FindLibraryTexture(TextureLibrary* library, s32 group, const std::string& prefix,
                                              const std::string& name) {
    return library->findTexture(group, prefix, name);
}

/** Whether `ref` names a bound texture. */
inline bool IsBound(const nn::g3d::TextureRef& ref) {
    return ref.pTextureView != nullptr && ref.descriptorSlot.IsValid();
}

/** Whether `name` ends in `suffix`. */
inline bool EndsWith(const char* name, const char* suffix) {
    size_t length = std::strlen(name);
    size_t suffixLength = std::strlen(suffix);
    return length >= suffixLength && std::memcmp(name + length - suffixLength, suffix, suffixLength) == 0;
}

/** Binds library texture `texture` to the textures of material `material` whose names end in `suffix`. */
// FAKE: always_inline: clang keeps it a call when shared by three callers.
__attribute__((always_inline)) inline void SetSuffixedTexture(ModelObj* model, const std::string& material,
                                                              const std::string& texture, const char* suffix,
                                                              s32 kind) {
    nn::g3d::TextureRef ref = FindLibraryTexture(g_Manager->m_TextureLibrary, kind, texture, std::string(""));
    if (ref.pTextureView == nullptr || !ref.descriptorSlot.IsValid()) {
        return;
    }
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
    if (g3d == nullptr) {
        return;
    }
    nn::g3d::MaterialObj* obj = g3d->FindMaterial(material.c_str());
    if (obj == nullptr) {
        return;
    }
    s32 count = obj->GetResource()->GetTextureCount();
    for (s32 i = 0; i < count; i++) {
        if (EndsWith(obj->GetResource()->GetTextureName(i), suffix)) {
            obj->SetTexture(i, ref);
        }
    }
}

}  // namespace

/**
 * Binds the battle stage's bake-fade and detail textures to every material of `model` (mobj::Mobj::setup and
 * the battle map's Init).
 */
void SetupBattleStageTextures(ModelObj* model, bool flag) {
    if (model == nullptr) {
        return;
    }
    wld::btl::FieldBattleInfo* info = wld::btl::g_BattleWork->m_FieldBattleInfo;
    if (info == nullptr) {
        return;
    }
    wld::btl::BattleSetData* setData = info->m_SetData;
    if (setData == nullptr) {
        return;
    }
    const wld::btl::BgSetAttackData* bgSet = setData->m_BgSetAttack;
    if (bgSet == nullptr) {
        return;
    }
    const char* stageId = bgSet->m_StageId;
    const char* stageName = bgSet->m_StageName;
    if (stageId != nullptr && stageName != nullptr && std::strcmp(stageId, "las_stg6") == 0) {
        stageName = "stg6";
    }
    const char* modelName = model->m_Name;
    s32 matCount = static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetMaterialCount();
    for (s32 i = 0; i < matCount; i++) {
        nn::g3d::MaterialObj* mat = static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetMaterial(i);
        std::string baseName(std::string(setData->m_Name), 0, 3);
        baseName += "_";
        baseName += stageName;
        if (!flag) {
            baseName += "_";
            baseName += modelName;
        }
        baseName += "_";
        baseName += mat->GetResource()->GetName();
        std::string fullName = info->m_StageModelName + "_" + baseName;

        const nn::g3d::ResMaterial* res = mat->GetResource();
        s32 texCount = res->GetTextureCount();
        for (s32 t = 0; t < texCount; t++) {
            const char* texName = mat->GetResource()->GetTextureName(t);
            if (std::strcmp(texName + std::strlen(texName) - 3, "_MM") == 0) {
                nn::g3d::TextureRef ref = FindLibraryTexture(g_Manager->m_TextureLibrary, 6, fullName, "_MM");
                if (!IsBound(ref)) {
                    ref = FindLibraryTexture(g_Manager->m_TextureLibrary, 6, baseName, "_MM");
                }
                if (IsBound(ref)) {
                    mat->SetTexture(t, ref);
                }
            }
            if (std::strcmp(texName + std::strlen(texName) - 3, "_DM") == 0) {
                nn::g3d::TextureRef ref = FindLibraryTexture(g_Manager->m_TextureLibrary, 7, fullName, "_DM");
                if (!IsBound(ref)) {
                    ref = FindLibraryTexture(g_Manager->m_TextureLibrary, 7, baseName, "_DM");
                }
                if (IsBound(ref)) {
                    mat->SetTexture(t, ref);
                }
            }
            if (std::strcmp(texName + std::strlen(texName) - 4, "_MM2") == 0) {
                nn::g3d::TextureRef ref = FindLibraryTexture(g_Manager->m_TextureLibrary, 6, fullName, "_MM2");
                if (!IsBound(ref)) {
                    ref = FindLibraryTexture(g_Manager->m_TextureLibrary, 6, baseName, "_MM2");
                }
                if (IsBound(ref)) {
                    mat->SetTexture(t, ref);
                }
            }
        }
    }
}

/**
 * Binds library texture `texture` (group 6) to the textures of material `material` whose names end in "_MM"
 * (the bake fade's source), "_MM2" (its destination) or "_DM" (the detail map) (btl::unit::Model's setters).
 */
void SetBakeFadeSrcTexture(ModelObj* model, const std::string& material, const std::string& texture) {
    SetSuffixedTexture(model, material, texture, "_MM", 6);
}

/** Replaces the texture that a material's baked texture fades to (sampler suffix "_MM2"). */
void SetBakeFadeDstTexture(ModelObj* model, const std::string& material, const std::string& texture) {
    SetSuffixedTexture(model, material, texture, "_MM2", 6);
}

/** Replaces a material's detail texture (sampler suffix "_DM"). */
void SetDetailTexture(ModelObj* model, const std::string& material, const std::string& texture) {
    SetSuffixedTexture(model, material, texture, "_DM", 7);
}

/** The opacity the model is drawn with: its fade (component 6) times its translucency (component 7). */
f32 CalcModelAlpha(ModelObj* model) {
    f32 alpha = 1.0f;
    ModelFadeComponent* fade = FindComponent<ModelFadeComponent>(model);
    if (fade != nullptr) {
        s32 mode = fade->m_Model->m_FadeType;
        if (mode == 0) {
            alpha = fade->m_Model->m_DisplayType == models::DefaultObj::DISPLAY_TYPE_NEAR_HIDE ? 0.0f : 1.0f;
        } else {
            if (fade->m_Length > 1.1920929e-07f) {
                alpha = std::min(std::max(fade->m_Time / fade->m_Length, 0.0f), 1.0f);
            } else {
                alpha = 1.0f;
            }
            if (mode == 2) {
                alpha = 1.0f - std::pow(1.0f - alpha, 2.2f);
            }
        }
    }
    ModelTranslucentComponent* translucent = FindComponent<ModelTranslucentComponent>(model);
    if (translucent != nullptr) {
        ModelTranslucentCtrl* ctrl = translucent->m_Ctrl.get();
        f32 opacity;
        if (!ctrl->m_IsOpaque) {
            opacity = ctrl->m_Opacity;
            for (const std::function<void(f32*)>& modifier : ctrl->m_AlphaModifiers) {
                modifier(&opacity);
            }
        } else {
            opacity = 1.0f;
        }
        alpha *= opacity;
    }
    return alpha;
}

}  // namespace util
}  // namespace gfx
