#pragma once

// The collision mesh of a map (RTTI: collision::mesh::MeshData): the scene and octree read from
// the map's collision files, shared through std::shared_ptr.

#include <memory>
#include <string>
#include <vector>

#include "global/c_collision_scene.h"
#include "global/c_tree_wii_u.h"
#include "fs/file.h"
#include "types.h"

namespace collision {
namespace mesh {

// FAKE (docs/FAKES.md): placement new into a direct call of the global operator new, returned as
// a unique_ptr: the member initialised from the returned unique_ptr is the call's noalias return
// slot (as with make_unique), so main stores the members before the objects' vtables.
template <typename T>
inline std::unique_ptr<T> NewUnique() {
    return std::unique_ptr<T>(new (::operator new(sizeof(T))) T());
}

class MeshData {
public:
    // Reads the scene from `mesh` and the octree from `tree` (0x71008c63ec).
    MeshData(const fs::File& mesh, const fs::File& tree);
    // Reads the scene from `mesh` alone (inlined in the one-file Create).
    // FAKE (docs/FAKES.md): NewUnique, not make_unique. A new-expression's builtin allocation
    // lets clang promote make_shared's file reference to the data pointer, read before the
    // allocations; main reads it after them.
    explicit inline MeshData(const fs::File& mesh)
        : m_Scene(NewUnique<CCollisionSceneWiiU>()), m_Tree(NewUnique<CTreeWiiU>()) {
        if (mesh.getData() != nullptr) {
            m_Scene->Load(mesh.getData());
        }
    }
    virtual ~MeshData();

    // The mesh of the one file `mesh`, named `name` (or after `mesh` when `name` is null); null
    // when the file is empty (0x71008c6748; Mobj::init).
    static std::shared_ptr<MeshData> Create(const fs::File& mesh, const char* name);

    // A mesh named `name`, or after the mesh file when `name` is null; null when the mesh file
    // is empty (0x71008c665c).
    static std::shared_ptr<MeshData> Create(const fs::File& mesh, const fs::File& tree, const char* name);
    // An empty mesh for a map without collision files (0x710093b0c0).
    static std::shared_ptr<MeshData> CreateEmpty();

protected:
    // For a derived mesh that sets the scene and tree itself (collision::hit::CheckNwMesh).
    MeshData() {}

public:

    std::unique_ptr<CCollisionSceneWiiU> m_Scene;
    std::unique_ptr<CTreeWiiU> m_Tree;
    std::string m_MeshName;
    std::string m_TreeName;
    std::string m_Name;
    std::vector<u8> m_Buffer;
};

}  // namespace mesh
}  // namespace collision
