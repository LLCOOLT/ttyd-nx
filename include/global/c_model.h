#pragma once

// CModel (RTTI, no namespace; CModelWiiU derives from it): a model format kept from the Wii U
// version, a set of meshes with their bounding box. Its code is at 0x7100207764-0x7100207978 (the
// deleting destructor, 0x710020756c, is the abstract-class trap clang 13 cannot match);
// CModelWiiU's is with the meshes (0x7100211b6c-0x7100211e4c). Slot and member names are invented
// (NAME_PROVENANCE.md).

#include <vector>

#include "global/c_mesh_wii_u.h"
#include "math/vector.h"
#include "types.h"

class CModel {
public:
    // Deletes the meshes (0x7100207764).
    virtual ~CModel();
    // Makes room for `count` meshes (slot 2; CModelWiiU's is 0x7100211b6c).
    virtual void Allocate(u32 count);
    // Reads the model from `stream` (slot 3; CModelWiiU's is 0x7100211c58).
    virtual void Load(void* stream) = 0;
    // The bounding box of every mesh (slot 4, 0x710020783c).
    virtual void CalcBounds();
    // The vertex and index totals of the meshes (slot 5, 0x7100207928).
    virtual void CalcCounts();
    // Mesh `index` (slot 6; CModelWiiU's is 0x7100211d20).
    virtual CMeshT* GetMesh(u32 index);
    // Slot 7.
    virtual void Reserved();

    u32 m_MeshCount;    // 0x08
    u32 m_IndexCount;   // 0x0c: three per face
    u32 m_VertexCount;  // 0x10
    u8 pad_14[0x18 - 0x14];
    CMeshWiiU* m_Meshes;  // 0x18: new[]
    math::Vec3 m_Min;     // 0x20
    math::Vec3 m_Max;     // 0x30
    // Cleared and freed by the destructor; nothing in CModel's own code fills it.
    std::vector<u8> m_Buffer;  // 0x40
};
static_assert(sizeof(CModel) == 0x60, "CModel layout");
