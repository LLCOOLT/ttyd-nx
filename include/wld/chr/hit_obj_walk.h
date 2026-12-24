#pragma once

// The work objects of the collision object's walk through the map (src/wld/chr/hit_obj.cpp). The names are
// invented after what the walk does with them.

#include <utility>
#include <vector>

#include "global/c_collision_scene.h"
#include "global/c_tree_wii_u.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "types.h"

namespace wld {
namespace chr {

struct HitObj;

// The attribute bits of the map's faces that the walk asks for. The game names only bits 1, 21, 31 and 36 of them
// (hit::COL_FLAG_IGNORE_*, wld/fld/constants.h); the names here are invented after what the walk does with the bit.
const u64 FACE_INVISIBLE_WALLS = 1ull << 1 | 1ull << 48;  // bit 1 is COL_FLAG_IGNORE_TOMEI; what 48 is isn't known
const u64 FACE_TWO_SIDED = 1ull << 5;       // counts from behind as well
const u64 FACE_STUCK_PASS = 1ull << 14;     // left out for 60 frames once the object is stuck in the walls
const u64 FACE_STUCK_WALL = 1ull << 15;     // left out, until the object is stuck even without FACE_STUCK_PASS
const u64 FACE_CARRY_FREE = 1ull << 18;     // a mesh that does not carry the object on it (Unknown: what it stands for)
const u64 FACE_ALWAYS_WALL = 1ull << 23;    // a wall whatever its slope, and ground only where it is flat
const u64 FACE_NEVER_WALL = 1ull << 33;     // never a wall for the walls pass
const u64 FACE_CARRY_ALL = 1ull << 43;      // a mesh whose carry is taken whole on flat ground too
const u64 FACE_ONE_WAY = 1ull << 46;        // never lifts an object from below
const u64 FACE_NO_FLOOR = 1ull << 52;       // neither ground nor ceiling
const u64 FACE_WATER = 0x1000000440ull;     // bits 6, 10 and 36: the walls around water, the last that still hold

/** The faces of HitObj::faces one pass of the walk looks at (0xc28 bytes on the stack). */
struct HitFaceSelection {
    /**
     * The faces that are not of `exclude`, not of a switched-off part, and stand upright enough to be walls
     * (with `slopeCheck`, between DebugFlag's wall slopes).
     */
    // FAKE: `unused` is passed by the callers (false for wallFaces, true for the others) but never read; weak keeps the
    // compiler from dropping it.
    void selectWalls(HitObj* obj, const CCollisionScene* scene, u64 exclude, bool slopeCheck, bool unused = false)
        __asm__("_ZN3wld3chr16HitFaceSelection11selectWallsEPNS0_6HitObjEPK15CCollisionScenemb")
        __attribute__((weak));
    /**
     * The faces that are not of `exclude` and lie flat enough to be floors, with `meshesOnly` only those of
     * the model's meshes.
     */
    // FAKE: `unused` is passed (true from walk, false from resolveGround) but never read; weak keeps the compiler from
    // dropping it, as for selectWalls.
    __attribute__((weak)) void selectFloors(HitObj* obj, const CCollisionScene* scene, u64 exclude, bool unused,
                                            bool meshesOnly);

    /** An empty selection of every kind of face (how the walk sets one up before a select). */
    void clear() {
        m_Obj = nullptr;
        m_Faces.m_Faces = nullptr;
        m_Faces.m_Count = 0;
        m_Count = 0;
        m_HasInvisibleWall = false;
        m_WaterOnly = false;
        m_SceneOnly = false;
    }

