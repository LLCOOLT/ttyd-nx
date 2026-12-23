#pragma once

// The collision scene of a map (global-namespace classes from RTTI: CCollisionScene and the
// CCollisionSceneWiiU that reads the Wii U collision format): the bounding shapes, a list of named
// parts, a mesh, the model of the map's meshes and a table of collision groups. Member names are
// invented (NAME_PROVENANCE.md).

#include <string.h>

#include <deque>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "collision/dbg/debug_flag.h"
#include "collision/type_dispatcher.h"
#include "global/c_b_shape_data.h"
#include "global/c_mesh_wii_u.h"
#include "global/c_model.h"
#include "global/collision_result.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "mem/manager.h"
#include "types.h"

namespace collision {
namespace object {
class ObjRoot;
}  // namespace object
namespace hit {
class CheckCTree;
struct ShapeObj;
}  // namespace hit
namespace mesh {
class MeshData;
}  // namespace mesh
}  // namespace collision
namespace wld {
namespace chr {
class Chr;
}  // namespace chr
}  // namespace wld
class CTreeNode;
class CTreeWiiU;
/** Whether MemAllocator<T>::construct has the capture below (only wld::chr::HitFaceHit). */
template <typename T>
struct MemAllocatorCaptures {
    enum { VALUE = 0 };
};

/** The allocator of the collision queries' vectors: heap 0 of the memory manager, 16-byte aligned. */
template <typename T>
struct MemAllocator {
    typedef T value_type;

    MemAllocator() {}
    template <typename U>
    MemAllocator(const MemAllocator<U>&) {}

    T* allocate(size_t n) {
        if (n > static_cast<size_t>(-1) / sizeof(T)) {
            std::__throw_length_error("allocator<T>::allocate(size_t n) 'n' exceeds maximum supported size");
        }
        size_t size = n * sizeof(T);
        return static_cast<T*>(mem::g_Manager->Alloc(size, 0x10, 0));
    }
    void deallocate(T* ptr, size_t) { mem::g_Manager->Free(ptr); }
    /** The moves of a reallocation go through here. */
    // FAKE: for wld::chr::HitFaceHitList::add: reading this allocator's address counts as a capture of the
    // vector, so when push_back is inlined through a __restrict pointer the moved elements' stores get no
    // noalias scope and m_Hits' begin is read again after them, as in main. It folds away
    // wherever the vector's alignment is known.
    template <typename U>
    void construct(U* p, U&& v) {
        ::new (static_cast<void*>(p)) U(static_cast<U&&>(v));
        if (MemAllocatorCaptures<U>::VALUE) {
            FAKE_CAPTURE_ALIGNED16(this);  // FAKE: counts as a capture of the vector (see above)
        }
    }

    template <typename U>
    bool operator==(const MemAllocator<U>&) const { return true; }
    template <typename U>
    bool operator!=(const MemAllocator<U>&) const { return false; }
};

class CCollisionScene {
public:
    /** The scene's own pointers are cleared in the body, after the members are built. */
    CCollisionScene() {
        m_Parts.m_Count = 0;
        m_Parts.m_NameOffsets = nullptr;
        m_Parts.m_FaceStarts = nullptr;
        m_Parts.m_Words = nullptr;
        m_Parts.m_Attributes = nullptr;
        m_Parts.m_Flags = nullptr;
        m_Parts.m_Disabled = nullptr;
        m_Parts.m_Groups = nullptr;
        m_Parts.m_NamePoolSize = 0;
        m_Parts.m_NamePool = nullptr;
        m_FaceInfo = nullptr;
        m_FaceWords = nullptr;
        m_FaceWork = nullptr;
        m_GroupNodeCount = 0;
        m_GroupNodes = nullptr;
        m_FaceLists = nullptr;
    }
    virtual ~CCollisionScene();

    /** A bounding shape: which list (SHAPE_*) and the index in it. */
    enum {
        SHAPE_AABB = 1,
        SHAPE_OBB = 2,
        SHAPE_HULL = 3,
    };
    struct ShapeRef {
        s32 m_Kind;
        u32 m_Index;
    };

