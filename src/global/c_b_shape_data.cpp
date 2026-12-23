// CBShapeData, the bounding shapes of the collision data.

#include "global/c_b_shape_data.h"

#include <algorithm>
#include <cmath>
#include <string.h>

#include "collision/dbg/debug_flag.h"
#include "fake.h"
#include "fs/crc32.h"
#include "global/c_collision_scene.h"
#include "global/collision_reader.h"
#include "global/c_tree_wii_u.h"
#include "math/vec3.h"

// FAKE: the library's swap, forced inline for the Hit sorts. With __sort4 below always_inline, it is
// inlined into __insertion_sort_incomplete by the mandatory inliner, before the two-element case's swap;
// its temporaries then come after that swap's in the entry block, so the swap temporary that store
// forwarding empties takes the lower stack slot. Main has the used slot at sp, which is the order the
// regular inliner gives (the case-two swap first, then __sort4).
__attribute__((always_inline)) inline void swap(CFaceHitQuery::Hit& a, CFaceHitQuery::Hit& b) {
    CFaceHitQuery::Hit t(std::move(a));
    a = std::move(b);
    b = std::move(t);
}

/** Sorts four hits by time: the library's __sort4. */
// FAKE: always_inline on a copy of the library's __sort4: main inlines the four-element step of HitCapsule's
// sort into the sort, its five-element step and its insertion step; ours finds it too costly (cost 610
// against 394), so this copy of the library's __sort4 is forced inline.
// FAKE: explicit specialization of __insertion_sort_incomplete for CFaceHitQuery::Hit* with case 4 using a
// whole-vector w-lane clear in the final swap(*__x1, *__x2). Without this, InstCombine looks through set_z's
// stored shuffle form when GVN forwards *__x2 into *__x1, leaving shufflevector(%118, %119, <0,1,6,3>) and
// extra mov v.s[2] instructions (1036 vs 1012 B). Kept separate from __sort4 so __sort5 and __sort are
// unaffected.
static __attribute__((always_inline)) inline void hit_swap_x12(CFaceHitQuery::Hit& a, CFaceHitQuery::Hit& b) {
    CFaceHitQuery::Hit t(std::move(a));
    memcpy(&a, &b, 8);
    a.m_Pos._v = vsetq_lane_f32(0.0f, b.m_Pos._v, 3);
    a.m_Normal._v = vsetq_lane_f32(0.0f, b.m_Normal._v, 3);
    memcpy(&a.m_Distance, &b.m_Distance, 5);
    b = std::move(t);
}

// FAKE: always_inline, so that it is inlined at every use, as in main.
static __attribute__((always_inline)) inline unsigned __sort4_ins(
    CFaceHitQuery::Hit* __x1, CFaceHitQuery::Hit* __x2, CFaceHitQuery::Hit* __x3, CFaceHitQuery::Hit* __x4,
    std::__less<CFaceHitQuery::Hit, CFaceHitQuery::Hit>& __c) {
    unsigned __r = std::__sort3<std::__less<CFaceHitQuery::Hit, CFaceHitQuery::Hit>&>(__x1, __x2, __x3, __c);
    if (__c(*__x4, *__x3)) {
        swap(*__x3, *__x4);
        ++__r;
        if (__c(*__x3, *__x2)) {
            swap(*__x2, *__x3);
            ++__r;
            if (__c(*__x2, *__x1)) {
                hit_swap_x12(*__x1, *__x2);
                ++__r;
            }
        }
    }
    return __r;
}

_LIBCPP_BEGIN_NAMESPACE_STD
template <>
inline bool __insertion_sort_incomplete<__less<CFaceHitQuery::Hit, CFaceHitQuery::Hit>&, CFaceHitQuery::Hit*>(
    CFaceHitQuery::Hit* __first, CFaceHitQuery::Hit* __last,
    __less<CFaceHitQuery::Hit, CFaceHitQuery::Hit>& __comp) {
    typedef CFaceHitQuery::Hit value_type;
    switch (__last - __first) {
    case 0:
    case 1:
        return true;
    case 2:
        if (__comp(*--__last, *__first))
            swap(*__first, *__last);
        return true;
    case 3:
        std::__sort3<__less<CFaceHitQuery::Hit, CFaceHitQuery::Hit>&>(__first, __first + 1, --__last, __comp);
        return true;
    case 4:
        __sort4_ins(__first, __first + 1, __first + 2, --__last, __comp);
        return true;
    case 5:
        std::__sort5<__less<CFaceHitQuery::Hit, CFaceHitQuery::Hit>&>(__first, __first + 1, __first + 2, __first + 3, --__last, __comp);
        return true;
    }
    CFaceHitQuery::Hit* __j = __first + 2;
    std::__sort3<__less<CFaceHitQuery::Hit, CFaceHitQuery::Hit>&>(__first, __first + 1, __j, __comp);
    const unsigned __limit = 8;
    unsigned __count = 0;
    for (CFaceHitQuery::Hit* __i = __j + 1; __i != __last; ++__i) {
        if (__comp(*__i, *__j)) {
            value_type __t(std::move(*__i));
            CFaceHitQuery::Hit* __k = __j;
            __j = __i;
            do {
                *__j = std::move(*__k);
                __j = __k;
            } while (__j != __first && __comp(__t, *--__k));
            *__j = std::move(__t);
            if (++__count == __limit)
                return ++__i == __last;
        }
        __j = __i;
    }
    return true;
}
_LIBCPP_END_NAMESPACE_STD

namespace std {
// FAKE: always_inline, so that it is inlined at every use, as in main.
template <>
__attribute__((always_inline)) inline unsigned __sort4<__less<CFaceHitQuery::Hit, CFaceHitQuery::Hit>&, CFaceHitQuery::Hit*>(
    CFaceHitQuery::Hit* __x1, CFaceHitQuery::Hit* __x2, CFaceHitQuery::Hit* __x3, CFaceHitQuery::Hit* __x4,
    __less<CFaceHitQuery::Hit, CFaceHitQuery::Hit>& __c) {
    unsigned __r = __sort3<__less<CFaceHitQuery::Hit, CFaceHitQuery::Hit>&>(__x1, __x2, __x3, __c);
    if (__c(*__x4, *__x3)) {
        swap(*__x3, *__x4);
        ++__r;
        if (__c(*__x3, *__x2)) {
            swap(*__x2, *__x3);
            ++__r;
            if (__c(*__x2, *__x1)) {
                swap(*__x1, *__x2);
                ++__r;
            }
        }
    }
    return __r;
}
}  // namespace std

/**
 * The unit normal of the triangle a, b, c (returned in memory). The declaration in
 * global/c_collision_scene.h with an out pointer is an older guess at the signature.
 */
// FAKE: main calls it out of line from HitSegmentMeshes, its only caller; plain inlining folds it in.
__attribute__((noinline)) math::Vec3 CalcTriangleNormal(const math::Vec3& a, const math::Vec3& b, const math::Vec3& c);
inline __attribute__((always_inline)) bool IntersectSegmentTriangleInline(
    const math::Vec3& start, const math::Vec3& delta, const math::Vec3& a, const math::Vec3& b,
    const math::Vec3& c, f32* t);

/** The empty shape data a scene without shapes uses. */
CBShapeData* CBShapeDataWiiU::GetDefault() {
    static CBShapeDataWiiU s_Default;
    return &s_Default;
}

CBShapeData::~CBShapeData() {
    m_Obbs.Free();
    m_Aabbs.Free();
    m_Hulls.Free();
    delete[] m_NameOffsets;
    delete[] m_Attributes;
    delete[] m_Groups;
    m_NamePoolSize = 0;
    delete[] m_NamePool;
}

ConvexHull::~ConvexHull() {
    delete[] m_Planes;
    delete[] m_Points;
    m_Planes = nullptr;
    m_Points = nullptr;
}

/** The matrix of the rotations about x, then y, then z by the angles `angles`. */
static inline math::Mtx43 MakeRotation(const nn::util::Vector3fType& value) {
    math::Vec3 angles(value._v);
    math::Mtx43 rotateX;
    rotateX.SetRotate(math::Vec3(angles.get_x(), 0.0f, 0.0f));
    math::Mtx43 rotateY;
    rotateY.SetRotate(math::Vec3(0.0f, angles.get_y(), 0.0f));
    math::Mtx43 rotateZ;
    rotateZ.SetRotate(math::Vec3(0.0f, 0.0f, angles.get_z()));
    return rotateX * rotateY * rotateZ;
}

