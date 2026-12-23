#pragma once

// gfx::ModelObj (RTTI name), the base of the render objects that show a model; gfx::models::DefaultObj and
// gfx::models::BatchObj derive from it. The game shows only the name of `collect`; the other virtual
// functions are named after what DefaultObj's overrides do.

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

/**
 * What a model is collected for: the pass whose elements collect gives. 64 bits wide: the collect overrides
 * compare the whole register (PrimMaskObj, ExtObj). The names follow the render objects that collect with
 * each value and what DefaultObj::collect lets through for it.
 */
enum CollectType : u64 {
    // gfx::DepthShadowObj's three cascades: the shapes of the shadow draw passes.
    COLLECT_TYPE_SHADOW_CASCADE_0 = 0,
    COLLECT_TYPE_SHADOW_CASCADE_1 = 1,
    COLLECT_TYPE_SHADOW_CASCADE_2 = 2,
    // Only the "StaticShadow" shapes of a model that keeps static shadows.
    COLLECT_TYPE_STATIC_SHADOW_0 = 3,
    COLLECT_TYPE_STATIC_SHADOW_1 = 4,
    // The shadow-casting shapes of draw pass 10 and 11.
    COLLECT_TYPE_SHADOW_DRAW_PASS_10 = 5,
    COLLECT_TYPE_SHADOW_DRAW_PASS_11 = 6,
    // gfx::OmniShadow's point and spot light shadows.
    COLLECT_TYPE_POINT_SHADOW = 7,
    COLLECT_TYPE_SPOT_SHADOW = 8,
    // The scenes' own pass (SceneObj::m_Pass): the G-buffer and forward elements.
    COLLECT_TYPE_DEFAULT = 9,
    // The scenes that draw unsorted (the fades and the logo set SceneObj::m_Pass 10).
    COLLECT_TYPE_UNSORTED = 10,
    // What the mask elements of models masked from the filters draw with.
    COLLECT_TYPE_GFX_FILTER_MASK = 0xb,
    // Only for models shown as a photo (DefaultObj::DISPLAY_TYPE_PHOTO).
    COLLECT_TYPE_PHOTO = 0xc,
    // The player silhouette's elements (DefaultObj::drawShape counts their samples).
    COLLECT_TYPE_SILHOUETTE = 0xd,
    // The event silhouettes' elements.
    COLLECT_TYPE_EVENT_SILHOUETTE = 0xe,
    // The plane reflection.
    COLLECT_TYPE_REFLECTION = 0xf,
    // The shapes of the shadow draw passes, for another shadow.
    COLLECT_TYPE_SHADOW_CASTERS = 0x10,
    // Only the shapes of render category 0x20 ("InsideShadow").
    COLLECT_TYPE_INSIDE_SHADOW = 0x11,
    // The elements of shapes changing their level of detail (DefaultObj::drawShape takes the shadow's level
    // for it).
    COLLECT_TYPE_LOD_CHANGE = 0x12,
    // gfx::OffScreenShadowObj's.
    COLLECT_TYPE_OFFSCREEN_SHADOW = 0x13,
    // gfx::VirtualScene's (the VirtualRenderComponent's shaders).
    COLLECT_TYPE_VIRTUAL = 0x14,
    // gfx::PeraObjShadow's paper shadows.
    COLLECT_TYPE_PERA_SHADOW = 0x15,
    // gfx::PlanarShadowReceiver's.
    COLLECT_TYPE_PLANAR_SHADOW = 0x17,
    // What the DepthWriteTranslucentComponent's elements draw with.
    COLLECT_TYPE_DEPTH_WRITE_TRANSLUCENT = 0x18,
};

class ModelObj : public HandlePtr, public RenderObj {
public:
    /** What a model is created from (BatchObj's constructor takes one; only the name is read so far). */
    struct InitArg {
        const char* m_Name;  // 0x00: "<noname>" when null
    };

