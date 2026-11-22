// gfx::util helpers that work on a model's nodes.

#include "gfx/util/model.h"

#include "gfx/element.h"
#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"

// NintendoWare g3d's bone lookup, which main has out of line in this unit.
namespace nn {
namespace g3d {

int ResSkeleton::FindBoneIndex(const char* name) const {
    const ResDic* dic = GetBoneDic();
    if (dic == nullptr) {
        return -1;
    }
    return dic->FindIndex(name);
}

}  // namespace g3d
}  // namespace nn

namespace gfx {
namespace util {

void Collect(const std::vector<ModelObj*>& models, element::Manager* manager, CollectType type, bool clear) {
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
