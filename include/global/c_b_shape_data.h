#pragma once

// The bounding shapes of a map's collision data (global-namespace classes from RTTI: CBShapeData,
// the CBShapeDataWiiU that reads the Wii U format, and the ConvexHull it holds). The data keeps
// three lists of shapes (oriented boxes, axis-aligned boxes and convex hulls), then a hash, a name
// offset and a word for every shape and the pool of names; wld::fld::col::Manager looks shapes up
// by name. Member and slot names are invented (NAME_PROVENANCE.md).

#include <string.h>

#include <string>
#include <vector>

#include "types.h"

// A convex volume given by planes (0x90 bytes, 16-byte aligned: arrays of hulls carry the 16-byte
// cookie).
class alignas(16) ConvexHull {
public:
    virtual ~ConvexHull();  // 0x710020a564

    u8 pad_08[0x40 - 0x08];
    // Two arrays of 16 bytes per plane, both made by the loader from the plane count.
    void* m_Planes;  // 0x40
    void* m_Points;  // 0x48
    u8 pad_50[0x90 - 0x50];
};
static_assert(sizeof(ConvexHull) == 0x90, "ConvexHull layout");

class CBShapeData {
public:
    // A box with its matrix, built from three rotations when it is read (0x80 bytes).
    struct Obb {
        u8 pad_00[0x80];
    };
    // A box without rotation (0x40 bytes).
    struct Aabb {
        u8 pad_00[0x40];
    };

    // A counted array of shapes with a byte per shape that the loader sets to 0xff.
    template <typename T>
    struct List {
        List() : m_Count(0), m_Items(nullptr), m_Marks(nullptr) {}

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
            if (strcmp(m_NamePool + m_NameOffsets[m_Aabbs.m_Count + m_Obbs.m_Count + i], name) == 0) {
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