    HitObj* m_Obj;      // 0x00
    s32 m_Count;        // 0x08
    u8 pad_0c[0x10 - 0x0c];
    // HitObj's face list, the list the indices point into.
    CFaceList m_Faces;  // 0x10
    /** Indices into HitObj::faces, -1 after the last. */
    s32 m_Indices[0x301];  // 0x20
    bool m_HasInvisibleWall;    // 0xc24: a face of FACE_INVISIBLE_WALLS was selected
    bool m_WaterOnly;   // 0xc25: only faces of the water kinds
    bool m_SceneOnly;   // 0xc26: only faces of the scene's own mesh
    u8 pad_c27;
};
static_assert(sizeof(HitFaceSelection) == 0xc28, "HitFaceSelection layout");
static_assert(offsetof(HitFaceSelection, m_SceneOnly) == 0xc26, "HitFaceSelection layout");

/** One face a sphere or capsule test hit (0x50 bytes). */
struct HitFaceHit {
    const CFaceHitQuery::Face* m_Face;  // 0x00
    f32 m_Time;            // 0x08: of the move, 0 to 1
    // The direction of the hit across (degrees, as math::CalcDir), set by calcPush.
    f32 m_Angle;           // 0x0c
    math::Vec3 m_Pos;      // 0x10
    math::Vec3 m_Offset;   // 0x20: m_Pos from the sphere's start
    math::Vec3 m_Normal;   // 0x30: the face's
    union {
        u64 m_Work[2];     // 0x40: the test's (CapsuleTriangleHit::m_Work)
        nn::util::Vector3fType m_PushOut;  // 0x40: the same read as CapsuleTriangleHit::m_Push
    };
};
static_assert(sizeof(HitFaceHit) == 0x50, "HitFaceHit layout");
}  // namespace chr
}  // namespace wld

// FAKE: for HitFaceHitList::add: the hits' allocator keeps the capture in construct.
template <>
struct MemAllocatorCaptures<wld::chr::HitFaceHit> {
    enum { VALUE = 1 };
};

namespace wld {
namespace chr {

// A hit as HitFaceHitList::calcPush orders them: its index in HitFaceHitList::m_Hits (first) and whether it
// was met on an edge of its face rather than straight against it (second).
typedef std::pair<s32, bool> SortedFaceHit;

/**
 * A sweep of a sphere, or of an upright capsule, through the selected faces and what it met. The sphere's
 * centre is the start; the capsule reaches `m_Height` above it.
 */
struct HitFaceHitList {
    HitFaceHitList() : m_Radius(0.0f), m_Height(0.0f), m_MinY(-99999.0f), m_Exclude(0), m_Settle(false),
                       m_FacingOnly(false), m_FirstTime(-1.0f), m_First(0), m_Inside(false), m_SizeX(0.0f),
                       m_SizeZ(0.0f), m_Angle(0.0f), m_Ellipse(false) {}

    /**
     * Takes the object's size across (x and z) and the angle and switch of its ellipse (the debug ellipse
     * test).
     */
    // FAKE: this and firstHit are in hit_obj.cpp, so that PushOutOfWalls and ResolveWalls inline
    // them at the link only.
    void setBody(f32 sizeX, f32 sizeZ, f32 angle, bool ellipse);
    /** The hit met first. */
    const HitFaceHit& firstHit() const;
    /** Adds `hit`, keeping the first. */
    void add(const HitFaceHit& hit);
    /**
     * Sweeps the sphere (or the capsule) from `center` against the selected faces, those of `only` alone when
     * it is not 0; on the ground the slopes are kept between DebugFlag's slope angles, in the air only
     * their lower bound counts.
     */
    void sweepSphere(f32 radius, const math::Vec3& center, bool grounded, const HitFaceSelection* selection,
                     u64 only);
    /**
     * Works out the push out of the faces met (m_Push) and whether the shape is wedged in or surrounded
     * (m_Inside); `skipSideTest` leaves out the test of hits on both sides of `velocity`.
     */
    void calcPush(const math::Vec3& velocity, bool skipSideTest);

