#pragma once

// The collision checks of characters against a map's octree (RTTI: collision::hit::CheckCTree),
// shared through std::shared_ptr. Only the members the code decompiled so far uses are mapped.

#include <memory>

#include "collision/mesh/mesh_data.h"

namespace collision {
namespace hit {

class CheckCTree {
public:
    std::shared_ptr<mesh::MeshData> m_MeshData;
};

}  // namespace hit
}  // namespace collision
