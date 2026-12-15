#pragma once

// The bounding shapes of a map's collision data (global-namespace classes from RTTI: CBShapeData,
// the CBShapeDataWiiU that reads the Wii U format, and the ConvexHull it holds). The data keeps
// three lists of shapes (oriented boxes, axis-aligned boxes and convex hulls), then a hash, a name
// offset and a word for every shape and the pool of names; wld::fld::col::Manager looks shapes up
// by name. Member and slot names are invented (NAME_PROVENANCE.md).

#include <string.h>

#include <string>
#include <vector>

#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "types.h"

// A convex volume given by planes (0x90 bytes, 16-byte aligned: arrays of hulls carry the 16-byte
// cookie).
class alignas(16) ConvexHull {
public:
    // Clears everything but the matrix (inline in CBShapeDataWiiU::Load's new[]).
    ConvexHull()
        : m_Flags(0), m_PlaneCount(0), m_Kind(0), m_Option(0), m_Center(), m_Extent(),
          m_Planes(nullptr), m_Points(nullptr) {}
    virtual ~ConvexHull();  // 0x710020a564

    // The low byte of the file's word for the hull.
    u8 m_Flags;        // 0x08
    u8 pad_09[0x0c - 0x09];
    u32 m_PlaneCount;  // 0x0c
    // 1 or 2 as read from the file; any other value reads as 0.
    u32 m_Kind;        // 0x10
    // A word the file has only for kind 1 hulls (after the matrix).
    u32 m_Option;      // 0x14
    u8 pad_18[0x20 - 0x18];
    nn::util::Vector3fType m_Center;  // 0x20
    nn::util::Vector3fType m_Extent;  // 0x30
    // Two arrays of 16 bytes per plane, both made by the loader from the plane count.
    void* m_Planes;  // 0x40
    void* m_Points;  // 0x48
    // The hull's rotation: the file gives three angles in the first row, and the loader
    // replaces them with the matrix of those rotations (x, then y, then z).
    nn::util::Vector3fType m_Rotation[4];  // 0x50
};
static_assert(sizeof(ConvexHull) == 0x90, "ConvexHull layout");

class CBShapeData {
public:
    // A box with its matrix, built from three rotations when it is read (0x80 bytes).
    struct Obb {
        Obb() : m_Center(), m_Extent(), m_HalfSize() {}

        // The low byte of the file's word for the box.
        u8 m_Flags;                         // 0x00
        u8 pad_01[0x10 - 0x01];
        nn::util::Vector3fType m_Center;    // 0x10
        nn::util::Vector3fType m_Extent;    // 0x20
        nn::util::Vector3fType m_HalfSize;  // 0x30
        // The box's axes, one per row (a 4x3 matrix). The file gives three angles in the first
        // row; the loader replaces them with the matrix of those rotations (x, then y, then z).
        nn::util::Vector3fType m_Axes[3];   // 0x40
        nn::util::Vector3fType m_Translate; // 0x70
    };
    // A box without rotation (0x40 bytes).
    struct Aabb {
        Aabb() : m_Center(), m_Extent() {}

        // The low byte of the file's word for the box.
        u8 m_Flags;                 // 0x00
        u8 pad_01[0x10 - 0x01];
        nn::util::Float3 m_Center;  // 0x10
        u8 pad_1c[0x20 - 0x1c];
        nn::util::Vector3fType m_Extent;  // 0x20
        // The point query (FindShapesAt) tests the distance to the centre against this.
        f32 m_Radius;               // 0x30
        u8 pad_34[0x40 - 0x34];
    };

    // A counted array of shapes with a byte per shape that the loader sets to 0xff.
    template <typename T>
    struct List {
        List() : m_Count(0), m_Items(nullptr), m_Marks(nullptr) {}

        // Makes `count` shapes, all switched on, unless the list already has its arrays.
        void Allocate(u32 count) {
            if (m_Items != nullptr) {
                return;
            }
            m_Items = new T[count];
            m_Marks = new u8[count];
            for (u32 i = 0; i < count; i++) {
                m_Marks[i] = 0xff;
            }
            m_Count = count;
        }

        void Free() {
            delete[] m_Items;
            m_Items = nullptr;
            delete[] m_Marks;
            m_Marks = nullptr;
            m_Count = 0;
        }

        // Marks entry `index` switched off (0) or on (0xff).
        void SetDisable(s32 index, bool disable) {
            if (index < (s32)m_Count) {
                m_Marks[index] = disable ? 0 : 0xff;
            }
        }

        u32 m_Count;
        T* m_Items;
        u8* m_Marks;
    };

    // One shape of the data or of its children, found by its index in one of the three lists
    // (0x50 bytes).
    struct Shape {
        Shape()
            : m_Aabb(nullptr), m_Obb(nullptr), m_Hull(nullptr), m_Index(0), m_Mark(nullptr),
              m_Attribute(nullptr), m_Group(nullptr), m_Name() {}

