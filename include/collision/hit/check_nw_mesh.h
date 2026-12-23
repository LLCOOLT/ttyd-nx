#pragma once

// collision::hit::CheckNwMesh (RTTI; derived from collision::mesh::MeshData): a collision mesh
// that also owns an array of model meshes. Only the empty mesh a map without collision gets is
// seen built; the member name is invented (NAME_PROVENANCE.md).

#include <stddef.h>
#include <memory>

#include "collision/mesh/mesh_data.h"
#include "global/c_mesh_wii_u.h"

namespace collision {
namespace hit {

class CheckNwMesh : public mesh::MeshData {
public:
    CheckNwMesh() {}
    ~CheckNwMesh() override;  // 0x710093b3cc

    std::unique_ptr<CMeshWiiU[]> m_Meshes;  // 0x78
};
static_assert(sizeof(CheckNwMesh) == 0x80, "CheckNwMesh layout");
static_assert(offsetof(CheckNwMesh, m_Meshes) == 0x78, "CheckNwMesh layout");

}  // namespace hit
}  // namespace collision
