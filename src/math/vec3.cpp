// The field's collision world and map (CollisionWorld, CollisionMap; 0x710021203c-0x710021c044),
// with the character collision step and the containers its code instantiates.

#include <string.h>

#include <memory>
#include <string>
#include <vector>

#include "collision/hit/check_c_tree.h"
#include "collision/hit/result_area_hit.h"
#include "collision/mesh/mesh_data.h"
#include "global/c_collision_scene.h"
#include "math/angle.h"
#include "script/game.h"
#include "wld/chr/chr.h"

// The segment test of the octree (0x710021f3d8, the unit after this one; not decompiled yet). `work`
// gets a buffer the caller frees; `filter` is a FaceFilter or the object to leave out.
struct SegmentWork {
    ~SegmentWork() { delete[] m_Buffer; }

    u8 pad_00[0x10];
    u8* m_Buffer;  // 0x10
};
bool CheckTreeSegment(collision::hit::CheckCTree* tree, const CollisionSegment& segment, CollisionResult* result,
                      std::unique_ptr<SegmentWork>* work, const void* filter, u64 mask, u32 flags);

CCollisionSceneWiiU* CollisionMap::getScene() const {
    return m_Tree->m_MeshData->m_Scene.get();
}

// 0x710021203c
void CollisionWorld::unload() {
    m_Scene->m_Tree.reset();
    m_Scene->m_ObjTree.reset();
    m_Scene->m_Meshes.clear();
    m_Scene->m_Meshes.shrink_to_fit();
}

// 0x71002122b8
void CollisionWorld::main() {}

// 0x71002122bc
void CollisionMap::setTree(const std::shared_ptr<collision::hit::CheckCTree>& tree) {
    m_Tree = tree;
    m_ObjTree.reset(new ObjTree());
    ObjTree* grid = m_ObjTree.get();
    CCollisionSceneWiiU* scene = getScene();
    u32 dimension = m_Tree->m_MeshData->m_Tree->m_Dimension;
    grid->m_Max = scene->m_Mesh.m_Max;
    grid->m_Min = scene->m_Mesh.m_Min;
    grid->m_Depth = 4;
    grid->m_Width = 0x10;
    grid->m_Plane = dimension == 2 ? 2 : dimension == 1;
    grid->m_Size = grid->m_Max - grid->m_Min;
    // 1 + 4 + 16 + 64 + 256 cells for the four levels below the whole map.
    grid->m_Cells.resize(0x155);
    for (u32 i = 0; i < grid->m_Cells.size(); i++) {
        grid->m_Cells[i].clear();
    }
    if (g_CollisionParam.m_DrawTree) {
        // 0x710021c5b0: the scene's face lists for drawing (CCollisionScene, not named yet).
        scene->CreateFaceLists(dimension);
    }
}

// 0x7100212784
void CollisionMap::addMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh) {
    CCollisionSceneWiiU* added = mesh->m_Scene.get();
    // TODO: each mesh's std::string at 0x1b0 is set to the mesh data's name here (CMeshWiiU maps
    // that string as m_OwnsBuffer and m_Buffer so far).
    CCollisionSceneWiiU* scene = getScene();
    u32 count = added->m_Model.m_MeshCount;
    if (&scene->m_Model != &added->m_Model) {
        for (u32 i = 0; i < count; i++) {
            CMeshWiiU& part = added->m_Model.m_Meshes[i];
            if (part.m_Kind != 1) {
                continue;
            }
            if (scene->m_Model.m_ExtraMeshes.size() >= 10000) {
                break;
            }
            scene->m_Model.m_ExtraMeshes.push_back(&part);
        }
    }
    CBShapeData& shapes = added->m_ShapeData;
    if (shapes.m_Aabbs.m_Count + shapes.m_Obbs.m_Count + shapes.m_Hulls.m_Count != 0) {
        shapes.m_Name = mesh->m_Name;
        if (&shapes != &scene->m_ShapeData && scene->m_ShapeData.m_Children.size() < 1000) {
            scene->m_ShapeData.m_Children.push_back(&shapes);
        }
    }
    m_Meshes.push_back(mesh);
}

