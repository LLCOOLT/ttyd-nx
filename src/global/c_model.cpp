// CModel, a model of meshes kept from the Wii U version.

#include "global/c_model.h"

/** Makes room for `count` meshes; the base class has none. */
void CModel::Allocate(u32 count) {}

/** Works out the box round all meshes. */
void CModel::CalcBounds() {
    m_Min = math::Vec3(99999.0f, 99999.0f, 99999.0f);
    m_Max = math::Vec3(-99999.0f, -99999.0f, -99999.0f);
    for (u32 i = 0; i < m_MeshCount; i++) {
        CMeshWiiU& mesh = m_Meshes[i];
        if (mesh.m_Min.get_x() < m_Min.get_x()) {
            m_Min.set_x(mesh.m_Min.get_x());
        }
        if (mesh.m_Min.get_y() < m_Min.get_y()) {
            m_Min.set_y(mesh.m_Min.get_y());
        }
        if (mesh.m_Min.get_z() < m_Min.get_z()) {
            m_Min.set_z(mesh.m_Min.get_z());
        }
        if (mesh.m_Max.get_x() > m_Max.get_x()) {
            m_Max.set_x(mesh.m_Max.get_x());
        }
        if (mesh.m_Max.get_y() > m_Max.get_y()) {
            m_Max.set_y(mesh.m_Max.get_y());
        }
        if (mesh.m_Max.get_z() > m_Max.get_z()) {
            m_Max.set_z(mesh.m_Max.get_z());
        }
    }
}

/** Adds up the vertices and indices of the meshes. */
void CModel::CalcCounts() {
    m_IndexCount = 0;
    m_VertexCount = 0;
    for (u32 i = 0; i < m_MeshCount; i++) {
        m_VertexCount += m_Meshes[i].m_VertexCount;
        m_IndexCount += m_Meshes[i].m_FaceCount * 3;
    }
}

/** The base class has no mesh to give. */
CMeshT* CModel::GetMesh() {
    return nullptr;
}

/** Does nothing; nobody calls it. */
void CModel::Reserved() {}
