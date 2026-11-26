#include "global/c_mesh_wii_u.h"

#include "global/c_model.h"

CMeshT::~CMeshT() {
    if (m_Vertices != nullptr) {
        delete[] m_Vertices;
        m_Vertices = nullptr;
        m_VertexCount = 0;
        m_VertexMax = 0;
    }
    if (m_Faces != nullptr) {
        delete[] m_Faces;
        m_FaceCount = 0;
        m_FaceMax = 0;
        m_Faces = nullptr;
    }
}

void CMeshT::SetName(const char* name) {
    for (u32 i = 0; i < NAME_SIZE - 1; i++) {
        if (name[i] == '\0') {
            break;
        }
        m_Name[i] = name[i];
        m_Name[i + 1] = '\0';
    }
}

void CMeshWiiU::Allocate(u32 vertexCount, u32 faceCount) {
    m_VertexCount = vertexCount;
    m_VertexMax = vertexCount;
    m_FaceCount = faceCount;
    m_FaceMax = faceCount;
    m_Vertices = new Vertex[vertexCount];
    m_Faces = new Face[faceCount];
}

CMeshWiiU::~CMeshWiiU() {
    Free();
    if (m_OwnsBuffer && m_Buffer != nullptr) {
        delete[] m_Buffer;
    }
}

void CMeshWiiU::Free() {
    delete[] m_Vertices;
    m_Vertices = nullptr;
    delete[] m_Faces;
    m_VertexCount = 0;
    m_VertexMax = 0;
    m_FaceCount = 0;
    m_FaceMax = 0;
    m_Faces = nullptr;
}

void CModelWiiU::Reserved() {}