static inline void StoreRows(nn::util::Vector3fType* out, const float32x4x4_t& rows) {
    out[0]._v = rows.val[0];
    out[1]._v = rows.val[1];
    out[2]._v = rows.val[2];
    out[3]._v = rows.val[3];
}

/** Reads three floats as a vector with 0 in its w lane. */
static inline void ReadVector(CCollisionReader* reader, nn::util::Vector3fType* out) {
    *out = reader->ReadVec3();
}

/** Reads the four rows of a matrix (three floats each). */
static inline void ReadRows(CCollisionReader* reader, nn::util::Vector3fType* out) {
    nn::util::Float3 values[4];
    ReadBytes(reader, values, sizeof(values));
    float32x4x4_t rows;
    for (s32 i = 0; i < 4; i++) {
        rows.val[i] = vcombine_f32(vld1_f32(&values[i].x),
                                   vcreate_f32(*reinterpret_cast<const u32*>(&values[i].z)));
    }
    StoreRows(out, rows);
}

/** The little endian word `b`, made as CMeshWiiU::Load reads its version. */
// FAKE: the annotations keep main's or-tree, ((b3 << 24 | b2 << 16) | b1 << 8) | b0 (lsl, bfi, bfi, orr);
// Reassociate sorts it by load order otherwise.
static inline u32 MakeWord(const u8 (&b)[4]) {
    u32 hi = __builtin_annotation((static_cast<u32>(b[3]) << 24) | (static_cast<u32>(b[2]) << 16), "fake");
    return __builtin_annotation(hi | (static_cast<u32>(b[1]) << 8), "fake") | static_cast<u32>(b[0]);
}

/** Memory for `count` values of type T. */
template <typename T>
static inline T* AllocArray(u32 count) {
    return static_cast<T*>(mem::g_Manager->Alloc(count * sizeof(T), 0x10, 0));
}

static inline void AllocatePlanes(ConvexHull& hull) {
    hull.m_Planes = new math::Vec3[hull.m_PlaneCount];
}

static inline void AllocatePoints(ConvexHull& hull) {
    hull.m_Points = new math::Vec3[hull.m_PlaneCount];
}

/** Reads the boxes, turned boxes and hulls of a collision file, then their attributes, groups and names. */
void CBShapeDataWiiU::Load(void* stream) {
    CCollisionReader* reader = static_cast<CCollisionReader*>(stream);

    // The axis-aligned boxes.
    reader->Read(&m_Aabbs.m_Count);
    u32 count = m_Aabbs.m_Count;
    if (count != 0) {
        m_Aabbs.Allocate(count);
        Aabb* aabbs = m_Aabbs.m_Items;
        count = m_Aabbs.m_Count;
        for (u32 i = 0; i < count; i++) {
            Aabb& aabb = aabbs[i];
            reader->Read(&aabb.m_Flags);
            reader->Skip(3);
            ReadVector(reader, &aabb.m_CenterVec);
            ReadVector(reader, &aabb.m_Extent);
            reader->Read(&aabb.m_Radius);
        }
    }

    // The oriented boxes.
    reader->Read(&m_Obbs.m_Count);
    count = m_Obbs.m_Count;
    if (count != 0) {
        m_Obbs.Allocate(count);
        Obb* obbs = m_Obbs.m_Items;
        count = m_Obbs.m_Count;
        for (u32 i = 0; i < count; i++) {
            Obb& obb = obbs[i];
            reader->Read(&obb.m_Flags);
            reader->Skip(3);
            ReadVector(reader, &obb.m_Center);
            ReadVector(reader, &obb.m_Extent);
            ReadVector(reader, &obb.m_HalfSize);
            ReadRows(reader, obb.m_Axes);
        }
        for (u32 i = 0; i < m_Obbs.m_Count; i++) {
            math::Mtx43 rotation = MakeRotation(m_Obbs.m_Items[i].m_Axes[0]);
            StoreRows(m_Obbs.m_Items[i].m_Axes, rotation._m);
        }
    }

    // The convex hulls.
    reader->Read(&m_Hulls.m_Count);
    count = m_Hulls.m_Count;
    if (count != 0) {
        m_Hulls.Allocate(count);
        for (u32 i = 0; i < m_Hulls.m_Count; i++) {
            u8 bytes[4];
            reader->Read(&bytes);
            m_Hulls.m_Items[i].m_Kind = 0;
            u32 kind = MakeWord(bytes);
            switch (kind) {
            case 1:
                m_Hulls.m_Items[i].m_Kind = 1;
                break;
            case 2:
                m_Hulls.m_Items[i].m_Kind = 2;
                break;
            }
            reader->Read(&m_Hulls.m_Items[i].m_PlaneCount);
            reader->Read(&m_Hulls.m_Items[i].m_Flags);
            ReadVector(reader, &m_Hulls.m_Items[i].m_Center);
            ReadVector(reader, &m_Hulls.m_Items[i].m_Extent);
            AllocatePlanes(m_Hulls.m_Items[i]);
            AllocatePoints(m_Hulls.m_Items[i]);
            ConvexHull* hull = &m_Hulls.m_Items[i];
            nn::util::Vector3fType* planes = static_cast<nn::util::Vector3fType*>(hull->m_Planes);
            u32 planeCount = hull->m_PlaneCount;
            for (u32 j = 0; j < planeCount; j++) {
                planes[j] = reader->ReadVec3();
            }
            hull = &m_Hulls.m_Items[i];
            nn::util::Vector3fType* points = static_cast<nn::util::Vector3fType*>(hull->m_Points);
            planeCount = hull->m_PlaneCount;
            for (u32 j = 0; j < planeCount; j++) {
                points[j] = reader->ReadVec3();
            }
            ReadRows(reader, m_Hulls.m_Items[i].m_Rotation);
            if (m_Hulls.m_Items[i].m_Kind == 1) {
                reader->Read(&m_Hulls.m_Items[i].m_Option);
            } else {
                m_Hulls.m_Items[i].m_Option = 0;
            }
            math::Mtx43 rotation = MakeRotation(m_Hulls.m_Items[i].m_Rotation[0]);
            StoreRows(m_Hulls.m_Items[i].m_Rotation, rotation._m);
        }
    }

    // The per-shape arrays: a format version, then 16 bytes the loader skips.
    u8 bytes[4];
    reader->Read(&bytes);
    u32 version = MakeWord(bytes);
    reader->Skip(0x10);
    s32 total = m_Obbs.m_Count + m_Aabbs.m_Count + m_Hulls.m_Count;
    if (total > 0) {
        u32* nameOffsets = AllocArray<u32>(total);
        m_NameOffsets = nameOffsets;
        for (s32 i = 0; i < total; i++) {
            reader->Read(&nameOffsets[i]);
        }
        u64* wide = AllocArray<u64>(total);
        m_Attributes = wide;
        if (version == 1) {
            for (s32 i = 0; i < total; i++) {
                reader->Read(&wide[i]);
            }
        } else {
            // The older files keep 32-bit attributes.
            u32* attributes = AllocArray<u32>(total);
            for (s32 i = 0; i < total; i++) {
                reader->Read(&attributes[i]);
            }
            for (s32 i = 0; i < total; i++) {
                m_Attributes[i] = attributes[i];
            }
            delete[] attributes;
        }
        u16* groups = AllocArray<u16>(total);
        m_Groups = groups;
        for (s32 i = 0; i < total; i++) {
            reader->Read(&groups[i]);
        }
    }

    // The pool of names.
    reader->Read(&m_NamePoolSize);
    u32 size = m_NamePoolSize;
    if (size != 0) {
        char* names = AllocArray<char>(size);
        m_NamePool = names;
        for (u32 i = 0; i < size; i++) {
            reader->Read(&names[i]);
        }
    }
}

