#pragma once

// The collision mesh of a map (RTTI: collision::mesh::MeshData): the scene and octree read from
// the map's collision files, shared through std::shared_ptr.

#include <memory>
#include <string>
#include <vector>

#include "global/c_collision_scene.h"
#include "global/c_tree_wii_u.h"
#include "types.h"

namespace fs {
class File;
}  // namespace fs

namespace collision {
namespace mesh {

class MeshData {
public:
    // Reads the scene from `mesh` and the octree from `tree` (0x71008c63ec). Not decompiled yet.
    MeshData(const fs::File& mesh, const fs::File& tree);
    virtual ~MeshData();

    // A mesh named `name`, or after the mesh file when `name` is null; null when the mesh file
    // is empty (0x71008c665c).
    static std::shared_ptr<MeshData> Create(const fs::File& mesh, const fs::File& tree, const char* name);

    std::unique_ptr<CCollisionSceneWiiU> m_Scene;
    std::unique_ptr<CTreeWiiU> m_Tree;
    std::string m_MeshName;
    std::string m_TreeName;
    std::string m_Name;
    std::vector<u8> m_Buffer;
};

}  // namespace mesh
}  // namespace collision