// 0x7100212c20
void CollisionMap::removeMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh) {
    CCollisionSceneWiiU* added = mesh->m_Scene.get();
    CCollisionSceneWiiU* scene = getScene();
    // The meshes and shapes are replaced with the defaults, so the indices of the others stay.
    std::vector<CMeshWiiU*>& extra = scene->m_Model.m_ExtraMeshes;
    for (u32 i = 0; i < added->m_Model.m_MeshCount && !extra.empty(); i++) {
        CMeshWiiU* part = &added->m_Model.m_Meshes[i];
        if (part->m_Kind != 1) {
            continue;
        }
        for (u32 j = 0; j < extra.size(); j++) {
            if (extra[j] == part) {
                extra[j] = static_cast<CMeshWiiU*>(scene->m_Model.GetMesh(0));
                break;
            }
        }
    }
    CBShapeData& shapes = added->m_ShapeData;
    if (shapes.m_Aabbs.m_Count + shapes.m_Obbs.m_Count + shapes.m_Hulls.m_Count != 0) {
        std::vector<CBShapeData*>& children = scene->m_ShapeData.m_Children;
        for (u32 j = 0; j < children.size(); j++) {
            if (children[j] == &shapes) {
                children[j] = scene->m_ShapeData.GetDefault();
                break;
            }
        }
    }
    // The first entry of `mesh` (or the first expired one when `mesh` is empty) goes.
    std::vector<std::weak_ptr<collision::mesh::MeshData>>::iterator it = m_Meshes.begin();
    for (; it != m_Meshes.end(); ++it) {
        std::shared_ptr<collision::mesh::MeshData> locked = it->lock();
        if (locked ? locked == mesh : mesh == nullptr) {
            break;
        }
    }
    if (it != m_Meshes.end()) {
        m_Meshes.erase(it);
    }
}

// 0x7100212e6c
bool CollisionWorld::checkFloor(const CollisionSegment& segment, CollisionResult* result) {
    CollisionResult hit;
    if (m_Scene->m_Tree == nullptr) {
        return false;
    }
    CheckTreeSegment(m_Scene->m_Tree.get(), segment, &hit, nullptr, nullptr, 0, 0);
    if (hit.m_Object == nullptr) {
        return false;
    }
    if (result != nullptr) {
        *result = hit;
    }
    return true;
}

// 0x7100212f34
bool CollisionWorld::checkSegment(CollisionResult* result, const CollisionSegment& segment, const void* ignore,
                                  u64 mask) {
    CollisionResult hit;
    if (m_Scene->m_Tree == nullptr) {
        return false;
    }
    std::unique_ptr<SegmentWork> work;
    CheckTreeSegment(m_Scene->m_Tree.get(), segment, &hit, &work, ignore, mask, 0);
    work.reset();
    if (hit.m_Object == nullptr) {
        return false;
    }
    *result = hit;
    return true;
}

// 0x7100213068
bool CollisionWorld::checkSegment(CollisionResult* result, const CollisionSegment& segment, const void* ignore) {
    CollisionResult hit;
    if (m_Scene->m_Tree == nullptr) {
        return false;
    }
    std::unique_ptr<SegmentWork> work;
    CheckTreeSegment(m_Scene->m_Tree.get(), segment, &hit, &work, ignore, 0, 0);
    work.reset();
    if (hit.m_Object == nullptr) {
        return false;
    }
    *result = hit;
    return true;
}