void SetDisableMeshCollision(const char* name, CCollisionScene* scene, bool disable, bool withGroup) {
    u16* group;
    s32 index = scene->m_Parts.Find(name);
    if (index >= 0) {
        scene->m_Parts.m_Disabled[index] = disable;
        group = &scene->m_Parts.m_Groups[index];
    } else if ((index = scene->FindMesh(name)) >= 0) {
        CMeshWiiU* mesh = scene->GetMesh(index);
        mesh->m_Disabled = disable;
        // Only the model's own meshes carry a group.
        if (index >= (s32)scene->m_Model.m_MeshCount) {
            return;
        }
        group = &scene->GetMesh(index)->m_Group;
    } else {
        CBShapeData& data = scene->m_ShapeData;
        if (data.m_NameOffsets == nullptr) {
            return;
        }
        if ((index = data.FindAabb(name)) >= 0) {
            data.m_Aabbs.SetDisable(index, disable);
        } else if ((index = data.FindObb(name)) >= 0) {
            data.m_Obbs.SetDisable(index, disable);
        } else if ((index = data.FindHull(name)) >= 0) {
            data.m_Hulls.SetDisable(index, disable);
        } else {
            return;
        }
        group = &data.m_Groups[index];
    }
    if (!withGroup) {
        return;
    }
    for (u32 node = 0; node < scene->m_GroupNodeCount; node++) {
        if (*group != scene->m_GroupNodes[node].m_Group) {
            continue;
        }
        u32 count = scene->m_GroupNodes[node].m_MemberCount;
        for (u32 i = 0; i < count; i++) {
            u32 member = node + i + 1;
            u16 id = scene->m_GroupNodes[member].m_Group;
            s32 found;
            if ((found = scene->m_Parts.FindGroup(id)) >= 0) {
                scene->m_Parts.m_Disabled[found] = disable;
            } else if ((found = scene->FindMeshGroup(id)) >= 0) {
                scene->GetMesh(found)->m_Disabled = disable;
            } else {
                CBShapeData& data = scene->m_ShapeData;
                if (data.m_Groups != nullptr) {
                    found = -1;
                    for (u32 j = 0; j < data.m_Aabbs.m_Count; j++) {
                        if (data.m_Groups[j] == id) {
                            found = j;
                            break;
                        }
                    }
                    if (found >= 0) {
                        data.m_Aabbs.SetDisable(found, disable);
                    } else if ((found = data.FindObbGroup(id)) >= 0) {
                        data.m_Obbs.SetDisable(found, disable);
                    } else if ((found = data.FindHullGroup(id)) >= 0) {
                        data.m_Hulls.SetDisable(found, disable);
                    }
                }
            }
            count += scene->m_GroupNodes[member].m_MemberCount;
        }
        return;
    }
}

/** Shape `index` of each list, counting this data's shapes first, then each child's. */
CBShapeData::Shape CBShapeData::GetAabb(u64 index) const {
    if (index < m_Aabbs.m_Count) {
        Shape shape;
        shape.m_Aabb = &m_Aabbs.m_Items[index];
        shape.m_Mark = &m_Aabbs.m_Marks[index];
        shape.m_Index = index;
        shape.m_Attribute = &m_Attributes[(u32)index];
        shape.m_Group = &m_Groups[(u32)index];
        if (m_Name == "") {
            shape.m_Name = GetShapeName(index);
        } else {
            shape.m_Name = m_Name + "/" + GetShapeName(index);
        }
        return shape;
    }
    index -= m_Aabbs.m_Count;
    for (u64 i = 0; i < m_Children.size(); i++) {
        u64 count = m_Children[i]->CountAabbs();
        if (index < count) {
            return m_Children[i]->GetAabb(index);
        }
        index -= count;
    }
    return Shape();
}

/** Turned box `index` with its name, attribute and group; an empty shape when there is none. */
CBShapeData::Shape CBShapeData::GetObb(u64 index) const {
    if (index < m_Obbs.m_Count) {
        Shape shape;
        shape.m_Obb = &m_Obbs.m_Items[index];
        shape.m_Mark = &m_Obbs.m_Marks[index];
        u32 shapeIndex = m_Aabbs.m_Count + index;
        shape.m_Index = shapeIndex;
        shape.m_Attribute = &m_Attributes[shapeIndex];
        shape.m_Group = &m_Groups[shapeIndex];
        if (m_Name == "") {
            shape.m_Name = GetShapeName(shapeIndex);
        } else {
            shape.m_Name = m_Name + "/" + GetShapeName(shapeIndex);
        }
        return shape;
    }
    index -= m_Obbs.m_Count;
    for (u64 i = 0; i < m_Children.size(); i++) {
        u64 count = m_Children[i]->CountObbs();
        if (index < count) {
            return m_Children[i]->GetObb(index);
        }
        index -= count;
    }
    return Shape();
}

/** Hull `index` with its name, attribute and group; an empty shape when there is none. */
CBShapeData::Shape CBShapeData::GetHull(u64 index) const {
    if (index < m_Hulls.m_Count) {
        Shape shape;
        shape.m_Hull = &m_Hulls.m_Items[index];
        shape.m_Mark = &m_Hulls.m_Marks[index];
        u32 shapeIndex = m_Aabbs.m_Count + index + m_Obbs.m_Count;
        shape.m_Index = shapeIndex;
        shape.m_Attribute = &m_Attributes[shapeIndex];
        shape.m_Group = &m_Groups[shapeIndex];
        if (m_Name == "") {
            shape.m_Name = GetShapeName(shapeIndex);
        } else {
            shape.m_Name = m_Name + "/" + GetShapeName(shapeIndex);
        }
        return shape;
    }
    index -= m_Hulls.m_Count;
    for (u64 i = 0; i < m_Children.size(); i++) {
        u64 count = m_Children[i]->CountHulls();
        if (index < count) {
            return m_Children[i]->GetHull(index);
        }
        index -= count;
    }
    return Shape();
}

/** The full name of a bounding shape, or an empty string. */
std::string CCollisionScene::GetShapeName(const ShapeRef& ref) const {
    const CBShapeData& data = m_ShapeData;
    std::string name;
    switch (ref.m_Kind) {
    case SHAPE_AABB:
        name = data.GetAabb(ref.m_Index).m_Name.c_str();
        break;
    case SHAPE_OBB:
        name = data.GetObb(ref.m_Index).m_Name.c_str();
        break;
    case SHAPE_HULL:
        name = data.GetHull(ref.m_Index).m_Name.c_str();
        break;
    }
    return name;
}

u32 FindShapesAt(const math::Vec3& pos, CCollisionScene* scene, ShapeHit* hits, u32 max) {
    const CBShapeData& data = scene->m_ShapeData;
    u32 found = 0;

    u32 count = data.CountAabbs();
    for (u32 i = 0; i < count; i++) {
        CBShapeData::Shape shape = data.GetAabb(i);
        if (*shape.m_Mark != 0xff) {
            continue;
        }
        const CBShapeData::Aabb* aabb = shape.m_Aabb;
        float32x4_t p = pos._v;
        // FAKE: keeps main's one `ldr q` of the point and its lane moves.
        FAKE_KEEP_VECTOR(p);
        f32 x = aabb->m_Center.x;
        f32 y = aabb->m_Center.y;
        f32 z = aabb->m_Center.z;
        f32 radius = aabb->m_Radius;
        math::Vec3 diff(x - vgetq_lane_f32(p, 0), y - vgetq_lane_f32(p, 1), z - vgetq_lane_f32(p, 2));
        if (diff.LengthSquared() < radius * radius) {
            if (found >= max) {
                return max;
            }
            ShapeHit& hit = hits[found++];
            hit.m_Kind = CCollisionScene::SHAPE_AABB;
            hit.m_Index = i;
            hit.m_Attribute = *shape.m_Attribute;
            hit.m_Depth = -1.0f;
        }
    }

    count = data.CountObbs();
    for (u32 i = 0; i < count; i++) {
        CBShapeData::Shape shape = data.GetObb(i);
        if (*shape.m_Mark != 0xff) {
            continue;
        }
        const CBShapeData::Obb* obb = shape.m_Obb;
        // The point in the box's space.
        float32x4_t offset = vsubq_f32(pos._v, obb->m_Center._v);
        float32x4x4_t axes;
        nn::util::neon::MatrixTranspose4x3(&axes, obb->m_Axes[0]._v, obb->m_Axes[1]._v, obb->m_Axes[2]._v);
        float32x4_t local = nn::util::neon::VectorTransform(offset, axes);
        // FAKE: main loads the half size after the transform, not paired with the axes.
        FAKE_BARRIER_VOLATILE();
        float32x4_t half = obb->m_HalfSize._v;
        f32 z = vgetq_lane_f32(local, 2);
        f32 x = vgetq_lane_f32(local, 0);
        f32 y = vgetq_lane_f32(local, 1);
        if (!(z > vgetq_lane_f32(half, 2) || z < -vgetq_lane_f32(half, 2) ||
              x > vgetq_lane_f32(half, 0) || x < -vgetq_lane_f32(half, 0) ||
              y > vgetq_lane_f32(half, 1) || y < -vgetq_lane_f32(half, 1))) {
            if (found >= max) {
                return max;
            }
            ShapeHit& hit = hits[found++];
            hit.m_Kind = CCollisionScene::SHAPE_OBB;
            hit.m_Index = i;
            hit.m_Attribute = *shape.m_Attribute;
            hit.m_Depth = -1.0f;
            // The height of the point above the bottom of the box.
            hit.m_Depth = pos.get_y() - (vgetq_lane_f32(obb->m_Center._v, 1) - vgetq_lane_f32(obb->m_HalfSize._v, 1));
        }
    }

    count = data.CountHulls();
    for (u32 i = 0; i < count; i++) {
        CBShapeData::Shape shape = data.GetHull(i);
        if (*shape.m_Mark != 0xff) {
            continue;
        }
        const ConvexHull* hull = shape.m_Hull;
        const nn::util::Vector3fType* points = static_cast<const nn::util::Vector3fType*>(hull->m_Points);
        const nn::util::Vector3fType* normals = static_cast<const nn::util::Vector3fType*>(hull->m_Planes);
        // The point is in the hull when it is behind every plane. The flag stays set when the loop
        // stops at a plane the point is in front of.
        u32 planeCount = hull->m_PlaneCount;
        bool outside = planeCount > 0;
        f32 distance;
        for (u64 plane = 0; plane != planeCount;) {
            {
                float32x4_t offset = vsetq_lane_f32(0.0f, vsubq_f32(pos._v, points[plane]._v), 3);
                float32x4_t product = vmulq_f32(normals[plane]._v, offset);
                float32x2_t sum = vadd_f32(vget_high_f32(product), vget_low_f32(product));
                distance = vget_lane_f32(vpadd_f32(sum, sum), 0);
            }
            if (distance > 0.0f) {
                break;
            }
            plane++;
            outside = plane < planeCount;
        }
        if (!outside) {
            if (found >= max) {
                return max;
            }
            ShapeHit& hit = hits[found++];
            hit.m_Kind = CCollisionScene::SHAPE_HULL;
            hit.m_Index = i;
            hit.m_Attribute = *shape.m_Attribute;
            hit.m_Depth = -1.0f;
        }
    }
    return found;
}

