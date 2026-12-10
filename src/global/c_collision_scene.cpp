// CCollisionScene, the collision scene of a map (0x710021c044-0x710021c5b0).

#include "global/c_collision_scene.h"

#include <algorithm>
#include <cmath>
#include <vector>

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

// 0x710021c5b0
void CCollisionScene::CreateFaceLists(u32 dimension) {
    DeleteFaceLists();
    m_FaceLists = new FaceLists();
    m_FaceLists->m_Dimension = dimension == 2 ? 2 : dimension == 1;
    m_FaceLists->m_Depth = 4;
    m_FaceLists->m_Resolution = 0x10;
    m_FaceLists->m_Max = m_Mesh.m_Max;
    m_FaceLists->m_Min = m_Mesh.m_Min;
    m_FaceLists->m_Size = m_FaceLists->m_Max - m_FaceLists->m_Min;
    // One list per cell of the five levels: 1 + 4 + 16 + 64 + 256.
    m_FaceLists->m_Lists.resize(0x155);
    for (std::vector<FaceLists::List>::iterator it = m_FaceLists->m_Lists.begin();
         it != m_FaceLists->m_Lists.end(); ++it) {
        it->clear();
    }
}
