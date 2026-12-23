#pragma once

// The hit test of the hammer's swing (0x7100563f68-0x71005678e0; the functions have no RTTI and
// their names are invented, NAME_PROVENANCE.md). The swing is a path of the hammer's head over
// the frames 0 to 6, sampled every half frame: HitHammerMesh turns the path to the swinging
// character, collects the map's faces around it and sweeps segments (and a capsule) of the
// head from frame to frame, keeping the first mesh or shape the head meets. The result is a
// collision::result::ResultPair with a DynamicTupleCore<hammerHitResult, ResultMeshHit>, which
// Player::updateHammerHit reads back.

#include <memory>
#include <vector>

#include "collision/hit/check_c_tree.h"
#include "collision/hit/shape_obj.h"
#include "global/c_collision_scene.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "script/game.h"
#include "types.h"
#include "wld/fld/player/hammer.h"

namespace user {

// The shape of the hammer's swing (RTTI user::HammerShape; kept in ShapeObj::m_Shape). Only what
// the swing's test reads is mapped.
struct HammerShape {
    math::Vec3 m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x00: placed on the owner (name invented, as HammerKaitenShape's)
    f32 m_Width = 1.5f;  // 0x10 (provisional name)
    f32 m_Yaw = 0.0f;    // 0x14: degrees, of the swinging character
    f32 m_Scale = 0.0f;  // 0x18: of the head's path
    f32 m_StartFrame = 0.0f;    // 0x1c
    f32 m_EndFrame = 0.0f;      // 0x20: 6 at most
    f32 m_ReachedFrame = 0.0f;  // 0x24: where the swing first meets a wall (0 until tested)
    bool m_Passed = false;      // 0x28: the swing went through something this frame
    bool m_PassThrough = false;  // 0x29: the faces of the kind 0x80000000 count as well
};
static_assert(offsetof(HammerShape, m_PassThrough) == 0x29, "HammerShape layout");

// The shape of the spinning hammer (RTTI user::HammerKaitenShape; ShapeObj kind 10). Only what
// the swing state and its test use is mapped (names invented).
struct HammerKaitenShape {
    math::Vec3 m_Pos;                 // 0x00: the swinging character's position when the swing started
    u8 m_Left = 0;                    // 0x10: the character faced left (the head turns the other way)
    bool m_ChecksIgnoreBlock = true;  // 0x11: look up the "BB_IgnoreBlockLv" shape once
    bool m_IgnoresBlock = false;      // 0x12: what that look-up found
    u8 pad_13 = 0;
    f32 m_FromAngle = 0.0f;    // 0x14: the head's angle the last frame
    f32 m_ToAngle = 0.0f;      // 0x18: and this frame
    f32 m_AngleOffset = 0.0f;  // 0x1c: cleared by the swing state
    u8 pad_20[0x24 - 0x20] = {};
    s32 m_Level = 0;           // 0x24: the charge level, 1 to 3
};
static_assert(offsetof(HammerKaitenShape, m_Level) == 0x24, "HammerKaitenShape layout");

}  // namespace user

namespace collision {
namespace hit {

// The hammer is ShapeObj kind 9, the spinning hammer is ShapeObj kind 10.
template <>
struct ShapeKindOf<user::HammerShape> {
    static const s32 value = SHAPE_KIND_HAMMER;
};
template <>
struct ShapeKindOf<user::HammerKaitenShape> {
    static const s32 value = 10;
};

// The shape test of `a` placed by `ma` against `b` placed by `mb` (0x71008c6bf4, not decompiled
// yet; the name is invented).
bool HitShapeObj(const ShapeObj& a, const ShapeObj& b, const math::Mtx43& ma, const math::Mtx43& mb,
                 math::Vec3* pos);

}  // namespace hit
}  // namespace collision

namespace wld {
namespace col {

// The number of samples of the head's path (frames 0 to 6, every half frame).
const s32 HAMMER_SAMPLES = 13;
// The points of the head that sweep segments, and the two of its edge.
const s32 HAMMER_HEAD_POINTS = 7;
const s32 HAMMER_EDGE_POINTS = 2;

// One sample of the swept head (0x100 bytes).
struct HammerSweepFrame {
    // The first four are plain SDK vectors, copied as one block: main's copies of a frame
    // (push_back, the reallocation) move their eight words in any order, unlike math::Vec3's.
    nn::util::Vector3f m_Pos;                     // 0x00
    nn::util::Vector3f m_Dir;                     // 0x10: the capsule's axis
    nn::util::Vector3f m_Work[2];                 // 0x20
    math::Vec3 m_Head[HAMMER_HEAD_POINTS];        // 0x40
    math::Vec3 m_Edge[HAMMER_EDGE_POINTS];        // 0xb0
    // What getFrame interpolates after the edge: two single words (a third of their vectors
    // is never read) around a vector it clears.
    f32 m_RestA;                                  // 0xd0
    math::Vec3 m_RestB;                           // 0xe0
    f32 m_RestC;                                  // 0xf0
};
static_assert(sizeof(HammerSweepFrame) == 0x100, "HammerSweepFrame layout");

// The swept head of every sample and the box around the whole path.
struct HammerSweep {
    // Fills the frames from the head's poses and the box around them (0x710090c990; the name is
    // invented).
    void init(const std::vector<math::Mtx43>& poses);
    // The frame at `frame`, between two samples interpolated (0x710090d92c; the name is
    // invented).
    HammerSweepFrame getFrame(f32 frame) const;

