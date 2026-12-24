#pragma once

// The manager of the characters' collision objects: a pool of objects and one shape controller per shape
// kind.

#include <vector>

#include "collision/fast_alloc.h"
#include "collision/hit/shape_obj_ctrl.h"
#include "collision/object/obj_root.h"
#include "types.h"

namespace collision {
namespace hit {

class ShapeObjManager {
public:
    static const u32 OBJ_MAX = 0x680;

    // The controllers by ShapeKind, from SHAPE_KIND_SEGMENT (index 0) to SHAPE_KIND_HAMMER_KAITEN.
    static const u32 SHAPE_KIND_MAX = 10;

    // FAKE: noinline: wld::Manager::initialize calls it.
    __attribute__((noinline)) ShapeObjManager();
    virtual ~ShapeObjManager();

    /** Takes an object from the pool; it joins m_Objects at the next cleanup. */
    object::ObjRoot* createObj();
    /** Takes `obj` out of the lists; cleanup gives it back to the pool. */
    void removeObj(object::ObjRoot* obj);
    /** Destroys the removed objects and moves the new ones to m_Objects. */
    void cleanup();

    util::FastAllocLite<object::ObjRoot, 0> m_ObjAlloc;
    ShapeObjCtrl* m_Ctrls[SHAPE_KIND_MAX];
    ShapeObjCtrl* m_NoShapeCtrl;  // for a character without a shape
    std::vector<object::ObjRoot*> m_Objects;  // the ones that are tested
    std::vector<object::ObjRoot*> m_NewObjects;  // made since the last cleanup
    std::vector<object::ObjRoot*> m_RemovedObjects;  // freed at the end of the frame
};

// The manager, as wld::Manager makes it.
// Kept (possibly original): hidden visibility: the destructor of wld::Manager reaches it directly.
extern __attribute__((visibility("hidden"))) ShapeObjManager* g_ShapeObjManager;

}  // namespace hit
}  // namespace collision
