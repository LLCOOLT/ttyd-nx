#include "collision/hit/check_nw_mesh.h"

namespace collision {

namespace mesh {

// The mesh of a map without collision files: an empty scene and tree, named "コリジョンなし"
// (no collision).
// 0x710093b0c0
std::shared_ptr<MeshData> MeshData::CreateEmpty() {
    std::shared_ptr<MeshData> mesh = std::make_shared<hit::CheckNwMesh>();
    // FAKE: placement new into mem::g_Manager->Alloc: main reloads the members after the
    // allocations, which a builtin new lets the compiler skip.
    mesh->m_Scene.reset(new (mem::g_Manager->Alloc(sizeof(CCollisionSceneWiiU), 0x10, 0)) CCollisionSceneWiiU());
    mesh->m_Tree.reset(new (mem::g_Manager->Alloc(sizeof(CTreeWiiU), 0x10, 0)) CTreeWiiU());
    mesh->m_Name.assign("コリジョンなし");
    return mesh;
}

}  // namespace mesh

namespace hit {

// 0x710093b3cc
CheckNwMesh::~CheckNwMesh() {}

}  // namespace hit

}  // namespace collision