    f32 m_Radius;   // 0x00
    f32 m_Height;   // 0x04: the capsule's length above the sphere's centre, 0 for a sphere
    // The centre is kept no lower than this (the floor found under the object, -99999 for
    // none); the capsule is shortened by what that lifts it.
    f32 m_MinY;     // 0x08
    u8 pad_0c[0x10 - 0x0c];
    u64 m_Exclude;  // 0x10: the faces of these kinds are not tested
    // Set for the settling sweeps of PushOutOfWalls (read by calcPush).
    bool m_Settle;      // 0x18
    // Only faces turned toward m_Dir (in x and z) are tested.
    bool m_FacingOnly;  // 0x19
    u8 pad_1a[0x20 - 0x1a];
    math::Vec3 m_Dir;   // 0x20
    // The hits, in storage for 0x900 of them (reserved before the sweep).
    std::vector<HitFaceHit, MemAllocator<HitFaceHit>> m_Hits;  // 0x30
    f32 m_FirstTime;      // 0x48: -1 while empty
    s32 m_First;          // 0x4c: the index of the first hit
    math::Vec3 m_FirstPos;     // 0x50
    math::Vec3 m_FirstNormal;  // 0x60
    // What calcPush worked out to move the shape by to leave the faces it met.
    math::Vec3 m_Push;    // 0x70
    bool m_Inside;        // 0x80: the shape starts inside a face (calcPush)
    // The object's size across (x and z) and the angle (degrees) of the ellipse it makes when
    // DebugFlag's debug ellipse test is on (HitObj::size, slopeTime and slopeSet).
    f32 m_SizeX;          // 0x84
    f32 m_SizeZ;          // 0x88
    f32 m_Angle;          // 0x8c
    bool m_Ellipse;       // 0x90
};
static_assert(offsetof(HitFaceHitList, m_Hits) == 0x30, "HitFaceHitList layout");
static_assert(offsetof(HitFaceHitList, m_Push) == 0x70, "HitFaceHitList layout");
static_assert(offsetof(HitFaceHitList, m_SizeX) == 0x84, "HitFaceHitList layout");
static_assert(offsetof(HitFaceHitList, m_Ellipse) == 0x90, "HitFaceHitList layout");

/** The wall or ceiling SweepProbes met over the body and its rise. */
struct CeilingHit {
    // How much lower than the top of the body and the rise the capsule is clear (0 or negative).
    f32 m_Depth;  // 0x00
    u8 pad_04[0x08 - 0x04];
    CFaceHitQuery::FaceInfo m_Info;  // 0x08: of the face met by the last sweep that met one
    math::Vec3 m_Normal;  // 0x20
};
static_assert(sizeof(CeilingHit) == 0x30, "CeilingHit layout");
static_assert(offsetof(CeilingHit, m_Info) == 0x08, "CeilingHit layout");
static_assert(offsetof(CeilingHit, m_Normal) == 0x20, "CeilingHit layout");

/** A segment test of the walls (CheckWallSegments). */
struct WallSegmentHit {
    bool m_SceneOnly;  // 0x00: only the walls of the scene's own mesh
    u8 pad_01[0x10 - 0x01];
    CFaceHitQuery m_Query;  // 0x10: the wall met
};
static_assert(offsetof(WallSegmentHit, m_Query) == 0x10, "WallSegmentHit layout");

/** What the face gathering keeps of the faces' bounds. */
struct HitFaceBounds {
    /** Notes whether the face's box lies above, below or outside the move's box. */
    void testBox(const math::Vec3& min, const math::Vec3& max);
    /**
     * Whether the face of normal `normal` and kinds `attribute`, its box tested by testBox, is left out of
     * the face list (m_LeftOut): never the water kinds; outside the body's box across with the box's centre
     * behind it (`behind`), by its slope; above the move's box, facing up more than
     * DebugFlag::m_UpperFaceNormalY; below it, too steep to stand on.
     */
    void checkFace(const math::Vec3& normal, u64 attribute, bool behind, bool grounded);

    // The move's box (its heights tell above and below) and the body's swept box (across).
    math::Vec3 m_BoxMin;  // 0x00
    math::Vec3 m_BoxMax;  // 0x10
    math::Vec3 m_Min;  // 0x20
    math::Vec3 m_Max;  // 0x30
    bool m_Above;      // 0x40: a face's box reaches above the move's
    bool m_Below;      // 0x41
    bool m_Outside;    // 0x42: a face's box lies outside the move's, across
    bool m_LeftOut;    // 0x43: the face checked last is left out of the list (checkFace)
};
static_assert(sizeof(HitFaceBounds) == 0x50, "HitFaceBounds layout");
static_assert(offsetof(HitFaceBounds, m_LeftOut) == 0x43, "HitFaceBounds layout");

/** The face a segment test met: the first 0x50 bytes of a CFaceHitQuery. */
struct FaceHit {
    FaceHit() {
        m_Normal._v = nn::util::neon::VectorZero();
        m_Pos._v = nn::util::neon::VectorZero();
        m_Work._v = nn::util::neon::VectorZero();
        // As in SegmentHit: the "no mesh" mark is set after the vectors are zeroed.
        m_Info.m_Mesh = -2;
    }

