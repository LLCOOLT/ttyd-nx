// The field's collision world and map (CollisionWorld, CollisionMap), with the character collision step and
// the containers its code instantiates.

#include <string.h>

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "fake.h"
#include "collision/dbg/debug_flag.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/collision_step.h"
#include "collision/hit/hit_info.h"
#include "collision/hit/relay_point.h"
#include "collision/hit/result_area_hit.h"
#include "collision/mesh/mesh_data.h"
#include "collision/object/obj_root.h"
#include "global/c_b_shape_data.h"
#include "global/c_collision_scene.h"
#include "gfx/camera.h"
#include "math/angle.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_Vector.h"
#include "nn/util/util_VectorZeroW.h"
#include "script/game.h"
#include "sys/time/manager.h"
#include "wld/chr/chr.h"
#include "wld/col/hammer_hit.h"
#include "wld/fld/manager.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

/** The map's collision scene, which belongs to the mesh data of its tree. */
CCollisionSceneWiiU* CollisionMap::getScene() const {
    return m_Tree->m_MeshData->m_Scene.get();
}

/** Drops the map's collision: its tree, its grid of objects and its list of meshes. */
void CollisionWorld::unload() {
    m_Scene->m_Tree.reset();
    m_Scene->m_ObjTree.reset();
    m_Scene->m_Meshes.clear();
    m_Scene->m_Meshes.shrink_to_fit();
}

/** Makes the map's collision tree (MapBase::load is its only caller). */
void CollisionWorld::setMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh) {
    std::shared_ptr<collision::hit::CheckCTree> tree = std::make_shared<collision::hit::CheckCTree>(mesh);
    m_Scene->setTree(tree);
}

/** The frame task; it does nothing. */
void CollisionWorld::main() {}

/**
 * The number of cells of a map grid with `depth` levels below the whole map
 * (src/collision/hit/collision_step.cpp).
 */
u32 CountGridCells(u32 depth);

/**
 * Lays `grid` over the box from `min` to `max` with `depth` levels of cells, all empty. `dimension` is the
 * collision file's and chooses the plane of the cells (ObjTree::m_Plane).
 */
inline void SetupGrid(CollisionMap::ObjTree* grid, const math::Vec3& max, const math::Vec3& min, u32 dimension,
                      u32 depth) {
    grid->m_Max = max;
    grid->m_Min = min;
    grid->m_Plane = dimension == 2 ? 2 : dimension == 1;
    grid->m_Depth = depth;
    grid->m_Width = 1 << depth;
    grid->m_Size = grid->m_Max - grid->m_Min;
    u32 count = CountGridCells(depth);
    grid->m_Cells.resize(count);
    for (auto& cell : grid->m_Cells) {
        cell.clear();
    }
}

/** Makes `tree` the map's collision tree and lays a new grid for the collision objects over the map. */
void CollisionMap::setTree(const std::shared_ptr<collision::hit::CheckCTree>& tree) {
    m_Tree = tree;
    m_ObjTree.reset(new (mem::g_Manager->Alloc(sizeof(ObjTree), 0x10, 0)) ObjTree());
    ObjTree* grid = m_ObjTree.get();
    u32 dimension = m_Tree->m_MeshData->m_Tree->m_Dimension;
    CCollisionSceneWiiU* scene = getScene();
    SetupGrid(grid, scene->m_Mesh.m_Max, scene->m_Mesh.m_Min, dimension, 4);
    if (collision::dbg::g_DebugFlag.m_UseMeshGrid) {
        // The scene's own grid, of its meshes.
        getScene()->CreateFaceLists(dimension);
    }
}

/** Adds the meshes and shapes of `mesh` to the map's scene and keeps it in m_Meshes. */
void CollisionMap::addMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh) {
    CCollisionSceneWiiU* added = mesh->m_Scene.get();
    CModel* addedModel = &added->m_Model;
    // FAKE: keeps the added model's address a value of its own.
    FAKE_VALUE(addedModel);
    for (u32 i = 0; i < added->m_Model.m_MeshCount; i++) {
        auto* meshes = added->m_Model.m_Meshes;
        meshes[i].m_ObjectName = mesh->m_Name.c_str();
    }
    CModel* sceneModel = &getScene()->m_Model;
    // FAKE: compares the addresses as integers, which keeps the order of the two sides.
    if (reinterpret_cast<uintptr_t>(sceneModel) != reinterpret_cast<uintptr_t>(addedModel)) {
        for (u32 i = 0; i < added->m_Model.m_MeshCount; i++) {
            CMeshWiiU& part = added->m_Model.m_Meshes[i];
            if (part.m_Kind != CMeshT::KIND_SHARED) {
                continue;
            }
            if (sceneModel->m_ExtraMeshes.size() >= 10000) {
                break;
            }
            sceneModel->m_ExtraMeshes.push_back(&part);
        }
    }
    CBShapeData& shapes = mesh->m_Scene->m_ShapeData;
    if (shapes.m_Aabbs.m_Count + shapes.m_Obbs.m_Count + shapes.m_Hulls.m_Count != 0) {
        CCollisionSceneWiiU* scene = getScene();
        shapes.m_Name = mesh->m_Name;
        CBShapeData* child = &shapes;
        if (child != &scene->m_ShapeData && scene->m_ShapeData.m_Children.size() < 1000) {
            scene->m_ShapeData.m_Children.push_back(child);
        }
    }
    m_Meshes.emplace_back(mesh);
}

/** Takes the meshes and shapes of `mesh` out of the map's scene again (wld::chr::Chr::~Chr). */
void CollisionMap::removeMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh) {
    // The meshes and shapes are replaced with the defaults, so the indices of the others stay.
    CCollisionSceneWiiU* added = mesh->m_Scene.get();
    CModel& model = getScene()->m_Model;
    for (u32 i = 0; i < added->m_Model.m_MeshCount && !model.m_ExtraMeshes.empty(); i++) {
        CMeshWiiU* part = &added->m_Model.m_Meshes[i];
        if (part->m_Kind != CMeshT::KIND_SHARED) {
            continue;
        }
        std::vector<CMeshWiiU*>::iterator it =
            std::find(model.m_ExtraMeshes.begin(), model.m_ExtraMeshes.end(), part);
        if (it != model.m_ExtraMeshes.end()) {
            *it = static_cast<CMeshWiiU*>(model.GetMesh());
        }
    }
    CBShapeData& shapes = mesh->m_Scene.get()->m_ShapeData;
    if (shapes.m_Aabbs.m_Count + shapes.m_Obbs.m_Count + shapes.m_Hulls.m_Count != 0) {
        CBShapeData& data = getScene()->m_ShapeData;
        std::vector<CBShapeData*>::iterator end = data.m_Children.end();
        std::vector<CBShapeData*>::iterator it = std::find(data.m_Children.begin(), end, &shapes);
        if (it != end) {
            *it = data.GetDefault();
        }
    }
    // The first entry of `mesh` (or the first expired one when `mesh` is empty) goes.
    std::vector<std::weak_ptr<collision::mesh::MeshData>>::iterator it =
        std::find_if(m_Meshes.begin(), m_Meshes.end(), [&mesh](const std::weak_ptr<collision::mesh::MeshData>& entry) {
            return entry.lock() == mesh;
        });
    if (it != m_Meshes.end()) {
        m_Meshes.erase(it);
    }
}

/** Whether the segment hits a face of the map; `result`, when given, gets the nearest hit. */
bool CollisionWorld::checkFloor(const CollisionSegment& segment, CollisionResult* result) {
    const FaceHitList* faces;
    CollisionResult hit;
    if (m_Scene->m_Tree == nullptr) {
        return false;
    }
    // No face list: the scene's mesh is tested.
    faces = nullptr;
    m_Scene->m_Tree->checkSegmentScene(segment, &hit, &faces, nullptr, 0, 0);
    bool found = hit.m_Object != nullptr;
    if (!found || result == nullptr) {
        return found;
    }
    *result = hit;
    return found;
}

/**
 * The nearest face of the map the segment hits, without the faces `filter` leaves out and the kinds in `exclude`;
 * false when there is none.
 */
bool CollisionWorld::checkSegment(CollisionResult* result, const CollisionSegment& segment, FaceFilter filter,
                                  u64 exclude) {
    CollisionResult hit;
    if (m_Scene->m_Tree == nullptr) {
        return false;
    }
    {
        SegmentFaces work;
        m_Scene->m_Tree->checkSegmentScene(segment, &hit,
                                           ListOf(work), filter, exclude, 0);
    }
    if (hit.m_Object == nullptr) {
        return false;
    }
    *result = hit;
    return true;
}

/** The nearest face of the map the segment hits, without the faces `filter` leaves out; false when there is none. */
bool CollisionWorld::checkSegment(CollisionResult* result, const CollisionSegment& segment, FaceFilter filter) {
    CollisionResult hit;
    if (m_Scene->m_Tree == nullptr) {
        return false;
    }
    {
        SegmentFaces work;
        m_Scene->m_Tree->checkSegmentScene(segment, &hit,
                                           ListOf(work), filter, 0, 0);
    }
    if (hit.m_Object == nullptr) {
        return false;
    }
    *result = hit;
    return true;
}

/** Builds the "<Y_Limit>" floor below the map and adds it to the scene. */
void CollisionMap::createYLimit() {
    m_YLimit.reset(new CMeshWiiU());
    CMeshWiiU* mesh = m_YLimit.get();
    mesh->Allocate(4, 2);
    CCollisionSceneWiiU* scene = getScene();
    // A quad at y = 0 that reaches 10 past the map on every side.
    math::Vec3 min = scene->m_Mesh.m_Min - math::Vec3(10.0f, 0.0f, 10.0f);
    math::Vec3 max = scene->m_Mesh.m_Max + math::Vec3(10.0f, 0.0f, 10.0f);
    min.set_y(0.0f);
    max.set_y(0.0f);
    vst1q_f32(mesh->m_Vertices[0].m_Pos, math::Vec3(min.get_x(), 0.0f, min.get_z())._v);
    vst1q_f32(mesh->m_Vertices[1].m_Pos, math::Vec3(min.get_x(), 0.0f, max.get_z())._v);
    vst1q_f32(mesh->m_Vertices[2].m_Pos, math::Vec3(max.get_x(), 0.0f, max.get_z())._v);
    vst1q_f32(mesh->m_Vertices[3].m_Pos, math::Vec3(max.get_x(), 0.0f, min.get_z())._v);
    mesh->m_Faces[0].m_Indices[0] = 0;
    mesh->m_Faces[0].m_Indices[1] = 1;
    mesh->m_Faces[0].m_Indices[2] = 2;
    vst1q_f32(mesh->m_Faces[0].m_Normal, math::Vec3(0.0f, 1.0f, 0.0f)._v);
    mesh->m_Faces[1].m_Indices[0] = 0;
    mesh->m_Faces[1].m_Indices[1] = 2;
    mesh->m_Faces[1].m_Indices[2] = 3;
    vst1q_f32(mesh->m_Faces[1].m_Normal, math::Vec3(0.0f, 1.0f, 0.0f)._v);
    mesh->m_Kind = CMeshT::KIND_SHARED;
    mesh->SetName("<Y_Limit>");
    mesh->SetBounds(min, max);
    mesh->m_Origin = math::Vec3(0.0f, 0.0f, 0.0f);
    mesh->SetMatrix(math::Mtx43::Identity());
    mesh->m_Disabled = 1;
    getScene()->m_Model.m_ExtraMeshes.push_back(mesh);
}

/** Normalises `v`, or sets it to `fallback` when it has no length. */
static void SafeNormalize(math::Vec3& v, const math::Vec3& fallback) {
    f32 lengthSquared;
    v._v = nn::util::neon::VectorNormalize(&lengthSquared, v._v);
    if (lengthSquared != 0.0f) {
        return;
    }
    v.set_x(fallback.get_x());
    v.set_y(fallback.get_y());
    v.set_z(fallback.get_z());
    v._v = vsetq_lane_f32(0.0f, v._v, 3);
}

/** The material of a face (collision::hit::Material), the low byte of its word. */
static inline u32 GetFaceMaterial(const CollisionHitInfo& info) {
    return info.m_PartWord & 0xff;
}

/**
 * Looks for safe ground in eight directions around a character at `pos` that faces `dir`, `depth` away: a floor under
 * the middle and eight points around it, and no wall or ceiling in between. Collects the places in the map's
 * m_SafetyZones and returns their number. With bit 0 of `flags` only turf, sand and soil count.
 */
