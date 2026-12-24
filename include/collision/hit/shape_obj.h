#pragma once

// An entry of a collision object (0xd0 bytes): one named shape of a character, its collision
// group and the groups it collides with. The shape is any one of the collision::shape types, kept
// in a buffer with the special functions of its type (util::type_traits::SpecialFunctions).

#include <type_traits>
#include <new>
#include <string>

#include "collision/shape/shape.h"
#include "collision/special_functions.h"
#include "types.h"

namespace collision {
namespace object {
class ObjRoot;
}  // namespace object

namespace hit {

/**
 * The index of each shape type in ShapeObj::m_ShapeKind, in the per-kind function tables (the type_info table
 * gives the order) and in the shape manager's controllers (the controllers are indexed one lower: the mesh
 * has none, nor do the point and the spinning hammer).
 */
enum ShapeKind {
    SHAPE_KIND_NONE = -1,
    SHAPE_KIND_SMESH = 0,
    SHAPE_KIND_SEGMENT = 1,
    SHAPE_KIND_SPHERE = 2,
    SHAPE_KIND_AABB = 3,
    SHAPE_KIND_AACYLINDER = 4,
    SHAPE_KIND_YAOBB = 5,
    SHAPE_KIND_OBB = 6,
    SHAPE_KIND_ELLIPSE = 7,
    SHAPE_KIND_POINT = 8,
    SHAPE_KIND_HAMMER = 9,
    SHAPE_KIND_HAMMER_KAITEN = 10,
    SHAPE_KIND_COUNT = 11,
};

/** The groups of the shapes, as bits: a shape collides with the groups of its m_CollideMask. */
enum ShapeGroup {
    SHAPE_GROUP_PLAYER = 1 << 0,
    SHAPE_GROUP_NPC = 1 << 1,
    SHAPE_GROUP_MOBJ_MESH = 1 << 3,  // the mesh of a map object
    SHAPE_GROUP_ITEM = 1 << 4,
    SHAPE_GROUP_HAMMER = 1 << 5,
    SHAPE_GROUP_PARTY = 1 << 6,
    SHAPE_GROUP_MAP = 1 << 8,  // the mesh of the map
    SHAPE_GROUP_AREA = 1 << 9,
    SHAPE_GROUP_EX_PARTY = 1 << 10,
    SHAPE_GROUP_MOBJ = 1 << 11,
    SHAPE_GROUP_HAMMER_RANGE = 1 << 12,   // the hammer's impact and shake range
    SHAPE_GROUP_HAMMER_DAMAGE = 1 << 13,  // the hammer's "hammer_damage"
    SHAPE_GROUP_NPC_HAMMER_HIT = 1 << 14,  // an NPC's "hammerhit", the part a hammer can hit
    SHAPE_GROUP_NPC_BODY = 1 << 15,        // the body of an NPC that has a "hammerhit"
    SHAPE_GROUP_ATTACK = 1 << 16,       // Bowser's breath, the partners' shell, wind and blast
    SHAPE_GROUP_HIPATTACK_RANGE = 1 << 17,  // the ground pound's impact and shake range
    SHAPE_GROUP_PARTY_HAMMER_HIT = 1 << 18,  // a partner's "thin_hammerhit"
};

/** The ShapeKind of a shape type. */
template <class T>
struct ShapeKindOf;
template <>
struct ShapeKindOf<shape::Point> {
    static const s32 value = SHAPE_KIND_POINT;
};
template <>
struct ShapeKindOf<shape::Segment> {
    static const s32 value = SHAPE_KIND_SEGMENT;
};
template <>
struct ShapeKindOf<shape::Sphere> {
    static const s32 value = SHAPE_KIND_SPHERE;
};
template <>
struct ShapeKindOf<shape::AABB> {
    static const s32 value = SHAPE_KIND_AABB;
};
template <>
struct ShapeKindOf<shape::AACylinder> {
    static const s32 value = SHAPE_KIND_AACYLINDER;
};
template <>
struct ShapeKindOf<shape::YAOBB> {
    static const s32 value = SHAPE_KIND_YAOBB;
};
template <>
struct ShapeKindOf<shape::OBB> {
    static const s32 value = SHAPE_KIND_OBB;
};
template <>
struct ShapeKindOf<shape::Ellipse> {
    static const s32 value = SHAPE_KIND_ELLIPSE;
};

struct ShapeObj {
    ShapeObj()
        : m_Name(), m_Owner(nullptr), m_Enabled(true), m_Active(true), m_ShapeKind(SHAPE_KIND_NONE),
          m_ShapeFuncs(nullptr), m_Group(0), m_CollideMask(0), reserved_98{-1, -1}, m_BlockedMask(-1), m_BlocksMask(-1), m_BoundsCenter(),
          m_BoundsRadius(__builtin_inff()) {}
    /** An entry of the group `group` that collides with the groups of `mask`. */
    ShapeObj(u32 group, u32 mask)
        : m_Name(), m_Owner(nullptr), m_Enabled(true), m_Active(true), m_ShapeKind(SHAPE_KIND_NONE),
          m_ShapeFuncs(nullptr), m_Group(group), m_CollideMask(mask), reserved_98{-1, -1}, m_BlockedMask(-1), m_BlocksMask(-1), m_BoundsCenter(),
          m_BoundsRadius(__builtin_inff()) {}
    ~ShapeObj();  // src/collision/hit/shape_visit.cpp

