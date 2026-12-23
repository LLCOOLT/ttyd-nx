#pragma once

// CModel (RTTI, no namespace; CModelWiiU derives from it): a model format kept from the Wii U version, a
// set of meshes with their bounding box. Slot and member names are invented (NAME_PROVENANCE.md).

#include <vector>

#include "global/c_mesh_wii_u.h"
#include "math/vector.h"
#include "types.h"

class CModel {
public:
    virtual ~CModel();
    /** Makes room for `count` meshes (slot 2). */
    virtual void Allocate(u32 count);
    /** Reads the model from `stream` (slot 3). */
    virtual void Load(void* stream) = 0;
    /** The bounding box of every mesh (slot 4). */
    virtual void CalcBounds();
    /** The vertex and index totals of the meshes (slot 5). */
    virtual void CalcCounts();
    /** Mesh `index` (slot 6). */
    virtual CMeshT* GetMesh();
    /** Slot 7. */
    virtual void Reserved();

    u32 m_MeshCount = 0;    // 0x08
    u32 m_IndexCount = 0;   // 0x0c: three per face
    u32 m_VertexCount = 0;  // 0x10
    u8 pad_14[0x18 - 0x14];
    CMeshWiiU* m_Meshes = nullptr;  // 0x18: new[]
    math::Vec3 m_Min;     // 0x20
    math::Vec3 m_Max;     // 0x30
    // Meshes after the array, counted after it (CCollisionScene's mesh lookups); the destructor only
    // empties the vector.
    std::vector<CMeshWiiU*> m_ExtraMeshes;  // 0x40
};
static_assert(sizeof(CModel) == 0x60, "CModel layout");

/**
 * Deletes the meshes. Inline: CModelWiiU's deleting destructor inlines it at compile time, so the
 * vector's first `end = begin` store dies before the delete.
 */
inline CModel::~CModel() {
    if (m_Meshes != nullptr) {
        delete[] m_Meshes;
        m_Meshes = nullptr;
    }
    m_MeshCount = 0;
    m_ExtraMeshes.clear();
}

class CModelWiiU : public CModel {
public:
    virtual ~CModelWiiU() {}
    virtual void Allocate(u32 count);
    virtual void Load(void* stream);
    virtual CMeshT* GetMesh();   // a function-local static mesh
    virtual void Reserved();
};
