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

#include "global/c_b_shape_data.h"
#include "global/c_mesh_wii_u.h"
#include "collision/type_dispatcher.h"
#include "global/c_model.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "mem/manager.h"
#include "types.h"

namespace collision {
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
// Whether MemAllocator<T>::construct has the capture below (only wld::chr::HitFaceHit, hit_obj_walk.h).
template <typename T>
struct MemAllocatorCaptures {
    enum { VALUE = 0 };
};

// The allocator of the collision queries' vectors: heap 0 of the memory manager, 16-byte aligned.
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
    // The moves of a reallocation go through here.
    // FAKE: for wld::chr::HitFaceHitList::add: reading this allocator's address counts as a capture of
    // the vector, so when push_back is inlined through a __restrict pointer the moved elements' stores
    // get no noalias scope and m_Hits' begin is read again after them, as in main. It folds away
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
    // The scene's own pointers are cleared in the body, after the members are built: main
    // clears m_Parts, the face arrays and the group table last (MeshData::CreateEmpty).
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
    virtual ~CCollisionScene();  // 0x710021c044

    // A bounding shape: which list (SHAPE_*) and the index in it.
    enum {
        SHAPE_AABB = 1,
        SHAPE_OBB = 2,
        SHAPE_HULL = 3,
    };
    struct ShapeRef {
        s32 m_Kind;
        u32 m_Index;
    };

    // Named parts of the collision, each with a switch and a collision group (0x50 bytes).
    struct PartList {
        // Part `name`, or -1.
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
        // The first part of collision group `group`, or -1.
        s32 FindGroup(u16 group) const {
            for (u32 i = 0; i < m_Count; i++) {
                if (m_Groups[i] == group) {
                    return i;
                }
            }
            return -1;
        }

        // Empties the list (the destructor).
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

    // A grid of the scene's meshes (0x60 bytes): a linear quadtree (or octree) over the scene's
    // bounds whose cells list the indices of the meshes inside them.
    struct FaceLists {
        typedef std::vector<u32> List;

        // FAKE: the global operator new's body as a class one, as gfx::element's lists: main keeps
        // the constructor's zero stores and copies the mesh bounds lane by lane into the new grid
        // (the builtin `new` is known to alias nothing).
        static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }

        // Where a box lies in the tree: how many levels down and the cell's index in that level.
        struct Cell {
            s32 m_Level;
            s32 m_Index;
        };

        // The first level of the tree that holds the whole box `code` (four cell coordinates,
        // two per corner) and the cell there (0x7100914c9c, 0x7100914e04; not decompiled yet).
        s32 GetCellIndex(const u8* code) const;
        Cell GetCell(const u8* code) const;
        // The cell index of the box from `min` to `max` (inlined into its callers).
        s32 GetCellIndex(const math::Vec3& min, const math::Vec3& max) const;

        // The meshes of every cell the box from `min` to `max` touches (0x710021db28).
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

    // Deletes m_FaceLists (0x710021c4c4).
    void DeleteFaceLists();
    // Replaces m_FaceLists with an empty grid over the mesh's bounds (0x710021c5b0).
    void CreateFaceLists(u32 dimension);
    // Files every mesh of the model in the cell of its bounds (0x710021c820).
    void BuildFaceLists();

    // An entry of the collision group table: a group and the number of entries that follow it as
    // its members (each of them a group with members of its own).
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
    // The name of the first member of `node`'s group; parts are only looked at for a mesh node
    // with `withParts` (0x710020d8d0).
    const char* GetGroupName(const GroupNode& node, bool withParts) const;

    // The number of meshes of the model, the array first.
    u32 GetMeshCount() const { return m_Model.m_MeshCount + m_Model.m_ExtraMeshes.size(); }
    CMeshWiiU* GetMesh(u32 index) const {
        if (index < m_Model.m_MeshCount) {
            return &m_Model.m_Meshes[index];
        }
        return m_Model.m_ExtraMeshes[index - m_Model.m_MeshCount];
    }
    // Mesh `name` of the model, or -1.
    s32 FindMesh(const char* name) const {
        for (u32 i = 0; i < GetMeshCount(); i++) {
            if (strcmp(name, GetMesh(i)->m_Name) == 0) {
                return i;
            }
        }
        return -1;
    }