// 0x710021319c
void CollisionMap::createYLimit() {
    m_YLimit.reset(new CMeshWiiU());
    CMeshWiiU* mesh = m_YLimit.get();
    mesh->Allocate(4, 2);
    CCollisionSceneWiiU* scene = getScene();
    const math::Vec3& min = scene->m_Mesh.m_Min;
    const math::Vec3& max = scene->m_Mesh.m_Max;
    // A quad at y = 0 that reaches 10 past the map on every side.
    f32 left = min.get_x() - 10.0f;
    f32 back = min.get_z() - 10.0f;
    f32 right = max.get_x() + 10.0f;
    f32 front = max.get_z() + 10.0f;
    CMeshT::Vertex* vertices = mesh->m_Vertices;
    vertices[0] = {{left, 0.0f, back, 0.0f}};
    vertices[1] = {{left, 0.0f, front, 0.0f}};
    vertices[2] = {{right, 0.0f, front, 0.0f}};
    vertices[3] = {{right, 0.0f, back, 0.0f}};
    CMeshT::Face* faces = mesh->m_Faces;
    faces[0].m_Indices[0] = 0;
    faces[0].m_Indices[1] = 1;
    faces[0].m_Indices[2] = 2;
    faces[0].m_Normal[0] = 0.0f;
    faces[0].m_Normal[1] = 1.0f;
    faces[0].m_Normal[2] = 0.0f;
    faces[0].m_Normal[3] = 0.0f;
    faces[1].m_Indices[0] = 0;
    faces[1].m_Indices[1] = 2;
    faces[1].m_Indices[2] = 3;
    faces[1].m_Normal[0] = 0.0f;
    faces[1].m_Normal[1] = 1.0f;
    faces[1].m_Normal[2] = 0.0f;
    faces[1].m_Normal[3] = 0.0f;
    mesh->m_Kind = 1;
    mesh->SetName("<Y_Limit>");
    mesh->SetBounds(math::Vec3(left, 0.0f, back), math::Vec3(right, 0.0f, front));
    mesh->m_Origin = math::Vec3(0.0f, 0.0f, 0.0f);
    mesh->SetMatrix(math::Mtx43::Identity());
    mesh->m_Disabled = 1;
    getScene()->m_Model.m_ExtraMeshes.push_back(mesh);
}

// Normalises `v`, or sets it to `fallback` when it has no length.
// 0x7100213f90
static void SafeNormalize(math::Vec3& v, const math::Vec3& fallback) {
    if (!v.Normalize()) {
        v = fallback;
    }
}

// 0x7100213524
bool CollisionWorld::searchSafetyZone(const math::Vec3& pos, const math::Vec3& dir, f32 width, f32 height,
                                      f32 depth, u64 mask, u32 flags) {
    m_Scene->m_SafetyZones.clear();
    // The box around the character: 1% larger than its size, raised by half its height.
    f32 halfHeight = (height + 2.7f + 6.0f) * 0.5f * 1.01f;
    math::Vec3 size((width + depth) * 1.01f, halfHeight, (width + depth) * 1.01f);
    math::Vec3 center(pos.get_x(), pos.get_y() + halfHeight - 6.0f, pos.get_z());
    // TODO: the rest of 0x7100213524 (2.6 KB): the area query 0x710021f664 over the box, then
    // for each candidate the direction's angle (angleABf, inlined with its table at
    // 0x7100d18094), a floor check below it (CheckTreeSegment) and push_back of the point into
    // m_SafetyZones (std::deque<math::Vec3>::__add_back_capacity, 0x710021969c).
    return !m_Scene->m_SafetyZones.empty();
}

// A shape as the shape tests take it: its data and the type that picks the test.
struct TypedShape {
    const void* m_Data;
    const std::type_info* m_Type;  // 0x08
};

// 0x710021400c
bool CollisionWorld::checkShapes(const void* a, const void* b, const void* dataA, const void* dataB,
                                 math::Vec3* pos) {
    const std::type_info& typeA = *static_cast<const TypedShape*>(a)->m_Type;
    const std::type_info& typeB = *static_cast<const TypedShape*>(b)->m_Type;
    if (pos != nullptr) {
        const util::TypeDispatcher<bool, math::Vec3&>::Function* test = m_Scene->m_PosDispatcher.find(typeA, typeB);
        if (test != nullptr) {
            return (*test)(dataA, dataB, *pos);
        }
    }
    const util::TypeDispatcher<bool>::Function* test = m_Scene->m_Dispatcher.find(typeA, typeB);
    if (test == nullptr) {
        return false;
    }
    return (*test)(dataA, dataB);
}

