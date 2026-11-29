// gfx::util helpers that work on a model's nodes.

#include "gfx/util/model.h"

#include <cmath>
#include <cstring>

#include "gfx/charge_component.h"
#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"

// NintendoWare g3d's bone lookup, which main has out of line in this unit.
namespace nn {
namespace g3d {

// 0x7100252280
int ResSkeleton::FindBoneIndex(const char* name) const {
    const ResDic* dic = GetBoneDic();
    if (dic == nullptr) {
        return -1;
    }
    return dic->FindIndex(name);
}

// 0x7100253390
MaterialObj* ModelObj::FindMaterial(const char* name) {
    const ResDic* dic = m_pRes->GetMaterialDic();
    if (dic == nullptr) {
        return nullptr;
    }
    int index = dic->FindIndex(name);
    if (index < 0) {
        return nullptr;
    }
    return &m_pMaterialArray[index];
}

}  // namespace g3d
}  // namespace nn

namespace gfx {
namespace util {

// 0x71002514e0
// FAKE: noinline (docs/FAKES.md): main keeps it a call in every caller.
__attribute__((noinline)) void Collect(const std::vector<ModelObj*>& models, element::Manager* manager, CollectType type, bool clear) {
    if (clear) {
        manager->m_ElementCount = 0;
    }
    // The model is read again at each use: the iterator, not a copy (main reloads it after each
    // call).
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
        arg.m_CollectType = 1;
        arg.m_Pass = 2;
        arg.m_Depth = (*it)->m_ElementDepth;
        manager->add(std::move(draw), arg);
    }
}

// Whether a shape on bone `bone` follows node `nodeIndex`: the bone is the node or one of its
// children.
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

// 0x71002527d0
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
    s32 i = 0;
    bool found = false;
    for (; i < shapeCount; i++) {
        const nn::g3d::ResShape* shape = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShape(i);
        bool follows = true;
        if (nodeIndex > 0) {
            follows = FollowsNode(skeleton, shape->GetBoneIndex(), nodeIndex);
        }
        if (follows) {
            found = true;
            break;
        }
    }
    return found ? i : -1;
}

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

}  // namespace util
}  // namespace gfx
namespace gfx {

// 0x7100253990
template <>
ChargeComponent* ModelObj::addComponent<ChargeComponent>() {
    ChargeComponent* component = new ChargeComponent();
    m_Components.emplace(ChargeComponent::KIND, component);
    return component;
}

namespace util {

namespace {

// Whether `name` ends in `suffix`.
inline bool EndsWith(const char* name, const char* suffix) {
    size_t length = std::strlen(name);
    size_t suffixLength = std::strlen(suffix);
    return length >= suffixLength && std::strcmp(name + length - suffixLength, suffix) == 0;
}

// Binds library texture `texture` to the textures of material `material` whose names end in
// `suffix`.
inline void SetSuffixedTexture(ModelObj* model, const std::string& material, const std::string& texture,
                               const char* suffix) {
    nn::g3d::TextureRef ref = g_Manager->m_TextureLibrary->findTextureRef(6, texture, std::string());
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
    const nn::g3d::ResMaterial* res = obj->GetResource();
    for (s32 i = 0; i < res->GetTextureCount(); i++) {
        if (EndsWith(res->GetTextureName(i), suffix)) {
            obj->SetTexture(i, ref);
        }
    }
}

}  // namespace

// 0x7100252920
void SetupBattleStageTextures(ModelObj* model, bool flag) {
    // TODO: not written yet. With a model and a battle stage whose name is "las_stg6" or holds
    // "stg6", it builds per material "<stage>_<material, first 3 letters>..." names (the flag
    // drops a part of them), looks each up in the texture library (group 6) with the "_MM",
    // "_MM2" and "_DM" suffixes and binds what it finds to the material textures ending in them,
    // as the setters below do.
    (void)model;
    (void)flag;
}

// 0x71002531f0
void SetBakeFadeSrcTexture(ModelObj* model, const std::string& material, const std::string& texture) {
    SetSuffixedTexture(model, material, texture, "_MM");
}

// 0x71002534b0
void SetBakeFadeDstTexture(ModelObj* model, const std::string& material, const std::string& texture) {
    SetSuffixedTexture(model, material, texture, "_MM2");
}

// 0x7100253640
void SetDetailTexture(ModelObj* model, const std::string& material, const std::string& texture) {
    SetSuffixedTexture(model, material, texture, "_DM");
}

// 0x71002537e0
f32 CalcModelAlpha(ModelObj* model) {
    f32 alpha = 1.0f;
    ModelFadeComponent* fade = FindComponent<ModelFadeComponent>(model);
    if (fade != nullptr) {
        s32 mode = fade->m_Model->m_FadeMode;
        if (mode == 0) {
            alpha = fade->m_Model->m_DisplayType == models::DefaultObj::DISPLAY_TYPE_NEAR_HIDE ? 0.0f : 1.0f;
        } else {
            if (fade->m_FadeLength <= 1.1920929e-07f) {
                alpha = 1.0f;
            } else {
                alpha = fade->m_FadeFrame / fade->m_FadeLength;
                if (alpha <= 0.0f) {
                    alpha = 0.0f;
                }
                if (alpha > 1.0f) {
                    alpha = 1.0f;
                }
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
            opacity = ctrl->m_Alpha;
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
