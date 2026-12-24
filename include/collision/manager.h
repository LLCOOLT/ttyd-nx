#pragma once

// The field's collision, as the rest of the game uses it.

#include <memory>
#include <vector>

#include "global/collision_result.h"
#include "math/vector.h"
#include "types.h"

// A non-virtual wrapper around the field's collision. The class has no RTTI of its own; its name is in
// the type of the std::bind that StartGame makes of its main.
class CollisionMap;  // global/c_collision_scene.h
struct FaceHitList;  // global/c_collision_scene.h
struct FaceHitListDeleter;
namespace collision {
namespace object {
class ObjRoot;
}  // namespace object
class Manager {
public:
    /**
     * True when `segment` hits a face; `result` gets the nearest hit. Faces of the kinds in `exclude` and those
     * `filter` is true for are skipped.
     */
    bool checkSegment(CollisionResult* result, const CollisionSegment& segment, FaceFilter filter, u64 exclude);
    /** The same against every face; `result` may be null. */
    bool checkFloor(const CollisionSegment& segment, CollisionResult* result);
    /** Drops the map's collision data. */
    void unload();
    /** Makes `mesh` the map's collision: a new CheckCTree for the scene (the name is invented). */
    void setMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh);
    /** The same as checkSegment with no excluded kinds. */
    bool checkSegment(CollisionResult* result, const CollisionSegment& segment, FaceFilter filter);
    // The frame task of the collision (empty; "g_Collision->main").
    void main();
    /** Refills the map's safety zones around `pos` (script SearchSafetyZone). */
    s32 searchSafetyZone(math::Vec3& out, const math::Vec3& pos, f32 width, f32 height, f32 depth,
                         const math::Vec3& dir, u64 mask, u32 flags);
    /**
     * The shape test of the shapes `a` and `b` (holders with their std::type_info at 0x08) on the data
     * `dataA` and `dataB`; with `pos`, the test that also gives the hit position.
     */
    bool checkShapes(const void* a, const void* b, const void* dataA, const void* dataB, math::Vec3* pos);
    // The collision step of the frame for `objects`.
    void update(const std::vector<collision::object::ObjRoot*>& objects);
    /** The faces that touch the box around `center`, half size `half` (CheckCTree::collectFaces). */
    std::unique_ptr<FaceHitList, FaceHitListDeleter> collectFaces(const math::Vec3& center, const math::Vec3& half,
                                                                   u64 exclude, u32 max);

    CollisionMap* m_Scene;       // 0x00
    collision::object::ObjRoot* m_MapHitShape;  // 0x08
};
static_assert(sizeof(Manager) == 0x10, "Manager layout");
static_assert(offsetof(Manager, m_MapHitShape) == 0x8, "Manager layout");
}  // namespace collision
// The name most of the code knows it by.
typedef collision::Manager CollisionWorld;

// The collision kinds the field's floor tests use.
const u64 COLLISION_MASK_FLOOR = 0x0210b6c004318b15;

// The field's collision.
extern CollisionWorld* g_CollisionScene;