// 0x71002142a4
void CollisionWorld::update(const std::vector<wld::chr::Chr*>& chrs) {
    std::vector<wld::chr::Chr*> work = chrs;
    if (m_Scene->m_Tree != nullptr) {
        CCollisionSceneWiiU* scene = m_Scene->getScene();
        if (!g_CollisionParam.m_DrawTree) {
            if (scene->m_FaceLists != nullptr) {
                scene->DeleteFaceLists();
            }
        } else {
            if (scene->m_FaceLists == nullptr) {
                scene->CreateFaceLists(m_Scene->m_Tree->m_MeshData->m_Tree->m_Dimension);
            }
            // 0x710021c820: draws the face lists (CCollisionScene, not named yet).
            scene->BuildFaceLists();
        }
    }
    // TODO: the collision of the characters: 0x71008d7c0c and 0x71008d7ed8 on a work block of
    // the character list and six result vectors; then, with the flags at 0x71025027bb and
    // 0x71025027ba of g_CollisionParam clear, 0x7100221f60 on each character's +0x38, the static
    // 0x2008-byte table at 0x7102502b20 (0x7100223114), and 0x7100418cfc on each character's
    // +0x18.
    // The frame's tasks: those that return false are taken out.
    u32 frame = 0;  // TODO: the u32 at +0xa0 of the object at 0x7100f0bea0's global
    for (u32 i = 0; i < m_Scene->m_Tasks.size();) {
        if (!m_Scene->m_Tasks[i](frame)) {
            m_Scene->m_Tasks.erase(m_Scene->m_Tasks.begin() + i);
        } else {
            i++;
        }
    }
}

// 0x7100214700
void MoveOnCollision(wld::chr::Chr* chr, const void* a, const void* b, bool flag, void* hit, bool flag5,
                     bool flag6, bool flag7, bool flag8, bool flag9, bool flag10, void* result) {
    // TODO: 13.5 KB, the character's collision step that 0x71008d7ed8 calls three times. It
    // tests the character's segments against the map (CheckSegmentFiltered with IsNotFloorFace,
    // IsNotWallFace and IsUpwardFace, HitSegmentMeshes), the shapes (CBShapeData::CountAabbs,
    // GetAabb), the face filters and the result lambdas of
    // CheckCTree::searchAndEntryMeshHit (its $_4 std::function), normalising with SafeNormalize.
}

// The face check of the field's map along start-end with `filter`; `pos` and `normal` get the
// hit (zero when there is none), and the map keeps the whole result.
// 0x7100217bf0
static bool CheckSegmentFiltered(const math::Vec3& start, const math::Vec3& end, math::Vec3* pos, math::Vec3* normal,
                                 const u64* mask, FaceFilter filter) {
    CollisionSegment segment(start, end);
    CollisionResult hit;
    std::unique_ptr<SegmentWork> work;
    CollisionMap* map = g_CollisionScene->m_Scene;
    std::shared_ptr<collision::hit::CheckCTree> tree = map->m_Tree;
    bool found = CheckTreeSegment(tree.get(), segment, &hit, &work, reinterpret_cast<const void*>(filter), *mask, 0);
    math::Vec3 hitPos(0.0f, 0.0f, 0.0f);
    math::Vec3 hitNormal(0.0f, 0.0f, 0.0f);
    if (found) {
        memcpy(map->m_LastResult, &hit, sizeof(map->m_LastResult));
        hitPos = hit.m_Pos;
        hitNormal = hit.m_Normal;
    }
    tree.reset();
    work.reset();
    *pos = hitPos;
    if (normal != nullptr) {
        *normal = hitNormal;
    }
    return found;
}