    /** Named parts of the collision, each with a switch and a collision group (0x50 bytes). */
    struct PartList {
        /** Part `name`, or -1. */
        s32 Find(const char* name) const {
            if (m_NamePool != nullptr && m_NameOffsets != nullptr) {
                for (u32 i = 0; i < m_Count; i++) {
                    if (strcmp(name, m_NamePool + m_NameOffsets[i]) == 0) {
                        return i;
                    }
                }
            }
            return -1;
        }
        /** The first part of collision group `group`, or -1. */
        s32 FindGroup(u16 group) const {
            for (u32 i = 0; i < m_Count; i++) {
                if (m_Groups[i] == group) {
                    return i;
                }
            }
            return -1;
        }

        /** Empties the list (the destructor). */
        void Free() {
            m_Count = 0;
            delete[] m_NameOffsets;
            m_NameOffsets = nullptr;
            delete[] m_FaceStarts;
            m_FaceStarts = nullptr;
            delete[] m_Words;
            m_Words = nullptr;
            delete[] m_Attributes;
            m_Attributes = nullptr;
            delete[] m_Flags;
            m_Flags = nullptr;
            delete[] m_Disabled;
            m_Disabled = nullptr;
            delete[] m_Groups;
            m_Groups = nullptr;
            m_NamePoolSize = 0;
            delete[] m_NamePool;
            m_NamePool = nullptr;
        }

        u8 pad_00[0x04];
        u32 m_Count;                // 0x04
        u32* m_NameOffsets;   // 0x08: into m_NamePool
        // The first face of each part in the scene's mesh, with the face total after the last.
        u32* m_FaceStarts;    // 0x10
        u32* m_Words;         // 0x18
        u64* m_Attributes;    // 0x20: one per part
        u32* m_Flags;         // 0x28: one per part, cleared by the loader
        u32* m_Disabled;      // 0x30: one per part
        u16* m_Groups;        // 0x38: one per part
        u32 m_NamePoolSize;         // 0x40
        char* m_NamePool;     // 0x48
    };

    /**
     * A grid of the scene's meshes (0x60 bytes): a linear quadtree (or octree) over the scene's
     * bounds whose cells list the indices of the meshes inside them.
     */
    struct FaceLists {
        typedef std::vector<u32> List;

        // FAKE: the global operator new's body as a class one, as gfx::element's lists: main keeps the
        // constructor's zero stores and copies the mesh bounds lane by lane into the new grid (the builtin
        // `new` is known to alias nothing).
        static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }

        /** Where a box lies in the tree: how many levels down and the cell's index in that level. */
        struct Cell {
            s32 m_Level;
            s32 m_Index;
        };

        /**
         * The first level of the tree that holds the whole box `code` (four cell coordinates,
         * two per corner) and the cell there.
         */
        s32 GetCellIndex(const u8* code) const;
        Cell GetCell(const u8* code) const;
        /** The cell index of the box from `min` to `max`. */
        s32 GetCellIndex(const math::Vec3& min, const math::Vec3& max) const;

        /** The meshes of every cell the box from `min` to `max` touches. */
        List GetEntries(const math::Vec3& min, const math::Vec3& max) const;

