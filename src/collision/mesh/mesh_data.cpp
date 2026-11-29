#include "collision/mesh/mesh_data.h"

#include "fs/file.h"

namespace collision {
namespace mesh {

// The scene is read from the mesh file; the octree only when the scene has faces and the tree
// file is there, and its work area is made in any case then.
// 0x71008c63ec
MeshData::MeshData(const fs::File& mesh, const fs::File& tree)
    : m_Scene(new CCollisionSceneWiiU()), m_Tree(new CTreeWiiU()) {
    if (mesh.getData() == nullptr) {
        return;
    }
    m_Scene->Load(mesh.getData());
    if (m_Scene->m_Mesh.m_FaceCount == 0 || tree.getData() == nullptr) {
        return;
    }
    if (tree.getSize() > 0) {
        m_Tree->Load(reinterpret_cast<const CTreeWiiU::FileHeader*>(tree.getData()));
    }
    if (m_Tree->m_Work == nullptr) {
        m_Tree->m_Work = new u8[CTreeWiiU::WORK_SIZE];
    }
}

// A mesh without an octree (inlined in Create).
MeshData::MeshData(const fs::File& mesh) : m_Scene(new CCollisionSceneWiiU()), m_Tree(new CTreeWiiU()) {
    if (mesh.getData() != nullptr) {
        m_Scene->Load(mesh.getData());
    }
}

// 0x71008c6a08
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

// The mesh of one file, named after it; null when the file is empty (Mobj::init).
// 0x71008c6748
std::shared_ptr<MeshData> MeshData::Create(const fs::File& mesh) {
    if (mesh.getSize() == 0) {
        return nullptr;
    }
    std::shared_ptr<MeshData> data = std::make_shared<MeshData>(mesh);
    data->m_Name = mesh.getName();
    data->m_MeshName = mesh.getName();
    return data;
}

}  // namespace mesh
}  // namespace collision
