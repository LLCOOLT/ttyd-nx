#pragma once

// The collision scene of a map (global-namespace classes from RTTI: CCollisionScene and the
// CCollisionSceneWiiU that reads the Wii U collision format): the bounding shapes, a list of named
// parts, a mesh, the model of the map's meshes and a table of collision groups. Member names are
// invented (NAME_PROVENANCE.md).

#include <string.h>

#include <deque>
#include <string>
#include <vector>

#include "global/c_b_shape_data.h"
#include "global/c_mesh_wii_u.h"
#include "global/c_model.h"
#include "math/vector.h"
#include "types.h"

class CCollisionScene {
public:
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
        u32 m_Count;          // 0x04
        u32* m_NameOffsets;   // 0x08: into m_NamePool
        // The first face of each part in the scene's mesh, with the face total after the last.
        u32* m_FaceStarts;    // 0x10
        u32* m_Words;         // 0x18
        u64* m_Attributes;    // 0x20: one per part
        u32* m_Flags;         // 0x28: one per part, cleared by the loader
        u32* m_Disabled;      // 0x30: one per part
        u16* m_Groups;        // 0x38: one per part
        u32 m_NamePoolSize;   // 0x40
        char* m_NamePool;     // 0x48
    };

    // Lists of faces (0x60 bytes; only the vector is mapped).
    struct FaceLists {
        u8 pad_00[0x48];
        std::vector<std::vector<u32>> m_Lists;  // 0x48
    };

    // Deletes m_FaceLists (0x710021c4c4).
    void DeleteFaceLists();

    // An entry of the collision group table: a group and the number of entries that follow it as
    // its members (each of them a group with members of its own).
    struct GroupNode {
        u16 m_Group;
        u8 pad_02;
        u8 m_MemberCount;
    };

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
    s32 FindMeshGroup(u16 group) const {
        for (u32 i = 0; i < m_Model.m_MeshCount; i++) {
            if (m_Model.m_Meshes[i].m_Group == group) {
                return i;
            }
        }
        return -1;
    }
    // The entry of group `group` in the group table, or -1.
    s32 FindGroupNode(u16 group) const {
        for (s32 i = 0; i < m_GroupNodeCount; i++) {
            if (m_GroupNodes[i].m_Group == group) {
                return i;
            }
        }
        return -1;
    }

    // The full name of a bounding shape, or an empty string (0x710020d7f0).
    std::string GetShapeName(const ShapeRef& ref) const;

    CBShapeDataWiiU m_ShapeData;  // 0x08: read by CCollisionSceneWiiU::Load
    PartList m_Parts;             // 0xb0
    CMeshWiiU m_Mesh;             // 0x100
    // Per-face records of the loader: 0x14 bytes, a u16 and 0x20 bytes per face.
    u8* m_FaceInfo;               // 0x2d0
    u16* m_FaceWords;             // 0x2d8
    u8* m_FaceWork;               // 0x2e0
    u8 pad_2e8[0x2f0 - 0x2e8];
    CModelWiiU m_Model;           // 0x2f0
    u16 m_GroupNodeCount;         // 0x350
    GroupNode* m_GroupNodes;      // 0x358
    FaceLists* m_FaceLists;       // 0x360
};
static_assert(sizeof(CCollisionScene::PartList) == 0x50, "PartList layout");
static_assert(offsetof(CCollisionScene, m_Model) == 0x2f0, "CCollisionScene layout");

class CCollisionSceneWiiU : public CCollisionScene {
public:
    virtual ~CCollisionSceneWiiU();  // 0x710021da50

    // Reads the scene from the collision file (0x710021cbe4).
    void Load(const void* data);

    u8 pad_368[0x370 - 0x368];
    std::vector<u8> m_Buffer;  // 0x370
};

// The object behind the field's collision (CollisionWorld::m_Scene; the name is invented,
// NAME_PROVENANCE.md): only the places the player is put back at after falling are mapped
// (hit::GetSafetyZone).
class CollisionMap {
public:
    u8 pad_00[0xb0];
    std::deque<math::Vec3> m_SafetyZones;  // 0xb0
};

// Switches the collision of the part, mesh or bounding shape `name` of `scene` off (or on), and
// with `withGroup` that of every member of its collision group (0x710020c430).
void SetDisableMeshCollision(const char* name, CCollisionScene* scene, bool disable, bool withGroup);