    std::vector<HammerSweepFrame> m_Frames;  // 0x00
    u8 pad_18[0x20 - 0x18];
    math::Vec3 m_Center;  // 0x20: of the box, from the character
    math::Vec3 m_Extent;  // 0x30
};
static_assert(sizeof(HammerSweep) == 0x40, "HammerSweep layout");
static_assert(offsetof(HammerSweep, m_Extent) == 0x30, "HammerSweep layout");

// The swing's head path (0x710257a160) and whether it is built (0x710257a1a0).
extern HammerSweep g_HammerSweep;
extern bool g_HammerSweepReady;
// The faces the last swing collected (0x710257a1a8): kept until the next swing for the debug
// drawing.
extern std::unique_ptr<FaceHitList, FaceHitListDeleter> g_HammerFaces;

// A mesh or shape the head met (0xc0 bytes): what goes into the ResultPair's tuple.
struct HammerHit {
    hammerHitResult m_Result;                 // 0x00
    collision::result::ResultMeshHit m_Mesh;  // 0x50 (0x60 bytes)
    collision::hit::ShapeObj* m_Other;        // 0xb0
    // 0xb8: tail padding of the 16-byte alignment (the copies skip it).
};
static_assert(sizeof(HammerHit) == 0xc0, "HammerHit layout");

// A shape the head passed through (0x60 bytes): it gets a ResultPair without a result.
struct HammerPassHit {
    hammerHitResult m_Result;           // 0x00: left clear
    f32 m_Frame;                        // 0x50: the latest frame the head was in it
    collision::hit::ShapeObj* m_Other;  // 0x58
};
static_assert(sizeof(HammerPassHit) == 0x60, "HammerPassHit layout");

// Where the sweep is: the sample and the fractions from it of the two ends of the step, and the
// sample and fraction the sweep ends at.
struct SweepCursor {
    s32 m_Frame;     // 0x00
    f32 m_From;      // 0x04
    f32 m_To;        // 0x08
    s32 m_EndFrame;  // 0x0c
    f32 m_End;       // 0x10
};
static_assert(sizeof(SweepCursor) == 0x14, "SweepCursor layout");
static_assert(offsetof(SweepCursor, m_End) == 0x10, "SweepCursor layout");

// The state of one swing's test (on HitHammerMesh's stack, 0x8a0 bytes).
class HammerHitCheck {
public:
    // Sweeps the head from the frame `from` to `to`; with `sceneOnly`, only the segments of the
    // head against the map. True when something was met (0x7100564864).
    bool sweep(f32 from, f32 to, bool sceneOnly);
    // The parts of a step of the sweep: the segments the head's points sweep and the capsule of its last
    // point against the collected faces (main has both only inlined).
    void testSegments(const SweepCursor& cursor, bool sceneOnly);
    void testCapsule(const SweepCursor& cursor);
    // Tests `segment` against `faces` (or the whole map) and enters what it meets at the frame
    // of `cursor` (0x71005656fc).
    void checkScene(const CollisionSegment& segment, const std::unique_ptr<FaceHitList, FaceHitListDeleter>& faces,
                    const SweepCursor& cursor, bool wide);
    // Tests `segment` against the other shapes (0x71005658bc).
    void checkShapes(const CollisionSegment& segment, const SweepCursor& cursor);
    // Keeps the mesh hit `result` met at `frame` (0x7100565e14).
    void entryMeshHit(const CollisionResult& result, f32 frame);
    // Keeps the shape `other` met at `frame` (0x7100566638).
    void entryShapeHit(f32 frame, collision::hit::ShapeObj* other);