// 0x7100218f7c
static void EntryAreaHit(void* context, s32 type, const std::string& name) {
    collision::hit::ResultAreaHit area;
    area.m_Name = name;
    area.m_Type = 3;
    // TODO: builds a result pair (the hit info 0x71008cb710 of the character at context's +8,
    // +0xaf0 with "" and 1; `type`; a new util::DynamicTuple::DynamicTupleCore<ResultAreaHit>
    // of `area`) and enters it (0x7100221c50 on *context). When the pair's name (or the empty
    // static string at 0x7102502b00) is in the list at 0x7102578e60 + 0x50 (0x71008f412c), it
    // is entered a second time with the type 0xd.
}

// 0x7100217e40
// Draft (unbuilt): the area hits of the player (CollisionStep::run calls it for "mario" with the
// map's scene). Each probe point finds the map's shapes there (FindShapesAt, at most 8) and
// enters their names as area hits of a type, then tests the field map's shape objects of kind
// 0x200 against the same point (collision::hit::HitShapeObj) and enters those too.
static void EntryPlayerAreaHit(wld::chr::Chr* chr, CCollisionScene* scene) {
    // TODO: the field map's shape objects: wld::fld::gmap::Manager::getGmap() of the manager at
    // +0x40 of the object at 0x7100f0bf38, when its list is not empty; the list is the vector at
    // +0x20 of the object at the map's +0xaf0 (null: none).
    // TODO: the context EntryAreaHit gets: the hit info at +0x38 of chr->m_HitShape, then `chr`.
    void* context[2] = {nullptr, chr};

    math::Vec3 pos = chr->m_Position + chr->m_HitOffsetPos;
    // TODO: whether the character's hit shape set has an enabled part of kind 7 whose shape's
    // query (vtable slot 2 with the type 0x7100f0bf68) gives 3; same below with kind 9 for the
    // head probe.
    bool inKind7 = false;
    bool inKind9 = false;

    ShapeHit hits[8];
    auto enterShapes = [&](const math::Vec3& at, s32 type, s32 extraType, bool extra) {
        u32 count = FindShapesAt(at, scene, hits, 8);
        for (u32 i = 0; i < count; i++) {
            CCollisionScene::ShapeRef ref = {hits[i].m_Kind, hits[i].m_Index};
            EntryAreaHit(context, type, scene->GetShapeName(ref));
            if (extra) {
                EntryAreaHit(context, extraType, scene->GetShapeName(ref));
            }
        }
        // TODO: then each shape object of kind 0x200 of the field map is tested against `at` with
        // collision::hit::HitShapeObj (a point ShapeObj at `at`, the identity matrix cached in a
        // function static, and the object's matrix at its +0x18's +0x80); a hit enters the
        // object's name with the same types.
    };

    // The feet: type 0; 7 inside a kind 7 part; 0x15 while the player's state is 0x10.
    enterShapes(pos, 0, 7, inKind7);
    // TODO: type 0x15 for every hit when the current state (m_StateManager's +0x28, its +0x48)
    // is 0x10.

    // The head: type 1; 0x18 inside a kind 9 part while the jump data is "mario_jumpbarabara".
    math::Vec3 head(pos.get_x(), pos.get_y() + chr->m_HitHeight, pos.get_z());
    bool barabara = inKind9 && chr->m_JumpData != nullptr && strcmp(chr->m_JumpData->name, "mario_jumpbarabara") == 0;
    enterShapes(head, 1, 0x18, barabara);

    // Half the height up, half the width in front (type 2) and behind (type 3).
    f32 frontX = pos.get_x();
    f32 frontZ = pos.get_z();
    math::MoveDir(frontX, frontZ, chr->m_HitWidth * 0.5f, chr->m_Dir);
    enterShapes(math::Vec3(frontX, pos.get_y() + chr->m_HitHeight * 0.5f, frontZ), 2, 0, false);
    f32 backX = pos.get_x();
    f32 backZ = pos.get_z();
    math::MoveDir(backX, backZ, chr->m_HitWidth * 0.5f, chr->m_Dir + 180.0f);
    enterShapes(math::Vec3(backX, pos.get_y() + chr->m_HitHeight * 0.5f, backZ), 3, 0, false);

    // TODO: the hammer: when bit 1 of the player's action flags is set and its hammer has hit
    // the map (HAMMER_HIT, HAMMER_HIT_KIND_MESH), the shapes at the hammer's m_HitPos are entered
    // with the type 0xf, and also 0x12 when the byte at +0x4d of the state manager's +8's +0x48
    // is set; the rest of the function (from 0x7100218c00) is not drafted.
}