    /** Destroys the shape held. */
    void ClearShape();  // src/collision/hit/shape_visit.cpp

    /** The owner's flag that the shape changed (read back by the shape manager). */
    void MarkChanged();
    /** The group; changing it marks the owner for registering again. */
    void SetGroup(u32 group);
    /** The same, with the owner marked first. */
    void SetGroupMarked(u32 group);
    /** The groups the shape collides with; changing them marks the owner too. */
    void SetCollideMask(u32 mask);
    /** Lets the player's hits reach the shape, or not (chr::EnableHitShapeForPlayer). */
    void SetPlayerHit(bool on);
    void SetEnabled(bool enabled) { m_Enabled = enabled; }
    /** The shape stops nobody (chr::IsDisableChrPush). */
    bool IsPushDisabled() const { return m_Active && m_BlocksMask == 0; }
    /** Whether the shape overlaps `other` (chr::HitCheck). The two objects' matrices are passed but not read. */
    bool isHitting(ShapeObj* other, const math::Mtx43& matrix, const math::Mtx43& otherMatrix);
    /**
     * Whether the wind's shape, its length scaled by `scale`, hits the map (the caller passes the shape twice,
     * party::Manager::startCloudWind).
     */
    bool isHitMap(f32 scale, ShapeObj* wind);

    /** Replaces the shape with a default T. */
    template <class T>
    void ReplaceShape() {
        T* shape = reinterpret_cast<T*>(m_Shape);
        MarkChanged();
        ClearShape();
        T* created = new (shape) T;
        // AACylinder has no default member initialisers.
        if constexpr (std::is_same_v<T, shape::AACylinder>) {
            created->radius = 0.0f;
            created->height = 0.0f;
        }
        m_ShapeKind = ShapeKindOf<T>::value;
        m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<T>::s_Instance;
    }

    /** Makes the shape a default T unless it already is one, then marks it changed. */
    template <class T>
    T& SetShape() {
        if (m_ShapeKind != ShapeKindOf<T>::value) {
            ReplaceShape<T>();
        }
        MarkChanged();
        return GetShape<T>();
    }

    /** Makes the shape a copy of `value`. */
    template <class T>
    T& SetShape(const T& value) {
        MarkChanged();
        ClearShape();
        T* created = new (m_Shape) T(value);
        m_ShapeKind = ShapeKindOf<T>::value;
        m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<T>::s_Instance;
        MarkChanged();
        return *created;
    }

    /** The shape held, which must be a T. */
    template <class T>
    T& GetShape() {
        return *reinterpret_cast<T*>(m_Shape);
    }

    template <class T>
    const T& GetShape() const {
        return *reinterpret_cast<const T*>(m_Shape);
    }

    std::string m_Name;        // 0x00
    object::ObjRoot* m_Owner;  // 0x18
    bool m_Enabled;            // 0x20
    bool m_Active;             // 0x21: false for the empty entry ObjRoot::FindShape returns
    u8 pad_22[0x30 - 0x22];
    alignas(16) u8 m_Shape[0x50];                              // 0x30
    s32 m_ShapeKind;                                           // 0x80: ShapeKind
    const util::type_traits::SpecialFunctions* m_ShapeFuncs;  // 0x88
    u32 m_Group;                                               // 0x90: ShapeGroup
    u32 m_CollideMask;                                         // 0x94: the groups it collides with
    s32 reserved_98[2];
    // The groups that stop the shape and the groups it stops (CollisionStep::checkPair needs both to push two
    // objects apart): all of them at first.
    u32 m_BlockedMask;    // 0xa0
    u32 m_BlocksMask;     // 0xa4 (chr::EnableStopHammer, npc::SetHitShapeNoPushForPlayer)
    u8 pad_a8[0xb0 - 0xa8];
    // The bounding sphere of the shape in the object's space (ObjRoot::updateBounds); infinite before.
    math::Vec3 m_BoundsCenter;  // 0xb0
    f32 m_BoundsRadius;         // 0xc0
};
static_assert(sizeof(ShapeObj) == 0xd0, "ShapeObj layout");

}  // namespace hit
}  // namespace collision
