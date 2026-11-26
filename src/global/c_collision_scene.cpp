// CCollisionScene, the collision scene of a map (0x710021c044-0x710021c5b0).

#include "global/c_collision_scene.h"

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

void CCollisionScene::DeleteFaceLists() {
    delete m_FaceLists;
    m_FaceLists = nullptr;
}