/** The face filters of the segment checks (CheckSegmentFiltered): true skips the face. */
bool IsNotFloorFace(const math::Vec3& normal) {
    f32 y = normal.get_y();
    return collision::dbg::g_DebugFlag.m_FloorNormalY >= y;
}

bool IsUpwardFace(const math::Vec3& normal) {
    return normal.get_y() > 0.0f;
}

bool IsNotWallFace(const math::Vec3& normal) {
    f32 y = normal.get_y();
    f32 limit = collision::dbg::g_DebugFlag.m_FloorNormalY;
    return !(limit >= y) || !(y >= -limit);
}

/** Lowers the corner `min` / raises the corner `max` of a box to hold `pos`. */
static inline void ExtendMin(math::Vec3* min, const math::Vec3& pos) {
    min->set_x((pos.get_x() < min->get_x() ? pos : *min).get_x());
    min->set_y((pos.get_y() < min->get_y() ? pos : *min).get_y());
    min->set_z((pos.get_z() < min->get_z() ? pos : *min).get_z());
}
static inline void ExtendMax(math::Vec3* max, const math::Vec3& pos) {
    max->set_x((max->get_x() < pos.get_x() ? pos : *max).get_x());
    max->set_y((max->get_y() < pos.get_y() ? pos : *max).get_y());
    max->set_z((max->get_z() < pos.get_z() ? pos : *max).get_z());
}

/** The part of the scene's face `face`, out of `count`. */
static inline u32 FindPart(const CCollisionSceneWiiU& scene, u32 count, u32 face) {
    if (count < 2) {
        return 0;
    }
    if (scene.m_FaceWords != nullptr) {
        return scene.m_FaceWords[face];
    }
    for (u32 part = 1; part != count; part++) {
        if (scene.m_Parts.m_FaceStarts[part] > face) {
            return part - 1;
        }
    }
    return count - 1;
}