    CFaceHitQuery::FaceInfo m_Info;   // 0x00
    f32 m_Time;                       // 0x18: of the segment, 0 to 1
    nn::util::Vector3fType m_Normal;  // 0x20
    nn::util::Vector3fType m_Pos;     // 0x30
    nn::util::Vector3fType m_Work;    // 0x40: the hit test's work (a point, assigned as one)
};
static_assert(sizeof(FaceHit) == 0x50, "FaceHit layout");

/** The ground HitObj::resolveGround found. */
struct GroundHit {
    math::Vec3 m_Pos;   // 0x00: where the highest probe met the floor
    f32 m_Time;         // 0x10
    u64 m_Attribute;    // 0x18: the floor's collision kinds
};
static_assert(sizeof(GroundHit) == 0x20, "GroundHit layout");

/** The ceiling HitObj::checkHeadBump found. */
struct HeadBumpHit {
    math::Vec3 m_Pos;   // 0x00
    f32 m_Time;         // 0x10
    u8 pad_14[0x20 - 0x14];
    FaceHit m_Hit;      // 0x20
};
static_assert(sizeof(HeadBumpHit) == 0x70, "HeadBumpHit layout");

/**
 * A ring of 16 ground rays around a centre, in 8 opposite pairs 22.5 degrees apart: the ground test of a
 * character whose probes stand on nothing.
 */
struct GroundRing {
    GroundRing(f32 radius, HitObj* obj, const CFaceList& faces, const s32* indices, const math::Vec3& center, f32 up,
               f32 length)
        : m_Radius(radius), m_Obj(obj), m_Faces(faces), m_Indices(indices), m_Center(center), m_Up(up),
          m_Length(length), m_Found(false) {
        m_Info.m_Mesh = -2;
        m_Work[0] = 0;
        m_Work[1] = 0;
    }

    /**
     * Tries the pairs; a pair counts when both rays meet a floor no more than half the step height apart, and
     * the pair whose lower floor is the highest is kept (in the ground contact and the first probe too). True
     * when one counts.
     */
    bool check();

    f32 m_Radius;               // 0x00
    HitObj* m_Obj;              // 0x08
    CFaceList m_Faces;          // 0x10: the object's face list
    const s32* m_Indices;       // 0x20: the floors of it, -1 after the last
    u8 pad_28[0x30 - 0x28];
    math::Vec3 m_Center;        // 0x30
    f32 m_Up;                   // 0x40: where the rays start above the centre
    f32 m_Length;               // 0x44: how far down they go
    bool m_Found;               // 0x48
    CFaceHitQuery::FaceInfo m_Info;  // 0x50: of the floor kept
    f32 m_Time;                 // 0x68
    math::Vec3 m_Normal;        // 0x70
    math::Vec3 m_Pos;           // 0x80
    u64 m_Work[2];              // 0x90
};
static_assert(offsetof(GroundRing, m_Center) == 0x30, "GroundRing layout");
static_assert(offsetof(GroundRing, m_Info) == 0x50, "GroundRing layout");
static_assert(offsetof(GroundRing, m_Work) == 0x90, "GroundRing layout");

/** A box of half size `m_Half` in the frame `m_Mtx`. */
struct HitBox {
    math::Vec3 m_Half;
    math::Mtx43 m_Mtx;
};

/** What the face gathering of a move works from and counts. */
struct HitFaceCollect {
    /** The two boxes; everything else is cleared, but for the counts (GatherFaces does those). */
    HitFaceCollect(math::Vec3 queryCenter, math::Vec3 queryHalf, math::Vec3 boxCenter, math::Vec3 boxHalf);
    void setBody(const math::Vec3& bodyMin, const math::Vec3& bodyMax);

