#pragma once

// The space-partitioning tree of a collision mesh (global-namespace classes from RTTI: CBasicData,
// CTreeNode, COcTree, CTreeOT, CTreeWiiU). The tree is an octree, or a quadtree for flat data, read
// from the map's collision file; each node lists the mesh faces inside it.

#include "math/vector.h"
#include "types.h"

// A counted array of face indices.
class CBasicData {
public:
    CBasicData() : m_Count(0), m_Data(nullptr) {}
    virtual ~CBasicData();

    u32 m_Count;
    u32* m_Data;
};

class CTreeNode {
public:
    static const u32 CHILD_MAX = 8;

    CTreeNode() : m_Index(-1), m_Size(0.0f) {
        for (u32 i = 0; i < CHILD_MAX; i++) {
            m_Children[i] = nullptr;
        }
    }
    virtual ~CTreeNode();

    bool HasChild() const {
        for (u32 i = 0; i < CHILD_MAX; i++) {
            if (m_Children[i] != nullptr) {
                return true;
            }
        }
        return false;
    }

    CBasicData m_Faces;
    s32 m_Index;
    u8 pad_24[0xC];
    math::Vec3 m_Center;
    f32 m_Size;
    CTreeNode* m_Children[CHILD_MAX];
};

class COcTree {
public:
    // m_Dimension and m_NodeCount are left to the zeroing of a value-initialized tree
    // (`new CTreeWiiU()`): main clears the object first, then stores the rest over it.
    COcTree() : m_IsOctree(1), m_Depth(0), m_Range(10000.0f), m_Unk1C(0), m_Root(nullptr) {}

    u32 m_IsOctree;  // 8 children per node, otherwise 4
    u32 m_Dimension;
    u32 m_Depth;
    u32 m_NodeCount;
    f32 m_Range;
    u32 m_Unk1C;  // set to 0 with m_Range: main writes both as one 8-byte store
    CTreeNode* m_Root;
};

class CTreeOT : public COcTree {
public:
    virtual ~CTreeOT();

    // Deletes `node` and everything below it (0x710021ebf4).
    void DeleteNode(CTreeNode* node);
};

class CTreeWiiU : public CTreeOT {
public:
    // The size of m_Work, which MeshData makes once the tree is read.
    static const u32 WORK_SIZE = 0x7d4;

    virtual ~CTreeWiiU();

    // The bits of three floats.
    struct FileVector {
        u32 x;
        u32 y;
        u32 z;
    };

    // One node as the collision file stores it (0x1C bytes).
    struct FileNode {
        FileVector center;
        u8 info[9];  // the size (f32), a word and the child mask, as Node lays them out
        u8 pad_15[3];
        u8 faceCount[4];
    };

    // The tree block of the collision file: a header, the nodes depth first, then the face
    // indices of every node in the same order.
    struct FileHeader {
        u32 version;
        u32 pad_04;
        u32 dimension;
        u32 depth;
        u32 pad_10;
        f32 range;
        u8 pad_18[0xC];
        u32 nodeCount;
        u32 pad_28;
        FileNode nodes[1];
    };

    // A node while the tree is read.
    struct Node {
        Node() : center(), size(0.0f), word(0), childMask(0), faceCount(0) {}
        // The nodes come from mem::g_Manager's default heap (main reloads the tree's members after
        // filling them: not the builtin operator new[]).
        static void* operator new[](size_t size);
        static void operator delete[](void* ptr) { ::operator delete[](ptr); }

        math::Vec3 center;
        f32 size;
        u32 word;
        u8 childMask;
        u32 faceCount;
    };

    // Builds the tree from the collision file's tree block (0x710021e384).
    void Load(const FileHeader* data);

    // Fills `node` and its children from consecutive file nodes (0x710021e640).
    static void ReadNode(const Node** cursor, CTreeNode* node, u32 childCount, s32* nodeIndex);
    // Fills the face lists of `node` and its children (0x710021e7c0).
    static void ReadFaces(const u32** cursor, CTreeNode* node, u32 childCount);

    u8* m_Work = nullptr;  // no constructor of its own, so `new CTreeWiiU()` zeroes the tree
};
static_assert(sizeof(CTreeWiiU::FileNode) == 0x1c, "CTreeWiiU::FileNode layout");