// FAKE: noescape: the function doesn't keep the pointer, which clang can't see from here.
bool HitSegmentMeshes(const math::Vec3* startPos, const math::Vec3* endPos,
                      __attribute__((noescape)) CFaceHitQuery* result, void* work,
                      const CCollisionScene* scene, bool twoSided, u64 exclude, u64 mask,
                      const SegmentHitInfo* ignore, FaceFilter filter) {
    const math::Vec3& start = *startPos;
    const math::Vec3& end = *endPos;
    struct RayWalk {
        bool m_Active;
        u8 pad_01[0x0f];
        math::Vec3 m_Min;
        math::Vec3 m_Max;
    };

    const CCollisionSceneWiiU* sceneW = static_cast<const CCollisionSceneWiiU*>(scene);
    math::Vec3 delta = end - start;
    float32x2_t dot = nn::util::neon::VectorDot(delta._v, delta._v);
    f32 lengthSquared = vget_lane_f32(dot, 0);
    float32x4_t lengthSquaredV = vcombine_f32(dot, dot);
    u32 hit = 0;
    // One way out: the empty segment leaves through the same return.
    do {
        if (lengthSquared == 0.0f) {
            break;
        }

        math::Vec3 segSum = end + start;
        math::Vec3 dir;
        dir = delta;
        dir.Normalize();

        math::Vec3 walkDir;
        math::Vec3 walkPos;
        RayWalk walk;
        walk.m_Max = start;
        walk.m_Min = start;
        ExtendMin(&walk.m_Min, end);
        ExtendMax(&walk.m_Max, end);
        walk.m_Active = true;
        static_cast<nn::util::Vector3fType&>(walkPos) = start;
        static_cast<nn::util::Vector3fType&>(walkDir) = dir;

        f32 t = 0.0f;
        math::Vec3 normal;
        float32x4_t lengthV;
        f32 nearest = 1e11f;

        {
            std::vector<u32> meshes;
            bool all = true;
            if (sceneW->m_FaceLists != nullptr) {
                meshes = sceneW->m_FaceLists->GetEntries(walk.m_Min, walk.m_Max);
                all = meshes.empty();
            }
            // FAKE: the size by its unsigned byte count: main shifts it with lsr as a 64-bit value.
            u64 meshBytes = reinterpret_cast<const u8*>(meshes.data() + meshes.size()) -
                            reinterpret_cast<const u8*>(meshes.data());
            u32 count = static_cast<u32>(all ? sceneW->GetMeshCount() : meshBytes / sizeof(u32));
            lengthV = vsqrtq_f32(lengthSquaredV);

            if (count != 0) {
                // FAKE: four times 0.5, hidden: only the order of the two constants.
                float32x4_t halves = vreinterpretq_f32_u32(vdupq_n_u32(__builtin_annotation(0x3f000000u, "fake")));
                f32 halfLen = vgetq_lane_f32(lengthV, 0) * 0.5f;
                math::Vec3 segMid(vmulq_f32(segSum._v, halves));
                for (u32 i = 0; i < count; i++) {
                    u32 index = all ? i : meshes[static_cast<s32>(i)];
                    const CMeshWiiU* mesh = sceneW->GetMesh(index);
                    if (mesh->m_Disabled) {
                        continue;
                    }
                    u64 meshAttr = mesh->m_Attribute;
                    if ((meshAttr & exclude) != 0) {
                        continue;
                    }
                    if (mask != 0 && (meshAttr & mask) == 0) {
                        continue;
                    }
                    math::Vec3 meshCenter = mesh->m_Origin + mesh->m_WorldCenter;
                    f32 distSquared = (meshCenter - segMid).LengthSquared();
                    f32 maxDist = halfLen + mesh->m_Radius * mesh->m_Scale;
                    if (distSquared > maxDist * maxDist) {
                        continue;
                    }

                    bool isNonUniform = mesh->m_IsNonUniform;
                    bool isTransformed = mesh->m_IsTransformed;
                    bool isScaled = mesh->m_IsScaled;
                    bool needWorldNormal = isNonUniform || isTransformed;
                    bool isMoved = isTransformed || isScaled;

                    math::Vec3 relStart = start - mesh->m_Origin;
                    math::Vec3 relEnd = end - mesh->m_Origin;
                    math::Vec3 localStart;
                    math::Vec3 localEnd;
                    localStart = relStart;
                    localEnd = relEnd;
                    if (isMoved) {
                        math::Mtx43 normalMtx;
                        mesh->GetNormalMatrix(&normalMtx);
                        localStart = normalMtx.Transform(relStart);
                        localEnd = normalMtx.Transform(relEnd);
                    }

                    math::Vec3 localMin;
                    localMin = localStart;
                    math::Vec3 localMax;
                    localMax = localStart;
                    localMax.set_x((localEnd.get_x() > localStart.get_x() ? localEnd : localMax).get_x());
                    if (localMax.get_x() < mesh->m_Min.get_x()) {
                        continue;
                    }
                    localMin.set_x((localStart.get_x() > localEnd.get_x() ? localEnd : localMin).get_x());
                    if (localMin.get_x() > mesh->m_Max.get_x()) {
                        continue;
                    }
                    // FAKE: the hints stand for two even tests each; both corners are made first.
                    localMax.set_y((localEnd.get_y() > localStart.get_y() ? localEnd : localMax).get_y());
                    localMin.set_y((localStart.get_y() > localEnd.get_y() ? localEnd : localMin).get_y());
                    if (__builtin_expect_with_probability(localMax.get_y() < mesh->m_Min.get_y() ||
                                                              localMin.get_y() > mesh->m_Max.get_y(), 1, 0.75)) {
                        continue;
                    }
                    localMin.set_z((localStart.get_z() > localEnd.get_z() ? localEnd : localMin).get_z());
                    localMax.set_z((localEnd.get_z() > localStart.get_z() ? localEnd : localMax).get_z());
                    // FAKE: branch weight: it decides the order of the blocks.
                    if (__builtin_expect_with_probability(localMax.get_z() < mesh->m_Min.get_z() ||
                                                              localMin.get_z() > mesh->m_Max.get_z(), 1, 0.75)) {
                        continue;
                    }
                    math::Vec3 localDelta = localStart - localEnd;
                    bool hasFilter = filter != nullptr;
                    // FAKE: the comparison is always true; it keeps the flag's widening inside the loop, as
                    // the other annotations keep main's and, ubfx and orr.
                    bool both = twoSided & (__builtin_annotation(index, "fake") == index);
                    u32 side = static_cast<u32>(both);
                    u32 bit = static_cast<u32>(__builtin_annotation(meshAttr << 58, "fake") >> 63);
                    u32 checkTwoSided = __builtin_annotation(side | bit, "fake");
                    bool filterBefore = !needWorldNormal && hasFilter;
                    bool filterAfter = needWorldNormal && hasFilter;
                    if (mesh->m_FaceCount == 0) {
                        continue;
                    }

                    for (u32 f = 0; f < mesh->m_FaceCount; f++) {
                        if (ignore != nullptr && ignore->m_Mesh >= 0 &&
                            index == static_cast<u16>(ignore->m_Mesh) && f == ignore->m_Face) {
                            continue;
                        }
                        const CMeshT::Face& face = mesh->m_Faces[f];
                        u32 a = face.m_Indices[0];
                        u32 b = face.m_Indices[1];
                        u32 c = face.m_Indices[2];
                        normal = *reinterpret_cast<const math::Vec3*>(face.m_Normal);
                        f32 dot = localDelta.Dot(normal);
                        if (checkTwoSided != 0) {
                            if (dot < 0.0f) {
                                normal = -normal;
                                std::swap(b, c);
                            }
                        } else if (dot < 0.0f) {
                            continue;
                        }
                        if (filterBefore && filter(normal)) {
                            continue;
                        }
                        const math::Vec3& va = reinterpret_cast<const math::Vec3&>(mesh->m_Vertices[a]);
                        const math::Vec3& vb = reinterpret_cast<const math::Vec3&>(mesh->m_Vertices[b]);
                        const math::Vec3& vc = reinterpret_cast<const math::Vec3&>(mesh->m_Vertices[c]);
                        if (IntersectSegmentTriangleInline(localStart, localDelta, va, vb, vc, &t) &&
                            t < nearest && t > 0.0f) {
                            if (isNonUniform) {
                                math::Vec3 wa = mesh->m_Matrix.Transform(va);
                                math::Vec3 wb = mesh->m_Matrix.Transform(vb);
                                math::Vec3 wc = mesh->m_Matrix.Transform(vc);
                                wa._v = vsetq_lane_f32(0.0f, wa._v, 3);
                                wb._v = vsetq_lane_f32(0.0f, wb._v, 3);
                                wc._v = vsetq_lane_f32(0.0f, wc._v, 3);
                                normal = CalcTriangleNormal(wa, wb, wc);
                            } else if (isTransformed) {
                                normal = mesh->m_InvMatrix.Transform(normal);
                            }
                            if (filterAfter && filter(normal)) {
                                continue;
                            }
                            nearest = t;
                            result->m_Time = t;
                            result->m_Normal._v = vsetq_lane_f32(0.0f, normal._v, 3);
                            result->m_Pos._v = vsetq_lane_f32(0.0f, (start + (end - start) * t)._v, 3);
                            CFaceHitQuery::FaceInfo info;
                            info.m_Attribute = mesh->m_Attribute;
                            info.m_PartWord = mesh->m_Flags;
                            info.m_Face = f;
                            result->m_Info.m_Mesh = static_cast<s16>(index);
                            result->m_Info.m_Behind = false;
                            result->m_Info.m_Reversed = false;
                            result->m_Info.m_Attribute = info.m_Attribute;
                            result->m_Info.m_PartWord = info.m_PartWord;
                            result->m_Info.m_Face = info.m_Face;
                            hit = 1;
                        }
                    }
                }
            }
        }

        // Walk the scene's octree/quadtree along the segment.
        CTreeWiiU* tree = static_cast<CTreeWiiU*>(work);
        f32 length = vgetq_lane_f32(lengthV, 0);
        math::Vec3 back = start - end;
        if (length > 0.0f) {
            f32 walked = 0.0f;
            bool atEnd = false;
            s32 steps = 0;
            bool stepOut = false;
            while (walked < length) {
                math::Vec3 pos(walkPos._v);
                CTreeNode* root = tree->m_Root;
                CTreeNode* leaf = nullptr;
                if (root != nullptr) {
                    f32 x = pos.get_x();
                    f32 y = pos.get_y();
                    f32 z = pos.get_z();
                    f32 r = root->m_Size;
                    s32 plane = static_cast<s32>(tree->m_Dimension);
                    bool inRoot;
                    switch (plane) {
                    case 2:
                        inRoot = root->m_Center.get_z() - r <= z && root->m_Center.get_z() + r >= z &&
                                 root->m_Center.get_y() - r <= y && root->m_Center.get_y() + r >= y;
                        break;
                    case 1:
                        inRoot = root->m_Center.get_x() - r <= x && root->m_Center.get_x() + r >= x &&
                                 root->m_Center.get_y() - r <= y && root->m_Center.get_y() + r >= y;
                        break;
                    case 0:
                        inRoot = root->m_Center.get_x() - r <= x && root->m_Center.get_x() + r >= x &&
                                 root->m_Center.get_z() - r <= z && root->m_Center.get_z() + r >= z;
                        break;
                    default:
                        inRoot = root->m_Center.get_x() - r <= x && root->m_Center.get_x() + r >= x &&
                                 root->m_Center.get_y() - r <= y && root->m_Center.get_y() + r >= y &&
                                 root->m_Center.get_z() - r <= z && root->m_Center.get_z() + r >= z;
                        break;
                    }
                    if (inRoot) {
                        FindTreeLeaf(x, y, z, plane, root, &leaf);
                    }
                }
                if (leaf != nullptr) {
                    u32 faceCount = leaf->m_Faces.m_Count;
                    for (u32 fi = 0; fi < faceCount; fi++) {
                        if (fi >= leaf->m_Faces.m_Count) {
                            continue;
                        }
                        u32 faceIdx = leaf->m_Faces.m_Data[fi];
                        if (static_cast<s32>(faceIdx) < 0) {
                            continue;
                        }
                        if (ignore != nullptr && ignore->m_Mesh == -1 && ignore->m_Face == faceIdx) {
                            continue;
                        }
                        u32 partCount = sceneW->m_Parts.m_Count;
                        u32 part = FindPart(*sceneW, partCount, faceIdx);
                        if (sceneW->m_Parts.m_Disabled[partCount > part ? part : partCount - 1] != 0) {
                            continue;
                        }
                        u64 attr = sceneW->m_Parts.m_Attributes[partCount > part ? part : partCount - 1];
                        if ((attr & exclude) != 0) {
                            continue;
                        }
                        if (mask != 0 && (attr & mask) == 0) {
                            continue;
                        }
                        if (!sceneW->IsFaceNear(faceIdx, walk.m_Min, walk.m_Max)) {
                            continue;
                        }
                        if (walk.m_Max.get_y() < sceneW->GetFaceBottom(part, faceIdx) ||
                            walk.m_Min.get_y() > sceneW->GetFaceTop(part, faceIdx)) {
                            continue;
                        }
                        f32 offsetY = sceneW->m_PartOffsetY[part];
                        const CMeshT::Face& face = sceneW->m_Mesh.m_Faces[faceIdx];
                        u32 a = face.m_Indices[0];
                        u32 b = face.m_Indices[1];
                        u32 c = face.m_Indices[2];
                        const math::Vec3* faceNormal = reinterpret_cast<const math::Vec3*>(face.m_Normal);
                        bool reversible = twoSided || (attr & 0x20) != 0;
                        if (reversible) {
                            if (back.Dot(*faceNormal) < 0.0f) {
                                normal = -*faceNormal;
                                faceNormal = &normal;
                                u32 last = c;
                                c = b;
                                b = last;
                            }
                        }
                        if (filter != nullptr && filter(*faceNormal)) {
                            continue;
                        }
                        bool found;
                        if (offsetY == 0.0f) {
                            found = IntersectSegmentTriangleInline(
                                start, back, reinterpret_cast<const math::Vec3&>(sceneW->m_Mesh.m_Vertices[a]),
                                reinterpret_cast<const math::Vec3&>(sceneW->m_Mesh.m_Vertices[b]),
                                reinterpret_cast<const math::Vec3&>(sceneW->m_Mesh.m_Vertices[c]), &t);
                        } else {
                            CMeshT::Vertex va = sceneW->m_Mesh.m_Vertices[a];
                            va.m_Pos[1] += offsetY;
                            CMeshT::Vertex vb = sceneW->m_Mesh.m_Vertices[b];
                            vb.m_Pos[1] += offsetY;
                            CMeshT::Vertex vc = sceneW->m_Mesh.m_Vertices[c];
                            vc.m_Pos[1] += offsetY;
                            found = IntersectSegmentTriangle(start, back, reinterpret_cast<const math::Vec3&>(va),
                                                             reinterpret_cast<const math::Vec3&>(vb),
                                                             reinterpret_cast<const math::Vec3&>(vc), &t);
                        }
                        if (found && t < nearest && t > 0.0f) {
                            nearest = t;
                            result->m_Time = t;
                            static_cast<math::Vec3&>(result->m_Normal) = *faceNormal;
                            result->m_Pos._v = vsetq_lane_f32(0.0f, (start + (end - start) * t)._v, 3);
                            u64 partAttribute = 
                                sceneW->m_Parts.m_Attributes[sceneW->m_Parts.m_Count > part ? part : sceneW->m_Parts.m_Count - 1];
                            u32 partWord = 
                                sceneW->m_Parts.m_Flags[sceneW->m_Parts.m_Count > part ? part : sceneW->m_Parts.m_Count - 1];
                            result->m_Info.m_Mesh = -1;
                            result->m_Info.m_Behind = false;
                            result->m_Info.m_Reversed = false;
                            result->m_Info.m_Attribute = partAttribute;
                            result->m_Info.m_PartWord = partWord;
                            result->m_Info.m_Face = faceIdx;
                            hit = 1;
                        }
                    }
                    f32 extentVal = leaf->m_Size * 1.5f;
                    math::Vec3 extent;
                    math::Vec3 nextPos;
                    extent.set_z(extentVal);
                    extent._v = __builtin_shufflevector(extent._v, extent._v, 2, 2, 2, 3);
                    if (tree->m_Dimension != 3) {
                        extent.set_y(extentVal * 99999.0f);
                    }
                    if (!IntersectRayAABB(&walkPos, &walkDir, &leaf->m_Center, &extent, &nextPos)) {
                        break;
                    }
                    math::Vec3 stepVec = nextPos - walkPos;
                    if (stepVec.LengthSquared() == 0.0f) {
                        break;
                    }
                    walkPos._v = vsetq_lane_f32(0.0f, nextPos._v, 3);
                    walked += stepVec.Length();
                    stepOut = true;
                } else {
                    if (stepOut || steps > 200 || atEnd) {
                        break;
                    }
                    f32 rem = length - walked;
                    atEnd = rem < 1.5f;
                    f32 range = tree->m_Range;
                    f32 step = (atEnd ? rem : 1.5f) * range;
                    steps++;
                    walkPos += math::Vec3(walkDir.get_x() * step, walkDir.get_y() * step, walkDir.get_z() * step);
                    walked += range * walkDir.Length();
                    stepOut = false;
                }
            }
        }
    } while (false);
    return hit & 1;
}