// Intersection tests of segments, rays, spheres, capsules and boxes with triangles and planes
// (0x7100219f94-0x710021c044). The segment-triangle tests are the scalar triple product test of
// Ericson's Real-Time Collision Detection.

#include "math/vec3.h"

#include <cmath>

#include "global/c_collision_scene.h"
#include "math/vector.h"

static inline math::Vec3 Load(const nn::util::Vector3fType* v) {
    return math::Vec3(v->_v);
}

// 0x710021aa80
bool IntersectSegmentTriangleTwoSided(const nn::util::Vector3fType* p, const nn::util::Vector3fType* q,
                                      const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                                      const nn::util::Vector3fType* c, f32* t) {
    math::Vec3 ab = Load(b) - Load(a);
    math::Vec3 ac = Load(c) - Load(a);
    math::Vec3 n = ab.Cross(ac);
    math::Vec3 qp = Load(p) - Load(q);
    math::Vec3 start = Load(p);
    f32 d = qp.Dot(n);
    if (d <= 0.0f) {
        // From the back: test the segment the other way round.
        qp = Load(q) - Load(p);
        d = qp.Dot(n);
        if (d <= 0.0f) {
            return false;
        }
        start = Load(q);
    }
    math::Vec3 ap = start - Load(a);
    *t = ap.Dot(n);
    if (*t < 0.0f || *t > d) {
        return false;
    }
    math::Vec3 e = qp.Cross(ap);
    f32 v = ac.Dot(e);
    if (v < 0.0f || v > d) {
        return false;
    }
    f32 w = -ab.Dot(e);
    if (w > 0.0f || v - w > d) {
        return false;
    }
    *t = (1.0f / d) * *t;
    return true;
}

// 0x710021b670
bool IntersectSegmentTriangle(const nn::util::Vector3fType* p, const nn::util::Vector3fType* q,
                              const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                              const nn::util::Vector3fType* c, f32* t) {
    math::Vec3 ab = Load(b) - Load(a);
    math::Vec3 ac = Load(c) - Load(a);
    math::Vec3 qp = Load(p) - Load(q);
    math::Vec3 n = ab.Cross(ac);
    f32 d = qp.Dot(n);
    if (d <= 0.0f) {
        return false;
    }
    math::Vec3 ap = Load(p) - Load(a);
    *t = ap.Dot(n);
    if (*t < 0.0f || *t > d) {
        return false;
    }
    math::Vec3 e = qp.Cross(ap);
    f32 v = ac.Dot(e);
    if (v < 0.0f || v > d) {
        return false;
    }
    f32 w = ab.Dot(e);
    if (w > 0.0f || v - w > d) {
        return false;
    }
    *t = (1.0f / d) * *t;
    return true;
}

// 0x710021ba60
bool IntersectSegmentTriangle(const nn::util::Vector3fType* p, const nn::util::Vector3fType* q,
                              const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                              const nn::util::Vector3fType* c, const nn::util::Vector3fType* normal, f32* t) {
    math::Vec3 ab = Load(b) - Load(a);
    math::Vec3 ac = Load(c) - Load(a);
    math::Vec3 qp = Load(p) - Load(q);
    math::Vec3 n = ab.Cross(ac);
    f32 d = qp.Dot(n);
    if (d <= 0.0f) {
        return false;
    }
    math::Vec3 ap = Load(p) - Load(a);
    *t = ap.Dot(n);
    if (*t < 0.0f || *t > d) {
        return false;
    }
    math::Vec3 e = qp.Cross(ap);
    f32 v = ac.Dot(e);
    if (v < 0.0f || v > d) {
        return false;
    }
    f32 w = ab.Dot(e);
    if (w > 0.0f || v - w > d) {
        return false;
    }
    *t = (1.0f / d) * *t;
    return true;
}