    f32 m_Yaw;                                              // 0x00
    f32 m_Scale;                                            // 0x04
    f32 m_From;                                             // 0x08
    f32 m_To;                                               // 0x0c
    math::Vec3 m_Pos;                                       // 0x10: of the swinging character
    const std::vector<collision::hit::ShapeObj*>* m_Others;  // 0x20
    collision::hit::ShapeObj* m_Self;                       // 0x28: the hammer
    bool m_PassThrough;                                     // 0x30
    std::vector<HammerHit> m_Hits;                          // 0x38
    std::vector<HammerPassHit> m_Passed;                    // 0x50
    f32 m_HitFrame;                                         // 0x68: of the first hit, FLT_MAX for none
    std::unique_ptr<FaceHitList, FaceHitListDeleter> m_Faces;  // 0x70
    // The head's points, edge and axis at each sample, turned to the character.
    math::Vec3 m_Head[HAMMER_SAMPLES][HAMMER_HEAD_POINTS];  // 0x80
    math::Vec3 m_Edge[HAMMER_SAMPLES][HAMMER_EDGE_POINTS];  // 0x630
    math::Vec3 m_Dir[HAMMER_SAMPLES];                       // 0x7d0
};
static_assert(sizeof(HammerHitCheck) == 0x8a0, "HammerHitCheck layout");

// The hammer's test against the map's meshes and the shapes `others`: adds the first hit, and
// the shapes passed before it, to `results` (0x7100564020).
void HitHammerMesh(user::HammerShape& shape, collision::hit::ShapeObj* self,
                   const std::vector<collision::hit::ShapeObj*>& others,
                   std::vector<collision::result::ResultPair>& results);

// A shape the spinning hammer met and how far from the swing (0x10 bytes; names invented).
// FAKE: its own assignment and swap: main copies and swaps it field by field, never the padding, as a
// std::pair<ShapeObj*, f32> would be (pair's assignment is user-provided and pair::swap swaps each
// member). So its sort keeps the 6-element insertion limit, __sort4 and __sort5 out of line and
// swaps two loads and two stores a field.
struct HammerKaitenShapeHit {
    collision::hit::ShapeObj* m_Other;  // 0x00
    f32 m_Distance;                     // 0x08

    HammerKaitenShapeHit& operator=(const HammerKaitenShapeHit& other) noexcept {
        m_Other = other.m_Other;
        m_Distance = other.m_Distance;
        return *this;
    }
};
static_assert(sizeof(HammerKaitenShapeHit) == 0x10, "HammerKaitenShapeHit layout");
static_assert(offsetof(HammerKaitenShapeHit, m_Distance) == 0x8, "HammerKaitenShapeHit layout");

}  // namespace col
}  // namespace wld

namespace std {
template <>
inline void swap(wld::col::HammerKaitenShapeHit& a, wld::col::HammerKaitenShapeHit& b) noexcept {
    swap(a.m_Other, b.m_Other);
    swap(a.m_Distance, b.m_Distance);
}
}  // namespace std

namespace wld {
namespace col {

// Sorts the shapes met nearest first (the comparator of HitHammerKaitenMesh's sort).
struct NearerShapeHit {
    bool operator()(const HammerKaitenShapeHit& a, const HammerKaitenShapeHit& b) const {
        return a.m_Distance < b.m_Distance;
    }
};

// The state of one spin's test (on HitHammerKaitenMesh's stack; only what is used is mapped).
class HammerKaitenHitCheck {
public:
    // Sweeps the head from `from` to `to`, both turned by `turn`, against the map; `wide` leaves out the faces of the
    // two highest kinds, `sceneOnly` enters no result. True when something was met (0x710090b284).
    bool sweepStep(const math::Mtx43& turn, const HammerSweepFrame& from, const HammerSweepFrame& to, bool wide,
                   bool sceneOnly);

    const user::HammerKaitenShape* m_Shape;                    // 0x00: the spin (its position is the swinging character's)
    collision::hit::ShapeObj* m_Self;                          // 0x08
    const std::vector<collision::hit::ShapeObj*>* m_Others;    // 0x10
    std::vector<collision::result::ResultPair>* m_Results;     // 0x18
    std::unique_ptr<FaceHitList, FaceHitListDeleter> m_Faces;  // 0x20
};
static_assert(offsetof(HammerKaitenHitCheck, m_Faces) == 0x20, "HammerKaitenHitCheck layout");

// The spin's head path (0x7102603520) and the box of the faces it collects (0x7102603550).
extern HammerSweep g_HammerKaitenSweep;

// The spinning hammer's test against the map and the shapes `others`: adds what it meets to
// `results`, nearest first (0x71009091c0).
void HitHammerKaitenMesh(user::HammerKaitenShape& shape, collision::hit::ShapeObj* self,
                         const std::vector<collision::hit::ShapeObj*>& others,
                         std::vector<collision::result::ResultPair>& results);

}  // namespace col
}  // namespace wld