s32 CollisionWorld::searchSafetyZone(math::Vec3& out, const math::Vec3& pos, f32 width, f32 height,
                                     f32 depth, const math::Vec3& dir, u64 mask, u32 flags) {
    m_Scene->m_SafetyZones.clear();
    // The box around the character: 1% larger than its size, raised by half its height.
    math::Vec3 size = math::Vec3(width + depth, (height + 2.7f + 6.0f) * 0.5f, width + depth) * 1.01f;
    math::Vec3 center = pos + math::Vec3(0.0f, size.get_y() - 6.0f, 0.0f);
    math::Vec3 upOffset(0.0f, height * 0.5f, 0.0f);
    math::Vec3 raisedPos = pos + upOffset;

    std::unique_ptr<FaceHitList, FaceHitListDeleter> faces =
        m_Scene->m_Tree->collectFaces(center, size, mask, 0x200);
    f32 lenSq;
    math::Vec3 normDir(nn::util::neon::VectorNormalize(&lenSq, dir._v));
    if (lenSq != 0.0f) {
    } else {
        normDir = math::Vec3(0.0f, 0.0f, 1.0f);
    }
    f32 baseAngle = math::CalcDir(normDir.get_x(), normDir.get_z());
    // FAKE: a branch hint, which changes only the order of the code.
    if (__builtin_expect_with_probability(!faces, 0, 0.626)) {
        return 0;
    }

    // The eight directions around the character: the front, then both sides by turns, then the back.
    math::Vec3 candidates[8];
    s32 count = 0;
    {
        math::Vec3 offset(0.0f, 0.0f, 0.0f);
        math::MoveDir(offset, 1.0f, baseAngle);
        candidates[count++] = pos + offset * depth;
    }
    for (s32 i = 1; i < 4; i++) {
        f32 angle = i * 45.0f;
        math::Vec3 left(0.0f, 0.0f, 0.0f);
        math::MoveDir(left, 1.0f, baseAngle + angle);
        candidates[count++] = pos + left * depth;
        math::Vec3 right(0.0f, 0.0f, 0.0f);
        math::MoveDir(right, 1.0f, baseAngle - angle);
        candidates[count++] = pos + right * depth;
    }
    {
        math::Vec3 offset(0.0f, 0.0f, 0.0f);
        math::MoveDir(offset, 1.0f, baseAngle + 180.0f);
        candidates[count++] = pos + offset * depth;
    }

    math::Vec3 minStepUp(0.0f, __builtin_fminf(height * 0.5f, 1.0f), 0.0f);
    math::Vec3 fullUp(0.0f, height, 0.0f);
    math::Vec3 floorStartOff(0.0f, 2.7f, 0.0f);
    math::Vec3 floorEndOff(0.0f, -6.0f, 0.0f);

    for (s32 i = 0; i < 8; i++) {
        math::Vec3 centerPos;
        s32 j = -1;
        do {
            math::Vec3 cand = candidates[i];
            if (j >= 0) {
                math::Vec3 stepOffset(0.0f, 0.0f, 0.0f);
                math::MoveDir(stepOffset, width, static_cast<f32>(j) * 360.0f * 0.125f);
                cand += stepOffset;
            }
            CollisionResult res;
            CollisionSegment floorSeg;
            floorSeg.m_Start = cand + floorStartOff;
            floorSeg.m_End = cand + floorEndOff;
            m_Scene->m_Tree->checkSegmentScene(floorSeg, &res,
                                               ListOf(faces), nullptr, 0, 0);
            f32 ny = res.m_Hit.m_Normal.get_y();
            if (res.m_Object == nullptr || collision::dbg::g_DebugFlag.m_FloorNormalY >= ny) {
                break;
            }
            if ((flags & 1) != 0) {
                u32 kind = GetFaceMaterial(res.m_Hit);
                if (kind != collision::hit::MATERIAL_TURF && kind != collision::hit::MATERIAL_SAND &&
                    kind != collision::hit::MATERIAL_SOIL) {
                    break;
                }
            }
            if (j == -1) {
                centerPos = res.m_Hit.m_Pos;
            }
            CollisionResult wallRes;
            CollisionSegment wallSeg;
            wallSeg.m_Start = raisedPos;
            wallSeg.m_End = cand + upOffset;
            m_Scene->m_Tree->checkSegmentScene(wallSeg, &wallRes,
                                               ListOf(faces), nullptr, 0, 0);
            if (wallRes.m_Object != nullptr) {
                break;
            }
            CollisionResult upRes;
            CollisionSegment upSeg;
            upSeg.m_Start = res.m_Hit.m_Pos + minStepUp;
            upSeg.m_End = res.m_Hit.m_Pos + fullUp;
            m_Scene->m_Tree->checkSegmentScene(upSeg, &upRes,
                                               ListOf(faces), nullptr, 0, 0);
            if (upRes.m_Object != nullptr) {
                break;
            }
            CollisionResult downRes;
            CollisionSegment downSeg;
            downSeg.m_Start = res.m_Hit.m_Pos + fullUp;
            downSeg.m_End = res.m_Hit.m_Pos + minStepUp;
            m_Scene->m_Tree->checkSegmentScene(downSeg, &downRes,
                                               ListOf(faces), nullptr, 0, 0);
            if (downRes.m_Object != nullptr) {
                break;
            }
        } while (++j < 8);
        if (j < 8) {
            continue;
        }
        // The zone nearest in height comes first, and is what `out` gets.
        if (m_Scene->m_SafetyZones.empty()) {
            out = centerPos;
            m_Scene->m_SafetyZones.push_front(centerPos);
        } else {
            f32 bestDiff = __builtin_fabsf(pos.get_y() - out.get_y());
            f32 candDiff = __builtin_fabsf(pos.get_y() - centerPos.get_y());
            if (candDiff + 1.0f < bestDiff) {
                out = centerPos;
                m_Scene->m_SafetyZones.push_front(centerPos);
            } else {
                m_Scene->m_SafetyZones.push_back(centerPos);
            }
        }
    }
    return m_Scene->m_SafetyZones.size();
}

/** A shape as the shape tests take it: its data and the type that picks the test. */
struct TypedShape {
    const void* m_Data;
    const std::type_info* m_Type;  // 0x08
};

/**
 * Whether the shapes `dataA` and `dataB` of the types `a` and `b` touch; with `pos` the test that also gives the place
 * is taken when there is one.
 */
bool CollisionWorld::checkShapes(const void* a, const void* b, const void* dataA, const void* dataB,
                                 math::Vec3* pos) {
    CollisionMap* scene = m_Scene;
    if (pos != nullptr &&
        scene->m_PosDispatcher.find(*static_cast<const std::type_info*>(a),
                                    *static_cast<const std::type_info*>(b)) != nullptr) {
        const util::TypeDispatcher<bool, math::Vec3&>::Function* test =
            scene->m_PosDispatcher.find(*static_cast<const std::type_info*>(a),
                                        *static_cast<const std::type_info*>(b));
        if (test == nullptr) {
            return false;
        }
        return (*test)(dataA, dataB, *pos);
    }
    const util::TypeDispatcher<bool>::Function* test =
        scene->m_Dispatcher.find(*static_cast<const std::type_info*>(a),
                                 *static_cast<const std::type_info*>(b));
    if (test == nullptr) {
        return false;
    }
    return (*test)(dataA, dataB);
}

using collision::dbg::DebugFlag;

/** The debug setting at `offset` of g_DebugFlag. */
// FAKE: reads a setting by its offset instead of as a member, which keeps the compiler from sharing the address of
// the settings between the reads.
template <typename T>
static inline T ReadDebugFlag(size_t offset) {
    return *reinterpret_cast<const T*>(reinterpret_cast<const u8*>(&collision::dbg::g_DebugFlag) + offset);
}

/**
 * The frame's collision step: rebuilds the mesh grid, moves the shapes, tests them against the map and each other,
 * tells the characters and runs the waiting tasks.
 */
void CollisionWorld::update(const std::vector<collision::object::ObjRoot*>& objects) {
    collision::hit::CollisionStep step;
    step.m_Objects = std::vector<collision::object::ObjRoot*>(objects);
    step.m_Grid = m_Scene->m_ObjTree.get();
    collision::hit::CheckCTree* tree = m_Scene->m_Tree.get();
    if (tree != nullptr) {
        if (!collision::dbg::g_DebugFlag.m_UseMeshGrid) {
            if (tree->m_MeshData->m_Scene->m_FaceLists != nullptr) {
                tree->m_MeshData->m_Scene->DeleteFaceLists();
            }
        } else {
            // The grid of the scene's meshes is rebuilt every frame.
            if (tree->m_MeshData->m_Scene->m_FaceLists != nullptr) {
                tree->m_MeshData->m_Scene->BuildFaceLists();
            } else {
                tree->m_MeshData->m_Scene->CreateFaceLists(tree->m_MeshData->m_Tree->m_Dimension);
                tree->m_MeshData->m_Scene->BuildFaceLists();
            }
        }
    }
    step.updatePositions();
    step.run();
    if (ReadDebugFlag<u8>(offsetof(DebugFlag, m_NoHitInfoUpdate)) == 0) {
        for (collision::object::ObjRoot* obj : objects) {
            obj->m_HitInfos.update();
        }
    }
    collision::hit::GetRelayTable().update();
    if (!ReadDebugFlag<bool>(offsetof(DebugFlag, m_NoUpdatePosition))) {
        for (collision::object::ObjRoot* obj : step.m_Objects) {
            wld::chr::Chr* chr = obj->m_Chr;
            if (chr != nullptr) {
                chr->updateHitChr(obj);
            }
        }
    }
    if (!m_Scene->m_Tasks.empty()) {
        f32 frame = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        for (std::vector<std::function<bool(f32)>>::iterator it = m_Scene->m_Tasks.begin();
             it != m_Scene->m_Tasks.end();) {
            if (!(*it)(frame)) {
                it = m_Scene->m_Tasks.erase(it);
            } else {
                ++it;
            }
        }
    }
    m_Scene->m_Objects = &objects;
}

static bool CheckSegmentFiltered(const math::Vec3& start, const math::Vec3& end, math::Vec3* pos, math::Vec3* normal,
                                 const u64* mask, FaceFilter filter);

/**
 * The ceiling test of MoveOnCollision: whether the segment from `start` to `end` hits a face that IsUpwardFace does
 * not leave out, nor the kinds in `mask`; `pos` gets the place, and the map keeps the whole result.
 */
static bool CheckCeilingSegment(const math::Vec3& start, const math::Vec3& end, math::Vec3* pos, const u64* mask) {
    math::Vec3 hitPos;
    bool found;
    {
        SegmentFaces work;
        CollisionSegment segment;
        segment.m_Start = start;
        segment.m_End = end;
        CollisionResult hit;
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        found = tree->checkSegmentScene(segment, &hit,
                                        ListOf(work), IsUpwardFace, *mask, 0);
        if (found) {
            CollisionResult* last = &g_CollisionScene->m_Scene->m_LastResult;
            *last = hit;
            hitPos = last->m_Hit.m_Pos;
        }
    }
    *pos = hitPos;
    return found;
}

/** The offset `offsetX` to the side, turned as the 3D camera looks. */
// FAKE: always_inline: the original has a copy at every use.
__attribute__((always_inline)) static inline math::Vec3 CameraSideOffset(f32 offsetX) {
    math::Vec3 offset(offsetX, 0.0f, 0.0f);
    if (::g_Wld != nullptr && ::g_Wld->m_GfxObj != nullptr) {
        gfx::Camera* cam = ::g_Wld->m_GfxObj->getCamera3d();
        if (cam != nullptr && offsetX != 0.0f) {
            offset = cam->m_InvViewMtx.TransformNormal(math::Vec3(offsetX, 0.0f, 0.0f));
            offset._v = vsetq_lane_f32(0.0f, offset._v, 3);
        }
    }
    return offset;
}

/** Sets the ground bits of the hit results: on the ground now, landed this frame or left it this frame. */
static inline void UpdateGroundFlags(wld::chr::Chr* chr, bool landed) {
    u32 flags = chr->m_HitResultFlags;
    // HIT_MAP, HIT_MAP_LANDED and HIT_MAP_LEFT; the old HIT_MAP (bit 16) decides about the other two.
    if (landed) {
        chr->m_HitResultFlags = ((flags & ~0x70000u) | (((flags >> 16) & 1u) << 17)) ^ 0x30000u;
    } else {
        chr->m_HitResultFlags = (flags & ~0x70000u) | (((flags >> 16) & 1u) << 18);
    }
}

/** The SDK's quick tangent. */
// FAKE: flatten inlines the sine and cosine it calls too.
__attribute__((always_inline, flatten)) static inline f32 TanEstFlat(f32 radian) {
    return nn::util::TanEst(radian);
}

/**
 * A contact as searchAndEntryMeshHit takes it (collision::walker::HitContactData), filled with the face of the map's
 * last hit.
 */
struct LastContact {
    LastContact() { m_Info.m_Mesh = 0xfffe; }
    const collision::walker::HitContactData& get() const {
        return reinterpret_cast<const collision::walker::HitContactData&>(*this);
    }

    CollisionHitInfo m_Info;
    alignas(16) math::Vec3 m_Normal;
    math::Vec3 m_Pos;
};
static_assert(sizeof(LastContact) == sizeof(collision::walker::HitContactData), "LastContact layout");

/** A copy of a shape of the map's collision data (CBShapeData::Shape), all of it but the index. */
// FAKE: stands for Shape's copy constructor, which would copy the index too.
struct ShapeCopy {
    ShapeCopy(const CBShapeData::Shape& o)
        : m_Aabb(o.m_Aabb), m_Obb(o.m_Obb), m_Hull(o.m_Hull), m_Mark(o.m_Mark), m_Attribute(o.m_Attribute), m_Group(o.m_Group), m_Name(o.m_Name) {}
    CBShapeData::Aabb* m_Aabb;
    CBShapeData::Obb* m_Obb;
    ConvexHull* m_Hull;
    u32 m_Index;
    u8* m_Mark;
    u64* m_Attribute;
    u16* m_Group;
    std::string m_Name;
};
/** A copy of box `i` of `shapes` and its children. */
static inline ShapeCopy GetAabb(const CBShapeData& shapes, u64 i) {
    const CBShapeData::Shape& s = shapes.GetAabb(i);
    return s;
}
/** The index of the box `name` of `shapes` (not of its children), or -1. */
static inline s32 FindBox(const CBShapeData& shapes, const char* name) {
    if (shapes.m_NameOffsets != nullptr) {
        for (u32 i = 0; i < shapes.m_Aabbs.m_Count; i++) {
            if (std::strcmp(shapes.m_NamePool + shapes.m_NameOffsets[i], name) == 0) {
                return i;
            }
        }
    }
    return -1;
}

/**
 * Whether `pos` is at one of the map's down pipes: 1 within 1.5 units of the centre of a pipe's area box, from
 * 2 units below it to 1 above; 2 when it is at none.
 */
s32 SearchDownDokan(math::Vec3 pos) {
    std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
    CBShapeData& shapes = tree->m_MeshData->m_Scene->m_ShapeData;
    s32 count = wld::fld::g_Manager->m_MaplinkManager->m_DownDokanCount;
    for (s32 i = 0; i < count; i++) {
        wld::fld::maplink::Manager* mgr = wld::fld::g_Manager->m_MaplinkManager;
        wld::fld::maplink::LinkNode* link =
            (static_cast<size_t>(i) < mgr->m_DownDokanCount) ? mgr->m_DownDokans[i] : nullptr;
        if (link == nullptr || link->m_Index == util::HANDLE_INDEX_NONE ||
            util::g_HandleSlots[link->m_Type][link->m_Index].object != link) {
            continue;
        }
        const char* locate = link->locateOrNull();
        s32 index = -1;
        if (std::strchr(locate, '/') != nullptr) {
            bool match = false;
            for (u64 j = 0; !match && shapes.CountAabbs() > j; j++) {
                ShapeCopy shape = GetAabb(shapes, j);
                match = shape.m_Name == locate;
                if (match) {
                    index = static_cast<s32>(j);
                }
            }
        } else {
            index = FindBox(shapes, locate);
        }
        if (index != -1) {
            ShapeCopy shape = GetAabb(shapes, index);
            const CBShapeData::Aabb* box = shape.m_Aabb;
            s32 status;
            if (*shape.m_Mark == CBShapeData::MARK_ON) {
                math::Vec3 center(box->m_CenterVec._v);
                f32 minY = center.get_y() - 2.0f;
                f32 maxY = minY + 3.0f;
                if (!(pos.get_y() < minY || pos.get_y() > maxY)) {
                    f32 distSq = (math::Vec3(pos.get_x(), 0.0f, pos.get_z()) -
                                  math::Vec3(center.get_x(), 0.0f, center.get_z()))
                                     .LengthSquared();
                    if (std::isnan(distSq)) {
                        distSq = 0.0f;
                    }
                    status = (distSq > 2.25f) ? 4 : 1;
                } else {
                    status = 4;
                }
            } else {
                status = 4;
            }
            if (status != 4) {
                return status;
            }
        }
    }
    return 2;
}

/** Whether the wall rays start under the ceiling above the old position: a partner's do. */
static inline bool IsWallRayFromCeiling(bool isPartner) {
    return isPartner && (ReadDebugFlag<u8>(offsetof(DebugFlag, m_WallRayFromCeiling)) & 1);
}

/** Whether the collision object is enabled and active. */
static inline bool IsOwnerActive(const collision::object::ObjRoot& obj) {
    return obj.m_Enabled && obj.m_Active;
}

/** Does nothing with the vector `v`. */
// FAKE: `v` stays in memory until this call is inlined, which changes the order of later stores.
static inline void PromoteLate(const void* v) {
    FAKE_CAPTURE_ALIGNED16(v);
}