    // The first mesh of the model's array in collision group `group`, or -1.
    s32 FindMeshGroup(u16 group) const;
    // The entry of group `group` in the group table, or -1.
    s32 FindGroupNode(u16 group) const {
        for (s32 i = 0; i < m_GroupNodeCount; i++) {
            if (m_GroupNodes[i].m_Group == group) {
                return i;
            }
        }
        return -1;
    }

    // The name of the part of the scene's mesh that face `face` belongs to, or an empty string.
    const char* GetFacePartName(u32 face) const {
        if (m_Parts.m_NamePool == nullptr || m_Parts.m_NameOffsets == nullptr) {
            return "";
        }
        return m_Parts.m_NamePool + m_Parts.m_NameOffsets[GetFacePart(face)];
    }
    // The part of the scene's mesh that face `face` belongs to.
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

    // The full name of a bounding shape, or an empty string (0x710020d7f0).
    std::string GetShapeName(const ShapeRef& ref) const;
    // Whether the box of the scene's face `face` meets the box from `min` to `max` in x and z.
    bool IsFaceNear(u32 face, const math::Vec3& min, const math::Vec3& max) const;
    // The lowest and highest point of the scene's face `face`, moved up with its part `part`.
    f32 GetFaceBottom(u32 part, u32 face) const;
    f32 GetFaceTop(u32 part, u32 face) const;

    CBShapeDataWiiU m_ShapeData;  // 0x08: read by CCollisionSceneWiiU::Load
    PartList m_Parts;             // 0xb0
    CMeshWiiU m_Mesh;             // 0x100
    // Per-face records of the loader: 0x14 bytes, a u16 and 0x20 bytes per face.
    union {
        u8* m_FaceInfo;     // 0x2d0
        // How far each part is moved up (wld::chr::CollectSceneFaces reads it so).
        f32* m_PartOffsetY;
    };
    u16* m_FaceWords;   // 0x2d8
    // The box of each face of the scene's mesh (0x20 bytes each).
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
static_assert(sizeof(CCollisionScene::PartList) == 0x50, "PartList layout");
static_assert(offsetof(CCollisionScene, m_Model) == 0x2f0, "CCollisionScene layout");
static_assert(sizeof(CCollisionScene::FaceLists) == 0x60, "CCollisionScene::FaceLists layout");
static_assert(offsetof(CCollisionScene::FaceLists, m_Lists) == 0x48, "CCollisionScene::FaceLists layout");
static_assert(sizeof(CCollisionScene::FaceBox) == 0x20, "CCollisionScene::FaceBox layout");

class CCollisionSceneWiiU : public CCollisionScene {
public:
    // Inlined where a scene is made (MeshData's constructors, 0x710093b0c0): every member but
    // the mesh's matrices starts cleared, one store at a time.
    CCollisionSceneWiiU() {}
    virtual ~CCollisionSceneWiiU();  // 0x710021da50

    // Reads the scene from the collision file (0x710021cbe4).
    void Load(const void* data);

    // Set when the file starts with the mark 0x01000100 or 0x02000100 instead of a version.
    bool m_Marked = false;  // 0x368
    u8 pad_369[0x370 - 0x369];
    std::vector<u32> m_Buffer;  // 0x370: the CRC-32 of each group node's name
};
static_assert(sizeof(CCollisionSceneWiiU) == 0x390, "CCollisionSceneWiiU layout");
static_assert(offsetof(CCollisionSceneWiiU, m_Marked) == 0x368, "CCollisionSceneWiiU layout");
static_assert(offsetof(CCollisionSceneWiiU, m_Buffer) == 0x370, "CCollisionSceneWiiU layout");

// The object behind the field's collision (CollisionWorld::m_Scene; the name is invented,
// NAME_PROVENANCE.md): only the places the player is put back at after falling are mapped
// (hit::GetSafetyZone).
class CollisionMap {
public:
    // Makes `tree` the map's octree and sets up m_ObjTree over its bounds (0x71002122bc).
    void setTree(const std::shared_ptr<collision::hit::CheckCTree>& tree);
    // Adds the meshes and shapes of `mesh` to the map's scene and keeps it in m_Meshes
    // (0x7100212784).
    void addMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh);
    // Takes them out again (0x7100212c20; wld::chr::Chr::~Chr).
    void removeMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh);
    // Builds the "<Y_Limit>" floor below the map and adds it to the scene (0x710021319c).
    void createYLimit();