/** The body of IntersectSegmentTriangle, for the sites where main inlines it. */
// FAKE: main inlines IntersectSegmentTriangle into HitSegmentMeshes' first test and into
// the test of a face list but calls it out of line for HitSegmentMeshes' back-face test.
inline __attribute__((always_inline)) bool IntersectSegmentTriangleInline(
    const math::Vec3& start, const math::Vec3& delta, const math::Vec3& a, const math::Vec3& b,
    const math::Vec3& c, f32* t) {
    math::Vec3 ab = b - a;
    math::Vec3 ac = c - a;
    math::Vec3 normal = ab.Cross(ac);
    f32 denom = delta.Dot(normal);
    if (denom <= 0.0f) {
        return false;
    }
    math::Vec3 toStart = start - a;
    *t = normal.Dot(toStart);
    if (*t < 0.0f || *t > denom) {
        return false;
    }
    math::Vec3 e = delta.Cross(toStart);
    e._v = vsetq_lane_f32(0.0f, e._v, 3);
    f32 v = ac.Dot(e);
    if (v < 0.0f || v > denom) {
        return false;
    }
    f32 w = ab.Dot(e);
    if (w > 0.0f || v - w > denom) {
        return false;
    }
    *t = (1.0f / denom) * *t;
    return true;
}

// FAKE: noinline, so that it stays a call, as in main.
__attribute__((noinline)) bool IntersectSegmentTriangle(const math::Vec3& start, const math::Vec3& delta,
                                                        const math::Vec3& a, const math::Vec3& b,
                                                        const math::Vec3& c, f32* t) {
    math::Vec3 ab = b - a;
    math::Vec3 ac = c - a;
    math::Vec3 normal = ab.Cross(ac);
    f32 denom = delta.Dot(normal);
    if (denom <= 0.0f) {
        return false;
    }
    math::Vec3 toStart = start - a;
    *t = normal.Dot(toStart);
    if (*t < 0.0f || *t > denom) {
        return false;
    }
    math::Vec3 e = delta.Cross(toStart);
    e._v = vsetq_lane_f32(0.0f, e._v, 3);
    f32 v = ac.Dot(e);
    if (v < 0.0f || v > denom) {
        return false;
    }
    f32 w = ab.Dot(e);
    if (w > 0.0f || v - w > denom) {
        return false;
    }
    *t = (1.0f / denom) * *t;
    return true;
}

/** The normal of a degenerate triangle. */
static const math::Vec3 s_DefaultNormal(0.0f, 1.0f, 0.0f);

math::Vec3 CalcTriangleNormal(const math::Vec3& a, const math::Vec3& b, const math::Vec3& c) {
    math::Vec3 normal = (b - a).Cross(c - a);
    if (!normal.Normalize()) {
        normal = s_DefaultNormal;
    }
    // FAKE: main clears w after the select (set_z does); a Vec3 built from x, y and z shuffles.
    normal.set_z(normal.get_z());
    return normal;
}

bool HitSegmentFaceList(const math::Vec3& start, const math::Vec3& end, CFaceHitQuery* result,
                        const CFaceList* faces, bool twoSided, u64 exclude, FaceFilter filter, u64 mask) {
    math::Vec3 delta = end - start;
    if (delta.LengthSquared() == 0.0f) {
        return false;
    }
    math::Vec3 back = start - end;
    f32 nearest = 1e11f;
    const CFaceHitQuery::Face* hit = nullptr;
    // With no faces it goes straight to the no-hit return.
    u32 count = faces->m_Count;
    for (u32 i = 0; i < count; i++) {
        const CFaceHitQuery::Face& face = faces->m_Faces[static_cast<s32>(i)];
        math::Vec3 normal(face.m_Normal._v);
        // A normal x of 2 marks a face that was taken out.
        // FAKE: the weight, a little above the default 0.625, lets `exclude` keep its register across the
        // filter call.
        if (__builtin_expect_with_probability(normal.get_x() == 2.0f, 0, 0.65)) {
            continue;
        }
        u64 attribute = face.m_Info.m_Attribute;
        if ((attribute & exclude) != 0) {
            continue;
        }
        if (mask != 0 && (attribute & mask) == 0) {
            continue;
        }
        if (!twoSided) {
            f32 facing = delta.Dot(normal);
            if ((attribute & 0x20) == 0 && facing > 0.0f) {
                continue;
            }
        }
        // FAKE: the byte offset keeps the argument's address apart from the one the normal was
        // loaded from; main computes it again next to the call.
        if (face.m_Info.m_Mesh == -1 && filter != nullptr &&
            filter(*reinterpret_cast<const math::Vec3*>(reinterpret_cast<const u8*>(&face) +
                                                        offsetof(CFaceHitQuery::Face, m_Normal)))) {
            continue;
        }
        math::Vec3 a(face.m_Vertices[0]._v);
        math::Vec3 b(face.m_Vertices[1]._v);
        math::Vec3 c(face.m_Vertices[2]._v);
        f32 t;
        if (IntersectSegmentTriangleInline(start, back, a, b, c, &t) && t < nearest && t > 0.0f) {
            nearest = t;
            hit = &face;
        }
    }
    if (hit == nullptr) {
        return false;
    }
    result->m_Time = nearest;
    result->m_Normal._v = vsetq_lane_f32(vgetq_lane_f32(hit->m_Normal._v, 0), result->m_Normal._v, 0);
    result->m_Normal._v = vsetq_lane_f32(vgetq_lane_f32(hit->m_Normal._v, 1), result->m_Normal._v, 1);
    result->m_Normal._v = vsetq_lane_f32(vgetq_lane_f32(hit->m_Normal._v, 2), result->m_Normal._v, 2);
    result->m_Normal._v = vsetq_lane_f32(0.0f, result->m_Normal._v, 3);
    result->m_Pos._v = vsetq_lane_f32(0.0f, (start + (end - start) * nearest)._v, 3);
    result->m_Info = hit->m_Info;
    return true;
}