/**
 * Moves `chr` from where it stood to its new position against the map: out of the walls, under the ceiling and onto
 * the floor, and enters what it hit in `results` (the name is invented).
 * `checkUpper`, `checkLower` and `checkSide` choose the tests for the ceiling, the floor and the walls, `mask` the
 * kinds of faces that are left out. A partner gets more rays than an NPC or an item. `wideRays`: the floor rays start
 * at the full half width. `noStep`: only floors up to 0.1 units above the feet count. `checkWaterSurface`: also looks
 * for the water around the character. No caller sets `snapToGround`, which looks for a floor in every case.
 */
void MoveOnCollision(wld::chr::Chr* chr, bool checkUpper, bool checkLower, bool checkSide, u64 mask, bool isPartner,
                     bool snapToGround, bool isItem, bool wideRays, bool checkWaterSurface, bool noStep,
                     std::vector<collision::result::ResultPair>& results) {
    bool isKpa = isPartner && std::strcmp(chr->m_Name, "P_KPA") == 0;
    static const f32 s_Tan45 = TanEstFlat(nn::util::DegreeToRadian(45.0f));
    f32 stepHeight = isKpa ? 2.2f : 1.2f;
    f32 probeOffsetY = noStep ? 0.1f : stepHeight;
    if (chr == nullptr) {
        return;
    }

    bool wideFloorRays = wideRays || (ReadDebugFlag<u8>(offsetof(DebugFlag, m_WideFloorRays)) & 1);
    u8 noMapHit = ReadDebugFlag<u8>(offsetof(DebugFlag, m_NoMapHit));
    chr->m_HitResultFlags &= ~(collision::hit::HIT_MAP_WALL | collision::hit::HIT_MAP_CEILING);
    u32 hitCheckFlags = chr->m_HitCheckFlags;
    // What flies through the air (npc::SetEnableCollision_Fly, SetEnableCollision_FlyWeapon and
    // SetEnableCollision_BoundWeapon) is tested at its middle and with fewer rays.
    const u32 FLYING = wld::chr::CHECK_FLG_COLLISION_FLY | wld::chr::CHECK_FLG_COLLISION_BOUND;

    wld::fld::party::Party* party = wld::chr::DynamicCast<wld::fld::party::Party>(chr);
    // Set for as long as a partner uses its ability (CHECK_FLAG_ABILITY in src/wld/fld/party/state/command.cpp).
    bool hasAction = (hitCheckFlags & 0x800000u) != 0;
    bool isParty = party != nullptr;
    bool isPartyMode = isParty && isPartner;
    bool isYoshi = isPartyMode && party->m_PartyMemberType == pouch::PARTY_BARREL && hasAction;
    bool isKoops = isPartyMode && party->m_PartyMemberType == pouch::PARTY_NOKOTARO && hasAction;
    bool isKoopsShellMoving = false;
    if (isKoops) {
        collision::hit::ShapeObj* koura =
            chr->m_HitShape->FindShape("koura_hit");
        collision::object::ObjRoot* owner = koura->m_Owner;
        if (owner == nullptr || IsOwnerActive(*owner)) {
            isKoopsShellMoving = koura->m_Enabled && koura->m_Active;
        }
    }

    // FAKE: keeps the test of HIT_MAP (bit 16) a value of its own for all later tests.
    bool grounded = __builtin_annotation(((chr->m_HitResultFlags >> 16) & 1) != 0, "fake");
    if (!checkUpper && !checkLower && !checkSide && !checkWaterSurface) {
        UpdateGroundFlags(chr, false);
        return;
    }

    f32 chrHeight = chr->m_HitHeight;
    f32 halfWidth = chr->m_HitWidth * 0.5f;
    f32 footYOffset = (hitCheckFlags & wld::chr::CHECK_FLG_COLLISION_WEAPON) ? chrHeight : 0.0f;
    math::Vec3 footOffset(0.0f, footYOffset, 0.0f);
    // The feet now and before the move; curPos follows footPos, then takes the hit offset and what the walls do.
    math::Vec3 footPos = chr->m_Position - footOffset;
    math::Vec3 curPos = footPos;
    math::Vec3 prevFootPos = chr->m_SetPos - footOffset;

    bool floatHeightTest = ReadDebugFlag<bool>(offsetof(DebugFlag, m_PartyFloat));
    bool hitFloatGround = false;
    bool canFloat = isParty && floatHeightTest;
    if (!canFloat) {
        // FAKE: keeps this empty arm in front of the other one.
        FAKE_BARRIER();
    } else if (party->m_Data != nullptr && party->m_Data->floating && checkLower) {
        f32 groundY = 0.0f;
        if (chr->m_GroundInfo != nullptr && ReadDebugFlag<bool>(offsetof(DebugFlag, m_FollowMovingGround)) && chr->m_GroundInfo->moving) {
            groundY = reinterpret_cast<const f32*>(&chr->m_GroundInfo->move)[1] + 0.0f;
        }
        f32 topY = prevFootPos.get_y() + groundY + chr->m_RiseHeight;
        f32 maxY = (footPos.get_y() < topY ? topY : footPos.get_y()) + probeOffsetY;
        f32 sideOffset = (wideFloorRays & !snapToGround) ? halfWidth : halfWidth * 0.5f;
        f32 sideOffsets[3] = {0.0f, sideOffset, -sideOffset};

        math::Vec3 start;
        math::Vec3 end;
        math::Vec3 hitPos(0.0f, 0.0f, 0.0f);
        math::Vec3 hitNormal(0.0f, 0.0f, 0.0f);
        u64 floorMask = mask;
        f32 bestY = footPos.get_y();
        {
            math::Vec3 offset = CameraSideOffset(0.0f);
            f32 footX = footPos.get_x();
            f32 footZ = footPos.get_z();
            start = math::Vec3(footX + offset.get_x(), maxY, footZ + offset.get_z());
            end = footPos;
            end.set_x(footX + offset.get_x());
            end.set_z(footZ + offset.get_z());
            bool ok1 = CheckSegmentFiltered(start, end, &hitPos, &hitNormal, &floorMask, IsNotFloorFace);
            f32 hy1 = hitPos.get_y();
            bestY = (ok1 && bestY < hy1) ? hy1 : bestY;
        }
        {
            math::Vec3 p = footPos + CameraSideOffset(sideOffsets[1]);
            start.set_x(p.get_x());
            start.set_z(p.get_z());
            end.set_x(p.get_x());
            end.set_z(p.get_z());
            bool ok2 = CheckSegmentFiltered(start, end, &hitPos, &hitNormal, &floorMask, IsNotFloorFace);
            f32 hy2 = hitPos.get_y();
            bestY = (ok2 && bestY < hy2) ? hy2 : bestY;
        }
        {
            math::Vec3 p = footPos + CameraSideOffset(sideOffsets[2]);
            start.set_x(p.get_x());
            start.set_z(p.get_z());
            end.set_x(p.get_x());
            end.set_z(p.get_z());
            bool ok3 = CheckSegmentFiltered(start, end, &hitPos, &hitNormal, &floorMask, IsNotFloorFace);
            f32 hy3 = hitPos.get_y();
            bestY = (ok3 && bestY < hy3) ? hy3 : bestY;
        }
        if (footPos.get_y() < bestY) {
            hitFloatGround = true;
            footPos.set_y(bestY - 0.1f);
            curPos._v = footPos._v;
            grounded = true;
        }
    }

    if (noMapHit == 1) {
        if (!checkLower) {
            return;
        }
        f32 localY = curPos.get_y() - footYOffset;
        bool landed = localY <= 0.0f;
        if (landed) {
            localY = 0.0f;
            chr->m_HitPlaceFlags |= collision::hit::HIT_PLACE_FLAG_ONGROUND;
        }
        chr->m_Position.set_y(footYOffset + localY);
        UpdateGroundFlags(chr, landed);
        return;
    }

    bool movedXZ = (curPos.get_x() != prevFootPos.get_x()) || (curPos.get_z() != prevFootPos.get_z());
    bool still = ReadDebugFlag<bool>(offsetof(DebugFlag, m_SkipStanding)) && !movedXZ;
    bool standing = still && grounded;
    if (standing && !isPartner && !snapToGround && !isItem &&
        (chr->m_HitResultFlags & collision::hit::HIT_MAP_FLOOR_TESTED) != 0) {
        wld::fld::npc::Npc* npc = wld::chr::DynamicCast<wld::fld::npc::Npc>(chr);
        if (npc == nullptr || npc->m_FallSpeed == 0.0f) {
            chr->m_HitPlaceFlags |= collision::hit::HIT_PLACE_FLAG_ONGROUND;
            chr->m_HitFootMaterials[1] = chr->m_HitFootMaterials[0];
            UpdateGroundFlags(chr, true);
            return;
        }
    }

    // FAKE: keeps the inverted snapToGround a value of its own for all later tests.
    bool notSnap = __builtin_annotation(!snapToGround, "fake");
    math::Vec3 hitOffset = chr->m_HitOffsetPos;
    math::Vec3 move = footPos - prevFootPos;
    curPos += hitOffset;
    math::Vec3 prevPos = prevFootPos + hitOffset;
    f32 koopsFloorY = curPos.get_y();
    // Where the character ends up (curPos with the height of the ground), and the segment and hit of most tests.
    math::Vec3 resultPos = curPos;
    math::Vec3 rayStart(0.0f, 0.0f, 0.0f);
    math::Vec3 rayEnd(0.0f, 0.0f, 0.0f);
    math::Vec3 hitPos(0.0f, 0.0f, 0.0f);

    // Koops is stopped by the faces of kind 16 and passes those of kind 27. Unknown: which faces these are.
    u64 wallMask = isKoops ? ((mask & ~0x10000ULL) | 0x8000000ULL) : mask;
    math::Vec3 avgWallNormal(0.0f, 0.0f, 0.0f);
    math::Vec3 wallHitPos(0.0f, 0.0f, 0.0f);
    // FAKE: changes only the order in which these vectors are cleared.
    PromoteLate(&wallHitPos);
    math::Vec3 wallNormal(1.0f, 0.0f, 0.0f);

    u32 hitWallMat = 0;
    u64 hitWallFlag = 0;
    bool hitWall2 = false;
    bool hitWall = false;

    if (checkSide) {
        u64 wallFlag = 0;
        u32 wallMat = 0;
        bool wallHit = false;
        bool sideHit = false;
        bool notPartner = !isPartner;
        f32 dy = curPos.get_y() - prevPos.get_y();
        s32 wallRayCount = ReadDebugFlag<s32>(offsetof(DebugFlag, m_WallRayCount));
        f32 yRangeMin;
        if ((hitCheckFlags & FLYING) == 0) {
            if (notPartner || grounded != 0 || isKoops || isYoshi ||
                (party->m_Data != nullptr && party->m_Data->floating)) {
                yRangeMin = probeOffsetY;
                // FAKE: keeps this arm a branch.
                FAKE_VALUE_FP(yRangeMin);
            } else {
                yRangeMin = 0.1f;
            }
        } else {
            yRangeMin = chrHeight * 0.5f;
        }

        f32 wallBottomY = yRangeMin;
        f32 wallStepY = ReadDebugFlag<f32>(offsetof(DebugFlag, m_WallRayStepY));
        f32 remH = chrHeight - yRangeMin;
        if ((hitCheckFlags & wld::chr::CHECK_FLG_COLLISION_FLY) != 0) {
            wallBottomY = std::fmin(chrHeight * 0.5f, 0.2f);
            wallStepY = 2.4f;
            remH = (chrHeight - 0.4f) - wallBottomY;
            // FAKE: keeps this arm a branch.
            __builtin_assume(chrHeight != 3.0f);
        }
        f32 wallHeight = std::max(-dy, 0.0f) + remH;

        // FAKE: copies of the ray's ends, whose values are kept over the calls.
        math::Vec3 wallStart;
        math::Vec3 wallRayEnd;
        wallStart = prevPos;
        if (IsWallRayFromCeiling(isPartner)) {
            wallStart.set_y(curPos.get_y() + wallBottomY);
            rayStart._v = wallStart._v;
            math::Vec3 upStart = math::Vec3(rayStart);
            math::Vec3 upEnd = math::Vec3(rayStart);
            math::Vec3 upHitPos(0.0f, 0.0f, 0.0f);
            upStart.set_y(upStart.get_y() + wallHeight);
            math::Vec3 upHitNorm(0.0f, 0.0f, 0.0f);
            if (CheckSegmentFiltered(upStart, upEnd, &upHitPos, &upHitNorm, &wallMask, IsNotWallFace)) {
                wallStart.set_y(upHitPos.get_y() + 0.001f);
                rayStart._v = wallStart._v;
            }
            wallRayEnd._v = curPos._v;
            wallRayEnd.set_y(wallStart.get_y());
        } else {
            f32 wallY = (prevPos.get_y() > curPos.get_y() ? wallStart : curPos).get_y() + wallBottomY;
            wallStart.set_y(wallY);
            rayStart._v = wallStart._v;
            wallRayEnd._v = curPos._v;
            wallRayEnd.set_y(wallY);
        }
        // FAKE: rayEnd = wallRayEnd, with an empty asm that only orders the stores.
        wallRayEnd._v[3] = 0.0f;
        FAKE_VALUE_FP(wallRayEnd._v);
        rayEnd._v = wallRayEnd._v;

        math::Vec3 moveDeltaXZ = rayEnd - wallStart;
        f32 moveDir = math::CalcDir(moveDeltaXZ.get_x(), moveDeltaXZ.get_z());
        if (moveDeltaXZ.LengthSquared() < 1.1920929e-7f) {
            moveDir = chr->m_Dir;
        }

        s32 wallHitCount = 0;
        if (moveDeltaXZ.get_x() * moveDeltaXZ.get_x() + moveDeltaXZ.get_z() * moveDeltaXZ.get_z() > 1e-6f) {
            if (notSnap & notPartner) {
                math::Vec3 segStart = math::Vec3(rayStart);
                math::Vec3 segEnd = math::Vec3(rayEnd);
                f32 endX = segEnd.get_x();
                f32 endZ = segEnd.get_z();
                math::MoveDir(endX, endZ, halfWidth, moveDir);
                segEnd.set_x(endX);
                segEnd.set_z(endZ);
                f32 rem = wallHeight;
                for (s32 iter = 0; iter < 10; iter++) {
                    math::Vec3 hNorm(0.0f, 0.0f, 0.0f);
                    if (CheckSegmentFiltered(segStart, segEnd, &hitPos, &hNorm, &wallMask, IsNotWallFace)) {
                        chr->m_HitResultFlags |= collision::hit::HIT_MAP_WALL;
                        const CollisionResult& last =
                            g_CollisionScene->m_Scene->m_LastResult;
                        wallFlag = last.m_Hit.m_Attribute;
                        wallMat = static_cast<u8>(last.m_Hit.m_PartWord);
                        math::Vec3 stopPos;
                        stopPos = math::Vec3(hitPos.get_x(), curPos.get_y(), hitPos.get_z());
                        // FAKE: sets w to 0 as an integer, with an assume, so that the vector is built part by part.
                        reinterpret_cast<int32x4_t&>(stopPos._v)[3] = 0;
                        __builtin_assume(reinterpret_cast<int64x2_t&>(stopPos._v)[1] != 0x7fffffff);
                        curPos._v = stopPos._v;
                        math::Vec3 pushSeg = hitPos - segStart;
                        pushSeg.set_y(0.0f);
                        if (halfWidth * halfWidth < pushSeg.LengthSquared()) {
                            f32 nx = hitPos.get_x();
                            f32 nz = hitPos.get_z();
                            math::MoveDir(nx, nz, -halfWidth, moveDir);
                            curPos.set_x(nx);
                            curPos.set_z(nz);
                        } else {
                            curPos = math::Vec3(prevPos.get_x(), stopPos.get_y(), prevPos.get_z());
                        }
                        resultPos = curPos;
                        wallHitPos = hitPos;
                        avgWallNormal += hNorm;
                        wallHitCount++;
                        wallHit = true;
                        break;
                    }
                    if (!(rem > 0.0f)) {
                        break;
                    }
                    f32 step = (rem < wallStepY) ? rem : wallStepY;
                    rem -= wallStepY;
                    segStart.set_y(segStart.get_y() + step);
                    segEnd.set_y(segEnd.get_y() + step);
                }
            } else {
                math::Vec3 moveNorm = move;
                moveNorm.set_y(0.0f);
                // FAKE: the first steps of the normalisation in the loop, computed before countF.
                const float32x4_t moveSq = vmulq_f32(moveNorm._v, moveNorm._v);
                const float32x2_t moveSqHigh = vget_high_f32(moveSq);
                __builtin_assume(__builtin_bit_cast(s64, moveSqHigh) != 0x7fffffff);
                f32 countF = static_cast<f32>(wallRayCount);
                s32 maxTotalIter = static_cast<s32>(countF * 2.5f);
                f32 maxStepAngle = countF * 0.5f + 0.5f;
                if (isKoops) {
                    maxStepAngle -= 2.0f;
                }
                s32 maxStepIdx = static_cast<s32>(maxStepAngle);

                math::Vec3 bestMove(0.0f, 0.0f, 0.0f);
                s32 hStep = 0;
                s32 dirIdx = 0;
                for (s32 totalIter = 0; totalIter < maxTotalIter; totalIter++) {
                    math::Vec3 segStart = math::Vec3(rayStart);
                    math::Vec3 segEnd = math::Vec3(rayEnd);
                    f32 offX = 0.0f;
                    f32 offZ = 0.0f;
                    s32 step = (dirIdx + 1) / 2;
                    s32 sign = (dirIdx & 1) ? 1 : -1;
                    f32 angle = static_cast<f32>(step) * 360.0f / countF * static_cast<f32>(sign);
                    angle += moveDir;
                    math::MoveDir(offX, offZ, halfWidth, angle);

                    f32 yOff = std::min(wallStepY * static_cast<f32>(hStep), wallHeight);
                    segEnd.set_x(offX + segEnd.get_x());
                    segEnd.set_z(offZ + segEnd.get_z());
                    segStart.set_y(segStart.get_y() + yOff);
                    segEnd.set_y(segEnd.get_y() + yOff);
                    math::Vec3 hNorm(0.0f, 0.0f, 0.0f);
                    bool rayHit =
                        CheckSegmentFiltered(segStart, segEnd, &hitPos, &hNorm, &wallMask, IsNotWallFace);
                    if (isKoops && rayHit) {
                        math::Vec3 faceNorm = hNorm;
                        math::Vec3 dir = moveNorm;
                        dir.Normalize();
                        // FAKE: an empty asm without effect: the two vectors only have to exist here.
                        FAKE_VALUE2_FP(faceNorm._v, dir._v);
                        rayHit = !(faceNorm.Dot(dir) > -0.06f);
                    }
                    if (rayHit) {
                        // FAKE: nine empty asms without effect. They make this part of the loop weigh more when the
                        // compiler decides which values to keep at hand.
                        FAKE_BARRIER_VOLATILE();
                        FAKE_BARRIER_VOLATILE();
                        FAKE_BARRIER_VOLATILE();
                        FAKE_BARRIER_VOLATILE();
                        FAKE_BARRIER_VOLATILE();
                        FAKE_BARRIER_VOLATILE();
                        FAKE_BARRIER_VOLATILE();
                        FAKE_BARRIER_VOLATILE();
                        FAKE_BARRIER_VOLATILE();
                        chr->m_HitResultFlags |= collision::hit::HIT_MAP_WALL;
                        const CollisionResult& last =
                            g_CollisionScene->m_Scene->m_LastResult;
                        wallFlag = last.m_Hit.m_Attribute;
                        wallMat = static_cast<u8>(last.m_Hit.m_PartWord);
                        if (isKoopsShellMoving) {
                            wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
                            LastContact contact;
                            contact.m_Info = g_CollisionScene->m_Scene->m_LastResult.m_Hit;
                            std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
                            tree->searchAndEntryMeshHit(mario, contact.get(), collision::hit::HIT_PLACE_KOURAHIT,
                                                        results);
                        }
                        if (isKoops) {
                            wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
                            if ((mario->m_Flags->action & (wld::fld::player::ACTION_KOURA_ATTACK |
                                                           wld::fld::player::ACTION_KOURA_ATTACK_RET)) != 0) {
                                LastContact contact;
                                contact.m_Info = g_CollisionScene->m_Scene->m_LastResult.m_Hit;
                                std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
                                tree->searchAndEntryMeshHit(mario, contact.get(),
                                                            collision::hit::HIT_PLACE_NOKOTAROHIT, results);
                            }
                        }

                        math::Vec3 pen = math::Vec3(0.0f, 0.0f, 0.0f) - (segEnd - hitPos);
                        f32 nSq = hNorm.LengthSquared();
                        if (nSq != 0.0f) {
                            pen = hNorm * (hNorm.Dot(pen) / nSq);
                        }
                        wallStart._v = rayStart._v;
                        math::Vec3 cand = pen + (rayEnd - wallStart);
                        if (!wallHit || bestMove.LengthSquared() > cand.LengthSquared()) {
                            bestMove = cand;
                        }
                        wallHitCount++;
                        wallHit = true;
                        wallHitPos = hitPos;
                        avgWallNormal += hNorm;
                    }

                    if (dirIdx < maxStepIdx) {
                        dirIdx++;
                    } else {
                        dirIdx = 0;
                        if (wallHit) {
                            break;
                        }
                        hStep++;
                        if (wallStepY * static_cast<f32>(hStep) > wallHeight) {
                            break;
                        }
                    }
                }

                // FAKE: the assume, a second use of the flag, keeps the order of the two ways.
                const bool anyHit = wallHit;
                __builtin_assume(anyHit || wallHitCount == 0);
                if (anyHit) {
                    math::Vec3 newPos = bestMove - (rayEnd - wallStart) + curPos;
                    curPos.set_x(newPos.get_x());
                    curPos.set_z(newPos.get_z());
                    math::Vec3 movedEnd = rayEnd;
                    rayEnd.set_x(newPos.get_x());
                    rayEnd.set_z(newPos.get_z());
                    resultPos._v = curPos._v;

                    if (isKoops) {
                        math::Vec3 wallEnd = rayEnd;
                        math::Vec3 hPos = math::Vec3::Zero();
                        math::Vec3 hNorm = math::Vec3::Zero();
                        math::Vec3 fwd = wallEnd - wallStart;
                        fwd.XZ_Normalize();
                        math::Vec3 segEnd = wallEnd + fwd * halfWidth;
                        if (CheckSegmentFiltered(rayStart, segEnd, &hPos, &hNorm, &wallMask, IsNotWallFace)) {
                            f32 hx = hPos.get_x() - fwd.get_x() * halfWidth;
                            f32 hz = hPos.get_z() - fwd.get_z() * halfWidth;
                            curPos.set_x(hx);
                            curPos.set_z(hz);
                            movedEnd.set_x(hx);
                            movedEnd.set_z(hz);
                            rayEnd._v = movedEnd._v;
                            resultPos._v = curPos._v;
                        }
                    }
                }
            }
        }

        // Vivian at a down pipe is not pushed out of the walls around her.
        bool inDownDokan = false;
        // FAKE: written as !(party == nullptr), so that the pointer is tested again.
        if (!(party == nullptr) && party->m_PartyMemberType == pouch::PARTY_VIVIAN) {
            inDownDokan = SearchDownDokan(resultPos) != 2;
        }

        // The second round of rays, out of the walls around the character.
        if (ReadDebugFlag<bool>(offsetof(DebugFlag, m_WallRingTest))) {
            // FAKE: keeps the test of the two flags apart from the one above.
            FAKE_BARRIER();
            if (!(notSnap & notPartner) && !inDownDokan) {
                math::Vec3 segStart = math::Vec3(rayEnd);
                f32 totalH = chrHeight - wallBottomY;
                s32 vSteps = isPartner ? static_cast<s32>(std::ceil(totalH / wallStepY) + 1.0f) : 1;
                s32 total = vSteps * wallRayCount;
                f32 bestDistSq = __FLT_MAX__;
                // FAKE: a copy that is stored back once, after the loop.
                math::Vec3 pushedPos = curPos;
                for (s32 i = 0; i < total; i++) {
                    s32 hStep = i / wallRayCount;
                    s32 dStep = i % wallRayCount;
                    f32 yOff = std::min(wallStepY * static_cast<f32>(hStep), totalH);
                    math::Vec3 probeFrom = segStart;
                    segStart.set_y(wallStart.get_y() + yOff);
                    s32 step = (dStep + 1) / 2;
                    s32 sign = (dStep & 1) ? 1 : -1;
                    f32 angle = moveDir + static_cast<f32>(step) * 360.0f / static_cast<f32>(wallRayCount) *
                                              static_cast<f32>(sign);
                    f32 endX = segStart.get_x();
                    f32 endZ = segStart.get_z();
                    math::MoveDir(endX, endZ, halfWidth + ReadDebugFlag<f32>(offsetof(DebugFlag, m_WallRingMargin)), angle);
                    math::Vec3 segEnd(endX, segStart.get_y(), endZ);
                    math::Vec3 hNorm(0.0f, 0.0f, 0.0f);
                    if (CheckSegmentFiltered(segStart, segEnd, &hitPos, &hNorm, &wallMask, IsNotWallFace)) {
                        if (!isKoops) {
                            chr->m_HitResultFlags |= collision::hit::HIT_MAP_WALL;
                        }
                        f32 distSq = (hitPos - segStart).LengthSquared();
                        if (bestDistSq > distSq) {
                            math::Vec3 pushVec = hitPos - segEnd;
                            pushVec.set_y(0.0f);
                            const CollisionResult& last =
                                g_CollisionScene->m_Scene->m_LastResult;
                            wallFlag = last.m_Hit.m_Attribute;
                            wallMat = static_cast<u8>(last.m_Hit.m_PartWord);
                            math::Vec3 nudgeStart = math::Vec3(segStart);
                            math::Vec3 nudgeEnd = segEnd;
                            f32 pushLen = pushVec.Length();
                            pushVec.Normalize();
                            math::Vec3 cand = probeFrom + pushVec * (pushLen + ReadDebugFlag<f32>(offsetof(DebugFlag, m_WallPushMargin)));
                            f32 candX = cand.get_x();
                            f32 candZ = cand.get_z();
                            nudgeEnd.set_x(candX);
                            nudgeEnd.set_z(candZ);
                            math::Vec3 nudgeDir = nudgeEnd - nudgeStart;
                            nudgeDir.set_y(0.0f);
                            nudgeDir.Normalize();
                            math::Vec3 hPos2 = math::Vec3::Zero();
                            math::Vec3 hNorm2 = math::Vec3::Zero();
                            math::Vec3 nudgeStop = nudgeEnd + nudgeDir * 0.1f;
                            if (CheckSegmentFiltered(nudgeStart, nudgeStop, &hPos2, &hNorm2, &wallMask, IsNotWallFace)) {
                                candX = segStart.get_x() + ((hPos2.get_x() - nudgeDir.get_x() * 0.1f) - segStart.get_x());
                                candZ = segStart.get_z() + ((hPos2.get_z() - nudgeDir.get_z() * 0.1f) - segStart.get_z());
                            }
                            pushedPos.set_x(candX);
                            pushedPos.set_z(candZ);
                            segStart.set_x(candX);
                            segStart.set_z(candZ);
                            resultPos._v = pushedPos._v;
                            avgWallNormal += hNorm;
                            wallHitCount++;
                            sideHit = true;
                            bestDistSq = distSq;
                        }
                    }
                }
                curPos._v = pushedPos._v;
            }
        }

        // FAKE: an empty asm that uses the material and the two vectors here, and both flags read as bytes, so that
        // the four are loaded in this place.
        FAKE_VALUE_USE2_FP(wallMat, wallHitPos._v, resultPos._v);
        hitWall2 = (reinterpret_cast<const u8&>(sideHit) & 1) != 0;
        hitWall = (reinterpret_cast<const u8&>(wallHit) & 1) != 0;
        hitWallFlag = wallFlag;
        hitWallMat = wallMat;
        if (wallHitCount > 0) {
            math::Vec3 n;
            n = avgWallNormal;
            SafeNormalize(n, wallNormal);
            wallNormal._v = n._v;
        }
    }

    // The floor under the character.
    bool groundHit = false;
    bool hitCeiling = false;
    bool koopsSweepHit = false;
    u32 bestGroundMat = 0;
    u64 bestGroundFlag = 0;
    if (checkLower) {
        u32 prevHitResultFlags = chr->m_HitResultFlags;
        if ((prevHitResultFlags & collision::hit::HIT_MAP_FLOOR_TESTED) == 0) {
            chr->m_HitResultFlags = prevHitResultFlags | collision::hit::HIT_MAP_FLOOR_TESTED;
        }
        f32 groundY = 0.0f;
        if (chr->m_GroundInfo != nullptr && ReadDebugFlag<bool>(offsetof(DebugFlag, m_FollowMovingGround)) && chr->m_GroundInfo->moving) {
            groundY = reinterpret_cast<const f32*>(&chr->m_GroundInfo->move)[1] + 0.0f;
        }
        f32 riseTopY = chr->m_RiseHeight + (prevPos.get_y() + groundY);
        f32 curY = curPos.get_y();

        if (isKoops) {
            math::Vec3 delta = curPos - prevPos;
            if (delta.Length() / halfWidth > 1.0f) {
                SafeNormalize(delta, math::Vec3(0.0f, 0.0f, 0.0f));
                math::Vec3 probePos = curPos + delta * halfWidth * 0.5f;
                f32 probeDist = (probePos - prevPos).Length();
                if (probeDist > 0.0f) {
                    f32 step = halfWidth * 0.25f;
                    f32 d = 0.0f;
                    f32 rem = probeDist;
                    do {
                        d += step;
                        if (d > probeDist) {
                            d = probeDist;
                        }
                        math::Vec3 s = prevPos + delta * d;
                        math::Vec3 e = math::Vec3(s);
                        math::Vec3 hPos(0.0f, 0.0f, 0.0f);
                        s.set_y(s.get_y() + probeOffsetY);
                        e.set_y(e.get_y() - probeOffsetY);
                        math::Vec3 hNorm(0.0f, 0.0f, 0.0f);
                        if (CheckSegmentFiltered(s, e, &hPos, &hNorm, &wallMask, IsNotFloorFace)) {
                            koopsFloorY = math::TruncateToPow2(std::max(koopsFloorY, hPos.get_y()), -16);
                            koopsSweepHit = true;
                        }
                        rem -= step;
                    } while (rem > 0.0f);
                }
            }
        }

        bool floatCheckHit = false;
        // FAKE: written as !(party == nullptr), so that the pointer is tested again.
        if (!(party == nullptr) && party->m_Data != nullptr && party->m_Data->floating &&
            !(riseTopY >= curY)) {
            math::Vec3 offset = CameraSideOffset(0.0f);
            // FAKE: `center` and `probeStart` are copies whose values are kept over the calls.
            math::Vec3 center = curPos;
            f32 probeX = curPos.get_x() + offset.get_x();
            f32 lowY = curPos.get_y() - 0.1f;
            f32 topY = std::max(curY, riseTopY) + probeOffsetY;
            f32 probeZ = curPos.get_z() + offset.get_z();
            f32 halfSide = halfWidth * 0.5f;
            bool hit;
            math::Vec3 probeStart;
            probeStart = curPos;
            probeStart.set_x(probeX);
            probeStart.set_y(topY);
            probeStart.set_z(probeZ);
            rayEnd = curPos;
            rayEnd.set_x(probeX);
            rayEnd.set_y(lowY);
            rayEnd.set_z(probeZ);
            rayStart._v = probeStart._v;
            f32 sideOff = (wideFloorRays && !snapToGround) ? halfWidth : halfSide;
            FaceFilter filter = isPartner ? IsNotFloorFace : nullptr;
            {
                math::Vec3 hNorm(0.0f, 0.0f, 0.0f);
                hit = CheckSegmentFiltered(rayStart, rayEnd, &hitPos, &hNorm, &wallMask, filter);
            }
            for (s32 i = 0; i < 2 && !hit; i++) {
                math::Vec3 p = center + CameraSideOffset(i == 0 ? sideOff : -sideOff);
                probeStart.set_x(p.get_x());
                probeStart.set_z(p.get_z());
                rayStart._v = probeStart._v;
                rayEnd.set_x(p.get_x());
                rayEnd.set_z(p.get_z());
                math::Vec3 hNorm(0.0f, 0.0f, 0.0f);
                hit = CheckSegmentFiltered(rayStart, rayEnd, &hitPos, &hNorm, &wallMask, filter);
            }
            floatCheckHit = hit;
        }

        f32 halfProbe = probeOffsetY * 0.5f;
        bool mayStayInAir = ReadDebugFlag<u8>(offsetof(DebugFlag, m_AlwaysTestFloor)) == 0 && notSnap;
        const bool isFly = (hitCheckFlags & wld::chr::CHECK_FLG_COLLISION_FLY) != 0;
        const bool isBound = (hitCheckFlags & wld::chr::CHECK_FLG_COLLISION_BOUND) != 0;
        if (!(mayStayInAir && !(riseTopY >= curY) &&
              !isBound && !isFly && !floatCheckHit &&
              !hitFloatGround)) {
            bool airborne = !grounded;
            rayStart = curPos;
            rayStart.set_y(std::max(curY, riseTopY));
            if (isKoops && koopsSweepHit) {
                rayStart.set_y(std::max(rayStart.get_y(), koopsFloorY));
            }
            rayEnd = curPos;
            f32 probeX = rayStart.get_x();
            f32 probeZ = rayStart.get_z();
            f32 startY = rayStart.get_y();
            f32 endY = curPos.get_y();
            if ((hitCheckFlags & FLYING) == 0) {
                if (std::fabs(startY - endY) < 0.1f && !airborne) {
                    f32 ext = std::max(chr->m_MoveSpeed * s_Tan45, probeOffsetY);
                    rayStart.set_y(startY + ext);
                    rayEnd.set_y(endY - ext);
                } else if (grounded == 0 && (prevHitResultFlags & collision::hit::HIT_MAP_FLOOR_TESTED) == 0) {
                    rayStart.set_y(startY + probeOffsetY);
                    rayEnd.set_y(endY - probeOffsetY);
                } else if (isPartner) {
                    f32 upY = startY + probeOffsetY;
                    bool high = !(std::fabs(startY - endY) < 0.1f) || grounded;
                    rayStart.set_y(upY);
                    if (!high) {
                        rayEnd.set_y(endY - 0.1f);
                    } else if (isKoops) {
                        rayEnd.set_y(endY - 0.1f);
                    }
                } else {
                    rayStart.set_y(startY + 0.1f);
                }
            } else {
                f32 scale = checkUpper ? 0.5f : 0.95f;
                rayStart.set_y(startY + scale * chrHeight);
            }
            f32 sideW = (wideFloorRays && notSnap) ? halfWidth : halfWidth * 0.5f;
            struct GroundProbe {
                f32 offsetX;
                s32 tag;
                f32 hitY;
            };
            GroundProbe probes[3] = {
                {0.0f, 1, -65536.0f},
                {sideW, 1, -65536.0f},
                {-sideW, 2, -65536.0f},
            };
            s32 maxProbes = (hitCheckFlags & FLYING) ? 1 : 3;
            s32 startProbe = (((hitCheckFlags & FLYING) != 0) | airborne | isPartner) ? 0 : 1;
            FaceFilter floorFilter = isPartner ? IsNotFloorFace : nullptr;

            bool movedX = curPos.get_x() != prevPos.get_x();
            bool movedZ = curPos.get_z() != prevPos.get_z();
            s32 bestGroundPart = -1;
            math::Vec3 prevProbeRel(0.0f, 0.0f, 0.0f);
            math::Vec3 bestProbeRel(0.0f, 0.0f, 0.0f);
            f32 secondMaxGroundY = -65536.0f;
            math::Vec3 normals[3] = {};
            s32 recordedCount = 0;
            bool retryPrev = false;
            f32 maxGroundY = -65536.0f;
            // FAKE: a use of the address, so that rayStart is read again after each call.
            __builtin_assume(reinterpret_cast<__UINTPTR_TYPE__>(&rayStart) != 0x1000);

            for (s32 i = startProbe; i < maxProbes; i++) {
                math::Vec3 camOff = CameraSideOffset(probes[i].offsetX);
                f32 rayX = probeX + camOff.get_x();
                rayStart.set_x(rayX);
                rayEnd.set_x(rayX);
                rayStart.set_z(probeZ + camOff.get_z());
                rayEnd.set_z(probeZ + camOff.get_z());
                math::Vec3 hNorm(0.0f, 0.0f, 0.0f);
                bool tryCenter = (retryPrev && i == 0);
                bool hit = tryCenter
                               ? CheckSegmentFiltered(prevPos, curPos, &hitPos, &hNorm, &wallMask, floorFilter)
                               : CheckSegmentFiltered(rayStart, rayEnd, &hitPos, &hNorm, &wallMask, floorFilter);

                if (isKoops && chr->m_GroundInfo != nullptr) {
                    const CollisionResult& last =
                        g_CollisionScene->m_Scene->m_LastResult;
                    if (static_cast<s16>(last.m_Hit.m_Mesh) < 0 || (!(hNorm.get_y() >= 0.99f) && !(reinterpret_cast<const f32*>(&chr->m_GroundInfo->move)[1] > 0.0f))) {
                        f32 truncY = math::TruncateToPow2(hitPos.get_y(), -16);
                        if (truncY < chr->m_Position.get_y() || !hit) {
                            hit = false;
                        }
                    }
                }

                if (!hit) {
                    if (airborne && i == 0) {
                        if (isKoops) {
                            i = 0;
                            continue;
                        }
                        if (retryPrev) {
                            break;
                        }
                        if (movedX) {
                            retryPrev = true;
                            i = -1;
                            continue;
                        }
                        if (movedZ) {
                            retryPrev = true;
                            i = -1;
                            continue;
                        }
                        break;
                    }
                    continue;
                }

                if (!(hitPos.get_y() < chrHeight + rayStart.get_y())) {
                    continue;
                }
                if (tryCenter) {
                    // The probe through the centre hit: the segment moves over the hit, and the point below it
                    // becomes the result (all three with w 0).
                    // FAKE: written part by part, two w's as integers, with two assumes: with the vectors' members the
                    // compiler would move two parts at once.
                    float32x4_t h = hitPos._v;
                    const s32 hx = reinterpret_cast<int32x4_t&>(h)[0];
                    __builtin_assume(hx != 0x7fffffff);
                    float32x4_t e = rayEnd._v;
                    e[0] = __builtin_bit_cast(f32, hx);
                    e = __builtin_shufflevector(e, h, 0, 1, 6, 3);
                    reinterpret_cast<int32x4_t&>(e)[3] = 0;
                    rayEnd._v = e;
                    float32x4_t s = __builtin_shufflevector(rayStart._v, h, 4, 1, 2, 3);
                    float32x4_t c = __builtin_shufflevector(s, resultPos._v, 0, 5, 2, 3);
                    s = __builtin_shufflevector(s, e, 0, 1, 6, 3);
                    // FAKE: the second assume; no code.
                    __builtin_assume(reinterpret_cast<int64x2_t&>(s)[1] != 0x7fffffff);
                    reinterpret_cast<int32x4_t&>(s)[3] = 0;
                    c = __builtin_shufflevector(c, s, 0, 1, 6, 3);
                    c[3] = 0.0f;
                    s[1] = std::max(rayStart.get_y(), hitPos.get_y() + probeOffsetY);
                    rayStart._v = s;
                    probeX = h[0];
                    probeZ = h[2];
                    resultPos._v = c;
                }

                f32 truncHitY = math::TruncateToPow2(hitPos.get_y(), -16);
                probes[i].hitY = truncHitY;
                if (recordedCount >= 1) {
                    f32 normalY = hNorm.get_y();
                    if (ReadDebugFlag<f32>(offsetof(DebugFlag, m_FloorNormalY)) >= normalY) {
                        groundHit = true;
                        continue;
                    }
                    // FAKE: the assume in the arm keeps it a branch, not three selects.
                    if (ReadDebugFlag<f32>(offsetof(DebugFlag, m_FloorNormalY)) >= normals[0].get_y()) {
                        recordedCount = 0;
                        bestGroundPart = 0;
                        maxGroundY = -65536.0f;
                        __builtin_assume(hNorm._v[0] != 3.0f);
                    }
                }
                normals[recordedCount] = hNorm;
                // FAKE: both ways end in the code at probeDone, which stands in the first one.
                if (!(truncHitY > maxGroundY)) {
                    if (secondMaxGroundY < truncHitY) {
                        secondMaxGroundY = truncHitY;
                    }
                    prevProbeRel.Set(camOff.get_x(), hitPos.get_y() - rayStart.get_y(), camOff.get_z());
                    // FAKE: an empty asm between the stores above and the one below, so that `groundHit` is set last.
                    s32 unused;
                    FAKE_SET_VOLATILE(unused);
                    groundHit = __builtin_annotation(true, "fake");
                probeDone:
                    recordedCount++;
                    continue;
                }
                prevProbeRel = bestProbeRel;
                bestProbeRel.Set(camOff.get_x(), hitPos.get_y() - rayStart.get_y(), camOff.get_z());
                secondMaxGroundY = maxGroundY;
                maxGroundY = truncHitY;
                const CollisionResult& last =
                    g_CollisionScene->m_Scene->m_LastResult;
                s16 mat = static_cast<s16>(last.m_Hit.m_Mesh);
                bestGroundPart = (mat < 0) ? -1 : static_cast<s32>(last.m_Hit.m_Mesh);
                bestGroundFlag = last.m_Hit.m_Attribute;
                bestGroundMat = static_cast<u8>(last.m_Hit.m_PartWord);
                groundHit = true;
                goto probeDone;
            }

            math::Vec3 groundNormal(0.0f, 1.0f, 0.0f);
            if (recordedCount == 3) {
                groundNormal = normals[1] + normals[2];
                SafeNormalize(groundNormal, math::Vec3(0.0f, 1.0f, 0.0f));
            } else if (recordedCount == 2) {
                groundNormal = normals[0] + normals[1];
                SafeNormalize(groundNormal, math::Vec3(0.0f, 1.0f, 0.0f));
            } else if (recordedCount == 1) {
                groundNormal = normals[0];
            }
            if (recordedCount > 1) {
                math::Vec3 slope = bestProbeRel - prevProbeRel;
                f32 slopeLenSq;
                slope._v = nn::util::neon::VectorNormalize(&slopeLenSq, slope._v);
                if (slopeLenSq == 0.0f) {
                    slope.set_x(1.0f);
                }
                bool keep;
                if (std::fabs(std::fabs(slope.get_x()) - groundNormal.get_y()) < ReadDebugFlag<f32>(offsetof(DebugFlag, m_FloorSlopeTolerance))) {
                    keep = isKoops;
                } else {
                    keep = isKoops || maxGroundY - secondMaxGroundY >= halfProbe;
                }
                if (!keep) {
                    isKoops = false;
                    if (chr->m_UseFootNormal || !(snapToGround || isKpa || movedXZ)) {
                        maxGroundY = (secondMaxGroundY + maxGroundY) * 0.5f;
                    }
                }
            }
            if (maxGroundY <= -65536.0f) {
                maxGroundY = curPos.get_y();
            }
            if (recordedCount > 0) {
                if (bestGroundPart >= 0) {
                    chr->setGroundPart(static_cast<u32>(bestGroundPart));
                }
                chr->m_HitFootFlag = bestGroundFlag;
                chr->m_HitFootMaterials[1] = bestGroundMat;
                chr->m_HitFootMaterials[0] = bestGroundMat;
                chr->m_FootNormal = groundNormal;

                {
                    LastContact contact;
                    contact.m_Info = g_CollisionScene->m_Scene->m_LastResult.m_Hit;
                    std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
                    tree->searchAndEntryMeshHit(chr, contact.get(), collision::hit::HIT_PLACE_FOOT, results);
                }
                // FAKE: three empty asms over a local nothing reads, so that maxGroundY is loaded again once.
                f32 spare;
                FAKE_VALUE_FP(spare);
                FAKE_USE_FP_VOLATILE(spare);
                FAKE_USE_FP_VOLATILE(spare);
            }
            resultPos.set_y(maxGroundY);
        }
    }

    // The water surface between the character's feet and its head.
    {
        math::Vec3 topPos = resultPos + math::Vec3(0.0f, chr->m_HitHeight, 0.0f);
        // FAKE: `*(&chr->m_SetPosPrev - 1)` is m_SetPos, whose address is computed again this way.
        math::Vec3 botPos = (resultPos.get_y() < chr->m_SetPos.get_y()) ? math::Vec3(resultPos) : math::Vec3(*(&chr->m_SetPosPrev - 1));
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        SegmentHit query;
        if (checkWaterSurface) {
            u64 meshMask = mask & ~collision::hit::COL_FLAG_IGNORE_WATERSURFACE;
            HitSegmentMeshes(&topPos, &botPos, reinterpret_cast<CFaceHitQuery*>(&query), tree->m_MeshData->m_Tree.get(),
                             tree->m_MeshData->m_Scene.get(), false, meshMask,
                             collision::hit::COL_FLAG_IGNORE_WATERSURFACE, nullptr, nullptr);
            if (query.m_Mesh >= -1) {
                f32 depth = query.m_Pos.get_y() - resultPos.get_y();
                math::Vec3 move(0.0f, 0.0f, 0.0f);
                if (query.m_Mesh != -1) {
                    CMeshWiiU* mesh = tree->m_MeshData->m_Scene->GetMesh(query.m_Mesh);
                    if (const math::Mtx43* motion = static_cast<const math::Mtx43*>(mesh->GetWork())) {
                        const math::Mtx43 matrix = tree->m_MeshData->m_Scene->GetMesh(query.m_Mesh)->m_Matrix;
                        move = matrix.Transform(motion->get_axis_w());
                    }
                }
                bool writeSurface = true;
                if (depth >= 0.0f) {
                    chr->m_SurfaceFound = true;
                    chr->m_OnSurface = false;
                } else {
                    bool prevFound = chr->m_SurfaceFound;
                    chr->m_SurfaceFound = false;
                    if (!prevFound) {
                        chr->m_OnSurface = false;
                        writeSurface = false;
                    } else {
                        chr->m_OnSurface = true;
                    }
                }
                if (writeSurface) {
                    chr->m_SurfaceHeight = depth;
                    chr->m_SurfaceMaterial = static_cast<u8>(query.m_PartWord);
                    chr->m_SurfaceMove = move;
                }
            } else {
                chr->m_SurfaceFound = false;
                chr->m_OnSurface = false;
            }
        } else {
            chr->m_SurfaceFound = false;
            chr->m_OnSurface = false;
        }
    }

    // The ceiling, when there is no floor.
    if (!groundHit && checkUpper) {
        f32 upDist = ((hitCheckFlags & FLYING) != 0 || isKoops) ? (checkLower ? 0.5f : 0.05f) * chrHeight : chrHeight;
        rayStart = curPos;
        rayStart.set_y(prevPos.get_y() + upDist);
        rayEnd = curPos;
        rayEnd.set_y(curPos.get_y() + chrHeight);
        if (rayStart.get_y() < rayEnd.get_y()) {
            if (CheckCeilingSegment(rayStart, rayEnd, &hitPos, &wallMask)) {
                resultPos.set_y(math::TruncateToPow2(hitPos.get_y(), -16) - chrHeight);
                chr->m_HitResultFlags |= collision::hit::HIT_MAP_CEILING;
                hitCeiling = true;
            }
        }
    }

    // What was found goes into the character.
    if (hitWall || groundHit || hitWall2 || koopsSweepHit || hitCeiling) {
        chr->m_Position = resultPos - hitOffset + footOffset;
        if (isKoops) {
            chr->m_Position.set_y(std::max(chr->m_Position.get_y(), koopsFloorY));
        }
        if (groundHit) {
            chr->m_HitPlaceFlags |= collision::hit::HIT_PLACE_FLAG_ONGROUND;
        }
        if (hitWall) {
            chr->m_HitPlaceFlags |= collision::hit::HIT_PLACE_FLAG_ONWALL;
        }
        if (hitCeiling) {
            chr->m_HitPlaceFlags |= collision::hit::HIT_PLACE_FLAG_ONCEIL;
        }
    }
    if (!checkLower) {
        chr->m_HitPlaceFlags |= collision::hit::HIT_PLACE_FLAG_ONGROUND;
    }
    chr->m_HitMapSideMaterial = hitWallMat;
    chr->m_HitMapFlag = hitWallFlag;
    math::Vec3 sidePos = wallHitPos;
    sidePos.set_y(curPos.get_y() + chrHeight * 0.5f);
    chr->m_HitMapSidePos = sidePos;
    chr->m_HitMapSideNormal = wallNormal;
    UpdateGroundFlags(chr, groundHit);
}

