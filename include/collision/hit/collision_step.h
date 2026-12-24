#pragma once

// One frame of the collision between the collision objects (the class name is invented).
// CollisionWorld::update builds it on the stack over the objects of the frame: run sorts their active shapes
// into the map's meshes, the other shapes and the hammers, tests the shapes against each other (every pair,
// or through the map's cell grid), pushes the characters out of what they meet and enters the hit records,
// then the characters' map tests and the hammers' swings.

#include <memory>
#include <vector>

#include "collision/dynamic_tuple.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "global/c_collision_scene.h"
#include "types.h"

/**
 * Moves `chr` from where it stood to its new position against the map: out of the walls, under the ceiling and onto
 * the floor, and enters what it hit in `results` (src/collision/collision_world.cpp; the name is invented).
 * `checkUpper`, `checkLower` and `checkSide` choose the tests for the ceiling, the floor and the walls, `mask` the
 * kinds of faces that are left out. A partner gets more rays than an NPC or an item. `wideRays`: the floor rays start
 * at the full half width. `noStep`: only floors up to 0.1 units above the feet count. `checkWaterSurface`: also looks
 * for the water around the character. No caller sets `snapToGround`, which looks for a floor in every case.
 */
void MoveOnCollision(wld::chr::Chr* chr, bool checkUpper, bool checkLower, bool checkSide, u64 mask, bool isPartner,
                     bool snapToGround, bool isItem, bool wideRays, bool checkWaterSurface, bool noStep,
                     std::vector<collision::result::ResultPair>& results);

namespace collision {
namespace hit {

/** What GetShapeCategory gives a shape: which of the step's lists it goes in. */
enum ShapeCategory {
    SHAPE_CATEGORY_NONE = 0,
    SHAPE_CATEGORY_MESH = 1,
    SHAPE_CATEGORY_SHAPE = 2,
    SHAPE_CATEGORY_HAMMER = 3,
};

/** The bits of the pair tests' `flags` (checkPair, checkShapes, CheckShapePairs). */
enum CheckFlag {
    // The test gives the hit position, and the shapes' hit indices must let them meet.
    CHECK_FLAG_POSITION = 1 << 0,
    // The second pass (after the characters moved).
    CHECK_FLAG_SECOND = 1 << 1,
    // The shapes are tested at all.
    CHECK_FLAG_TEST = 1 << 2,
};

class CollisionStep;

/** The context of the CheckShapePairs visit of `m_Shape`. */
struct ShapePairContext {
    ShapeObj* m_Shape;
    CollisionStep* m_Step;
    u32 m_Flags;
};
/** Tests every plain shape of `step` against all the others (in shape_visit.cpp). */
void VisitShapePairs(CollisionStep* step, u32 flags);

/**
 * The context of the hammers' visits (CheckHitMeshA to D): the hammer, the shapes it is tested
 * against and the step.
 */
struct HammerContext {
    ShapeObj* m_Hammer;
    std::vector<ShapeObj*>* m_Others;
    CollisionStep* m_Step;
};

class CollisionStep {
public:
    typedef std::vector<ShapeObj*> ShapeList;

    /** The characters' positions, the ones followed before their followers. */
    void updatePositions();
    /** The frame's tests. */
    void run();
    /** The hammers' tests against the meshes and shapes; bit 1 of `flags`: the second pass. */
    void checkMeshes(u32 flags);
    /** The tests of the shapes against each other through the grid. */
    void checkShapes(u32 flags);
    /**
     * Enters the hit records of the results and empties them: with `both`, each side of a pair that may hit
     * the other; without, the first side only, the character of the first pushed out of the second.
     */
    void entryResults(bool both);
    /** Tests `a` against `b` and keeps the pair when they meet. */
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

/**
 * Enters the contact of `self` with `other` in the hit records of `self`'s object
 * (src/collision/hit/shape_hit.cpp).
 */
void EntryHit(ShapeObj* self, ShapeObj* other, std::unique_ptr<util::DynamicTuple::DynamicTupleBase>& result,
              bool react);

}  // namespace hit
}  // namespace collision