    /** Registers the handle, names the render object and enters `scene`. */
    ModelObj(Manager* manager, SceneObj* scene, const char* name)
        : HandlePtr(0), RenderObj(*manager, name), m_Scene(scene), m_ElementDepth(0.0f) {
        // FAKE: the byte at 0x5d0 (the first byte after ModelObj: DefaultObj's m_MaskFromGfxFilter, the
        // others' reserved_5d0) is cleared here, before the subclass's vptr stores, as every subclass
        // constructor in the original shows. Written through `this` so that ModelObj's type (and so
        // DefaultObj's) stays as it was: making it a ModelObj member changes how
        // DefaultObj's users are compiled.
        reinterpret_cast<bool*>(this)[0x5d0] = false;
    }
    /** The same from the model's description. */
    ModelObj(Manager& manager, SceneObj* scene, const InitArg& arg)
        : HandlePtr(0), RenderObj(manager, arg.m_Name), m_Scene(scene), m_ElementDepth(0.0f) {
        // FAKE: the same store as in the other constructor.
        reinterpret_cast<bool*>(this)[0x5d0] = false;
    }
    ~ModelObj() override;
    /** Leaves the scene the model is in, or queues the model for deletion. */
    bool destroy() override;
    /** Recomputes the model's matrices. */
    virtual void calcWorld() {}
    /** Draws every visible shape with `count` instances. */
    virtual void drawShapes(CommandBuffer& buffer, s32 count) {}
    /** Adds the model's draw elements of `type` to the manager. */
    virtual bool collect(element::Manager& manager, CollectType type) const { return false; }
    /** Slot 7. */
    virtual void calcView(const void* view) {}
    /** True when the bone of shape `shapeIndex` is visible. */
    virtual bool isShapeVisible(s32 shapeIndex) const { return false; }
    /** The world matrix of the bone of shape `shapeIndex`. */
    virtual nn::util::MatrixRowMajor4x3fType getShapeMatrix(s32 shapeIndex) const {
        return nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    }
    /**
     * The alpha of shape `shapeIndex` (slot 10; GrassDrawObj::calc passes the shape of an instance's run).
     */
    virtual f32 getAlpha(s32 shapeIndex) const { return 1.0f; }
    /** The name of the bone of shape `shapeIndex`. */
    virtual const char* getShapeBoneName(s32 shapeIndex) const { return nullptr; }
    /** Centre and radius of shape `shapeIndex`. */
    virtual float32x4_t getShapeBoundingSphere(s32 shapeIndex) const {
        float32x4_t sphere = {0.0f, 0.0f, 0.0f, 1.0f};
        return sphere;
    }
    /** Slots 13-14: flags of the model resource. */
    virtual bool isOpaque() const { return false; }
    virtual u32 getDrawFlags() const { return 0; }
    /** Slot 15. */
    virtual s32 getShapeCount() const { return 1; }
    /** The model's resource file and its g3d model (slots 16-17, null in the base). */
    virtual void* getResFile() const { return nullptr; }
    virtual void* getG3dModel() { return nullptr; }

    /**
     * The component of type T, created and set up when the model has none yet (defined in
     * gfx/models/default_obj.h).
     */
    template <class T>
    T* getComponent();
    /** A new component of type T added at T::KIND, without looking for one first. */
    template <class T>
    T* addComponent();

    SceneObj* m_Scene;  // 0x5a8: the scene showing the model, if any
    f32 m_ElementDepth;  // 0x5b0: the depth of the elements of models that give no position
    u8 pad_5b4[0x5b8 - 0x5b4];
    // The model's components by kind; deleted with the model.
    std::map<u16, ModelComponent*> m_Components;  // 0x5b8
};
static_assert(sizeof(ModelObj) == 0x5d0, "ModelObj layout");
static_assert(offsetof(ModelObj, m_Scene) == 0x5a8, "ModelObj layout");
static_assert(offsetof(ModelObj, m_Components) == 0x5b8, "ModelObj layout");

/**
 * The component of type T of `model`, or null when it has none (T::KIND is its key). A free function: the
 * natives call it on a model they have not tested for null.
 */
template <class T>
T* FindComponent(const ModelObj* model) {
    auto it = model->m_Components.find(T::KIND);
    return it != model->m_Components.end() ? static_cast<T*>(it->second) : nullptr;
}

namespace util {
/** include/gfx/util/model.h. */
void Collect(const std::vector<ModelObj*>& models, element::Manager* manager, CollectType type, bool clear);
}  // namespace util

/** The name gfx::util::Collect had before RTTI gave it, kept for the callers not renamed yet. */
inline void CollectModels(const std::vector<ModelObj*>& models, element::Manager* manager, size_t pass, bool clear) {
    util::Collect(models, manager, static_cast<CollectType>(pass), clear);
}

}  // namespace gfx
