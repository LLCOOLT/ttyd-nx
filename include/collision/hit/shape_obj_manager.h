#pragma once

// The manager of the characters' collision objects (RTTI: collision::hit::ShapeObjManager): a
// pool of objects and one shape controller per shape kind.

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

    // The controllers by shape kind: segment, sphere, AABB, vertical cylinder, YAOBB, OBB, vertical
    // ellipse, (none), hammer, (none).
    static const u32 SHAPE_KIND_MAX = 10;

    // FAKE: noinline (main calls it from wld::Manager::initialize): otherwise ThinLTO imports it
    // into that unit, the pool's Initialize is exported with it and no longer inlined here.
    __attribute__((noinline)) ShapeObjManager();  // 0x71002266a0
    virtual ~ShapeObjManager();

    // Takes an object from the pool; it joins m_Objects at the next cleanup (0x7100226d08).
    object::ObjRoot* createObj();
    // Takes `obj` out of the lists; cleanup gives it back to the pool (0x7100226f48).
    void removeObj(object::ObjRoot* obj);
    // Destroys the removed objects and moves the new ones to m_Objects (0x7100227110).
    void cleanup();

    util::FastAllocLite<object::ObjRoot, 0> m_ObjAlloc;
    ShapeObjCtrl* m_Ctrls[SHAPE_KIND_MAX];
    ShapeObjCtrl* m_NoShapeCtrl;
    std::vector<object::ObjRoot*> m_Objects;
    std::vector<object::ObjRoot*> m_ActiveObjects;
    std::vector<object::ObjRoot*> m_RemovedObjects;  // freed at the end of the frame
};

// The manager, as wld::Manager makes it (0x7102504c30).
// FAKE: hidden until wld::Manager's initialisation (0x71002f179c) defines it; data/lto_symbols.txt
// gives it a stand-in, so the destructor reaches it directly as in main.
extern __attribute__((visibility("hidden"))) ShapeObjManager* g_ShapeObjManager;

}  // namespace hit
}  // namespace collision