    // The scene of the map: the octree's mesh data's.
    CCollisionSceneWiiU* getScene() const;

    // A grid of four levels over the map (0x155 = 1 + 4 + 16 + 64 + 256 cells; 0x60 bytes).
    struct ObjTree {
        // Files `shape` in the cell of the box from `min` to `max` (0x71008daf54; the name is
        // invented). The cell is found as CCollisionScene::FaceLists finds its own: the grid
        // has the same layout.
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
    // The characters of the last CollisionWorld::update (0x71002142a4 stores it at the end).
    const std::vector<wld::chr::Chr*>* m_Chrs;                        // 0x30
    std::unique_ptr<ObjTree> m_ObjTree;                               // 0x38
    // The result of the last CheckSegmentFiltered hit (0x70 bytes).
    u8 m_LastResult[0xb0 - 0x40];                                     // 0x40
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

// The collision tuning values (0x71025027b0; the name is invented). Only what the face filters
// read is mapped.
struct CollisionParam {
    u8 pad_00[0x7e];
    // The probe sweeps keep every face they hit, not only the first (wld::chr::SweepProbeFaces;
    // name invented).
    bool m_SweepAllHits;  // 0x7e
    u8 pad_7f[0x84 - 0x7f];
    f32 m_FloorNormalY;  // 0x84: faces whose normal's Y is above this are floors
    // The collision object's walk (wld::chr::HitFaceSelection; names invented): the floors it
    // takes, and the lowest normal Y a wall may have.
    f32 m_WalkFloorNormalY;  // 0x88
    // The walk's face tests keep a face above the move's box whose normal's Y is above this,
    // and the probe sweeps the faces whose normal's Y is not (wld::chr::HitFaceBounds::checkFace,
    // SweepProbeFaces; name invented).
    f32 m_UpperFaceNormalY;  // 0x8c
    f32 m_WallMinNormalY;    // 0x90
    // The player's down pipes (PlayerStateManager::checkArea; provisional names): the wait
    // given as one is found, the radius it is found within and the one it is left beyond.
    f32 m_DownDokanWait;     // 0x94
    u8 pad_98[0x9c - 0x98];
    f32 m_DownDokanMoveScale;    // 0x9c: the ground move over a pipe once the wait is over
    u8 pad_a0[0xa4 - 0xa0];
    f32 m_DownDokanRadius;       // 0xa4
    f32 m_DownDokanLeaveRadius;  // 0xa8
    // How much the shape tests without a hit position grow the shapes when placing them
    // (provisional name).
    f32 m_ShapeMargin;  // 0xac
    u8 pad_b0[0xc0 - 0xb0];
    // Copied to m_NearFaceLimit before each walk of the collision object (CheckCTree::_checkMap;
    // name invented).
    s32 m_NearFaceLimitBase;  // 0xc0
    u8 pad_c4[0xd9 - 0xc4];
    bool m_DrawTree;  // 0xd9: debug drawing of the octree's face lists
    u8 pad_da[0xe8 - 0xda];
    // The hammer's hit (Player::updateHammerHit; names invented): how far from it background objects
    // are crushed and grass is bent, how long the damage shape stays (in frames) and its width, and
    // how long before the hit frame a contact already stops the swing (in frames).
    f32 m_HammerCrushRadius;     // 0xe8
    f32 m_HammerGrassRadius;     // 0xec
    u8 pad_f0[0xf4 - 0xf0];
    s32 m_HammerDamageTime;      // 0xf4
    f32 m_HammerDamageDiameter;  // 0xf8
    u8 pad_fc[0x100 - 0xfc];
    f32 m_HammerEarlyHitFrames;  // 0x100
    u8 pad_104[0x190 - 0x104];
    // The step pass of the collision object's walls (wld::chr::PushOutOfWalls; names
    // invented): its sphere is the object's radius times a scale that grows from
    // m_StepScaleMin (0.3) to m_StepScaleMax (0.9) over m_StepGrowTime (4) frames of standing
    // still, and runs from m_StepBottom (0.45) above the feet to the step height.
    f32 m_StepScaleMin;   // 0x190
    f32 m_StepScaleMax;   // 0x194
    f32 m_StepGrowTime;   // 0x198
    f32 m_StepBottom;     // 0x19c
    u8 pad_1a0[0x1d0 - 0x1a0];
    // The slopes (degrees) the face gathering keeps when asked to (wld::chr::GetSlopeAngle).
    f32 m_SlopeAngleMax;  // 0x1d0
    f32 m_SlopeAngleMin;  // 0x1d4
    u8 pad_1d8[0x1e3 - 0x1d8];
    // A body stuck in the walls keeps only the water walls at once (wld::chr::ResolveWalls;
    // clear by default).
    bool m_StuckWaterOnly;  // 0x1e3
    u8 pad_1e4[0x1e8 - 0x1e4];
    // The collision object's face gathering (wld::chr::HitObj::collectNearFaces; names
    // invented): above this many faces it gathers again with a smaller box; what its first
    // gathering found, kept and dropped, and what its last one found.
    s32 m_NearFaceLimit;     // 0x1e8
    u8 pad_1ec[0x1f0 - 0x1ec];
    s32 m_NearFacesKept;     // 0x1f0
    s32 m_NearFacesDropped;  // 0x1f4
    u32 m_NearFacesFound;    // 0x1f8
    u32 m_NearFacesTested;   // 0x1fc
    s32 m_StuckKind15Timer;  // 0x200
    s32 m_StuckWaterTimer;   // 0x204
    s32 m_WallKind15Timer;   // 0x208
    s32 m_WallWaterTimer;    // 0x20c
    s32 m_StuckInWallsTimer; // 0x210
    u8 pad_214[0x23c - 0x214];
    // Debug copies of the collision object's walls pass: a pass was blocked, and the frames
    // left of its extra exclusion (wld::chr::ResolveStep, ResolveWalls).
    bool m_WallsBlocked;  // 0x23c
    u8 pad_23d[0x278 - 0x23d];
    f32 m_ExtraExcludeTime;  // 0x278
    u8 pad_27c[0x288 - 0x27c];
    // Which of the hits HitFaceHitList::sortHits counts and how it takes their directions (1-7, 0
    // for the plain way; name invented).
    s32 m_HitSortMode;  // 0x288
    // The debug ellipse test of the collision object's sphere sweeps (HitFaceHitList::sweepSphere;
    // names invented): with it on, an object whose sizes across differ is tested as an upright
    // ellipse; m_EllipseRound tests a round one that way too, and m_EllipseFlatPush keeps only the
    // part of the push along the face's normal across, for lists that ask for it.
    bool m_EllipseTest;      // 0x28c
    bool m_EllipseRound;     // 0x28d
    bool m_EllipseFlatPush;      // 0x28e
    bool m_DisablePlayerMapHit;  // 0x28f
    u8 pad_290[0x2a0 - 0x290];
    // The hit and the push of sortHits' last ellipse push (debug copies).
    math::Vec3 m_SortHitPos;  // 0x2a0
    math::Vec3 m_SortPush;    // 0x2b0
    u8 pad_2c0[0x2e0 - 0x2c0];
    // What the last ellipse test pushed by, before and after m_EllipseFlatPush, with their
    // lengths (each written twice), and the second length as a percentage of the first.
    math::Vec3 m_EllipsePush;        // 0x2e0
    f32 m_EllipsePushLength;           // 0x2f0
    u8 pad_2f4[0x300 - 0x2f4];
    math::Vec3 m_EllipseFlatPushed;  // 0x300
    f32 m_EllipseFlatPushedLength;     // 0x310
    f32 m_EllipsePushPercent;          // 0x314
    u8 pad_318[0x31a - 0x318];
    bool m_UseWallMinNormalY;  // 0x31a: walls must reach m_WallMinNormalY
};
static_assert(offsetof(CollisionParam, m_HammerEarlyHitFrames) == 0x100, "CollisionParam layout");
static_assert(offsetof(CollisionParam, m_StepBottom) == 0x19c, "CollisionParam layout");
static_assert(offsetof(CollisionParam, m_ExtraExcludeTime) == 0x278, "CollisionParam layout");
static_assert(offsetof(CollisionParam, m_HitSortMode) == 0x288, "CollisionParam layout");
static_assert(offsetof(CollisionParam, m_NearFaceLimit) == 0x1e8, "CollisionParam layout");
static_assert(offsetof(CollisionParam, m_NearFacesTested) == 0x1fc, "CollisionParam layout");
static_assert(offsetof(CCollisionScene, m_FaceWork) == 0x2e0, "CCollisionScene layout");
static_assert(offsetof(CollisionParam, m_EllipseTest) == 0x28c, "CollisionParam layout");
static_assert(offsetof(CollisionParam, m_SortPush) == 0x2b0, "CollisionParam layout");
static_assert(offsetof(CollisionParam, m_EllipsePush) == 0x2e0, "CollisionParam layout");
static_assert(offsetof(CollisionParam, m_EllipsePushPercent) == 0x314, "CollisionParam layout");
static_assert(offsetof(CollisionParam, m_UseWallMinNormalY) == 0x31a, "CollisionParam layout");
extern CollisionParam g_CollisionParam;

// A face filter of the segment checks: true for faces to skip (0x710020a690-0x710020a6c0).
typedef bool (*FaceFilter)(const math::Vec3& normal);
bool IsNotFloorFace(const math::Vec3& normal);
bool IsUpwardFace(const math::Vec3& normal);
bool IsNotWallFace(const math::Vec3& normal);

// Switches the collision of the part, mesh or bounding shape `name` of `scene` off (or on), and
// with `withGroup` that of every member of its collision group (0x710020c430).
void SetDisableMeshCollision(const char* name, CCollisionScene* scene, bool disable, bool withGroup);

// Whether the node `node` of `scene` is `branch` or below it (0x710020dac0, not decompiled yet; the
// name is invented).
bool IsSceneNodeInBranch(const std::string& branch, const std::string& node, const CCollisionScene* scene);

// A bounding shape that holds a point (0x18 bytes): the shape, its attribute and how far the
// point is above the bottom of an oriented box (-1 for the other shapes).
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

// Writes the switched-on bounding shapes of `scene` that hold `pos` to `hits` and returns their
// number; `max` when there are more than `max` (0x710020c8d0).
u32 FindShapesAt(const math::Vec3& pos, CCollisionScene* scene, ShapeHit* hits, u32 max);

// The result of the capsule-triangle test 0x710021ac14 (0x30 bytes).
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

// Tests the capsule of `radius` and `height` at the origin against the triangle a, b, c with
// normal `normal` (0x710021ac14; the name is invented). Partly decompiled.
// The same for a sphere of `radius` (0x710021a6ec; the name is invented).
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

// A query of a list of faces that keeps the first face a capsule hits (the name is invented).
class CFaceHitQuery {
public:
    // What a face carries besides its triangle (0x18 bytes).
    struct FaceInfo {
        u64 m_Attribute;
        union {
            u64 m_Word08;
            // As the collision object's face gathering fills them (wld::chr::CollectSceneFaces):
            // the part's word and the face's index in its mesh.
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
    // A triangle with its normal (0x60 bytes).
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
    // A face the capsule hits (0x40 bytes); HitCapsule sorts these by time.
    struct Hit {
        s32 m_Face;                       // 0x00
        f32 m_Time;                       // 0x04
        math::Vec3 m_Pos;                // 0x10: in the capsule's space
        math::Vec3 m_Normal;             // 0x20: in the capsule's space
        f32 m_Distance;                   // 0x30: of the capsule's origin from the face's plane
        bool m_Valid;                     // 0x34

