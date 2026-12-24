// collision::mesh::MeshData: a map's or an object's collision, read from its mesh file and its octree file.

#include "collision/mesh/mesh_data.h"

#include "fs/file.h"

namespace collision {
namespace mesh {

/**
 * The scene is read from the mesh file; the octree only when the scene has faces and the tree file is there,
 * and its work area is made in any case then.
 */
MeshData::MeshData(const fs::File& mesh, const fs::File& tree)
    : m_Scene(std::make_unique<CCollisionSceneWiiU>()), m_Tree(std::make_unique<CTreeWiiU>()) {
    CCollisionSceneWiiU* scene = m_Scene.get();
    CTreeWiiU* octree = m_Tree.get();
    if (mesh.getData() == nullptr) {
        return;
    }
    scene->Load(mesh.getData());
    if (scene->m_Mesh.m_FaceCount == 0 || tree.getData() == nullptr) {
        return;
    }
    if (tree.getSize() > 0) {
        octree->Load(reinterpret_cast<const CTreeWiiU::FileHeader*>(tree.getData()));
    }
    if (octree->m_Work == nullptr) {
        octree->m_Work = new u8[CTreeWiiU::WORK_SIZE];
    }
}

/** Has nothing to free but its members. */
MeshData::~MeshData() {}

/** A mesh named `name`, or after the mesh file when `name` is null; null when the mesh file is empty. */
std::shared_ptr<MeshData> MeshData::Create(const fs::File& mesh, const fs::File& tree, const char* name) {
    if (mesh.getSize() != 0) {
        std::shared_ptr<MeshData> data = std::make_shared<MeshData>(mesh, tree);
        if (name != nullptr) {
            data->m_Name = name;
        } else {
            data->m_Name = mesh.getName();
        }
        data->m_MeshName = mesh.getName();
        data->m_TreeName = tree.getName();
        return data;
    }
    return nullptr;
}

/**
 * The mesh of the one file `mesh`, named `name` (or after `mesh` when `name` is null); null when the file
 * is empty (Mobj::init).
 */
std::shared_ptr<MeshData> MeshData::Create(const fs::File& mesh, const char* name) {
    if (mesh.getSize() != 0) {
        std::shared_ptr<MeshData> data = std::make_shared<MeshData>(mesh);
        if (name != nullptr) {
            data->m_Name = name;
        } else {
            data->m_Name = mesh.getName();
        }
        data->m_MeshName = mesh.getName();
        return data;
    }
    return nullptr;
}

}  // namespace mesh
}  // namespace collision

namespace collision {
namespace hit {
struct ShapeObj;
}  // namespace hit
}  // namespace collision

// Kept (possibly original): the original has a vector's destructor in this file that only a record of statics uses.
// Guess: the element type.
template class std::__vector_base<collision::hit::ShapeObj*, std::allocator<collision::hit::ShapeObj*> >;