/** The segment-triangle test of the next unit: `start` may be moved, `t` gets the fraction. */
bool HitSegmentTriangle(math::Vec3* start, const math::Vec3& end, const nn::util::Vector3fType& a,
                        const nn::util::Vector3fType& b, const nn::util::Vector3fType& c,
                        const nn::util::Vector3fType& normal, f32* t, bool twoSided);

// FAKE: noinline keeps 10 cross-TU call sites out-of-line as in orig
__attribute__((noinline)) bool HitSegmentFaces(const math::Vec3& start, const math::Vec3& end, CFaceHitQuery* result,
                     CFaceList faces, const void* unused, const s32* indices, u64 exclude, u64 mask) {
    f32 nearest = 1e11f;
    const CFaceHitQuery::Face* hit = nullptr;
    math::Vec3 hitStart;
    math::Vec3 from = start;
    f32 t = 0.0f;
    for (s32 index = *indices; index != -1; index = *++indices) {
        const CFaceHitQuery::Face& face = faces.m_Faces[index];
        u64 attribute = face.m_Info.m_Attribute;
        if (((attribute & exclude) != 0) | ((mask != 0) & ((attribute & mask) == 0))) {
            continue;
        }
        from = start;
        if (HitSegmentTriangle(&from, end, face.m_Vertices[0], face.m_Vertices[1], face.m_Vertices[2],
                               face.m_Normal, &t, (face.m_Info.m_Attribute >> 5) & 1) &&
            t < nearest && t > 0.0f) {
            nearest = t;
            hit = &face;
            hitStart = from;
        }
    }
    if (hit == nullptr) {
        return false;
    }
    result->m_Time = nearest;
    result->m_Normal._v = vsetq_lane_f32(vgetq_lane_f32(hit->m_Normal._v, 0), result->m_Normal._v, 0);
    result->m_Normal._v = vsetq_lane_f32(vgetq_lane_f32(hit->m_Normal._v, 1), result->m_Normal._v, 1);
    result->m_Normal._v = vsetq_lane_f32(vgetq_lane_f32(hit->m_Normal._v, 2), result->m_Normal._v, 2);
    result->m_Normal._v = vsetq_lane_f32(0.0f, result->m_Normal._v, 3);
    result->m_Pos._v = vsetq_lane_f32(0.0f, (hitStart + (end - hitStart) * nearest)._v, 3);
    // The start the hit test moved, assigned as a Vec3 (w cleared) into the untyped work area.
    math::Vec3 work;
    work = hitStart;
    memcpy(result->m_Work, &work, sizeof(result->m_Work));
    result->m_Info = hit->m_Info;
    return true;
}

/**
 * Tests the capsule at `pos` turned by `mtx` against every face whose attribute has none of the bits of
 * `exclude` (and one of m_Mask, when that is set), and keeps the first hit.
 */
bool CFaceHitQuery::HitCapsule(f32 radius, f32 height, const math::Vec3& pos, const math::Mtx43& mtx, u64 exclude) {
    std::vector<Hit, MemAllocator<Hit>> hits;
    Face* faces = m_Faces;
    u32 count = m_FaceCount;
    nn::util::Vector3fType velocity;
    velocity._v = nn::util::neon::VectorZero();
    nn::util::Vector3fType up;
    up._v = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f);

    // The matrix into the capsule's space.
    float32x4x4_t inverse;
    nn::util::neon::MatrixTranspose4x3(&inverse, mtx._m.val[0], mtx._m.val[1], mtx._m.val[2]);

    // The middle of the capsule and the radius of the sphere around it.
    float32x4_t center = pos._v;
    f32 reach = radius;
    if (height > 0.0f) {
        f32 half = height * 0.5f;
        float32x4_t offset = nn::util::neon::VectorTransformNormal(nn::util::neon::VectorSet(0.0f, half, 0.0f), mtx._m);
        reach = half + radius;
        center = vaddq_f32(center, vsetq_lane_f32(0.0f, offset, 3));
    }

    for (u32 i = 0; i != count; i++) {
        u64 attribute = faces[static_cast<s32>(i)].m_Info.m_Attribute;
        if ((attribute & exclude) != 0) {
            continue;
        }
        if (m_Mask != 0 && (m_Mask & attribute) == 0) {
            continue;
        }
        CapsuleTriangleHit result;
        result.m_Hit = false;
        result.m_Time = 0.0f;
        result.m_Pos._v = nn::util::neon::VectorZero();
        result.m_Work[0] = 0;
        result.m_Work[1] = 0;

        nn::util::Vector3fType a;
        nn::util::Vector3fType b;
        nn::util::Vector3fType c;
        // Skip the faces whose plane is out of the capsule's reach.
        const Face& face = faces[static_cast<s32>(i)];
        float32x4_t product = vmulq_f32(face.m_Normal._v, vsubq_f32(face.m_Vertices[0]._v, center));
        float32x2_t sum = vadd_f32(vget_high_f32(product), vget_low_f32(product));
        if (std::fabs(vget_lane_f32(vpadd_f32(sum, sum), 0)) > reach) {
            continue;
        }

        a._v = vsubq_f32(face.m_Vertices[0]._v, pos._v);
        b._v = vsubq_f32(face.m_Vertices[1]._v, pos._v);
        c._v = vsubq_f32(face.m_Vertices[2]._v, pos._v);
        nn::util::Vector3fType normal = face.m_Normal;
        a._v = vsetq_lane_f32(0.0f, nn::util::neon::VectorTransformNormal(a._v, inverse), 3);
        b._v = vsetq_lane_f32(0.0f, nn::util::neon::VectorTransformNormal(b._v, inverse), 3);
        c._v = vsetq_lane_f32(0.0f, nn::util::neon::VectorTransformNormal(c._v, inverse), 3);
        normal._v = vsetq_lane_f32(0.0f, nn::util::neon::VectorTransformNormal(normal._v, inverse), 3);

        // FAKE: HitCapsuleTriangle through a forwarder the link inlines.
        if (TestCapsuleTriangle(radius, height, &result, &velocity, &a, &b, &c, &normal, &up)) {
            Hit hit;
            hit.m_Face = i;
            hit.m_Time = result.m_Time;
            float32x4_t d = vmulq_f32(a._v, normal._v);
            hit.m_Distance = vgetq_lane_f32(d, 0) + vgetq_lane_f32(d, 1) + vgetq_lane_f32(d, 2);
            static_cast<nn::util::Vector3fType&>(hit.m_Pos) = result.m_Pos;
            hit.m_Normal._v = normal._v;
            hit.m_Valid = true;
            hits.push_back(std::move(hit));
        }
    }

    std::sort(hits.begin(), hits.end());
    if (hits.empty()) {
        return false;
    }

    auto first = std::find_if(hits.begin(), hits.end(), [](const Hit& hit) { return hit.m_Valid; });
    if (first == hits.end() || first != hits.begin()) {
        return false;
    }

    const Hit& hit = hits.front();
    const Face& face = faces[hit.m_Face];
    m_Info = face.m_Info;
    m_Time = hit.m_Time;
    m_Normal._v = vsetq_lane_f32(vgetq_lane_f32(face.m_Normal._v, 0), m_Normal._v, 0);
    m_Normal._v = vsetq_lane_f32(vgetq_lane_f32(face.m_Normal._v, 1), m_Normal._v, 1);
    m_Normal._v = vsetq_lane_f32(vgetq_lane_f32(face.m_Normal._v, 2), m_Normal._v, 2);
    m_Normal._v = vsetq_lane_f32(0.0f, m_Normal._v, 3);
    m_Pos._v = vsetq_lane_f32(vgetq_lane_f32(hit.m_Pos._v, 0), m_Pos._v, 0);
    m_Pos._v = vsetq_lane_f32(vgetq_lane_f32(hit.m_Pos._v, 1), m_Pos._v, 1);
    m_Pos._v = vsetq_lane_f32(vgetq_lane_f32(hit.m_Pos._v, 2), m_Pos._v, 2);
    m_Pos._v = vsetq_lane_f32(0.0f, m_Pos._v, 3);
    // Back into the world.
    m_Pos._v = vsetq_lane_f32(0.0f, nn::util::neon::VectorTransformNormal(m_Pos._v, mtx._m), 3);
    m_Pos._v = vaddq_f32(pos._v, m_Pos._v);
    m_Work[0] = 0;
    m_Work[1] = 0;
    return true;
}