        u32 m_Dimension = 0;  // 0x00: 2 for an octree, otherwise the axes are x and z (1) or x and y
        u8 pad_04[0x10 - 0x04];
        math::Vec3 m_Max;          // 0x10
        math::Vec3 m_Min;          // 0x20
        math::Vec3 m_Size;         // 0x30
        u32 m_Depth = 4;           // 0x40
        u32 m_Resolution = 0x10;   // 0x44: cells along an axis at the deepest level
        std::vector<List> m_Lists;  // 0x48: by cell, the shallow levels first
    };

    /** Deletes m_FaceLists. */
    void DeleteFaceLists();
    /** Replaces m_FaceLists with an empty grid over the mesh's bounds. */
    void CreateFaceLists(u32 dimension);
    /** Files every mesh of the model in the cell of its bounds. */
    void BuildFaceLists();

    /**
     * An entry of the collision group table: a group and the number of entries that follow it as
     * its members (each of them a group with members of its own).
     */
    struct GroupNode {
        u16 m_Group;
        // What the group's members are: KIND_PART, KIND_MESH, otherwise bounding shapes.
        u8 m_Kind;
        u8 m_MemberCount;
    };
    enum {
        KIND_PART = 0,
        KIND_MESH = 1,
    };
    /**
     * The name of the first member of `node`'s group; parts are only looked at for a mesh node with
     * `withParts`.
     */
    const char* GetGroupName(const GroupNode& node, bool withParts) const;

    /** The number of meshes of the model, the array first. */
    u32 GetMeshCount() const { return m_Model.m_MeshCount + m_Model.m_ExtraMeshes.size(); }
    CMeshWiiU* GetMesh(u32 index) const {
        if (index < m_Model.m_MeshCount) {
            return &m_Model.m_Meshes[index];
        }
        return m_Model.m_ExtraMeshes[index - m_Model.m_MeshCount];
    }
    /** Mesh `name` of the model, or -1. */
    s32 FindMesh(const char* name) const {
        for (u32 i = 0; i < GetMeshCount(); i++) {
            if (strcmp(name, GetMesh(i)->m_Name) == 0) {
                return i;
            }
        }
        return -1;
    }

    /** The first mesh of the model's array in collision group `group`, or -1. */
    s32 FindMeshGroup(u16 group) const;
    /** The entry of group `group` in the group table, or -1. */
    s32 FindGroupNode(u16 group) const {
        for (s32 i = 0; i < m_GroupNodeCount; i++) {
            if (m_GroupNodes[i].m_Group == group) {
                return i;
            }
        }
        return -1;
    }

    /** The name of the part of the scene's mesh that face `face` belongs to, or an empty string. */
    const char* GetFacePartName(u32 face) const {
        if (m_Parts.m_NamePool == nullptr || m_Parts.m_NameOffsets == nullptr) {
            return "";
        }
        return m_Parts.m_NamePool + m_Parts.m_NameOffsets[GetFacePart(face)];
    }
    /** The part of the scene's mesh that face `face` belongs to. */
    u32 GetFacePart(u32 face) const {
        if (m_Parts.m_Count < 2) {
            return 0;
        }
        if (m_FaceWords != nullptr) {
            return m_FaceWords[face];
        }
        for (u32 i = 1; i != m_Parts.m_Count; i++) {
            if (face < m_Parts.m_FaceStarts[i]) {
                return i - 1;
            }
        }
        return m_Parts.m_Count - 1;
    }

    /** The full name of a bounding shape, or an empty string. */
    std::string GetShapeName(const ShapeRef& ref) const;
    /** Whether the box of the scene's face `face` meets the box from `min` to `max` in x and z. */
    bool IsFaceNear(u32 face, const math::Vec3& min, const math::Vec3& max) const;
    /** The lowest and highest point of the scene's face `face`, moved up with its part `part`. */
    f32 GetFaceBottom(u32 part, u32 face) const;
    f32 GetFaceTop(u32 part, u32 face) const;

    CBShapeDataWiiU m_ShapeData;  // 0x08: read by CCollisionSceneWiiU::Load
    PartList m_Parts;             // 0xb0
    CMeshWiiU m_Mesh;             // 0x100
    /** Per-face records of the loader: 0x14 bytes, a u16 and 0x20 bytes per face. */
    union {
        u8* m_FaceInfo;     // 0x2d0
        // How far each part is moved up (wld::chr::CollectSceneFaces reads it so).
        f32* m_PartOffsetY;
    };
    u16* m_FaceWords;   // 0x2d8
    /** The box of each face of the scene's mesh (0x20 bytes each). */
    struct FaceBox {
        math::Vec3 m_Min;
        math::Vec3 m_Max;
    };
    union {
        u8* m_FaceWork;     // 0x2e0
        FaceBox* m_FaceBoxes;
    };
    u8 pad_2e8[0x2f0 - 0x2e8];
    CModelWiiU m_Model;           // 0x2f0
    u16 m_GroupNodeCount;          // 0x350
    GroupNode* m_GroupNodes; // 0x358
    FaceLists* m_FaceLists;  // 0x360
};
static_assert(offsetof(CCollisionScene, m_FaceWork) == 0x2e0, "CCollisionScene layout");
static_assert(sizeof(CCollisionScene::PartList) == 0x50, "PartList layout");
static_assert(offsetof(CCollisionScene, m_Model) == 0x2f0, "CCollisionScene layout");
static_assert(sizeof(CCollisionScene::FaceLists) == 0x60, "CCollisionScene::FaceLists layout");
static_assert(offsetof(CCollisionScene::FaceLists, m_Lists) == 0x48, "CCollisionScene::FaceLists layout");
static_assert(sizeof(CCollisionScene::FaceBox) == 0x20, "CCollisionScene::FaceBox layout");