// The slab of one axis: narrows [tmin, tmax] to where the ray is between min and max.
static inline bool ClipSlab(f32 origin, f32 dir, f32 min, f32 max, f32* tmin, f32* tmax) {
    if (std::fabs(dir) < 0.0001f) {
        return min <= origin && origin <= max;
    }
    f32 ood = 1.0f / dir;
    f32 t1 = ood * (min - origin);
    f32 t2 = ood * (max - origin);
    if (t1 > t2) {
        f32 swap = t1;
        t1 = t2;
        t2 = swap;
    }
    if (*tmin <= t1) {
        *tmin = t1;
    }
    if (t2 <= *tmax) {
        *tmax = t2;
    }
    return *tmin <= *tmax;
}

// 0x710021b7e0
bool IntersectRayAABB(const nn::util::Vector3fType* p, const nn::util::Vector3fType* dir,
                      const nn::util::Vector3fType* center, const nn::util::Vector3fType* extent,
                      nn::util::Vector3fType* hit) {
    math::Vec3 origin = Load(p);
    math::Vec3 d = Load(dir);
    math::Vec3 min = Load(center) - Load(extent);
    math::Vec3 max = Load(center) + Load(extent);
    f32 tmin = 0.0f;
    f32 tmax = 9999999.0f;
    if (!ClipSlab(origin.get_x(), d.get_x(), min.get_x(), max.get_x(), &tmin, &tmax) ||
        !ClipSlab(origin.get_y(), d.get_y(), min.get_y(), max.get_y(), &tmin, &tmax) ||
        !ClipSlab(origin.get_z(), d.get_z(), min.get_z(), max.get_z(), &tmin, &tmax)) {
        return false;
    }
    hit->_v = (origin + d * tmin)._v;
    return true;
}

// 0x710021bbd0
bool TestAABBPlane(f32 distance, const nn::util::Vector3fType* extent, const nn::util::Vector3fType* center,
                   const nn::util::Vector3fType* normal, f32* depth) {
    math::Vec3 n = Load(normal);
    math::Vec3 e = Load(extent);
    f32 r = std::fabs(n.get_z()) * e.get_z() + std::fabs(n.get_x()) * e.get_x() + std::fabs(n.get_y()) * e.get_y();
    f32 s;
    if (center == nullptr) {
        s = -distance;
    } else {
        // The four lanes: the plane's distance is in the normal's w.
        float32x4_t prod = vmulq_f32(normal->_v, center->_v);
        s = vgetq_lane_f32(prod, 0) + vgetq_lane_f32(prod, 1) + vgetq_lane_f32(prod, 2) + vgetq_lane_f32(prod, 3) -
            distance;
    }
    if (std::fabs(s) <= r) {
        *depth = r - s;
    }
    return std::fabs(s) <= r;
}