// The empty string the name lookups return for data without names.
static const char s_NoName[] = "";

// FAKE: FindMeshGroup64 keeps the mesh-group loop index in i64 and the extra-mesh lookup masks `(mesh -
// m_Model.m_MeshCount) & 0xffffffffULL` instead of calling FindMeshGroup + GetMesh (which narrows the
// subtraction to i32 in InstCombine); this lets LSR share `neg x12, x9` with the i64 loop exit test and
// choose the i64 `{0, +, -1}` IV (`mov x11, xzr; neg x12, x9; sub x11, x11, #1; cmp x12, x11; neg x12, x11;
// tbnz w12, #0x1f`) as in main.
static inline s64 FindMeshGroup64(const CCollisionScene* scene, u16 group) {
    for (u64 i = 0; i < scene->m_Model.m_MeshCount; i++) {
        if (scene->m_Model.m_Meshes[i].m_Group == group) {
            return i;
        }
    }
    return -1;
}

/**
 * The name of the first member of `node`'s group; parts are only looked at for a mesh node with
 * `withParts`.
 */
const char* CCollisionScene::GetGroupName(const GroupNode& node, bool withParts) const {
    u16 group = node.m_Group;
    if (node.m_Kind == KIND_PART) {
        s32 part = m_Parts.FindGroup(group);
        if (part < 0) {
            return nullptr;
        }
        if (m_Parts.m_NamePool == nullptr || m_Parts.m_NameOffsets == nullptr) {
            return s_NoName;
        }
        u32 name = part;
        if (name >= m_Parts.m_Count) {
            name = m_Parts.m_Count - 1;
        }
        return m_Parts.m_NamePool + m_Parts.m_NameOffsets[name];
    }
    if (node.m_Kind == KIND_MESH) {
        s64 mesh = FindMeshGroup64(this, group);
        if ((s32)mesh >= 0) {
            return ((u32)mesh < m_Model.m_MeshCount
                        ? &m_Model.m_Meshes[(u32)mesh]
                        : m_Model.m_ExtraMeshes[(mesh - m_Model.m_MeshCount) & 0xffffffffULL])
                ->m_Name;
        }
        if (!withParts) {
            return nullptr;
        }
        s32 part = m_Parts.FindGroup(group);
        if (part < 0) {
            return nullptr;
        }
        if (m_Parts.m_NamePool == nullptr || m_Parts.m_NameOffsets == nullptr) {
            return s_NoName;
        }
        u32 name = part;
        if (name >= m_Parts.m_Count) {
            name = m_Parts.m_Count - 1;
        }
        return m_Parts.m_NamePool + m_Parts.m_NameOffsets[name];
    }
    const CBShapeData& data = m_ShapeData;
    if (data.m_Groups == nullptr) {
        return nullptr;
    }
    s32 index = -1;
    for (u32 i = 0; i < data.m_Aabbs.m_Count; i++) {
        if (data.m_Groups[i] == group) {
            index = i;
            break;
        }
    }
    if (index >= 0) {
    } else if ((index = data.FindObbGroup(group)) >= 0) {
    } else if ((index = data.FindHullGroup(group)) >= 0) {
    } else {
        return nullptr;
    }
    if (data.m_Aabbs.m_Count + data.m_Obbs.m_Count + data.m_Hulls.m_Count <= (u32)index) {
        return nullptr;
    }
    return data.m_NamePool + data.m_NameOffsets[(u32)index];
}

bool IsInCollisionGroup(const char* group, const char* name, const CCollisionSceneWiiU* scene) {
    if (group == nullptr || name == nullptr) {
        return false;
    }
    u32 groupHash = crc32(0, group, strlen(group));
    u32 nameHash = crc32(0, name, strlen(name));
    u64 count = scene->m_GroupNodeCount;
    if (count == 0) {
        return false;
    }
    const auto* nodes = scene->m_GroupNodes;
    // One CRC-32 per group node, of its name, at the start of the Wii U scene's vector at 0x370.
    const u32* hashes = reinterpret_cast<const u32*>(scene->m_Buffer.data());
    s32 first = -1;
    for (u64 i = 0; i < count; i++) {
        const char* nodeName;
        if (hashes[i] == groupHash && (nodeName = scene->GetGroupName(nodes[i], true)) != nullptr &&
            strcmp(nodeName, group) == 0) {
            first = i;
            break;
        }
    }
    s32 last = -1;
    for (u64 i = 0; i < count; i++) {
        const char* nodeName;
        if (hashes[i] == nameHash && (nodeName = scene->GetGroupName(nodes[i], true)) != nullptr &&
            strcmp(nodeName, name) == 0) {
            last = i;
            break;
        }
    }
    if (first < 0 || first >= (s32)count) {
        return false;
    }
    if (last < 0 || last >= (s32)count) {
        return false;
    }
    if (first == last) {
        return true;
    }
    if (nodes[first].m_MemberCount == 0 || last < first) {
        return false;
    }
    // Walk the members of `first` depth first, keeping the members still to see per level.
    alignas(8) s32 pending[0x20];
    bool inside = false;
    s32 depth = 0;
    memset(&pending[1], 0, sizeof(pending) - sizeof(s32));
    pending[0] = 1;
    // FAKE: `node` is bound to x11: it takes its register after the two addresses into `pending`, as in main.
    register u64 node asm("x11") = (u32)first;
    for (;;) {
        while (pending[depth] <= 0 && depth >= 0) {
            depth--;
        }
        if (depth < 0) {
            return inside;
        }
        // FAKE: an empty asm hides `node` from the optimiser.
        FAKE_VALUE(node);
        pending[depth]--;
        u32 members = nodes[node].m_MemberCount;
        if (members != 0) {
            pending[++depth] = members;
        }
        inside = (u32)last <= node;
        if ((u32)++node == (u32)last + 1) {
            return inside;
        }
    }
}

/** Whether `v` lies within `size` of `center`. */
static inline bool IsInSpan(f32 v, f32 center, f32 size) {
    return center - size <= v && v <= center + size;
}

void FindTreeLeaf(f32 x, f32 y, f32 z, s32 plane, CTreeNode* node, CTreeNode** leaf) {
    if (*leaf != nullptr) {
        return;
    }
    bool hasChild = false;
    for (u32 i = 0; i < CTreeNode::CHILD_MAX; i++) {
        CTreeNode* child = node->m_Children[i];
        if (child == nullptr) {
            continue;
        }
        f32 size = child->m_Size;
        const math::Vec3& center = child->m_Center;
        if (plane == 2) {
            if (!IsInSpan(z, center.get_z(), size) || !IsInSpan(y, center.get_y(), size)) {
                hasChild = true;
                continue;
            }
        } else if (plane == 1) {
            if (!IsInSpan(x, center.get_x(), size) || !IsInSpan(y, center.get_y(), size)) {
                hasChild = true;
                continue;
            }
        } else if (plane == 0) {
            if (!IsInSpan(x, center.get_x(), size) || !IsInSpan(z, center.get_z(), size)) {
                hasChild = true;
                continue;
            }
        } else {
            if (!IsInSpan(x, center.get_x(), size) || !IsInSpan(y, center.get_y(), size) ||
                !IsInSpan(z, center.get_z(), size)) {
                hasChild = true;
                continue;
            }
        }
        FindTreeLeaf(x, y, z, plane, child, leaf);
        if (*leaf != nullptr) {
            return;
        }
        hasChild = true;
    }
    if (!hasChild) {
        *leaf = node;
    }
}