/**
 * The nearest face of the map on the segment from `start` to `end`, without the faces `filter` leaves out and the
 * kinds in `mask`: `pos` and `normal` get the place and the face's normal (zero when nothing is hit), and the map
 * keeps the whole result.
 */
// FAKE: noinline: the original calls it everywhere, where the compiler would copy it into its callers.
__attribute__((noinline)) static bool CheckSegmentFiltered(const math::Vec3& start, const math::Vec3& end, math::Vec3* pos, math::Vec3* normal,
                                                           const u64* mask, FaceFilter filter) {
    math::Vec3 hitPos(0.0f, 0.0f, 0.0f);
    math::Vec3 hitNormal(0.0f, 0.0f, 0.0f);
    bool found;
    {
        SegmentFaces work;
        CollisionSegment segment;
        segment.m_Start = math::Vec3(start);
        segment.m_End = math::Vec3(end);
        CollisionResult hit;
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        found = tree->checkSegmentScene(segment, &hit,
                                        ListOf(work), filter, *mask, 0);
        if (found) {
            CollisionResult* last = &g_CollisionScene->m_Scene->m_LastResult;
            *last = hit;
            hitPos = last->m_Hit.m_Pos;
            hitNormal = last->m_Hit.m_Normal;
        }
    }
    *pos = hitPos;
    if (normal != nullptr) {
        *normal = hitNormal;
    }
    return found;
}

