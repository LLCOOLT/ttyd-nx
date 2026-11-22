#pragma once

// gfx::ModelObj, the base of the render objects that show a model (RTTI: gfx::HandlePtr at 0,
// gfx::RenderObj at 0x10; gfx::models::DefaultObj and gfx::models::BatchObj derive from it).
// Overrides of RenderObj's virtuals get slots of their own in the primary vtable (the Itanium
// rule for a non-primary base), after the new virtuals of the class that declares them.
// Only `collect` is named by main (a lambda signature); the other virtual and member names are
// invented after what DefaultObj's overrides do (NAME_PROVENANCE.md).

#include <map>
#include <vector>

#include <arm_neon.h>

#include "gfx/handle.h"
#include "gfx/model_component.h"
#include "gfx/render_obj.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

class SceneObj;

namespace element {
class Manager;
}

// What a model is collected for (values not mapped yet). 64 bits wide: the collect overrides
// compare the whole register (PrimMaskObj, ExtObj).
enum CollectType : u64;

class ModelObj : public HandlePtr, public RenderObj {
public:
    ~ModelObj() override;  // 0x7100358778
    // Leaves the scene the model is in, or queues the model for deletion (slot 3, 0x71003588e4).
    bool destroy() override;
    // Recomputes the model's matrices (slot 4).
    virtual void calcWorld() {}
    // Draws every visible shape with `count` instances (slot 5).
    virtual void drawShapes(CommandBuffer& buffer, s32 count) {}
    // Adds the model's draw elements of `type` to the manager (slot 6).
    virtual bool collect(element::Manager& manager, CollectType type) const { return false; }
    // Slot 7.
    virtual void calcView(const void* view) {}
    // True when the bone of shape `shapeIndex` is visible (slot 8).
    virtual bool isShapeVisible(s32 shapeIndex) const { return false; }
    // The world matrix of the bone of shape `shapeIndex` (slot 9).
    virtual nn::util::MatrixRowMajor4x3fType getShapeMatrix(s32 shapeIndex) const {
        return nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    }
    // Slot 10.
    virtual f32 getAlpha() const { return 1.0f; }
    // The name of the bone of shape `shapeIndex` (slot 11).
    virtual const char* getShapeBoneName(s32 shapeIndex) const { return nullptr; }
    // Centre and radius of shape `shapeIndex` (slot 12).
    virtual float32x4_t getShapeBoundingSphere(s32 shapeIndex) const {
        float32x4_t sphere = {0.0f, 0.0f, 0.0f, 1.0f};
        return sphere;
    }
    // Slots 13-14: flags of the model resource.
    virtual bool isOpaque() const { return false; }
    virtual u32 getDrawFlags() const { return 0; }
    // Slot 15.
    virtual s32 getShapeCount() const { return 1; }
    // The model's resource file and its g3d model (slots 16-17, null in the base).
    virtual void* getResFile() const { return nullptr; }
    virtual void* getG3dModel() { return nullptr; }

    // The component of type T, created and set up when the model has none yet (defined in
    // gfx/models/default_obj.h).
    template <class T>
    T* getComponent();

    SceneObj* m_Scene;  // 0x5a8: the scene showing the model, if any
    f32 m_ElementDepth;  // 0x5b0: the depth of the elements of models that give no position
    u8 pad_5b4[0x5b8 - 0x5b4];
    // The model's components by kind (created by 0x7100260558; deleted with the model).
    std::map<u16, ModelComponent*> m_Components;  // 0x5b8
};

// The component of type T of `model`, or null when it has none (T::KIND is its key). A free
// function: the natives call it on a model they have not tested for null.
template <class T>
T* FindComponent(const ModelObj* model) {
    auto it = model->m_Components.find(T::KIND);
    return it != model->m_Components.end() ? static_cast<T*>(it->second) : nullptr;
}

namespace util {
// include/gfx/util/model.h (0x71002514e0).
void Collect(const std::vector<ModelObj*>& models, element::Manager* manager, CollectType type, bool clear);
}  // namespace util

// The name gfx::util::Collect had before RTTI gave it, kept for the callers not renamed yet.
inline void CollectModels(const std::vector<ModelObj*>& models, element::Manager* manager, size_t pass, bool clear) {
    util::Collect(models, manager, static_cast<CollectType>(pass), clear);
}

}  // namespace gfx