class CCollisionSceneWiiU : public CCollisionScene {
public:
    /**
     * Inlined where a scene is made (MeshData's constructors): every member but the mesh's matrices
     * starts cleared, one store at a time.
     */
    CCollisionSceneWiiU() {}
    virtual ~CCollisionSceneWiiU();

    /** Reads the scene from the collision file. */
    void Load(const void* data);

    // Set when the file starts with the mark 0x01000100 or 0x02000100 instead of a version.
    bool m_Marked = false;  // 0x368
    u8 pad_369[0x370 - 0x369];
    std::vector<u32> m_Buffer;  // 0x370: the CRC-32 of each group node's name
};
static_assert(sizeof(CCollisionSceneWiiU) == 0x390, "CCollisionSceneWiiU layout");
static_assert(offsetof(CCollisionSceneWiiU, m_Marked) == 0x368, "CCollisionSceneWiiU layout");
static_assert(offsetof(CCollisionSceneWiiU, m_Buffer) == 0x370, "CCollisionSceneWiiU layout");

/**
 * The object behind the field's collision (CollisionWorld::m_Scene; the name is invented,
 * NAME_PROVENANCE.md): only the places the player is put back at after falling are mapped
 * (hit::GetSafetyZone).
 */
class CollisionMap {
public:
    /** Makes `tree` the map's octree and sets up m_ObjTree over its bounds. */
    void setTree(const std::shared_ptr<collision::hit::CheckCTree>& tree);
    /** Adds the meshes and shapes of `mesh` to the map's scene and keeps it in m_Meshes. */
    void addMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh);
    /** Takes them out again (wld::chr::Chr::~Chr). */
    void removeMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh);
    /** Builds the "<Y_Limit>" floor below the map and adds it to the scene. */
    void createYLimit();

    /** The scene of the map: the octree's mesh data's. */
    CCollisionSceneWiiU* getScene() const;

    /** A grid of four levels over the map (0x155 = 1 + 4 + 16 + 64 + 256 cells; 0x60 bytes). */
    struct ObjTree {
        /**
         * Files `shape` in the cell of the box from `min` to `max` (the name is invented). The
         * cell is found as CCollisionScene::FaceLists finds its own: the grid has the same
         * layout.
         */
        void entry(const math::Vec3& min, const math::Vec3& max, collision::hit::ShapeObj* shape);

        u32 m_Plane;                                  // 0x00: of the octree's dimension
        u8 pad_04[0x10 - 0x04];
        math::Vec3 m_Max;                             // 0x10
        math::Vec3 m_Min;                             // 0x20
        math::Vec3 m_Size;                            // 0x30
        u32 m_Depth = 4;                              // 0x40: 4
        u32 m_Width = 0x10;                           // 0x44: 0x10
        std::vector<std::vector<collision::hit::ShapeObj*>> m_Cells;  // 0x48
    };

    std::vector<std::weak_ptr<collision::mesh::MeshData>> m_Meshes;  // 0x00
    u8 pad_18[0x20 - 0x18];
    std::shared_ptr<collision::hit::CheckCTree> m_Tree;              // 0x20
    // The collision objects of the last CollisionWorld::update, which stores them at its end.
    const std::vector<collision::object::ObjRoot*>* m_Objects;        // 0x30
    std::unique_ptr<ObjTree> m_ObjTree;                               // 0x38
    // The result of the last CheckSegmentFiltered hit (0x70 bytes).
    CollisionResult m_LastResult;                                     // 0x40
    std::deque<math::Vec3> m_SafetyZones;  // 0xb0
    std::unique_ptr<CMeshWiiU> m_YLimit;                              // 0xe0
    // The shape tests of CollisionWorld::checkShapes, with and without a hit position.
    util::TypeDispatcher<bool, math::Vec3&> m_PosDispatcher;          // 0xe8
    util::TypeDispatcher<bool> m_Dispatcher;                          // 0x118
    std::vector<std::function<bool(f32)>> m_Tasks;                    // 0x148
};
static_assert(offsetof(CollisionMap, m_SafetyZones) == 0xb0, "CollisionMap layout");
static_assert(offsetof(CollisionMap, m_Tasks) == 0x148, "CollisionMap layout");
static_assert(sizeof(CollisionMap::ObjTree) == 0x60, "CollisionMap::ObjTree layout");
static_assert(offsetof(CollisionMap::ObjTree, m_Cells) == 0x48, "CollisionMap::ObjTree layout");

