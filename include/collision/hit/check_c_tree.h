#pragma once

// The collision checks of characters against a map's octree, shared through std::shared_ptr.

#include <functional>
#include <memory>
#include <vector>

#include "collision/dynamic_tuple.h"
#include "collision/hit/hit_place.h"
#include "collision/mesh/mesh_data.h"
#include "math/vector.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"

namespace wld {
namespace chr {
class Chr;
}  // namespace chr
}  // namespace wld

struct CollisionSegment;   // script/game.h
struct CollisionResult;    // script/game.h
struct FaceHitList;        // global/c_collision_scene.h
struct FaceHitListDeleter;

namespace collision {
namespace object {
class ObjRoot;
}  // namespace object

namespace hit {

struct ShapeObj;

}  // namespace hit

namespace walker {

/** What the walker found for one face it met (0x40 bytes). */
struct HitContactData {
    u64 m_Attribute;  // 0x00
    u32 m_PartWord;   // 0x08: the low byte is the material (COL_MATERIAL_*)
    u32 m_Face;       // 0x0c: in the scene's mesh
    s16 m_Mesh;       // 0x10: the model's mesh, -1 for the scene's mesh, below -1 for none
    u8 pad_12[0x20 - 0x12];
    nn::util::Float3 m_Normal;  // 0x20
    u8 pad_2c[0x30 - 0x2c];
    nn::util::Float3 m_Pos;  // 0x30
    u8 pad_3c[0x40 - 0x3c];
};
static_assert(sizeof(HitContactData) == 0x40, "HitContactData layout");

}  // namespace walker

/** The shape of a map's collision mesh: the mesh data it stands for. */
struct SMesh {
    std::weak_ptr<mesh::MeshData> data;
    math::Vec3 m_Offset;  // 0x10: moved by the owner's translation when the shape is placed
    f32 m_Radius;         // 0x20: of the bounding sphere
    // 0x24: on. A byte of its own (the copy constructor copies it alone); the rest up to 0x30 is padding.
    bool m_Enabled;
    math::Vec3 m_Center;  // 0x30: of the bounding sphere
};
static_assert(sizeof(SMesh) == 0x40, "SMesh layout");
static_assert(offsetof(SMesh, m_Center) == 0x30, "SMesh layout");


namespace result {

/** The place of a mesh hit, kept beside the ResultMeshHit. */
struct ResultHitPlace {
    bool operator==(const ResultHitPlace& other) const { return m_Place == other.m_Place; }

    hit::HitPlace m_Place;
};

/** The two shapes of a ResultPair. */
struct ResultShapes {
    ResultShapes(hit::ShapeObj* self, hit::ShapeObj* other) : m_Self(self), m_Other(other) {}
    ResultShapes(const ResultShapes&) = default;
    /** The copy ResultPair's copy constructor makes: m_Other first, then m_Self. */
    // FAKE: the copy ResultPair's copy constructor makes: main copies m_Other first, then m_Self, one at a
    // time (ldr/str pairs), and with this form CheckCTree::entryMeshHit keeps the vector growth's
    // zero-capacity test as main does (the copy's stores are not the null phi's first user).
    struct Reversed {};
    ResultShapes(const ResultShapes& other, Reversed) {
        m_Other = other.m_Other;
        m_Self = other.m_Self;
    }

    hit::ShapeObj* m_Self;   // 0x00
    hit::ShapeObj* m_Other;  // 0x08
};
static_assert(sizeof(ResultShapes) == 0x10, "ResultShapes layout");
static_assert(offsetof(ResultShapes, m_Other) == 0x8, "ResultShapes layout");

/** Two shapes in contact and what the test found (0x30 bytes). */
struct alignas(16) ResultPair : ResultShapes {
    ResultPair() : ResultShapes{nullptr, nullptr}, m_Pos(), m_Result() {}
    /** Copying clones the result. */
    ResultPair(const ResultPair& other)
        : ResultShapes(other, ResultShapes::Reversed{}), m_Pos(other.m_Pos),
          m_Result(other.m_Result ? other.m_Result->Clone() : nullptr) {}
    ResultPair(ResultPair&&) = default;

    /** The hit position the pair tests give: a math::Vec3 copied as two words. */
    struct Pos {
        u64 m_XY;
        u64 m_ZW;
    };
    Pos m_Pos;  // 0x10
    std::unique_ptr<util::DynamicTuple::DynamicTupleBase> m_Result;  // 0x20
};
static_assert(sizeof(ResultPair) == 0x30, "ResultPair layout");
static_assert(offsetof(ResultPair, m_Pos) == 0x10, "ResultPair layout");
static_assert(offsetof(ResultPair, m_Result) == 0x20, "ResultPair layout");

}  // namespace result

namespace hit {

/** A run of contacts (passed by reference to searchAndEntryMeshHit). */
struct HitContactList {
    const walker::HitContactData* begin() const { return m_Data; }
    const walker::HitContactData* end() const { return m_Data + m_Count; }

    const walker::HitContactData* m_Data;
    s32 m_Count;
};

class CheckCTree {
public:
    explicit CheckCTree(const std::shared_ptr<mesh::MeshData>& meshData);
    /**
     * Adds a ResultPair of `chr`'s shape "." and `mesh`'s shape "mesh" with a ResultMeshHit named `name` and
     * the place `place` to `results`.
     */
    static void entryMeshHit(wld::chr::Chr* chr, object::ObjRoot* mesh, const char* name, HitPlace place,
                             u64 attribute, u32 word, const nn::util::Float3& pos, const nn::util::Float3& normal,
                             std::vector<result::ResultPair>& results);
    /** Enters the mesh hit of every contact, with the place `place` gives it. */
    void searchAndEntryMeshHit(wld::chr::Chr* chr, const HitContactList& contacts,
                               std::function<HitPlace(const walker::HitContactData&)> place,
                               std::vector<result::ResultPair>& results) const;
    /** The same for one contact and a fixed place. */
    void searchAndEntryMeshHit(wld::chr::Chr* chr, const walker::HitContactData& contact, HitPlace place,
                               std::vector<result::ResultPair>& results) const;
    /** Looks for the water surface under `chr` and fills its surface fields. */
    void _checkWaterSurface(wld::chr::Chr* chr, bool react) const;
    /** The map hits of `chr`. */
    void _checkMap(wld::chr::Chr* chr, std::vector<result::ResultPair>& results) const;
    /**
     * Tests `segment` against the mesh data's scene (with `*faces` null) or the faces of `*faces`, and keeps
     * the hit in `result` when it is nearer than what `result` holds. Faces of the kinds in `exclude` and those
     * `filter` is true for are skipped; when `mask` is not 0, so are faces of none of its kinds.
     */
    bool checkSegmentScene(const CollisionSegment& segment, CollisionResult* result, const FaceHitList* const* faces,
                           FaceFilter filter, u64 exclude, u64 mask) const;
    /**
     * The faces that touch the box around `center` with the half size `half`, without those of the kinds in
     * `exclude`: at most `max`, and null when there are none.
     */
    std::unique_ptr<FaceHitList, FaceHitListDeleter> collectFaces(const math::Vec3& center, const math::Vec3& half,
                                                                   u64 exclude, u32 max) const;

    std::shared_ptr<mesh::MeshData> m_MeshData;
};

/** The octree of the map's collision (in shape_hit.cpp; the name is invented). */
// FAKE: defined in another file than its callers, so that it is inlined only at the link.
// The octree of the map's collision (in shape_hit.cpp; main has it only inlined at the link; name invented).
std::shared_ptr<CheckCTree> GetMapTree();

}  // namespace hit
}  // namespace collision