// 0x710021bc50
bool TestAABBTriangle(const nn::util::Vector3fType* center, const f32* extent, const nn::util::Vector3fType* a,
                      const nn::util::Vector3fType* b, const nn::util::Vector3fType* c, f32* depth, f32* axis) {
    // FAKE: main's first argument is the box's half size and the second its (optional) centre;
    // the parameter names follow the name in data/functions.csv until the call sites are read.
    math::Vec3 e = Load(center);
    math::Vec3 v0 = Load(a);
    math::Vec3 v1 = Load(b);
    math::Vec3 v2 = Load(c);
    if (extent != nullptr) {
        math::Vec3 offset(extent);
        v0 -= offset;
        v1 -= offset;
        v2 -= offset;
    }
    // The box's face normals.
    for (s32 i = 0; i < 3; i++) {
        f32 p0 = i == 0 ? v0.get_x() : i == 1 ? v0.get_y() : v0.get_z();
        f32 p1 = i == 0 ? v1.get_x() : i == 1 ? v1.get_y() : v1.get_z();
        f32 p2 = i == 0 ? v2.get_x() : i == 1 ? v2.get_y() : v2.get_z();
        f32 r = i == 0 ? e.get_x() : i == 1 ? e.get_y() : e.get_z();
        f32 lo = std::fmin(p0, std::fmin(p1, p2));
        f32 hi = std::fmax(p0, std::fmax(p1, p2));
        if (lo > r || hi < -r) {
            return false;
        }
    }
    // TODO: main then tests the nine cross products of the box axes and the triangle's edges
    // (the second half of 0x710021bc50) before the triangle's plane.
    math::Vec3 normal = (v1 - v0).Cross(v2 - v0);
    nn::util::Vector3fType plane;
    plane._v = normal._v;
    plane._v = vsetq_lane_f32(normal.Dot(v0), plane._v, 3);
    nn::util::Vector3fType extentV;
    extentV._v = e._v;
    if (axis != nullptr) {
        *axis = 0.0f;
    }
    return TestAABBPlane(normal.Dot(v0), &extentV, nullptr, &plane, depth);
}

// 0x710021a6ec
bool HitSphereTriangle(f32 radius, CapsuleTriangleHit* hit, const nn::util::Vector3fType* velocity,
                       const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                       const nn::util::Vector3fType* c, const nn::util::Vector3fType* normal,
                       const nn::util::Vector3fType* up) {
    // TODO: main sweeps the sphere along `velocity`: it moves the triangle's plane out by
    // `radius`, finds where the centre crosses it, and when that point is outside the triangle
    // tests the segment against the triangle's edges (IntersectSegmentTriangleTwoSided, with a
    // function-local zero vector); the hit is written to `hit`.
    math::Vec3 n = Load(normal);
    math::Vec3 v = Load(velocity);
    f32 dist = n.Dot(math::Vec3() - Load(a));
    f32 speed = n.Dot(v);
    hit->m_Hit = false;
    if (speed >= 0.0f) {
        return false;
    }
    f32 t = (radius - dist) / speed;
    if (t < 0.0f || t > 1.0f) {
        return false;
    }
    f32 time = 0.0f;
    nn::util::Vector3fType from;
    from._v = math::Vec3()._v;
    nn::util::Vector3fType to;
    to._v = (v - n * radius)._v;
    if (!IntersectSegmentTriangleTwoSided(&from, &to, a, b, c, &time)) {
        return false;
    }
    hit->m_Hit = true;
    hit->m_Time = time;
    hit->m_Pos._v = (v * time - n * radius)._v;
    (void)up;
    return true;
}

// 0x710021ac14
bool HitCapsuleTriangle(f32 radius, f32 height, CapsuleTriangleHit* hit, const nn::util::Vector3fType* velocity,
                        const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                        const nn::util::Vector3fType* c, const nn::util::Vector3fType* normal,
                        const nn::util::Vector3fType* up) {
    // TODO: main tests the capsule's two end spheres and its side against the triangle (2648
    // bytes, sharing HitSphereTriangle's tail); only the end sphere test is written.
    math::Vec3 top = Load(up) * height;
    nn::util::Vector3fType ta;
    nn::util::Vector3fType tb;
    nn::util::Vector3fType tc;
    ta._v = (Load(a) - top)._v;
    tb._v = (Load(b) - top)._v;
    tc._v = (Load(c) - top)._v;
    if (HitSphereTriangle(radius, hit, velocity, &ta, &tb, &tc, normal, up)) {
        return true;
    }
    return HitSphereTriangle(radius, hit, velocity, a, b, c, normal, up);
}
