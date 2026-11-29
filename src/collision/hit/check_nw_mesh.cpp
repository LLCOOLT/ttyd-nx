#include "collision/hit/check_nw_mesh.h"

namespace collision {

namespace mesh {

// The mesh of a map without collision files: an empty scene and tree, named "コリジョンなし"
// (no collision).
// 0x710093b0c0
std::shared_ptr<MeshData> MeshData::CreateEmpty() {
    std::shared_ptr<hit::CheckNwMesh> mesh = std::make_shared<hit::CheckNwMesh>();
    mesh->m_Scene.reset(new CCollisionSceneWiiU());
    mesh->m_Tree.reset(new CTreeWiiU());
    mesh->m_Name.assign("コリジョンなし");
    return mesh;
}

}  // namespace mesh

namespace hit {

// 0x710093b3cc
CheckNwMesh::~CheckNwMesh() {}

}  // namespace hit

}  // namespace collision