static_assert(offsetof(CCollisionScene, m_FaceWork) == 0x2e0, "CCollisionScene layout");

bool IsNotFloorFace(const math::Vec3& normal);
bool IsUpwardFace(const math::Vec3& normal);
bool IsNotWallFace(const math::Vec3& normal);

/**
 * Switches the collision of the part, mesh or bounding shape `name` of `scene` off (or on), and with
 * `withGroup` that of every member of its collision group.
 */
void SetDisableMeshCollision(const char* name, CCollisionScene* scene, bool disable, bool withGroup);

/** Whether the node `node` of `scene` is `branch` or below it (the name is invented). */
bool IsSceneNodeInBranch(const std::string& branch, const std::string& node, const CCollisionScene* scene);

/**
 * A bounding shape that holds a point (0x18 bytes): the shape, its attribute and how far the
 * point is above the bottom of an oriented box (-1 for the other shapes).
 */
struct ShapeHit {
    union {
        CCollisionScene::ShapeRef m_Ref;
        struct {
            s32 m_Kind;  // CCollisionScene::SHAPE_*
            u32 m_Index;
        };
    };
    u64 m_Attribute;
    f32 m_Depth;
};
static_assert(sizeof(ShapeHit) == 0x18, "ShapeHit layout");

/**
 * Writes the switched-on bounding shapes of `scene` that hold `pos` to `hits` and returns their number;
 * `max` when there are more than `max`.
 */
u32 FindShapesAt(const math::Vec3& pos, CCollisionScene* scene, ShapeHit* hits, u32 max);

/** The result of the capsule-triangle test (0x30 bytes). */
struct CapsuleTriangleHit {
    bool m_Hit;                    // 0x00
    f32 m_Time;                    // 0x04
    u8 pad_08[0x10 - 0x08];
    nn::util::Vector3fType m_Pos;  // 0x10
    union {
        u64 m_Work[2];                  // 0x20
        // How far the shape moves to leave the triangle (as HitFaceHitList::sweepSphere reads it).
        nn::util::Vector3fType m_Push;  // 0x20
    };
};
static_assert(sizeof(CapsuleTriangleHit) == 0x30, "CapsuleTriangleHit layout");

/**
 * Tests the capsule of `radius` and `height` at the origin against the triangle a, b, c with normal
 * `normal` (the name is invented). The same for a sphere of `radius` (the name is invented).
 */
bool HitSphereTriangle(f32 radius, CapsuleTriangleHit* hit, const nn::util::Vector3fType* velocity,
                       const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                       const nn::util::Vector3fType* c, const nn::util::Vector3fType* normal,
                       const nn::util::Vector3fType* up);
bool HitCapsuleTriangle(f32 radius, f32 height, CapsuleTriangleHit* hit,
                        const nn::util::Vector3fType* velocity, const nn::util::Vector3fType* a,
                        const nn::util::Vector3fType* b, const nn::util::Vector3fType* c,
                        const nn::util::Vector3fType* normal, const nn::util::Vector3fType* up);
// FAKE: forwards to HitCapsuleTriangle for CFaceHitQuery::HitCapsule, inlined at link time.
bool TestCapsuleTriangle(f32 radius, f32 height, __attribute__((noescape)) CapsuleTriangleHit* hit,
                         const nn::util::Vector3fType* velocity, const nn::util::Vector3fType* a,
                         const nn::util::Vector3fType* b, const nn::util::Vector3fType* c,
                         const nn::util::Vector3fType* normal, const nn::util::Vector3fType* up);