        bool operator<(const Hit& other) const { return m_Time < other.m_Time; }
    };

    // Tests the capsule at `pos` turned by `mtx` against every face whose attribute has none of
    // the bits of `exclude` (and one of m_Mask, when that is set), and keeps the first hit
    // (0x710020bf20).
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

// A list of faces of the queries (the pair at CFaceHitQuery::m_Faces).
struct CFaceList {
    CFaceList() {}
    CFaceList(CFaceHitQuery::Face* faces, u32 count) : m_Faces(faces), m_Count(count) {}
    CFaceList(const CFaceList& other) : m_Faces(other.m_Faces), m_Count(other.m_Count) {}
    CFaceList& operator=(const CFaceList&) = default;

    CFaceHitQuery::Face* m_Faces;
    u32 m_Count;
};

// A face a segment check leaves out (the one it started on).
struct SegmentHitInfo {
    u8 pad_00[0x0c];
    u32 m_Face;   // 0x0c
    s16 m_Mesh;   // 0x10: -1 for none
};
static_assert(sizeof(SegmentHitInfo) == 0x14, "SegmentHitInfo layout");
static_assert(offsetof(SegmentHitInfo, m_Mesh) == 0x10, "SegmentHitInfo layout");

// The nearest face of the scene's meshes that the segment start-end hits; true when there is one
// (0x710020a6f0).
// FAKE: noescape on `result` stands for what LTO infers from main's definition (_checkWaterSurface
// orders the stores to its local SegmentHit freely around its other loads).
bool HitSegmentMeshes(const math::Vec3* start, const math::Vec3* end,
                      __attribute__((noescape)) CFaceHitQuery* result, void* work, const CCollisionScene* scene,
                      bool twoSided, u64 exclude, u64 mask, const SegmentHitInfo* ignore, FaceFilter filter);
// The segment start + t * delta against the triangle a, b, c; `t` gets the fraction (0x710020b7b0).
bool IntersectSegmentTriangle(const math::Vec3& start, const math::Vec3& delta, const math::Vec3& a,
                              const math::Vec3& b, const math::Vec3& c, f32* t);
// The unit normal of the triangle a, b, c (0x710020b930).
void CalcTriangleNormal(math::Vec3* out, const math::Vec3& a, const math::Vec3& b, const math::Vec3& c);
// The nearest face of `faces` that the segment hits (0x710020ba00).
bool HitSegmentFaceList(const math::Vec3& start, const math::Vec3& end, CFaceHitQuery* result,
                        const CFaceList* faces, bool twoSided, u64 exclude, FaceFilter filter, u64 mask);
// The same over the faces listed in `indices` (ended by -1) (0x710020bd70).
bool HitSegmentFaces(const math::Vec3& start, const math::Vec3& end, CFaceHitQuery* result,
                     CFaceList faces, const void* unused, const s32* indices, u64 exclude, u64 mask);
// True when the group `name` is `group` or lies inside it in the scene's group table (0x710020dac0).
bool IsInCollisionGroup(const char* group, const char* name, const CCollisionSceneWiiU* scene);
// The leaf of the tree below `node` that holds the point, looking at two axes for the planes
// 0 (x, z), 1 (x, y) and 2 (y, z), and at all three otherwise (0x710020dd20).
void FindTreeLeaf(f32 x, f32 y, f32 z, s32 plane, CTreeNode* node, CTreeNode** leaf);
// The faces CollisionWorld::collectFaces found along a segment (0x20 bytes, from heap 0; the
// name is invented).
struct FaceHitList {
    CFaceHitQuery::Face* m_Faces;   // 0x00
    u32 m_FaceCount;                // 0x08
    CFaceHitQuery::Face* m_Buffer;  // 0x10
    u32 m_Max;                      // 0x18
    u32 m_Found;                    // 0x1c
};
static_assert(sizeof(FaceHitList) == 0x20, "FaceHitList layout");

// Frees a FaceHitList and its faces (the buffer pointer is cleared first, as a member
// unique_ptr would).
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

// What the segment test of CollisionWorld::checkSegmentScene finds (0x50 bytes; copied to
// CollisionResult + 0x20).
struct SegmentHit {
    // The "no mesh" mark is set after the vectors are zeroed.
    SegmentHit() { m_Mesh = -2; }

    u64 m_Attribute;       // 0x00
    u32 m_Word08;          // 0x08
    u32 m_Face;            // 0x0c: in the scene's mesh
    s16 m_Mesh;            // 0x10: the model's mesh, -1 for the scene's mesh, below -1 for none
    u8 pad_12[0x18 - 0x12];
    f32 m_Distance;        // 0x18
    math::Vec3 m_Normal;   // 0x20
    math::Vec3 m_Pos;      // 0x30
    math::Vec3 m_Contact;  // 0x40
};
static_assert(sizeof(SegmentHit) == 0x50, "SegmentHit layout");