/** What an area hit of the player is entered with: the hit records of the player's shapes and the player. */
struct PlayerAreaContext {
    collision::hit::HitInfoList* m_HitInfos;
    wld::fld::player::Player* m_Player;
};

/** Enters a hit of the player at `place` with the area `name`, and a second one when the area has an action balloon. */
static void EntryAreaHit(PlayerAreaContext* context, s32 place, const std::string& name) {
    collision::hit::ResultAreaHit area;
    area.m_Name = name;
    area.m_Type = collision::hit::HIT_TYPE_AREA;
    wld::fld::player::Player* player = context->m_Player;
    collision::hit::HitContact contact;
    contact.m_Self = player->m_HitShape->FindShape(".");
    contact.m_Place = place;
    contact.m_Result = std::unique_ptr<util::DynamicTuple::DynamicTupleBase>(
        new util::DynamicTuple::DynamicTupleCore<collision::hit::ResultAreaHit>(area));
    context->m_HitInfos->entry(contact);
    if (wld::fld::player::g_Manager->m_Param->isActionBalloon(contact.getName().c_str())) {
        contact.m_Place = collision::hit::HIT_PLACE_BUTTON;
        context->m_HitInfos->entry(contact);
    }
}

/**
 * The number of field maps (the SDK's IntrusiveList::size, a walk of the list; as in
 * gmap::Manager::getGmap).
 */