/** A query of a list of faces that keeps the first face a capsule hits (the name is invented). */
class CFaceHitQuery {
public:
    /** What a face carries besides its triangle (0x18 bytes). */
    struct FaceInfo {
        u64 m_Attribute;
        union {
            u64 m_PartAndFace;
            /**
             * As the collision object's face gathering fills them (wld::chr::CollectSceneFaces):
             * the part's word and the face's index in its mesh.
             */
            struct {
                u32 m_PartWord;
                u32 m_Face;
            };
        };
        // The model mesh (-1 for the scene's mesh, -2 for none), whether the box's centre lay
        // behind the face and whether this is the back of a two-sided face.
        s16 m_Mesh;
        bool m_Behind;
        bool m_Reversed;
    };
    /** A triangle with its normal (0x60 bytes). */
    struct Face {
        Face() = default;
        Face(const Face& other)
            : m_Info(other.m_Info), m_Normal(other.m_Normal),
              m_Vertices{other.m_Vertices[0], other.m_Vertices[1], other.m_Vertices[2]} {}
        Face& operator=(const Face&) = default;

        FaceInfo m_Info;                       // 0x00
        nn::util::Vector3fType m_Normal{};       // 0x20
        nn::util::Vector3fType m_Vertices[3]{};  // 0x30
    };
    /** A face the capsule hits (0x40 bytes); HitCapsule sorts these by time. */
    struct Hit {
        s32 m_Face;                       // 0x00
        f32 m_Time;                       // 0x04
        math::Vec3 m_Pos;                // 0x10: in the capsule's space
        math::Vec3 m_Normal;             // 0x20: in the capsule's space
        f32 m_Distance;                   // 0x30: of the capsule's origin from the face's plane
        bool m_Valid;                     // 0x34

        bool operator<(const Hit& other) const { return m_Time < other.m_Time; }
    };

    /**
     * Tests the capsule at `pos` turned by `mtx` against every face whose attribute has none of the
     * bits of `exclude` (and one of m_Mask, when that is set), and keeps the first hit.
     */
    bool HitCapsule(f32 radius, f32 height, const math::Vec3& pos, const math::Mtx43& mtx, u64 exclude);

    FaceInfo m_Info;                  // 0x00: of the face hit
    f32 m_Time;                       // 0x18
    nn::util::Vector3fType m_Normal;  // 0x20: the face's
    nn::util::Vector3fType m_Pos;     // 0x30: where the capsule touches the face
    u64 m_Work[2];                    // 0x40
    Face* m_Faces;                    // 0x50
    u32 m_FaceCount;                  // 0x58
    u64 m_Mask;                       // 0x60
};
static_assert(sizeof(CFaceHitQuery::Face) == 0x60, "Face layout");
static_assert(sizeof(CFaceHitQuery::Hit) == 0x40, "Hit layout");
static_assert(offsetof(CFaceHitQuery, m_Mask) == 0x60, "CFaceHitQuery layout");
static_assert(sizeof(CFaceHitQuery::FaceInfo) == 0x18, "FaceInfo layout");

/** A list of faces of the queries (the pair at CFaceHitQuery::m_Faces). */
struct CFaceList {
    CFaceList() {}
    CFaceList(CFaceHitQuery::Face* faces, u32 count) : m_Faces(faces), m_Count(count) {}
    CFaceList(const CFaceList& other) : m_Faces(other.m_Faces), m_Count(other.m_Count) {}
    CFaceList& operator=(const CFaceList&) = default;

    CFaceHitQuery::Face* m_Faces;
    u32 m_Count;
};

/** A face a segment check leaves out (the one it started on). */
struct SegmentHitInfo {
    u8 pad_00[0x0c];
    u32 m_Face;   // 0x0c
    s16 m_Mesh;   // 0x10: -1 for none
};
static_assert(sizeof(SegmentHitInfo) == 0x14, "SegmentHitInfo layout");
static_assert(offsetof(SegmentHitInfo, m_Mesh) == 0x10, "SegmentHitInfo layout");

