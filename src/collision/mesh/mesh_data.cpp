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

MeshData::~MeshData() {}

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

/** The mesh of one file, named `name` (or after `mesh` when `name` is null); null when empty (Mobj::init). */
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

// Kept (possibly original): main keeps a vector-base destructor in this unit (0x71008dc558) taken only as the
// destructor of PlaneMode's s_Touched/s_TouchedPrev in a static registration record (0x7100f1b250) that our
// toolchain does not emit; the element type is a guess.
template class std::__vector_base<collision::hit::ShapeObj*, std::allocator<collision::hit::ShapeObj*> >;