static inline s32 GmapCount(wld::fld::gmap::Manager* manager) {
    s32 count = 0;
    for (auto it = manager->m_ChrList.begin(); it != manager->m_ChrList.end(); ++it) {
        count++;
    }
    return count;
}

/** The collision object of the field's map, or null. */
static inline collision::object::ObjRoot* GetGmapObj() {
    wld::fld::gmap::Manager* manager = wld::fld::g_Manager->m_GmapManager;
    if (GmapCount(manager) != 0) {
        wld::fld::gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            return gmap->m_HitShape;
        }
    }
    return nullptr;
}

/** HitInfo::getType, inline. */
static inline s32 GetHitType(const collision::hit::HitInfo* info) {
    const collision::hit::ResultAreaHit* area = info->GetResult<collision::hit::ResultAreaHit>();
    if (area != nullptr) {
        return area->m_Type;
    }
    return info->GetResult<collision::result::ResultMeshHit>() != nullptr ? collision::hit::HIT_TYPE_MESH
                                                                          : collision::hit::HIT_TYPE_SHAPE;
}

/** Whether there is a contact of this frame at `place` (HitPlace) with something else than an area. */
static inline bool IsOnNonArea(const collision::hit::HitInfoList& infos, u32 place) {
    return std::find_if(infos.m_Units.begin(), infos.m_Units.end(), [place](const collision::hit::HitInfoUnit* info) {
               return info->m_Updated && info->m_Place == place && GetHitType(info) != collision::hit::HIT_TYPE_AREA;
           }) != infos.m_Units.end();
}

/** A shape entry with the point `point` and the player's groups, which meets the map's areas. */
static inline collision::hit::ShapeObj MakeAreaProbe(const collision::shape::Point& point) {
    collision::hit::ShapeObj probe(collision::hit::SHAPE_GROUP_PLAYER, wld::fld::player::PLAYER_COLLIDE_MASK);
    probe.SetShape(point);
    return probe;
}

/** Whether `shape` is an area of the map that holds `probe`. */
static inline bool HitArea(const collision::hit::ShapeObj& probe, const collision::hit::ShapeObj* shape) {
    if (shape->m_Group != collision::hit::SHAPE_GROUP_AREA) {
        return false;
    }
    const collision::object::ObjRoot* owner = shape->m_Owner;
    return collision::hit::HitShapeObj(probe, *shape, math::Mtx43::Identity(), owner->m_Matrix, nullptr);
}

/**
 * The area hits of the player (CollisionStep::run calls it for "mario" with the map's scene): at each probe
 * point (the feet, the head, the front, the back and where the hammer hit the map) the map's bounding shapes,
 * then the areas added to the field map's collision object, are entered in the player's hit records.
 */
void EntryPlayerAreaHit(wld::fld::player::Player* player, CCollisionScene* scene, CTreeWiiU*) {
    collision::object::ObjRoot* map = GetGmapObj();
    math::Vec3 sum = player->m_Position + player->m_HitOffsetPos;
    math::Vec3 pos(sum.get_x(), sum.get_y(), sum.get_z());
    collision::object::ObjRoot* root = player->m_HitShape;
    ShapeHit hit;
    ShapeHit hits[8];
    PlayerAreaContext context = {&root->m_HitInfos, player};

    {
        bool onGround = IsOnNonArea(root->m_HitInfos, collision::hit::HIT_PLACE_ONGROUND);
        hit = ShapeHit();
        math::Vec3 at = pos;
        u32 count = FindShapesAt(at, scene, hits, 8);
        for (u32 i = 0; i < count; i++) {
            hit = hits[i];
            EntryAreaHit(&context, collision::hit::HIT_PLACE_FOOT, scene->GetShapeName(hit.m_Ref));
            if (onGround) {
                EntryAreaHit(&context, collision::hit::HIT_PLACE_ONGROUND, scene->GetShapeName(hit.m_Ref));
            }
            if (player->m_StateManager->m_Current != nullptr &&
                player->m_StateManager->m_Current->m_Id == wld::fld::player::STATE_HIP_ATTACK) {
                EntryAreaHit(&context, collision::hit::HIT_PLACE_HIPATTACK, scene->GetShapeName(hit.m_Ref));
            }
        }
        collision::hit::ShapeObj probe = MakeAreaProbe({at});
        for (const std::unique_ptr<collision::hit::ShapeObj>& it : map->m_Shapes) {
            const collision::hit::ShapeObj* shape = it.get();
            if (!HitArea(probe, shape)) {
                continue;
            }
            EntryAreaHit(&context, collision::hit::HIT_PLACE_FOOT, std::string(shape->m_Name));
            if (onGround) {
                EntryAreaHit(&context, collision::hit::HIT_PLACE_ONGROUND, std::string(shape->m_Name));
            }
            if (player->m_StateManager->m_Current != nullptr &&
                player->m_StateManager->m_Current->m_Id == wld::fld::player::STATE_HIP_ATTACK) {
                EntryAreaHit(&context, collision::hit::HIT_PLACE_HIPATTACK, std::string(shape->m_Name));
            }
        }
    }
    f32 y = sum.get_y();
    {
        bool onCeiling = IsOnNonArea(root->m_HitInfos, collision::hit::HIT_PLACE_ONCEIL);
        hit = ShapeHit();
        math::Vec3 at = pos;
        at.set_y(y + player->m_HitHeight);
        u32 count = FindShapesAt(at, scene, hits, 8);
        for (u32 i = 0; i < count; i++) {
            hit = hits[i];
            EntryAreaHit(&context, collision::hit::HIT_PLACE_HEAD, scene->GetShapeName(hit.m_Ref));
            if (onCeiling && player->isJabaraJumpData()) {
                EntryAreaHit(&context, collision::hit::HIT_PLACE_JABARAJUMP_HEAD, scene->GetShapeName(hit.m_Ref));
            }
        }
        collision::hit::ShapeObj probe = MakeAreaProbe({at});
        for (const std::unique_ptr<collision::hit::ShapeObj>& it : map->m_Shapes) {
            const collision::hit::ShapeObj* shape = it.get();
            if (!HitArea(probe, shape)) {
                continue;
            }
            EntryAreaHit(&context, collision::hit::HIT_PLACE_HEAD, std::string(shape->m_Name));
            if (onCeiling && player->isJabaraJumpData()) {
                EntryAreaHit(&context, collision::hit::HIT_PLACE_JABARAJUMP_HEAD, std::string(shape->m_Name));
            }
        }
    }
    {
        math::Vec3 at = pos;
        at.set_y(y + player->m_HitHeight * 0.5f);
        f32 x = sum.get_x();
        f32 z = sum.get_z();
        math::MoveDir(x, z, player->m_HitWidth * 0.5f, player->m_Dir);
        at.set_x(x);
        at.set_z(z);
        hit = ShapeHit();
        u32 count = FindShapesAt(at, scene, hits, 8);
        for (u32 i = 0; i < count; i++) {
            hit = hits[i];
            EntryAreaHit(&context, collision::hit::HIT_PLACE_FRONT, scene->GetShapeName(hit.m_Ref));
        }
        collision::hit::ShapeObj probe = MakeAreaProbe({at});
        for (const std::unique_ptr<collision::hit::ShapeObj>& it : map->m_Shapes) {
            const collision::hit::ShapeObj* shape = it.get();
            if (HitArea(probe, shape)) {
                EntryAreaHit(&context, collision::hit::HIT_PLACE_FRONT, std::string(shape->m_Name));
            }
        }
    }
    {
        math::Vec3 at = pos;
        at.set_y(y + player->m_HitHeight * 0.5f);
        f32 x = sum.get_x();
        f32 z = sum.get_z();
        math::MoveDir(x, z, player->m_HitWidth * 0.5f, player->m_Dir + 180.0f);
        at.set_x(x);
        at.set_z(z);
        hit = ShapeHit();
        u32 count = FindShapesAt(at, scene, hits, 8);
        for (u32 i = 0; i < count; i++) {
            hit = hits[i];
            EntryAreaHit(&context, collision::hit::HIT_PLACE_BACK, scene->GetShapeName(hit.m_Ref));
        }
        collision::hit::ShapeObj probe = MakeAreaProbe({at});
        for (const std::unique_ptr<collision::hit::ShapeObj>& it : map->m_Shapes) {
            const collision::hit::ShapeObj* shape = it.get();
            if (HitArea(probe, shape)) {
                EntryAreaHit(&context, collision::hit::HIT_PLACE_BACK, std::string(shape->m_Name));
            }
        }
    }
    const wld::fld::player::Hammer* hammer;
    if ((player->m_Flags->action & wld::fld::player::ACTION_HAMMER) != 0 &&
        (hammer = player->m_Hammer.get(), (hammer->m_HitFlags & wld::fld::player::HAMMER_HIT) != 0) &&
        hammer->m_HitKind == wld::fld::player::HAMMER_HIT_KIND_MESH) {
        const wld::fld::player::state::Hammer* state = static_cast<const wld::fld::player::state::Hammer*>(
            player->m_StateManager->m_States[wld::fld::player::STATE_HAMMER].get());
        math::Vec3 at = hammer->m_HitPos;
        u32 count = FindShapesAt(at, scene, hits, 8);
        for (u32 i = 0; i < count; i++) {
            hit = hits[i];
            EntryAreaHit(&context, collision::hit::HIT_PLACE_HAMMER, scene->GetShapeName(hit.m_Ref));
            if (state->m_EntersMapHit) {
                EntryAreaHit(&context, collision::hit::HIT_PLACE_HAMMER_KAITEN, scene->GetShapeName(hit.m_Ref));
            }
        }
        collision::hit::ShapeObj probe = MakeAreaProbe({at});
        for (const std::unique_ptr<collision::hit::ShapeObj>& it : map->m_Shapes) {
            const collision::hit::ShapeObj* shape = it.get();
            if (!HitArea(probe, shape)) {
                continue;
            }
            EntryAreaHit(&context, collision::hit::HIT_PLACE_HAMMER, std::string(shape->m_Name));
            if (state->m_EntersMapHit) {
                EntryAreaHit(&context, collision::hit::HIT_PLACE_HAMMER_KAITEN, std::string(shape->m_Name));
            }
        }
    }
}