    math::Vec3 m_QueryCenter;  // 0x00: the box the octree and the faces' boxes are tested with
    math::Vec3 m_QueryHalf;    // 0x10
    math::Vec3 m_BoxCenter;    // 0x20: the move's box
    math::Vec3 m_BoxHalf;      // 0x30
    math::Vec3 m_BodyMin;      // 0x40: the body's feet and top at both ends of the move
    math::Vec3 m_BodyMax;      // 0x50
    const CTreeWiiU* m_Tree = nullptr;             // 0x60
    const CCollisionSceneWiiU* m_Scene = nullptr;  // 0x68
    HitObj* m_Obj = nullptr;                       // 0x70
    // A model mesh whose faces are not gathered (CollectModelFaces).
    const CMeshWiiU* m_SkipMesh = nullptr;  // 0x78
    u64 m_Exclude = 0;         // 0x80: faces of these kinds are left out
    u64 m_Mask = 0;            // 0x88: when not 0, only faces of these kinds
    bool m_UseBounds = false;  // 0x90: HitFaceBounds tests each face
    bool m_Reserved[2] = {};   // 0x91: cleared, not read
    bool m_NoBoxTest = false;  // 0x93: the triangle is not tested against the box
    bool m_SlopeTest = false;  // 0x94: only slopes between DebugFlag's slope angles
    u8 pad_95[0x98 - 0x95];
    u32 m_Count;               // 0x98: the faces found (written while there is room)
    u32 m_LeftOut;             // 0x9c: the faces HitFaceBounds left out
};
static_assert(sizeof(HitFaceCollect) == 0xa0, "HitFaceCollect layout");
static_assert(offsetof(HitFaceCollect, m_SkipMesh) == 0x78, "HitFaceCollect layout");

/** The passes of the walk (src/wld/chr/hit_obj.cpp). */
void SweepProbeFaces(f32 radius, HitFaceHitList* list, const math::Vec3& velocity,
                     const HitFaceSelection* selection);
/** A sweep list with storage for its 0x900 hits. */
HitFaceHitList MakeHitList();
/**
 * The segment from `start` to `end` against the walls of `obj`'s face list, in two legs: across then down
 * when it goes down, up then across otherwise; the legs that rise are not tested.
 */
bool CheckWallSegments(WallSegmentHit* out, HitObj* obj, const CCollisionSceneWiiU* scene,
                       const math::Vec3& start, const math::Vec3& end, u64 exclude);
/**
 * How far the body capsule over `from` (radius 0.45 x minRadius, from the step height up twice the half
 * height plus `rise`) is clear of the walls and ceilings of `selection`: false when it is clear, else the
 * clear height found in four halvings.
 */
bool SweepProbes(f32 rise, CeilingHit* out, HitObj* obj, const CCollisionSceneWiiU* scene, u64 exclude,
                 const HitFaceSelection* selection, const math::Vec3& from);
/**
 * Moves only the position of `obj` to `pos`.
 */
// FAKE: a function of hit_obj.cpp, so that ResolveWalls inlines it at the link only.
void SetBodyPos(HitObj* obj, const math::Vec3& pos);
// The kinds of wall test PushOutOfWalls makes (four-character codes).
const u32 WALL_PASS_STEP = 0x73746570;   // 'step': a small sphere from 0.45 to the step height
const u32 WALL_PASS_FRONT = 0x66726e74;  // 'frnt': the body, from the step height up
/**
 * Finds the push across that takes the body, or for WALL_PASS_STEP the small sphere at its feet, out of the walls it
 * stands in: swept once, and once more after a first push. `*blocked` is set when the walls keep it from walking on.
 */
bool PushOutOfWalls(HitObj* obj, const math::Vec3& moveDir, const math::Vec3* prevPos,
                    const HitFaceSelection* selection, f32 dy, f32 fall, f32 floorY, const u64& exclude,
                    math::Vec3* push, bool* blocked, u32 pass);
/**
 * Moves the object across. First it gets the body out of the walls it is stuck in: with the smaller stuck size, then
 * without the faces of FACE_STUCK_PASS, then with the water walls only. Then the move goes in up to 8 steps, and after
 * each the walls push the body out.
 */
void ResolveWalls(bool* shrunk, math::Vec3* shrunkSize, HitObj* obj, const CCollisionSceneWiiU* scene,
                  u64* passExclude, u64* ceilingExclude, u64* groundExclude, bool* slopeWall,
                  HitFaceSelection* walls, bool* waterOnly, bool* pushed, bool* cornered,
                  u64 slopeWallAttribute, f32 moveLength, f32 dy, f32 fall, f32 floorY, math::Vec3 from,
                  math::Vec3 flatMove, math::Vec3 moveDir, bool moved);
/**
 * The last pushes of a move: on the ground the walls push the feet off, and an object that did not move is pushed out
 * where it stands, or put back at `from`.
 */
void ResolveStep(f32 dy, f32 fall, f32 floorY, HitObj* obj, const CCollisionSceneWiiU* scene,
                 const HitFaceSelection* walls, bool* pushed, u64 passExclude, u64 ceilingExclude,
                 u64 groundExclude, bool waterOnly, math::Vec3 from, bool moved);
// FAKE: the steps of HitObj::collectNearFaces that hit_obj.cpp holds, so that they are inlined only at the link
// (HitFaceCollect's constructor and setBody too).
// Gathers the faces `collect` asks for into the storage of `list` and marks the end of them (a normal x of 2).
void GatherFaces(HitFaceCollect* collect, CFaceList list);
/**
 * Takes the gathered faces as `obj`'s face list: `found` of them, as far as the storage holds them (at least
 * one, the end mark).
 */
void KeepFaces(HitObj* obj, s32 found);
/** Whether the triangle of `face` meets the box (its axes are the world's; `center` is its centre). */
bool TestBoxFace(const HitBox& box, const math::Vec3& center, const CFaceHitQuery::Face& face, math::Vec3* normal);
/**
 * The faces of the scene's mesh and of the model's meshes the move's box meets
 * (CollisionWorld::collectFaces uses them too).
 */
void CollectSceneFaces(HitFaceCollect* collect, CFaceList* out, HitFaceBounds* bounds);
void CollectModelFaces(HitFaceCollect* collect, CFaceList* out, HitFaceBounds* bounds);
/**
 * The deepest node below `node` with no child of at least `size` on the way to the point (x, y, z), looking
 * at the axes of `plane` (0: x and z, 1: x and y, 2: y and z, else all three); left null when a child that
 * large misses the point.
 */
void FindTreeNode(f32 size, f32 x, f32 y, f32 z, s32 plane, CTreeNode* node, CTreeNode** found);

/** Fills `face` with the triangle a, b, c and its normal. */
void SetFaceTriangle(CFaceHitQuery::Face* face, const math::Vec3& normal, const math::Vec3& a,
                     const math::Vec3& b, const math::Vec3& c);
/** Whether the box of half size `halfSize` at `center` meets the triangle a, b, c of normal `normal`. */
bool TestBoxTriangle(nn::util::Vector3fType center, nn::util::Vector3fType a, nn::util::Vector3fType b,
                     nn::util::Vector3fType c, const math::Vec3& halfSize, f32* normal);
/** The slope of the face normal `normal` in degrees, 0 for a flat floor. */
f32 GetSlopeAngle(const math::Vec3& normal);

/** Mesh `index` of the scene's model: the array's, then the extra ones. */
static inline const CMeshWiiU* GetModelMesh(const CCollisionScene* scene, u32 index) {
    const CModel& model = scene->m_Model;
    if (index < model.m_MeshCount) {
        return &model.m_Meshes[index];
    }
    return model.m_ExtraMeshes[index - model.m_MeshCount];
}

/** `v` projected onto `n`, or `v` itself when `n` has no length. */
static inline void Project(math::Vec3* out, const math::Vec3& v, const math::Vec3& n) {
    f32 length = n.LengthSquared();
    if (length == 0.0f) {
        *out = v;
        return;
    }
    *out = n * (v.Dot(n) / length);
}

}  // namespace chr
}  // namespace wld