        // One of the three is set.
        Aabb* m_Aabb;
        Obb* m_Obb;
        ConvexHull* m_Hull;
        u32 m_Index;  // in the per-shape arrays of the data holding the shape
        u8* m_Mark;
        u64* m_Attribute;
        u16* m_Group;
        // The shape's name, after the names of the data that hold it ("parent/child/shape").
        std::string m_Name;
    };

    CBShapeData()
        : m_Obbs(), m_Aabbs(), m_Hulls(), m_NameOffsets(nullptr), m_Attributes(nullptr),
          m_Groups(nullptr), m_NamePoolSize(0), m_NamePool(nullptr), m_Children(), m_Name() {}
    virtual ~CBShapeData();  // 0x710020a25c
    // The default data of the class (slot 2; CBShapeDataWiiU's is 0x710020a1b8).
    virtual CBShapeData* GetDefault() { return nullptr; }
    // Reads the shapes from the collision file (slot 3; CBShapeDataWiiU's is 0x7100208958).
    virtual void Load(void* stream) = 0;

    // The name of shape `index` of the per-shape arrays, or null.
    const char* GetShapeName(u32 index) const {
        if (index < m_Aabbs.m_Count + m_Obbs.m_Count + m_Hulls.m_Count) {
            return m_NamePool + m_NameOffsets[index];
        }
        return nullptr;
    }

    // The index of the shape `name` in each list (this data's shapes only), or -1.
    s32 FindAabb(const char* name) const {
        for (u32 i = 0; i < m_Aabbs.m_Count; i++) {
            if (strcmp(m_NamePool + m_NameOffsets[i], name) == 0) {
                return i;
            }
        }
        return -1;
    }
    s32 FindObb(const char* name) const {
        for (u32 i = 0; i < m_Obbs.m_Count; i++) {
            if (strcmp(m_NamePool + m_NameOffsets[m_Aabbs.m_Count + i], name) == 0) {
                return i;
            }
        }
        return -1;
    }
    s32 FindHull(const char* name) const {
        for (u32 i = 0; i < m_Hulls.m_Count; i++) {
            if (strcmp(m_NamePool + m_NameOffsets[m_Obbs.m_Count + m_Aabbs.m_Count + i], name) == 0) {
                return i;
            }
        }
        return -1;
    }
    // The index of the first shape of collision group `group` in each list, or -1.
    s32 FindAabbGroup(u16 group) const {
        for (u32 i = 0; i < m_Aabbs.m_Count; i++) {
            if (m_Groups[i] == group) {
                return i;
            }
        }
        return -1;
    }
    s32 FindObbGroup(u16 group) const {
        for (u32 i = 0; i < m_Obbs.m_Count; i++) {
            if (m_Groups[m_Aabbs.m_Count + i] == group) {
                return i;
            }
        }
        return -1;
    }
    s32 FindHullGroup(u16 group) const {
        for (u32 i = 0; i < m_Hulls.m_Count; i++) {
            if (m_Groups[m_Aabbs.m_Count + m_Obbs.m_Count + i] == group) {
                return i;
            }
        }
        return -1;
    }

    // The number of shapes of each list here and in every child (0x710020cd34, 0x710020d0c4,
    // 0x710020d458). Inline: as linkonce_odr definitions they are not marked readonly, so their
    // callers reload the children after each call.
    u64 CountAabbs() const {
        u64 count = m_Aabbs.m_Count;
        for (u64 i = 0; i < m_Children.size(); i++) {
            count += m_Children[i]->CountAabbs();
        }
        return count;
    }
    u64 CountObbs() const {
        u64 count = m_Obbs.m_Count;
        for (u64 i = 0; i < m_Children.size(); i++) {
            count += m_Children[i]->CountObbs();
        }
        return count;
    }
    u64 CountHulls() const {
        u64 count = m_Hulls.m_Count;
        for (u64 i = 0; i < m_Children.size(); i++) {
            count += m_Children[i]->CountHulls();
        }
        return count;
    }
    // Shape `index` of each list, counting this data's shapes first, then each child's
    // (0x710020cd90, 0x710020d120, 0x710020d4ac).
    Shape GetAabb(u64 index) const;
    Shape GetObb(u64 index) const;
    Shape GetHull(u64 index) const;

    List<Obb> m_Obbs;         // 0x08
    List<Aabb> m_Aabbs;       // 0x20
    List<ConvexHull> m_Hulls; // 0x38: new[] of hulls
    // One entry per shape, the axis-aligned boxes first, then the oriented boxes, then the hulls.
    u32* m_NameOffsets;  // 0x50: into m_NamePool
    u64* m_Attributes;   // 0x58
    u16* m_Groups;       // 0x60
    u32 m_NamePoolSize;  // 0x68
    char* m_NamePool;    // 0x70
    std::vector<CBShapeData*> m_Children;  // 0x78
    std::string m_Name;                    // 0x90
};
static_assert(sizeof(CBShapeData) == 0xa8, "CBShapeData layout");

class CBShapeDataWiiU : public CBShapeData {
public:
    virtual CBShapeData* GetDefault();
    virtual void Load(void* stream);
};