/** The nearest face of the scene's meshes that the segment start-end hits; true when there is one. */
// FAKE: noescape on `result` stands for what LTO infers from main's definition (_checkWaterSurface orders the
// stores to its local SegmentHit freely around its other loads).
bool HitSegmentMeshes(const math::Vec3* start, const math::Vec3* end,
                      __attribute__((noescape)) CFaceHitQuery* result, void* work, const CCollisionScene* scene,
                      bool twoSided, u64 exclude, u64 mask, const SegmentHitInfo* ignore, FaceFilter filter);
/** The segment start + t * delta against the triangle a, b, c; `t` gets the fraction. */
bool IntersectSegmentTriangle(const math::Vec3& start, const math::Vec3& delta, const math::Vec3& a,
                              const math::Vec3& b, const math::Vec3& c, f32* t);
/** The unit normal of the triangle a, b, c. */
void CalcTriangleNormal(math::Vec3* out, const math::Vec3& a, const math::Vec3& b, const math::Vec3& c);
/** The nearest face of `faces` that the segment hits. */
bool HitSegmentFaceList(const math::Vec3& start, const math::Vec3& end, CFaceHitQuery* result,
                        const CFaceList* faces, bool twoSided, u64 exclude, FaceFilter filter, u64 mask);
/** The same over the faces listed in `indices` (ended by -1). */
bool HitSegmentFaces(const math::Vec3& start, const math::Vec3& end, CFaceHitQuery* result,
                     CFaceList faces, const void* unused, const s32* indices, u64 exclude, u64 mask);
/** True when the group `name` is `group` or lies inside it in the scene's group table. */
bool IsInCollisionGroup(const char* group, const char* name, const CCollisionSceneWiiU* scene);
/**
 * The leaf of the tree below `node` that holds the point, looking at two axes for the planes 0 (x, z), 1
 * (x, y) and 2 (y, z), and at all three otherwise.
 */
void FindTreeLeaf(f32 x, f32 y, f32 z, s32 plane, CTreeNode* node, CTreeNode** leaf);
/**
 * The faces CollisionWorld::collectFaces found along a segment (0x20 bytes, from heap 0; the
 * name is invented).
 */
struct FaceHitList {
    CFaceHitQuery::Face* m_Faces;   // 0x00
    u32 m_FaceCount;                // 0x08
    CFaceHitQuery::Face* m_Buffer;  // 0x10
    u32 m_Max;                      // 0x18
    u32 m_Found;                    // 0x1c
};
static_assert(sizeof(FaceHitList) == 0x20, "FaceHitList layout");

/**
 * Frees a FaceHitList and its faces (the buffer pointer is cleared first, as a member
 * unique_ptr would).
 */
struct FaceHitListDeleter {
    void operator()(FaceHitList* list) const {
        CFaceHitQuery::Face* buffer = list->m_Buffer;
        list->m_Buffer = nullptr;
        if (buffer != nullptr) {
            mem::g_Manager->Free(buffer);
        }
        mem::g_Manager->Free(list);
    }
};

/** The faces a segment test is limited to (CheckCTree::collectFaces); null for the whole map. */
using SegmentFaces = std::unique_ptr<FaceHitList, FaceHitListDeleter>;

/** `faces` as CheckCTree::checkSegmentScene takes it: the address of the pointer to the list. */
inline const FaceHitList* const* ListOf(const SegmentFaces& faces) {
    return reinterpret_cast<const FaceHitList* const*>(&faces);
}

// What the segment test of CollisionWorld::checkSegmentScene finds (0x50 bytes; copied to
// CollisionResult + 0x20).
struct SegmentHit {
    /** The "no mesh" mark is set after the vectors are zeroed. */
    SegmentHit() { m_Mesh = -2; }

    u64 m_Attribute;       // 0x00
    u32 m_PartWord;        // 0x08: the low byte is the material (COL_MATERIAL_*)
    u32 m_Face;            // 0x0c: in the scene's mesh
    s16 m_Mesh;            // 0x10: the model's mesh, -1 for the scene's mesh, below -1 for none
    u8 pad_12[0x18 - 0x12];
    f32 m_Distance;        // 0x18
    math::Vec3 m_Normal;   // 0x20
    math::Vec3 m_Pos;      // 0x30
    math::Vec3 m_Contact;  // 0x40
};
static_assert(sizeof(SegmentHit) == 0x50, "SegmentHit layout");