// The second part of this file: intersection tests of segments, rays, spheres, capsules and boxes with triangles and
// planes. The
// segment-triangle tests are the scalar triple product test of Ericson's Real-Time Collision Detection.

#include "math/vec3.h"

#include <cmath>

#include "global/c_collision_scene.h"
#include "math/vector.h"

/** The SDK vector `v` as a math::Vec3. */
static inline math::Vec3 Load(const nn::util::Vector3fType* v) {
    return math::Vec3(v->_v);
}

/** The cross product a x b, with w cleared. */
static inline math::Vec3 Cross(const math::Vec3& a, const math::Vec3& b) {
    return math::Vec3(vsetq_lane_f32(0.0f, nn::util::neon::VectorCross(a._v, b._v), 3));
}

/** Whether the segment from `p` to `q` crosses the front of the triangle a, b, c; `t` gets where along it. */
bool IntersectSegmentTriangle(const nn::util::Vector3fType* p, const nn::util::Vector3fType* q,
                              const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                              const nn::util::Vector3fType* c, f32* t) {
    math::Vec3 ab = Load(b) - Load(a);
    math::Vec3 ac = Load(c) - Load(a);
    math::Vec3 qp = Load(p) - Load(q);
    math::Vec3 n = Cross(ab, ac);
    f32 d = qp.Dot(n);
    if (d <= 0.0f) {
        return false;
    }
    math::Vec3 ap = Load(p) - Load(a);
    *t = ap.Dot(n);
    if (*t < 0.0f || *t > d) {
        return false;
    }
    math::Vec3 e = Cross(qp, ap);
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

/** The same test for a caller that has the triangle's normal; `normal` is not used. */
bool IntersectSegmentTriangle(const nn::util::Vector3fType* p, const nn::util::Vector3fType* q,
                              const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                              const nn::util::Vector3fType* c, const nn::util::Vector3fType* normal, f32* t,
                              bool twoSided) {
    math::Vec3 ab = Load(b) - Load(a);
    math::Vec3 ac = Load(c) - Load(a);
    math::Vec3 qp = Load(p) - Load(q);
    math::Vec3 n = Cross(ab, ac);
    f32 d = qp.Dot(n);
    if (d <= 0.0f) {
        return false;
    }
    math::Vec3 ap = Load(p) - Load(a);
    *t = ap.Dot(n);
    if (*t < 0.0f || *t > d) {
        return false;
    }
    math::Vec3 e = Cross(qp, ap);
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

/** The point `t` along the ray from `p` in `dir`. */
static inline void SetRayPoint(nn::util::Vector3fType* hit, const nn::util::Vector3fType* p,
                               const nn::util::Vector3fType* dir, f32 t) {
    math::Vec3* out = static_cast<math::Vec3*>(hit);
    out->set_x(p->_v[0] + dir->_v[0] * t);
    out->set_y(p->_v[1] + t * dir->_v[1]);
    out->set_z(p->_v[2] + t * dir->_v[2]);
}

/** Whether the ray from `p` along `dir` meets the box `center` +- `extent`; `hit` gets the first point. */
bool IntersectRayAABB(const nn::util::Vector3fType* p, const nn::util::Vector3fType* dir,
                      const nn::util::Vector3fType* center, const nn::util::Vector3fType* extent,
                      nn::util::Vector3fType* hit) {
    f32 tmin = 0.0f;
    f32 tmax = 9999999.0f;
    for (s32 i = 0; i < 3; i++) {
        f32 d = dir->_v[i];
        if (std::fabs(d) < 0.0001f) {
            f32 origin = p->_v[i];
            f32 c = center->_v[i];
            f32 e = extent->_v[i];
            if (origin < c - e || origin > c + e) {
                return false;
            }
        } else {
            f32 ood = 1.0f / d;
            f32 c = center->_v[i];
            f32 e = extent->_v[i];
            f32 lo = c - e;
            f32 origin = p->_v[i];
            f32 t1 = ood * (lo - origin);
            f32 t2 = ood * (c + e - origin);
            if (t1 > t2) {
                std::swap(t1, t2);
            }
            tmin = tmin > t1 ? tmin : t1;
            tmax = std::min(t2, tmax);
            if (tmin > tmax) {
                return false;
            }
        }
    }
    // From inside the box, the point where the ray leaves it.
    if (tmin != 0.0f) {
        SetRayPoint(hit, p, dir, tmin);
    } else {
        SetRayPoint(hit, p, dir, tmax);
    }
    return true;
}

/**
 * Whether the box of half size `extent` at `center` (the origin when null) crosses the plane of the points whose dot
 * product with `normal` is `distance`; `depth` gets how far the box must move along the normal to leave it.
 */
bool TestAABBPlane(f32 distance, const nn::util::Vector3fType* extent, const nn::util::Vector3fType* center,
                   const nn::util::Vector3fType* normal, f32* depth) {
    float32x4_t n = normal->_v;
    float32x4_t e = extent->_v;
    f32 ax = std::fabs(vgetq_lane_f32(n, 0));
    f32 rx = ax * vgetq_lane_f32(e, 0);
    f32 ay = std::fabs(vgetq_lane_f32(n, 1));
    f32 ry = ay * vgetq_lane_f32(e, 1);
    f32 rxy = rx + ry;
    f32 az = std::fabs(vgetq_lane_f32(n, 2));
    f32 rz = az * vgetq_lane_f32(e, 2);
    f32 r = rz + rxy;
    f32 s;
    if (center == nullptr) {
        s = -distance;
    } else {
        // The four lanes: the plane's distance is in the normal's w.
        s = vget_lane_f32(nn::util::neon::VectorDot(n, center->_v), 0) - distance;
    }
    if (std::fabs(s) <= r) {
        *depth = r - s;
    }
    return std::fabs(s) <= r;
}

/**
 * Whether the projections pa and pb of a triangle lie outside the box's projected radius, the sum of two edge
 * components times half extents.
 */
template <bool SecondFirst>
static inline bool IsSeparated(f32 pa, f32 pb, f32 fa, f32 halfA, f32 fb, f32 halfB) {
    f32 min;
    f32 max;
    if (pa < pb) {
        min = pa;
        max = pb;
    } else {
        min = pb;
        max = pa;
    }
    f32 r;
    if constexpr (SecondFirst) {
        r = fb * halfB + fa * halfA;
    } else {
        r = fa * halfA + fb * halfB;
    }
    return min > r || max < -r;
}

/**
 * Whether the box of half size `halfSize` around `center` (null: the origin) and the triangle a, b, c with the normal
 * `planeNormal` overlap; `depth` gets how deep the box is in the triangle's plane. Tomas Moller's triBoxOverlap
 * (tribox3.c) with its tests in another order: the box's three axes, the nine
 * edge cross products, then the triangle's plane. The vertices of each product test and the order of its
 * compare (AXISTEST_Z12 tests p2 < p1) follow the macros there.
 */
bool TestAABBTriangle(const nn::util::Vector3fType* halfSize, const f32* center, const nn::util::Vector3fType* a,
                      const nn::util::Vector3fType* b, const nn::util::Vector3fType* c, f32* planeNormal, f32* depth) {
    float32x4_t va = a->_v;
    f32 v1x, v1y, v1z;
    f32 v0x, v0y, v0z;
    f32 v2z, v2y, v2x;
    if (center != nullptr) {
        float32x4_t boxCenter = reinterpret_cast<const nn::util::Vector3fType*>(center)->_v;
        float32x4_t d0 = vsubq_f32(va, boxCenter);
        v0x = vgetq_lane_f32(d0, 0);
        v0y = vgetq_lane_f32(d0, 1);
        v0z = vgetq_lane_f32(d0, 2);
        float32x4_t d1 = vsubq_f32(b->_v, boxCenter);
        v1x = vgetq_lane_f32(d1, 0);
        v1y = vgetq_lane_f32(d1, 1);
        v1z = vgetq_lane_f32(d1, 2);
        float32x4_t d2 = vsubq_f32(c->_v, boxCenter);
        v2x = vgetq_lane_f32(d2, 0);
        v2y = vgetq_lane_f32(d2, 1);
        v2z = vgetq_lane_f32(d2, 2);
        // FAKE: always v2z; keeps the compiler from merging the two arms.
        v2z = __builtin_constant_p(v2z) ? 0.0f : v2z;
    } else {
        v0x = vgetq_lane_f32(va, 0);
        v0y = vgetq_lane_f32(va, 1);
        v0z = vgetq_lane_f32(va, 2);
        float32x4_t d1 = b->_v;
        v1x = vgetq_lane_f32(d1, 0);
        v1y = vgetq_lane_f32(d1, 1);
        v1z = vgetq_lane_f32(d1, 2);
        float32x4_t d2 = c->_v;
        v2y = vgetq_lane_f32(d2, 1);
        v2x = vgetq_lane_f32(d2, 0);
        v2z = vgetq_lane_f32(d2, 2);
    }
    float32x4_t vb = b->_v;
    float32x4_t vc = c->_v;
    float32x4_t half;

    auto min = [](f32 x, f32 y) { return x < y ? x : y; };
    auto max = [](f32 x, f32 y) { return x > y ? x : y; };

    // The box's axes.
    {
        f32 lo = min(v2x, min(v1x, v0x));
        f32 hi = max(v2x, max(v1x, v0x));
        half = halfSize->_v;
        if (lo > vgetq_lane_f32(half, 0) || hi < -vgetq_lane_f32(half, 0)) {
            return false;
        }
    }
    {
        f32 lo = min(v2y, min(v1y, v0y));
        f32 hi = max(v2y, max(v1y, v0y));
        if (lo > vgetq_lane_f32(half, 1) || hi < -vgetq_lane_f32(half, 1)) {
            return false;
        }
    }
    {
        f32 lo = min(v2z, min(v1z, v0z));
        f32 hi = max(v2z, max(v1z, v0z));
        if (lo > vgetq_lane_f32(half, 2) || hi < -vgetq_lane_f32(half, 2)) {
            return false;
        }
    }

    f32 e0x = vgetq_lane_f32(vb, 0) - vgetq_lane_f32(va, 0);
    f32 e0y = vgetq_lane_f32(vb, 1) - vgetq_lane_f32(va, 1);
    f32 e0z = vgetq_lane_f32(vb, 2) - vgetq_lane_f32(va, 2);
    f32 e1x = vgetq_lane_f32(vc, 0) - vgetq_lane_f32(vb, 0);
    f32 e1y = vgetq_lane_f32(vc, 1) - vgetq_lane_f32(vb, 1);
    f32 e1z = vgetq_lane_f32(vc, 2) - vgetq_lane_f32(vb, 2);
    f32 e2x = vgetq_lane_f32(va, 0) - vgetq_lane_f32(vc, 0);
    f32 e2y = vgetq_lane_f32(va, 1) - vgetq_lane_f32(vc, 1);
    f32 e2z = vgetq_lane_f32(va, 2) - vgetq_lane_f32(vc, 2);

    // Edge 0.
    {
        f32 fex = std::fabs(e0x);
        f32 fey = std::fabs(e0y);
        f32 fez = std::fabs(e0z);
        f32 pX0 = e0z * v0y - e0y * v0z;
        f32 pX2 = e0z * v2y - e0y * v2z;
        if (IsSeparated<true>(pX0, pX2, fey, vgetq_lane_f32(half, 2), fez, vgetq_lane_f32(half, 1))) {
            return false;
        }
        f32 pY0 = e0x * v0z - e0z * v0x;
        f32 pY2 = e0x * v2z - e0z * v2x;
        if (IsSeparated<true>(pY0, pY2, fex, vgetq_lane_f32(half, 2), fez, vgetq_lane_f32(half, 0))) {
            return false;
        }
        f32 pZ1 = e0y * v1x - e0x * v1y;
        f32 pZ2 = e0y * v2x - e0x * v2y;
        if (IsSeparated<true>(pZ2, pZ1, fex, vgetq_lane_f32(half, 1), fey, vgetq_lane_f32(half, 0))) {
            return false;
        }
    }

    // Edge 1.
    {
        f32 fex = std::fabs(e1x);
        f32 fey = std::fabs(e1y);
        f32 fez = std::fabs(e1z);
        f32 pX0 = e1z * v0y - e1y * v0z;
        f32 pX2 = e1z * v2y - e1y * v2z;
        if (IsSeparated<false>(pX0, pX2, fez, vgetq_lane_f32(half, 1), fey, vgetq_lane_f32(half, 2))) {
            return false;
        }
        f32 pY0 = e1x * v0z - e1z * v0x;
        f32 pY2 = e1x * v2z - e1z * v2x;
        if (IsSeparated<false>(pY0, pY2, fez, vgetq_lane_f32(half, 0), fex, vgetq_lane_f32(half, 2))) {
            return false;
        }
        f32 pZ0 = e1y * v0x - e1x * v0y;
        f32 pZ1 = e1y * v1x - e1x * v1y;
        if (IsSeparated<false>(pZ0, pZ1, fey, vgetq_lane_f32(half, 0), fex, vgetq_lane_f32(half, 1))) {
            return false;
        }
    }

    // Edge 2.
    {
        f32 fex = std::fabs(e2x);
        f32 fey = std::fabs(e2y);
        f32 fez = std::fabs(e2z);
        f32 pX0 = e2z * v0y - e2y * v0z;
        f32 pX1 = e2z * v1y - e2y * v1z;
        if (IsSeparated<false>(pX0, pX1, fez, vgetq_lane_f32(half, 1), fey, vgetq_lane_f32(half, 2))) {
            return false;
        }
        f32 pY0 = e2x * v0z - e2z * v0x;
        f32 pY1 = e2x * v1z - e2z * v1x;
        if (IsSeparated<false>(pY0, pY1, fez, vgetq_lane_f32(half, 0), fex, vgetq_lane_f32(half, 2))) {
            return false;
        }
        f32 pZ1 = e2y * v1x - e2x * v1y;
        f32 pZ2 = e2y * v2x - e2x * v2y;
        if (IsSeparated<false>(pZ2, pZ1, fey, vgetq_lane_f32(half, 0), fex, vgetq_lane_f32(half, 1))) {
            return false;
        }
    }

    // The triangle's plane.
    const nn::util::Vector3fType* normal = reinterpret_cast<const nn::util::Vector3fType*>(planeNormal);
    f32 d = vget_lane_f32(nn::util::neon::VectorDot(va, normal->_v), 0);
    return TestAABBPlane(d, halfSize, reinterpret_cast<const nn::util::Vector3fType*>(center), normal, depth);
}

/** `v` projected onto `onto`; `v` itself when `onto` is zero. */
static void ProjectOnto(math::Vec3& out, const math::Vec3& v, const math::Vec3& onto) {
    f32 ontoLenSq = onto.Dot(onto);
    if (ontoLenSq == 0.0f) {
        out = v;
    } else {
        out = onto * (onto.Dot(v) / ontoLenSq);
    }
}

/**
 * Whether the sphere of `radius` around `center` touches the triangle a, b, c
 * with the normal `normal`: across the face first, then, when `up` points straight up, at the height of the centre
 * along the edges. `hit` gets the place and how near it is, 0 to 1 of the radius (the name is invented).
 */
bool HitSphereTriangle(f32 radius, CapsuleTriangleHit* hit, const nn::util::Vector3fType* center,
                       const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                       const nn::util::Vector3fType* c, const nn::util::Vector3fType* normal,
                       const nn::util::Vector3fType* up) {
    hit->m_Hit = false;
    hit->m_Time = 0.0f;

    math::Vec3 n = Load(normal);
    math::Vec3 upV = Load(up);
    math::Vec3 proj;
    ProjectOnto(proj, n, upV);
    math::Vec3 ab = Load(b) - Load(a);
    math::Vec3 ac = Load(c) - Load(a);
    math::Vec3 perp;
    perp = n - proj;

    static const math::Vec3 s_Zero(nn::util::Vector3f::ConstantZero);
    math::Vec3 dir = perp;
    if (!dir.Normalize()) {
        dir = s_Zero;
    }

    math::Vec3 startV = Load(center);
    math::Vec3 target = startV - dir * radius;
    nn::util::Vector3fType start = *center;
    nn::util::Vector3fType end;
    end._v = target._v;
    f32 time = 0.0f;
    bool hitTri = IntersectSegmentTriangleTwoSided(&start, &end, a, b, c, &time);
    hit->m_Hit = hitTri;
    if (hitTri) {
        hit->m_Time = time;
        math::Vec3 pos = Load(&start) + (target - Load(&start)) * time;
        pos._v = vsetq_lane_f32(0.0f, pos._v, 3);
        hit->m_Pos._v = pos._v;
        return true;
    }

    const nn::util::Vector3f* up3 = static_cast<const nn::util::Vector3f*>(up);
    if (up3->GetY() != 1.0f || up3->GetX() != 0.0f || up3->GetZ() != 0.0f) {
        return false;
    }

    math::Vec3 va = Load(a);
    math::Vec3 vb = Load(b);
    math::Vec3 vc = Load(c);
    math::Vec3 middle = Load(center);
    math::Vec3 da = va - middle;
    math::Vec3 db = vb - middle;
    math::Vec3 dc = vc - middle;
    math::Vec3 bc = Load(c) - Load(b);
    // The third point is taken back from c along ac.

    f32 rSq = radius * radius;
    bool found = false;

    if (da.get_y() * db.get_y() <= 0.0f) {
        math::Vec3 p = Load(a) + ab * (da.get_y() / (da.get_y() - db.get_y()));
        math::Vec3 d = p - Load(center);
        f32 dSq = d.Dot(d);
        if (dSq < rSq) {
            rSq = dSq;
            p._v = vsetq_lane_f32(0.0f, p._v, 3);
            hit->m_Hit = true;
            hit->m_Pos._v = p._v;
            found = true;
        }
    }
    // FAKE: an empty asm that keeps the results of the first edge apart from those of the next two.
    FAKE_BARRIER();
    if (db.get_y() * dc.get_y() <= 0.0f) {
        math::Vec3 p = bc * (db.get_y() / (db.get_y() - dc.get_y())) + Load(b);
        math::Vec3 d = p - Load(center);
        f32 dSq = d.Dot(d);
        if (dSq < rSq) {
            rSq = dSq;
            p._v = vsetq_lane_f32(0.0f, p._v, 3);
            hit->m_Hit = true;
            hit->m_Pos._v = p._v;
            found = true;
        }
    }
    if (dc.get_y() * da.get_y() <= 0.0f) {
        math::Vec3 p = Load(c) - ac * (dc.get_y() / (dc.get_y() - da.get_y()));
        math::Vec3 d = p - Load(center);
        f32 dSq = d.Dot(d);
        if (dSq < rSq) {
            rSq = dSq;
            p._v = vsetq_lane_f32(0.0f, p._v, 3);
            hit->m_Hit = true;
            hit->m_Pos._v = p._v;
            found = true;
        }
    }

    if (!found) {
        return false;
    }
    hit->m_Time = __builtin_sqrtf(rSq) / radius;
    return hit->m_Hit;
}

/**
 * Where the segment from `p` crosses the triangle at `a` with the edges `ab` and `ac` and the normal `n`; `t` gets
 * the distance along the normal, up to `d`.
 */
static inline bool IntersectSegmentTriangleWithNormal(const nn::util::Vector3fType* p,
                                                      const nn::util::Vector3fType* a, const math::Vec3& ab,
                                                      const math::Vec3& ac, const math::Vec3& qp, const math::Vec3& n,
                                                      f32 d, f32* t) {
    math::Vec3 ap = Load(p) - Load(a);
    *t = ap.Dot(n);
    if (*t < 0.0f || *t > d) {
        return false;
    }
    math::Vec3 e = Cross(qp, ap);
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

/** Whether the segment from `p` to `q` crosses the triangle a, b, c from either side; `t` gets where along it. */
// FAKE: noinline: the original calls it, where the compiler would copy it into HitSphereTriangle.
__attribute__((noinline)) bool IntersectSegmentTriangleTwoSided(const nn::util::Vector3fType* p,
                                                                const nn::util::Vector3fType* q,
                                                                const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                                                                const nn::util::Vector3fType* c, f32* t) {
    math::Vec3 ab = Load(b) - Load(a);
    math::Vec3 ac = Load(c) - Load(a);
    math::Vec3 qp = Load(p) - Load(q);
    math::Vec3 n = Cross(ab, ac);
    f32 d = qp.Dot(n);
    if (d <= 0.0f) {
        qp._v = (Load(q) - Load(p))._v;
        d = qp.Dot(n);
        if (d <= 0.0f) {
            return false;
        }
        return IntersectSegmentTriangleWithNormal(q, a, ab, ac, qp, n, d, t);
    }
    return IntersectSegmentTriangleWithNormal(p, a, ab, ac, qp, n, d, t);
}

/** The vectors of a CapsuleTriangleHit as math::Vec3, whose assignment clears w. */
static inline math::Vec3& AsVec3(nn::util::Vector3fType& v) {
    return static_cast<math::Vec3&>(v);
}

/**
 * Whether the upright cylinder of `radius` and `height` that stands at `foot` touches the triangle
 * a, b, c with the normal `normal`: the face along its axis, the edges between foot and top, then the face from the
 * side at foot and top. `hit` gets the nearest place, how near it is and the push out of it. Without a height it is a
 * sphere (the name is invented).
 */
bool HitCapsuleTriangle(f32 radius, f32 height, CapsuleTriangleHit* hit, const nn::util::Vector3fType* foot,
                        const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                        const nn::util::Vector3fType* c, const nn::util::Vector3fType* normal,
                        const nn::util::Vector3fType* up) {
    if (height == 0.0f) {
        return HitSphereTriangle(radius, hit, foot, a, b, c, normal, up);
    }

    hit->m_Hit = false;
    hit->m_Time = 0.0f;

    const math::Vec3& p = *static_cast<const math::Vec3*>(foot);
    f32 baseY = p.get_y();
    math::Vec3 va = Load(a);
    const math::Vec3* pb = static_cast<const math::Vec3*>(b);
    const math::Vec3* pc = static_cast<const math::Vec3*>(c);

    if (va.get_y() < baseY && pb->get_y() < baseY && pc->get_y() < baseY) {
        return false;
    }
    f32 topY = baseY + height;
    if (va.get_y() > topY && pb->get_y() > topY && pc->get_y() > topY) {
        return false;
    }

    math::Vec3 diff = p - va;
    math::Vec3 n = Load(normal);
    if (n.Dot(diff) <= 0.0f) {
        diff.set_y(diff.get_y() + height);
        if (n.Dot(diff) <= 0.0f) {
            return false;
        }
    }
    nn::util::Vector3fType topPos = *foot;
    bool flatX = n.get_x() == 0.0f;
    bool flatZ = n.get_z() == 0.0f;
    bool sloped = n.get_y() != 0.0f;
    reinterpret_cast<f32*>(&topPos)[1] += height;
    bool flat = flatX && flatZ;
    // FAKE: a branch hint that puts the code of this test behind the edge loop.
    if (__builtin_expect_with_probability(sloped, 0, 0.55)) {
        f32 t = 0.0f;
        if (IntersectSegmentTriangleTwoSided(foot, &topPos, a, b, c, &t)) {
            const math::Vec3* footPos = static_cast<const math::Vec3*>(foot);
            math::Vec3* pos = static_cast<math::Vec3*>(&hit->m_Pos);
            pos->set_x(footPos->get_x());
            pos->set_y(footPos->get_y());
            pos->set_z(footPos->get_z());
            pos->set_y(pos->get_y() + t * height);
            hit->m_Time = 0.0f;
            hit->m_Hit = true;
            AsVec3(hit->m_Push) = math::Vec3::Zero();
            return true;
        }
    }

    if (!hit->m_Hit) {
        bool noEdgeHit = true;
        f32 minDistSq = radius * radius;
        const nn::util::Vector3fType* verts[4] = {a, b, c, a};
        const nn::util::Vector3fType* start = a;
        for (s32 i = 0; i < 3; start = verts[++i]) {
            math::Vec3 pos = Load(foot);
            math::Vec3 v0 = Load(start);
            math::Vec3 v1 = Load(verts[i + 1]);
            math::Vec3 s0(v0._v);
            math::Vec3 s1(v1._v);
            math::Vec3 d;
            bool above;
            if (v0.get_y() < baseY) {
                if (v1.get_y() < baseY) {
                    continue;
                }
                above = v1.get_y() > topY;
                if (v0.get_y() > topY && above) {
                    continue;
                }
                d._v = (v1 - v0)._v;
                s0 += d * std::fabs((v0.get_y() - baseY) / d.get_y());
            } else {
                above = v1.get_y() > topY;
                if (v0.get_y() > topY && above) {
                    continue;
                }
                d._v = (v1 - v0)._v;
                if (v1.get_y() < baseY) {
                    s1 -= d * std::fabs((v1.get_y() - baseY) / d.get_y());
                }
            }
            if (v0.get_y() > topY) {
                math::Vec3 clip = d * std::fabs((v0.get_y() - topY) / d.get_y());
                // FAKE: keeps the two sides of the sum in this order.
                FAKE_VALUE_FP(s0._v);
                s0._v = (clip + s0)._v;
            } else if (above) {
                s1 -= d * std::fabs((v1.get_y() - topY) / d.get_y());
            }

            f32 distSq = (s0.get_x() - pos.get_x()) * (s0.get_x() - pos.get_x()) +
                         (s0.get_z() - pos.get_z()) * (s0.get_z() - pos.get_z());
            f32 endZ = s1.get_z();
            f32 dx = s1.get_x() - s0.get_x();
            f32 dz = endZ - s0.get_z();
            math::Vec3 best;
            best = s0;
            math::Vec3 dir(dx, 0.0f, dz);
            if (dx != 0.0f || dz != 0.0f) {
                math::Vec3 toP(pos.get_x() - s0.get_x(), 0.0f, pos.get_z() - s0.get_z());
                math::Vec3 proj;
                // FAKE: keeps the two sides of the dot product in this order.
                FAKE_VALUE_FP(toP._v);
                ProjectOnto(proj, toP, dir);
                f32 endSq = (s1.get_x() - pos.get_x()) * (s1.get_x() - pos.get_x()) +
                            (s1.get_z() - pos.get_z()) * (s1.get_z() - pos.get_z());
                const math::Vec3* nearest = &s0;
                if (!(distSq <= endSq)) {
                    nearest = &s1;
                    distSq = endSq;
                }
                best = *nearest;
                bool between;
                if (dx >= 0.0f) {
                    between = proj.get_x() > 0.0f && proj.get_x() < dx;
                } else {
                    between = proj.get_x() > dx && proj.get_x() < 0.0f;
                }
                if (!between) {
                    if (dz >= 0.0f) {
                        between = proj.get_z() > 0.0f && proj.get_z() < dz;
                    } else {
                        between = proj.get_z() > dz && proj.get_z() < 0.0f;
                    }
                }
                if (between) {
                    f32 projSq = (proj - toP).LengthSquared();
                    if (projSq < distSq) {
                        distSq = projSq;
                        f32 t = 0.0f;
                        if (std::fabs(dx) >= std::fabs(dz)) {
                            t = proj.get_x() / dx;
                        } else {
                            t = proj.get_z() / dz;
                        }
                        t = std::fmin(std::fmax(std::fabs(t), 0.0f), 1.0f);
                        best = s0 + (s1 - s0) * t;
                    }
                }
            }

            if (distSq <= minDistSq) {
                minDistSq = distSq;
                hit->m_Hit = true;
                noEdgeHit = false;
                AsVec3(hit->m_Pos) = best;
                math::Vec3 diff = AsVec3(hit->m_Pos) - p;
                diff.set_y(0.0f);
                math::Vec3 dir = diff;
                dir.Normalize();
                AsVec3(hit->m_Push) = diff - dir * radius;
            }
        }

        if (!noEdgeHit) {
            hit->m_Time = std::sqrt(minDistSq) / radius;
        }
    }

    if (!flat) {
        math::Vec3 nXZ = Load(normal);
        nXZ.set_y(0.0f);
        SafeNormalize(nXZ, math::Vec3::Zero());
        float32x4_t reach = vdupq_n_f32(radius);
        math::Vec3 from = Load(foot);
        math::Vec3 to = from - math::Vec3(vmulq_f32(nXZ._v, reach));
        f32 t = 0.0f;
        if (IntersectSegmentTriangle(&from, &to, a, b, c, &t) && (!hit->m_Hit || t < hit->m_Time)) {
            hit->m_Time = t;
            hit->m_Hit = true;
            math::Vec3 pos = from + (to - from) * t;
            AsVec3(hit->m_Pos) = pos;
            math::Vec3 diff = AsVec3(hit->m_Pos) - p;
            diff.set_y(0.0f);
            math::Vec3 dir = diff;
            dir.Normalize();
            AsVec3(hit->m_Push) = diff - dir * radius;
        }

        from.set_y(from.get_y() + height);
        to.set_y(to.get_y() + height);
        if (IntersectSegmentTriangle(&from, &to, a, b, c, &t) && (!hit->m_Hit || t < hit->m_Time)) {
            hit->m_Time = t;
            hit->m_Hit = true;
            math::Vec3 pos = from + (to - from) * t;
            AsVec3(hit->m_Pos) = pos;
            math::Vec3 diff = AsVec3(hit->m_Pos) - p;
            diff.set_y(0.0f);
            math::Vec3 dir = diff;
            dir.Normalize();
            AsVec3(hit->m_Push) = diff - dir * radius;
        }
    }

    return hit->m_Hit;
}
