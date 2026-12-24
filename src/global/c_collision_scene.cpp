// CCollisionScene, the collision scene of a map.

#include "global/c_collision_scene.h"

#include <algorithm>
#include <cmath>
#include <vector>

/** Frees the parts, the records of the faces and the grid of the meshes. */
CCollisionScene::~CCollisionScene() {
    m_Parts.Free();
    delete[] m_FaceInfo;
    m_FaceInfo = nullptr;
    delete[] m_FaceWords;
    m_FaceWords = nullptr;
    delete[] m_FaceWork;
    m_FaceWork = nullptr;
    DeleteFaceLists();
    if (m_Model.m_Meshes != nullptr) {
        delete[] m_Model.m_Meshes;
        m_Model.m_Meshes = nullptr;
    }
    m_Model.m_MeshCount = 0;
    m_Model.m_ExtraMeshes.clear();
    m_Mesh.Free();
    delete[] m_GroupNodes;
    m_GroupNodes = nullptr;
    m_GroupNodeCount = 0;
}

/** Deletes m_FaceLists. */
void CCollisionScene::DeleteFaceLists() {
    delete m_FaceLists;
    m_FaceLists = nullptr;
}

/** Replaces m_FaceLists with an empty grid over the mesh's bounds. */
void CCollisionScene::CreateFaceLists(u32 dimension) {
    DeleteFaceLists();
    FaceLists* lists = new FaceLists;
    m_FaceLists = lists;
    lists->m_Max = m_Mesh.m_Max;
    lists->m_Min = m_Mesh.m_Min;
    lists->m_Dimension = dimension == 2 ? 2 : dimension == 1;
    lists->m_Depth = 4;
    lists->m_Resolution = 0x10;
    lists->m_Size = lists->m_Max - lists->m_Min;
    // One list per cell of the five levels: 1 + 4 + 16 + 64 + 256.
    lists->m_Lists.resize(0x155);
    for (FaceLists::List& list : lists->m_Lists) {
        list.clear();
    }
}

/** Calls HitCapsuleTriangle. */
// FAKE: it stands in this file so that it is inlined into CFaceHitQuery::HitCapsule only at the link.
bool TestCapsuleTriangle(f32 radius, f32 height, __attribute__((noescape)) CapsuleTriangleHit* hit,
                         const nn::util::Vector3fType* foot, const nn::util::Vector3fType* a,
                         const nn::util::Vector3fType* b, const nn::util::Vector3fType* c,
                         const nn::util::Vector3fType* normal, const nn::util::Vector3fType* up) {
    return HitCapsuleTriangle(radius, height, hit, foot, a, b, c, normal, up);
}

/** The index of the shape `name` in each list (this data's shapes only), or -1. */
// FAKE: the four lookups below stand in this file so that they are inlined into SetDisableMeshCollision only at
// the link; the original has no copies of them.
s32 CBShapeData::FindAabb(const char* name) const {
    for (u32 i = 0; i < m_Aabbs.m_Count; i++) {
        if (strcmp(m_NamePool + m_NameOffsets[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

/** The index of the turned box called `name`, -1 for none. */
s32 CBShapeData::FindObb(const char* name) const {
    for (u32 i = 0; i < m_Obbs.m_Count; i++) {
        if (strcmp(m_NamePool + m_NameOffsets[m_Aabbs.m_Count + i], name) == 0) {
            return i;
        }
    }
    return -1;
}

/** The index of the hull called `name`, -1 for none. */
s32 CBShapeData::FindHull(const char* name) const {
    for (u32 i = 0; i < m_Hulls.m_Count; i++) {
        if (strcmp(m_NamePool + m_NameOffsets[m_Obbs.m_Count + m_Aabbs.m_Count + i], name) == 0) {
            return i;
        }
    }
    return -1;
}

/** The first mesh of the model's array in collision group `group`, or -1. */
s32 CCollisionScene::FindMeshGroup(u16 group) const {
    for (u32 i = 0; i < m_Model.m_MeshCount; i++) {
        if (m_Model.m_Meshes[i].m_Group == group) {
            return i;
        }
    }
    return -1;
}
