#pragma once

// One frame of the collision between the collision objects (0x71008d7c0c-0x71008db2b4; the
// class has no RTTI and its name is invented, NAME_PROVENANCE.md). CollisionWorld::update builds
// it on the stack over the objects of the frame: run sorts their active shapes into the map's
// meshes, the other shapes and the hammers, tests the shapes against each other (every pair, or
// through the map's cell grid), pushes the characters out of what they meet and enters the hit
// records, then the characters' map tests and the hammers' swings.

#include <memory>
#include <vector>

#include "collision/dynamic_tuple.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "global/c_collision_scene.h"
#include "types.h"

namespace collision {
namespace hit {

// What GetShapeCategory gives a shape: which of the step's lists it goes in.
enum ShapeCategory {
    SHAPE_CATEGORY_NONE = 0,
    SHAPE_CATEGORY_MESH = 1,
    SHAPE_CATEGORY_SHAPE = 2,
    SHAPE_CATEGORY_HAMMER = 3,
};

// The bits of the pair tests' `flags` (checkPair, checkShapes, CheckShapePairs).
enum CheckFlag {
    // The test gives the hit position, and the shapes' hit indices must let them meet.
    CHECK_FLAG_POSITION = 1 << 0,
    // The second pass (after the characters moved).
    CHECK_FLAG_SECOND = 1 << 1,
    // The shapes are tested at all.
    CHECK_FLAG_TEST = 1 << 2,
};

class CollisionStep;

// The context of the CheckShapePairs visit of `m_Shape`.
struct ShapePairContext {
    ShapeObj* m_Shape;
    CollisionStep* m_Step;
    u32 m_Flags;
};
// Tests every shape of `step` against the ones after it (in shape_visit.cpp; not a function of its own in main).
void VisitShapePairs(CollisionStep* step, u32 flags);

// The context of the hammers' visits (CheckHitMeshA to D): the hammer, the shapes it is tested
// against and the step.
struct HammerContext {
    ShapeObj* m_Hammer;
    std::vector<ShapeObj*>* m_Others;
    CollisionStep* m_Step;
};

class CollisionStep {
public:
    typedef std::vector<ShapeObj*> ShapeList;

    // The characters' positions, the ones followed before their followers (0x71008d7c0c).
    void updatePositions();
    // The frame's tests (0x71008d7ed8).
    void run();
    // The hammers' tests against the meshes and shapes (0x71008d9338); bit 1 of `flags`: the
    // second pass.
    void checkMeshes(u32 flags);
    // The tests of the shapes against each other through the grid (0x71008da048).
    void checkShapes(u32 flags);
    // Enters the hit records of the results and empties them (0x71008dac78): with `both`, each
    // side of a pair that may hit the other; without, the first side only, the character of the
    // first pushed out of the second.
    void entryResults(bool both);
    // Tests `a` against `b` and keeps the pair when they meet (0x71008db1d8).
    void checkPair(ShapeObj* a, ShapeObj* b, u32 flags);

    std::vector<object::ObjRoot*> m_Objects;  // 0x00
    // The map's cell grid of the shapes (null: every pair is tested).
    CollisionMap::ObjTree* m_Grid;                    // 0x18
    ShapeList m_Meshes;                               // 0x20: SHAPE_CATEGORY_MESH
    ShapeList m_Shapes;                               // 0x38: SHAPE_CATEGORY_SHAPE
    ShapeList m_Hammers;                              // 0x50: SHAPE_CATEGORY_HAMMER
    std::vector<result::ResultPair> m_Results;  // 0x68
};
static_assert(sizeof(CollisionStep) == 0x80, "CollisionStep layout");
static_assert(offsetof(CollisionStep, m_Results) == 0x68, "CollisionStep layout");

// Enters the contact of `self` with `other` in the hit records of `self`'s object
// (0x71008c708c, src/collision/hit/shape_hit.cpp).
void EntryHit(ShapeObj* self, ShapeObj* other, std::unique_ptr<util::DynamicTuple::DynamicTupleBase>& result,
              bool react);

}  // namespace hit
}  // namespace collision
