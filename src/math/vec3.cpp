// The field's collision world and map (CollisionWorld, CollisionMap; 0x710021203c-0x710021c044),
// with the character collision step and the containers its code instantiates.

#include <string.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "fake.h"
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
#include "wld/fld/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

// The faces a segment test collects (the filter of collision::hit::CheckCTree::checkSegmentScene); freed by the
// caller.
using SegmentFaces = std::unique_ptr<FaceHitList, FaceHitListDeleter>;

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

// Inlined in MapBase::load, its only caller; std::__shared_ptr_emplace<CheckCTree>'s members (0x71002195b0) are in this
// unit because of it.
void CollisionWorld::setMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh) {
    std::shared_ptr<collision::hit::CheckCTree> tree = std::make_shared<collision::hit::CheckCTree>(mesh);
    m_Scene->setTree(tree);
}

// 0x71002122b8
void CollisionWorld::main() {}

// The number of cells of a map grid with `depth` levels below the whole map (src/collision/hit/collision_step.cpp,
// inlined at the link).
u32 CountGridCells(u32 depth);

// Lays `grid` over the box from `min` to `max` with `depth` levels of cells, all empty.
inline void SetupGrid(CollisionMap::ObjTree* grid, const math::Vec3& max, const math::Vec3& min, u32 dimension,
                      u32 depth) {
    grid->m_Max = max;
    grid->m_Min = min;
    grid->m_Plane = dimension == 2 ? 2 : dimension == 1;
    grid->m_Depth = depth;
    grid->m_Width = 1 << depth;
    grid->m_Size = grid->m_Max - grid->m_Min;
    // FAKE: CountGridCells is defined in another file so that it is inlined at link time (docs/FAKES.md).
    u32 count = CountGridCells(depth);
    grid->m_Cells.resize(count);
    for (auto& cell : grid->m_Cells) {
        cell.clear();
    }
}

// 0x71002122bc
void CollisionMap::setTree(const std::shared_ptr<collision::hit::CheckCTree>& tree) {
    m_Tree = tree;
    m_ObjTree.reset(new (mem::g_Manager->Alloc(sizeof(ObjTree), 0x10, 0)) ObjTree());
    ObjTree* grid = m_ObjTree.get();
    u32 dimension = m_Tree->m_MeshData->m_Tree->m_Dimension;
    CCollisionSceneWiiU* scene = getScene();
    SetupGrid(grid, scene->m_Mesh.m_Max, scene->m_Mesh.m_Min, dimension, 4);
    if (g_CollisionParam.m_DrawTree) {
        // 0x710021c5b0: the scene's face lists for drawing (CCollisionScene, not named yet).
        getScene()->CreateFaceLists(dimension);
    }
}

// 0x7100212784
void CollisionMap::addMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh) {
    CCollisionSceneWiiU* added = mesh->m_Scene.get();
    CModel* addedModel = &added->m_Model;
    // FAKE: FAKE_VALUE (docs/FAKES.md): main keeps the added model's address in its own register.
    FAKE_VALUE(addedModel);
    for (u32 i = 0; i < added->m_Model.m_MeshCount; i++) {
        // The mesh array is read before the name, as main does.
        auto* meshes = added->m_Model.m_Meshes;
        *reinterpret_cast<std::string*>(reinterpret_cast<u8*>(&meshes[i]) + 0x1b0) = mesh->m_Name.c_str();
    }
    CModel* sceneModel = &getScene()->m_Model;
    // Compared as addresses: the integer compare keeps main's operand order.
    if (reinterpret_cast<uintptr_t>(sceneModel) != reinterpret_cast<uintptr_t>(addedModel)) {
        for (u32 i = 0; i < added->m_Model.m_MeshCount; i++) {
            CMeshWiiU& part = added->m_Model.m_Meshes[i];
            if (part.m_Kind != 1) {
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

// 0x7100212c20
void CollisionMap::removeMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh) {
    // The meshes and shapes are replaced with the defaults, so the indices of the others stay.
    CCollisionSceneWiiU* added = mesh->m_Scene.get();
    CModel& model = getScene()->m_Model;
    for (u32 i = 0; i < added->m_Model.m_MeshCount && !model.m_ExtraMeshes.empty(); i++) {
        CMeshWiiU* part = &added->m_Model.m_Meshes[i];
        if (part->m_Kind != 1) {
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
        // The end is read once, before the search (main skips the search's result test when empty).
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

// 0x7100212e6c
bool CollisionWorld::checkFloor(const CollisionSegment& segment, CollisionResult* result) {
    u64 faces;
    CollisionResult hit;
    if (m_Scene->m_Tree == nullptr) {
        return false;
    }
    // No face list: the scene's mesh is tested.
    faces = 0;
    m_Scene->m_Tree->checkSegmentScene(segment, &hit, &faces, nullptr, 0, 0);
    bool found = hit.m_Object != nullptr;
    if (!found || result == nullptr) {
        return found;
    }
    *result = hit;
    return found;
}

// 0x7100212f34
bool CollisionWorld::checkSegment(CollisionResult* result, const CollisionSegment& segment, const void* ignore,
                                  u64 mask) {
    CollisionResult hit;
    if (m_Scene->m_Tree == nullptr) {
        return false;
    }
    {
        SegmentFaces work;
        m_Scene->m_Tree->checkSegmentScene(segment, &hit,
            reinterpret_cast<const u64*>(&work), ignore, mask, 0);
    }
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
    {
        SegmentFaces work;
        m_Scene->m_Tree->checkSegmentScene(segment, &hit,
            reinterpret_cast<const u64*>(&work), ignore, 0, 0);
    }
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
    mesh->m_Kind = 1;
    mesh->SetName("<Y_Limit>");
    mesh->SetBounds(min, max);
    mesh->m_Origin = math::Vec3(0.0f, 0.0f, 0.0f);
    mesh->SetMatrix(math::Mtx43::Identity());
    mesh->m_Disabled = 1;
    getScene()->m_Model.m_ExtraMeshes.push_back(mesh);
}

// Normalises `v`, or sets it to `fallback` when it has no length.
// 0x7100213f90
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

// The kind of floor a face is, in the low byte of its word.
static inline u32 GetFaceKind(const CollisionHitInfo& info) {
    return info.m_Word28 & 0xff;
}

// 0x7100213524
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
    // FAKE: (docs/FAKES.md) a branch hint next to the compiler's own guess of 0.625: its rounding settles a register tie.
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
                reinterpret_cast<const u64*>(&faces), nullptr, 0, 0);
            f32 ny = res.m_Hit.m_Normal.get_y();
            if (res.m_Object == nullptr || g_CollisionParam.m_FloorNormalY >= ny) {
                break;
            }
            if ((flags & 1) != 0) {
                u32 kind = GetFaceKind(res.m_Hit);
                if (kind != 1 && kind != 9 && kind != 18) {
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
                reinterpret_cast<const u64*>(&faces), nullptr, 0, 0);
            if (wallRes.m_Object != nullptr) {
                break;
            }
            CollisionResult upRes;
            CollisionSegment upSeg;
            upSeg.m_Start = res.m_Hit.m_Pos + minStepUp;
            upSeg.m_End = res.m_Hit.m_Pos + fullUp;
            m_Scene->m_Tree->checkSegmentScene(upSeg, &upRes,
                reinterpret_cast<const u64*>(&faces), nullptr, 0, 0);
            if (upRes.m_Object != nullptr) {
                break;
            }
            CollisionResult downRes;
            CollisionSegment downSeg;
            downSeg.m_Start = res.m_Hit.m_Pos + fullUp;
            downSeg.m_End = res.m_Hit.m_Pos + minStepUp;
            m_Scene->m_Tree->checkSegmentScene(downSeg, &downRes,
                reinterpret_cast<const u64*>(&faces), nullptr, 0, 0);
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

// A shape as the shape tests take it: its data and the type that picks the test.
struct TypedShape {
    const void* m_Data;
    const std::type_info* m_Type;  // 0x08
};

// 0x710021400c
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

template <typename T>
static inline T CollisionParamAt(size_t offset) {
    return *reinterpret_cast<const T*>(reinterpret_cast<const u8*>(&g_CollisionParam) + offset);
}

// 0x71002142a4
void CollisionWorld::update(const std::vector<wld::chr::Chr*>& chrs) {
    collision::hit::CollisionStep step;
    step.m_Objects = std::vector<collision::object::ObjRoot*>(reinterpret_cast<const std::vector<collision::object::ObjRoot*>&>(chrs));
    step.m_Grid = m_Scene->m_ObjTree.get();
    collision::hit::CheckCTree* tree = m_Scene->m_Tree.get();
    if (tree != nullptr) {
        if (!g_CollisionParam.m_DrawTree) {
            if (tree->m_MeshData->m_Scene->m_FaceLists != nullptr) {
                tree->m_MeshData->m_Scene->DeleteFaceLists();
            }
        } else {
            // 0x710021c820 draws the face lists (CCollisionScene, not named yet). Built in both
            // branches: main reaches the call with the scene it already holds when the lists exist.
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
    if (CollisionParamAt<u8>(0x0b) == 0) {
        for (wld::chr::Chr* chr : chrs) {
            reinterpret_cast<collision::hit::HitInfoList*>(reinterpret_cast<u8*>(chr) + 0x38)->update();
        }
    }
    collision::hit::GetRelayTable().update();
    if (!CollisionParamAt<bool>(0x0a)) {
        for (collision::object::ObjRoot* obj : step.m_Objects) {
            wld::chr::Chr* chr = static_cast<wld::chr::Chr*>(obj->m_User);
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
    m_Scene->m_Chrs = &chrs;
}

static bool CheckSegmentFiltered(const math::Vec3& start, const math::Vec3& end, math::Vec3* pos, math::Vec3* normal,
                                 const u64* mask, FaceFilter filter);

// The ceiling test of MoveOnCollision: the same check against upward faces, without the normal.
static bool CheckCeilingSegment(const math::Vec3& start, const math::Vec3& end, math::Vec3* pos, const u64* mask) {
    math::Vec3 hitPos;
    bool found;
    {
        SegmentFaces work;
        CollisionSegment segment(start, end);
        CollisionResult hit;
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        found = tree->checkSegmentScene(segment, &hit,
            reinterpret_cast<const u64*>(&work), reinterpret_cast<const void*>(IsUpwardFace), *mask, 0);
        if (found) {
            CollisionResult* last = reinterpret_cast<CollisionResult*>(g_CollisionScene->m_Scene->m_LastResult);
            *last = hit;
            hitPos = last->m_Hit.m_Pos;
        }
    }
    *pos = hitPos;
    return found;
}

// FAKE: always_inline matches main inlining every call site (two sites stay out of line under plain inline).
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

static inline void UpdateGroundFlags(wld::chr::Chr* chr, bool landed) {
    u32 flags = chr->m_HitResultFlags;
    if (landed) {
        chr->m_HitResultFlags = ((flags & ~0x70000u) | (((flags >> 16) & 1u) << 17)) ^ 0x30000u;
    } else {
        chr->m_HitResultFlags = (flags & ~0x70000u) | (((flags >> 16) & 1u) << 18);
    }
}

// FAKE: flatten forces SinCosEst inline into s_Tan45 guard as in main (0x71002179bc).
__attribute__((always_inline, flatten)) static inline f32 TanEstFlat(f32 radian) {
    return nn::util::TanEst(radian);
}

// 0x7100214700
void MoveOnCollision(wld::chr::Chr* chr, const void* a, const void* b, bool flag, void* hit, bool flag5,
                     bool flag6, bool flag7, bool flag8, bool flag9, bool flag10, void* result) {
    bool isKpa = flag5 && std::strcmp(chr->m_Name, "P_KPA") == 0;
    static const f32 s_Tan45 = TanEstFlat(nn::util::DegreeToRadian(45.0f));
    f32 stepHeight = isKpa ? 2.2f : 1.2f;
    f32 probeOffsetY = flag10 ? 0.1f : stepHeight;
    if (chr == nullptr) {
        return;
    }

    bool param13c = CollisionParamAt<bool>(0x13c);
    u8 param08 = CollisionParamAt<u8>(0x08);
    chr->m_HitResultFlags &= ~0x180000u;
    u32 hitCheckFlags = chr->m_HitCheckFlags;

    wld::fld::party::Party* party = wld::chr::DynamicCast<wld::fld::party::Party>(chr);
    bool isYoshi = false;
    bool isKoops = false;
    bool isKoopsShellMoving = false;
    if (party != nullptr && flag5) {
        s32 memberType = party->m_PartyMemberType;
        bool hasAction = (hitCheckFlags & 0x800000u) != 0;
        isYoshi = (memberType == 3) && hasAction;
        if (memberType == 2 && hasAction) {
            isKoops = true;
            collision::hit::ShapeObj* koura =
                reinterpret_cast<collision::object::ObjRoot*>(chr->m_HitShape)->FindShape("koura_hit");
            collision::object::ObjRoot* owner = koura->m_Owner;
            if (owner == nullptr || (owner->m_Enabled && owner->m_Active)) {
                isKoopsShellMoving = koura->m_Enabled && koura->m_Active;
            }
        }
    }

    bool checkUpper = (static_cast<u32>(reinterpret_cast<uintptr_t>(a)) & 1u) != 0;
    bool checkLower = (static_cast<u32>(reinterpret_cast<uintptr_t>(b)) & 1u) != 0;
    if (!checkUpper && !checkLower && !flag && !flag9) {
        UpdateGroundFlags(chr, false);
        return;
    }

    f32 chrHeight = chr->m_HitHeight;
    f32 halfWidth = chr->m_HitWidth * 0.5f;
    u32 grounded = (chr->m_HitResultFlags >> 16) & 1;
    f32 footYOffset = (hitCheckFlags & 0x400000u) ? chrHeight : 0.0f;
    math::Vec3 footOffset(0.0f, footYOffset, 0.0f);
    math::Vec3 curPos = chr->m_Position - footOffset;
    math::Vec3 prevPos = chr->m_SetPos - footOffset;
    bool flag8OrParam13c = flag8 || param13c;
    bool notFlag6 = !flag6;
    u64 mask = reinterpret_cast<uintptr_t>(hit);

    bool param319 = CollisionParamAt<bool>(0x319);
    bool hitFloatGround = false;
    // FAKE: __builtin_expect keeps float-ground body ahead of param08 == 1 as in main (0x2a4..0x65c) (docs/FAKES.md).
    if (__builtin_expect(party != nullptr && param319, 1) &&
        __builtin_expect(party->m_FloatState != nullptr && party->m_FloatState->floating && checkLower, 1)) {
        f32 groundY = 0.0f;
        if (chr->m_GroundInfo != nullptr && CollisionParamAt<bool>(0x165) && chr->m_GroundInfo->moving) {
            groundY = *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(chr->m_GroundInfo) + 0x24) + 0.0f;
        }
        f32 topY = prevPos.get_y() + groundY + chr->m_RiseHeight;
        f32 maxY = (curPos.get_y() < topY ? topY : curPos.get_y()) + probeOffsetY;
        f32 sideOffset = (flag8OrParam13c && notFlag6) ? halfWidth : halfWidth * 0.5f;

        math::Vec3 hitPos(0.0f, 0.0f, 0.0f);
        math::Vec3 hitNormal(0.0f, 0.0f, 0.0f);
        f32 bestY = curPos.get_y();
        math::Vec3 start(curPos.get_x(), maxY, curPos.get_z());
        math::Vec3 end(curPos.get_x(), curPos.get_y(), curPos.get_z());
        {
            math::Vec3 p = curPos + CameraSideOffset(0.0f);
            start.set_x(p.get_x());
            start.set_z(p.get_z());
            end.set_x(p.get_x());
            end.set_z(p.get_z());
            bool ok1 = CheckSegmentFiltered(start, end, &hitPos, &hitNormal, &mask, IsNotFloorFace);
            f32 hy1 = hitPos.get_y();
            bestY = (ok1 && bestY < hy1) ? hy1 : bestY;
        }
        {
            math::Vec3 p = curPos + CameraSideOffset(sideOffset);
            start.set_x(p.get_x());
            start.set_z(p.get_z());
            end.set_x(p.get_x());
            end.set_z(p.get_z());
            bool ok2 = CheckSegmentFiltered(start, end, &hitPos, &hitNormal, &mask, IsNotFloorFace);
            f32 hy2 = hitPos.get_y();
            bestY = (ok2 && bestY < hy2) ? hy2 : bestY;
        }
        {
            math::Vec3 p = curPos + CameraSideOffset(-sideOffset);
            start.set_x(p.get_x());
            start.set_z(p.get_z());
            end.set_x(p.get_x());
            end.set_z(p.get_z());
            bool ok3 = CheckSegmentFiltered(start, end, &hitPos, &hitNormal, &mask, IsNotFloorFace);
            f32 hy3 = hitPos.get_y();
            bestY = (ok3 && bestY < hy3) ? hy3 : bestY;
        }
        if (curPos.get_y() < bestY) {
            hitFloatGround = true;
            curPos.set_y(bestY - 0.1f);
            grounded = 1;
        }
    }

    if (param08 == 1) {
        if (!checkLower) {
            return;
        }
        f32 localY = curPos.get_y() - footYOffset;
        if (localY <= 0.0f) {
            localY = 0.0f;
            chr->m_DrawFlags |= 0x80;
            UpdateGroundFlags(chr, true);
        } else {
            UpdateGroundFlags(chr, false);
        }
        chr->m_Position.set_y(footYOffset + localY);
        return;
    }

    bool movedXZ = (curPos.get_x() != prevPos.get_x()) || (curPos.get_z() != prevPos.get_z());
    // FAKE: bitwise-and a3Pre keeps PreLink O3 branch frequency for DownDokan/Ground above the inline threshold
    // by preventing SimplifyCFG FoldBranchToCommonDest from merging flag5..flag7 into !movedXZ && grounded.
    u32 a3Pre = static_cast<u32>(CollisionParamAt<bool>(0x318)) & static_cast<u32>(!movedXZ) & grounded;
    if (a3Pre == 1 && !flag5 && !flag6 && !flag7 &&
        (chr->m_HitResultFlags & 0x01000000u) != 0) {
        wld::fld::npc::Npc* npc = wld::chr::DynamicCast<wld::fld::npc::Npc>(chr);
        if (npc == nullptr || npc->m_FallSpeed == 0.0f) {
            chr->m_DrawFlags |= 0x80;
            chr->m_HitFootMaterials[1] = chr->m_HitFootMaterials[0];
            UpdateGroundFlags(chr, true);
            return;
        }
    }

    auto* results = static_cast<std::vector<collision::result::ResultPair>*>(result);
    math::Vec3 hitOffset = chr->m_HitOffsetPos;
    curPos += hitOffset;
    prevPos += hitOffset;
    f32 koopsFloorY = curPos.get_y();

    u64 wallMask = isKoops ? ((mask & ~0x10000ULL) | 0x8000000ULL) : mask;
    math::Vec3 avgWallNormal(0.0f, 0.0f, 0.0f);
    math::Vec3 wallHitPos(0.0f, 0.0f, 0.0f);
    math::Vec3 wallNormal(1.0f, 0.0f, 0.0f);

    u64 hitWallFlag = 0;
    u32 hitWallMat = 0;
    bool hitWall = false;
    bool hitWall2 = false;

    if (flag) {
        bool notFlag5 = !flag5;
            s32 wallRayCount = CollisionParamAt<s32>(0x108);
        f32 yRangeMin;
        if ((hitCheckFlags & 0x300000u) == 0) {
            if ((notFlag5 | grounded | isKoops | isYoshi) ||
                (party->m_FloatState != nullptr && party->m_FloatState->floating)) {
                yRangeMin = probeOffsetY;
            } else {
                yRangeMin = 0.1f;
            }
        } else {
            yRangeMin = chrHeight * 0.5f;
        }

        f32 dy = std::max(prevPos.get_y() - curPos.get_y(), 0.0f);
        f32 minHalfH = std::min(chrHeight * 0.5f, 0.2f);
        bool isBit20 = (hitCheckFlags & 0x100000u) != 0;
        f32 wallStepY = isBit20 ? 2.4f : CollisionParamAt<f32>(0x10c);
        f32 wallBottomY = isBit20 ? minHalfH : yRangeMin;
        f32 remH = isBit20 ? ((chrHeight - 0.4f) - minHalfH) : (chrHeight - yRangeMin);
        f32 wallHeight = dy + remH;

        f32 baseRayY;
        if (flag5 && CollisionParamAt<bool>(0x166)) {
            f32 startY = curPos.get_y() + wallBottomY;
            math::Vec3 upStart = prevPos;
            upStart.set_y(startY);
            math::Vec3 upEnd = upStart;
            upEnd.set_y(upEnd.get_y() + wallHeight);
            math::Vec3 upHitPos(0.0f, 0.0f, 0.0f);
            math::Vec3 upHitNorm(0.0f, 0.0f, 0.0f);
            if (CheckSegmentFiltered(upStart, upEnd, &upHitPos, &upHitNorm, &wallMask, IsNotWallFace)) {
                baseRayY = upHitPos.get_y() + 0.001f;
            } else {
                baseRayY = startY;
            }
        } else {
            baseRayY = (prevPos.get_y() > curPos.get_y() ? prevPos : curPos).get_y() + wallBottomY;
        }

        math::Vec3 moveDeltaXZ(curPos.get_x() - prevPos.get_x(), 0.0f, curPos.get_z() - prevPos.get_z());
        f32 moveDir = math::CalcDir(moveDeltaXZ.get_x(), moveDeltaXZ.get_z());
        if (moveDeltaXZ.LengthSquared() < 1.1920929e-7f) {
            moveDir = chr->m_Dir;
        }

        f32 xzMoveSq = moveDeltaXZ.get_x() * moveDeltaXZ.get_x() + moveDeltaXZ.get_z() * moveDeltaXZ.get_z();
        s32 wallHitCount = 0;
        math::Vec3 baseStart(prevPos.get_x(), baseRayY, prevPos.get_z());
        math::Vec3 baseCur(curPos.get_x(), baseRayY, curPos.get_z());

        if (xzMoveSq > 1e-6f) {
            if (notFlag6 & notFlag5) {
                math::Vec3 rayStart = baseStart;
                math::Vec3 rayEnd = baseCur;
                f32 endX = rayEnd.get_x();
                f32 endZ = rayEnd.get_z();
                math::MoveDir(endX, endZ, halfWidth, moveDir);
                rayEnd.set_x(endX);
                rayEnd.set_z(endZ);
                f32 rem = wallHeight;
                for (s32 iter = 10; iter != 0; iter--) {
                    math::Vec3 hPos;
                    math::Vec3 hNorm(0.0f, 0.0f, 0.0f);
                    // FAKE: __builtin_expect_with_probability keeps simple-loop hit path at 0x1d38 as in main (docs/FAKES.md).
                    if (__builtin_expect_with_probability(CheckSegmentFiltered(rayStart, rayEnd, &hPos, &hNorm, &wallMask, IsNotWallFace), 0, 0.95)) {
                        chr->m_HitResultFlags |= 0x100000u;
                        const CollisionResult& last =
                            *reinterpret_cast<const CollisionResult*>(g_CollisionScene->m_Scene->m_LastResult);
                        hitWallFlag = last.m_Hit.m_Attribute;
                        hitWallMat = static_cast<u8>(last.m_Hit.m_Word28);
                        math::Vec3 pushSeg(hPos.get_x() - rayStart.get_x(), 0.0f, hPos.get_z() - rayStart.get_z());
                        math::Vec3 newXZ = hPos;
                        if (pushSeg.LengthSquared() > halfWidth * halfWidth) {
                            f32 nx = hPos.get_x();
                            f32 nz = hPos.get_z();
                            math::MoveDir(nx, nz, -halfWidth, moveDir);
                            newXZ.set_x(nx);
                            newXZ.set_z(nz);
                        }
                        curPos.set_x(newXZ.get_x());
                        curPos.set_z(newXZ.get_z());
                        baseCur.set_x(newXZ.get_x());
                        baseCur.set_z(newXZ.get_z());
                        wallHitPos = hPos;
                        avgWallNormal = hNorm + math::Vec3(0.0f, 0.0f, 0.0f);
                        wallHitCount = 1;
                        hitWall = true;
                        break;
                    }
                    if (rem <= 0.0f) {
                        break;
                    }
                    f32 step = std::min(rem, wallStepY);
                    rem -= wallStepY;
                    rayStart.set_y(rayStart.get_y() + step);
                    rayEnd.set_y(rayEnd.get_y() + step);
                }
            } else {
                f32 countF = static_cast<f32>(wallRayCount);
                f32 maxStepAngle = countF * 0.5f + 0.5f;
                if (isKoops) {
                    maxStepAngle -= 2.0f;
                }
                s32 maxTotalIter = static_cast<s32>(countF * 2.5f);
                if (maxTotalIter >= 1) {
                    s32 maxStepIdx = static_cast<s32>(maxStepAngle);
                    math::Vec3 moveNorm = curPos - prevPos;
                    moveNorm.set_y(0.0f);
                    f32 moveNormLenSq;
                    moveNorm._v = nn::util::neon::VectorNormalize(&moveNormLenSq, moveNorm._v);

                    math::Vec3 bestMove(0.0f, 0.0f, 0.0f);
                    s32 hStep = 0;
                    s32 dirIdx = 0;
                    s32 totalIter = 0;
                    while (true) {
                        s32 halfIdx = (dirIdx + 1 < 0 ? dirIdx + 2 : dirIdx + 1) >> 1;
                        s32 sign = (dirIdx & 1) ? 1 : -1;
                        f32 angle = moveDir + (static_cast<f32>(halfIdx) * 360.0f / countF) * static_cast<f32>(sign);
                        f32 offX = 0.0f;
                        f32 offZ = 0.0f;
                        math::MoveDir(offX, offZ, halfWidth, angle);

                        f32 yOff = std::min(wallStepY * static_cast<f32>(hStep), wallHeight);
                        math::Vec3 segStart(baseStart.get_x(), baseStart.get_y() + yOff, baseStart.get_z());
                        math::Vec3 segEnd(baseCur.get_x() + offX, baseCur.get_y() + yOff, baseCur.get_z() + offZ);
                        math::Vec3 hPos(0.0f, 0.0f, 0.0f);
                        math::Vec3 hNorm(0.0f, 0.0f, 0.0f);
                        bool rayHit =
                            CheckSegmentFiltered(segStart, segEnd, &hPos, &hNorm, &wallMask, IsNotWallFace);
                        if (rayHit && (!isKoops || hNorm.Dot(moveNorm) <= -0.06f)) {
                            chr->m_HitResultFlags |= 0x100000u;
                            CollisionMap* map = g_CollisionScene->m_Scene;
                            const CollisionResult& last =
                                *reinterpret_cast<const CollisionResult*>(map->m_LastResult);
                            hitWallFlag = last.m_Hit.m_Attribute;
                            hitWallMat = static_cast<u8>(last.m_Hit.m_Word28);
                            if (isKoopsShellMoving) {
                                wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
                                collision::walker::HitContactData contact;
                                std::memcpy(&contact, map->m_LastResult + 0x20, 0x18);
                                std::shared_ptr<collision::hit::CheckCTree> tree = map->m_Tree;
                                tree->searchAndEntryMeshHit(mario, contact, static_cast<collision::hit::HitPlace>(0x1a),
                                                            *results);
                            }
                            if (isKoops) {
                                wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
                                if ((mario->m_Flags->action & 0x2800u) != 0) {
                                    collision::walker::HitContactData contact;
                                    std::memcpy(&contact, map->m_LastResult + 0x20, 0x18);
                                    std::shared_ptr<collision::hit::CheckCTree> tree = map->m_Tree;
                                    tree->searchAndEntryMeshHit(
                                        mario, contact, static_cast<collision::hit::HitPlace>(0x1b), *results);
                                }
                            }

                            math::Vec3 pen = hPos - segEnd;
                            f32 nSq = hNorm.LengthSquared();
                            if (nSq != 0.0f) {
                                pen = hNorm * (hNorm.Dot(pen) / nSq);
                            }
                            math::Vec3 cand = pen + (baseCur - baseStart);
                            if (!hitWall || cand.LengthSquared() < bestMove.LengthSquared()) {
                                bestMove = cand;
                            }
                            wallHitCount++;
                            hitWall = true;
                            wallHitPos = hPos;
                            avgWallNormal += hNorm;
                        }

                        if (dirIdx < maxStepIdx) {
                            dirIdx++;
                        } else if (hitWall) {
                            break;
                        } else {
                            hStep++;
                            dirIdx = 0;
                            if (wallStepY * static_cast<f32>(hStep) > wallHeight) {
                                break;
                            }
                        }
                        totalIter++;
                        if (totalIter >= maxTotalIter) {
                            break;
                        }
                    }

                    if (hitWall) {
                        math::Vec3 newPos = (bestMove - (baseCur - baseStart)) + curPos;
                        curPos.set_x(newPos.get_x());
                        curPos.set_z(newPos.get_z());
                        baseCur.set_x(newPos.get_x());
                        baseCur.set_z(newPos.get_z());

                        if (isKoops) {
                            math::Vec3 hPos = math::Vec3::Zero();
                            math::Vec3 hNorm = math::Vec3::Zero();
                            math::Vec3 fwd = newPos - baseStart;
                            fwd.XZ_Normalize();
                            math::Vec3 segEnd = baseCur + fwd * halfWidth;
                            if (CheckSegmentFiltered(baseCur, segEnd, &hPos, &hNorm, &wallMask, IsNotWallFace)) {
                                curPos.set_x(hPos.get_x() - fwd.get_x() * halfWidth);
                                curPos.set_z(hPos.get_z() - fwd.get_z() * halfWidth);
                                baseCur.set_x(curPos.get_x());
                                baseCur.set_z(curPos.get_z());
                            }
                        }
                    }
                }
            }
        }

        // Section C: Vivian DownDokan check
        bool inDownDokan = false;
        // FAKE: __builtin_expect keeps DownDokan right after simple loop without lowering radial-1 BFI (docs/FAKES.md).
        if (__builtin_expect(party != nullptr && party->m_PartyMemberType == 6, 1)) {
            std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
            CBShapeData& shapes = tree->m_MeshData->m_Scene->m_ShapeData;
            s32 count = wld::fld::g_Manager->m_MaplinkManager->m_DownDokanCount;
            s32 status = 2;
            for (s32 i = 0; i < count; i++) {
                // FAKE: bounds-checked DownDokan indexing keeps loop BFI matching main so FindAabb/~shared_ptr inline.
                wld::fld::maplink::Manager* mgr = wld::fld::g_Manager->m_MaplinkManager;
                wld::fld::maplink::LinkNode* link =
                    (static_cast<size_t>(i) < mgr->m_DownDokanCount) ? mgr->m_DownDokans[i] : nullptr;
                if (link == nullptr || link->m_Index == util::HANDLE_INDEX_NONE ||
                    util::g_HandleSlots[link->m_Type][link->m_Index].object != link) {
                    continue;
                }
                const char* locate = link->locateOrNull();
                s32 index = -1;
                if (std::strchr(locate, '/') == nullptr) {
                    index = shapes.FindAabb(locate);
                } else {
                    for (u64 j = 0; j < shapes.CountAabbs(); j++) {
                        CBShapeData::Shape shape = static_cast<const CBShapeData::Shape&>(shapes.GetAabb(j));
                        if (shape.m_Name == locate) {
                            index = static_cast<s32>(j);
                            break;
                        }
                    }
                }
                if (index != -1) {
                    CBShapeData::Shape shape = static_cast<const CBShapeData::Shape&>(shapes.GetAabb(index));
                    const CBShapeData::Aabb* box = shape.m_Aabb;
                    if (*shape.m_Mark == 0xff) {
                        f32 minY = box->m_Center.y - 2.0f;
                        f32 maxY = minY + 3.0f;
                        // FAKE: __builtin_expect places status=4 before distSq as in main 0xfb8..0x1040 (docs/FAKES.md).
                        if (__builtin_expect(curPos.get_y() >= minY && curPos.get_y() <= maxY, 0)) {
                            f32 distSq = math::Vec3(curPos.get_x() - box->m_Center.x, 0.0f,
                                                    curPos.get_z() - box->m_Center.z)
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
                        break;
                    }
                }
            }
            inDownDokan = (status != 2);
        }

        // Second radial wall check (CollisionParam+0x104)
        // FAKE: __builtin_expect_with_probability keeps koops sweep + float probe 1 between DownDokan and radial-1 (docs/FAKES.md).
        if (CollisionParamAt<bool>(0x104) && !(notFlag6 & notFlag5) && __builtin_expect_with_probability(!inDownDokan, 0, 0.7)) {
            f32 totalH = chrHeight - yRangeMin;
            s32 vSteps = flag5 ? static_cast<s32>(std::ceil(totalH / wallStepY) + 1.0f) : 1;
            s32 total = vSteps * wallRayCount;
            if (total >= 1) {
                math::Vec3 startBase = baseCur;
                f32 bestDistSq = __FLT_MAX__;
                for (s32 i = 0; i < total; i++) {
                    s32 hStep = wallRayCount != 0 ? i / wallRayCount : 0;
                    s32 dStep = i - wallRayCount * hStep;
                    f32 yOff = std::min(wallStepY * static_cast<f32>(hStep), totalH);
                    f32 rayY = baseRayY + yOff;
                    s32 sign = (dStep & 1) ? 1 : -1;
                    s32 step = static_cast<s32>(static_cast<u32>(dStep + 1) >> 1);
                    f32 angle = moveDir + (static_cast<f32>(step) * 360.0f / static_cast<f32>(wallRayCount)) *
                                              static_cast<f32>(sign);
                    f32 endX = startBase.get_x();
                    f32 endZ = startBase.get_z();
                    math::MoveDir(endX, endZ, halfWidth + CollisionParamAt<f32>(0x110), angle);
                    math::Vec3 segStart(startBase.get_x(), rayY, startBase.get_z());
                    math::Vec3 segEnd(endX, rayY, endZ);
                    math::Vec3 hPos;
                    math::Vec3 hNorm;
                    if (CheckSegmentFiltered(segStart, segEnd, &hPos, &hNorm, &wallMask, IsNotWallFace)) {
                        if (!isKoops) {
                            chr->m_HitResultFlags |= 0x100000u;
                        }
                        f32 distSq = (hPos - segStart).LengthSquared();
                        if (distSq < bestDistSq) {
                            const CollisionResult& last =
                                *reinterpret_cast<const CollisionResult*>(g_CollisionScene->m_Scene->m_LastResult);
                            hitWallFlag = last.m_Hit.m_Attribute;
                            hitWallMat = static_cast<u8>(last.m_Hit.m_Word28);
                            math::Vec3 pushVec(hPos.get_x() - endX, 0.0f, hPos.get_z() - endZ);
                            f32 pushLen = pushVec.Length() + CollisionParamAt<f32>(0x114);
                            f32 pushLenSq = 0.0f;
                            pushVec._v = nn::util::neon::VectorNormalize(&pushLenSq, pushVec._v);
                            math::Vec3 cand = startBase + pushVec * pushLen;
                            math::Vec3 nudgeDir(cand.get_x() - segStart.get_x(), 0.0f, cand.get_z() - segStart.get_z());
                            f32 nudgeLenSq = 0.0f;
                            nudgeDir._v = nn::util::neon::VectorNormalize(&nudgeLenSq, nudgeDir._v);
                            math::Vec3 nudgeEnd(cand.get_x() + nudgeDir.get_x() * 0.1f,
                                                cand.get_y() + nudgeDir.get_y() * 0.1f,
                                                cand.get_z() + nudgeDir.get_z() * 0.1f);
                            math::Vec3 hPos2 = math::Vec3::Zero();
                            math::Vec3 hNorm2 = math::Vec3::Zero();
                            if (CheckSegmentFiltered(segStart, nudgeEnd, &hPos2, &hNorm2, &wallMask, IsNotWallFace)) {
                                cand.set_x(startBase.get_x() + ((hPos2.get_x() - nudgeDir.get_x() * 0.1f) -
                                                                startBase.get_x()));
                                cand.set_z(startBase.get_z() + ((hPos2.get_z() - nudgeDir.get_z() * 0.1f) -
                                                                startBase.get_z()));
                            }
                            startBase.set_x(cand.get_x());
                            startBase.set_z(cand.get_z());
                            curPos.set_x(cand.get_x());
                            curPos.set_z(cand.get_z());
                            wallHitPos.set_x(cand.get_x());
                            wallHitPos.set_z(cand.get_z());
                            avgWallNormal += hNorm;
                            wallHitCount++;
                            hitWall2 = true;
                            bestDistSq = distSq;
                        }
                    }
                }
            }
        }

        if (wallHitCount > 0) {
            math::Vec3 n(avgWallNormal.get_x(), avgWallNormal.get_y(), avgWallNormal.get_z());
            if (n.LengthSquared() != 0.0f) {
                f32 avgLenSq;
                wallNormal._v = nn::util::neon::VectorNormalize(&avgLenSq, n._v);
            }
        }
    }

    // Section D: Ground pass (checkLower)
    bool groundHit = false;
    bool hitCeiling = false;
    // FAKE: FAKE_VALUE_VOLATILE (docs/FAKES.md): keeps checkLower reloaded at the if(flag) join block as in main (+0x1174), preventing tail-duplication.
    FAKE_VALUE_VOLATILE(checkLower);
    if (checkLower) {
        u32 prevHitResultFlags = chr->m_HitResultFlags;
        if ((prevHitResultFlags & 0x01000000u) == 0) {
            chr->m_HitResultFlags = prevHitResultFlags | 0x01000000u;
        }
        f32 groundY = 0.0f;
        if (chr->m_GroundInfo != nullptr && CollisionParamAt<bool>(0x165) && chr->m_GroundInfo->moving) {
            groundY = *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(chr->m_GroundInfo) + 0x24) + 0.0f;
        }
        f32 riseTopY = prevPos.get_y() + groundY + chr->m_RiseHeight;

        bool koopsSweepHit = false;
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
                        d = std::min(d + step, probeDist);
                        math::Vec3 pt = prevPos + delta * d;
                        math::Vec3 s(pt.get_x(), pt.get_y() + probeOffsetY, pt.get_z());
                        math::Vec3 e(pt.get_x(), pt.get_y() - probeOffsetY, pt.get_z());
                        math::Vec3 hPos;
                        math::Vec3 hNorm;
                        if (CheckSegmentFiltered(s, e, &hPos, &hNorm, &wallMask, IsNotFloorFace)) {
                            koopsFloorY = math::TruncateToPow2(std::max(hPos.get_y(), koopsFloorY), -16);
                            koopsSweepHit = true;
                        }
                        rem -= step;
                    } while (rem > 0.0f);
                }
            }
        }

        bool floatCheckHit = false;
        if (party != nullptr && party->m_FloatState != nullptr && party->m_FloatState->floating &&
            riseTopY < curPos.get_y()) {
            f32 rayTop = probeOffsetY + std::max(riseTopY, curPos.get_y());
            f32 rayBot = curPos.get_y() - 0.1f;
            f32 sideOff = (flag8OrParam13c && notFlag6) ? halfWidth : halfWidth * 0.5f;
            FaceFilter filter = flag5 ? IsNotFloorFace : nullptr;
            math::Vec3 start(curPos.get_x(), rayTop, curPos.get_z());
            math::Vec3 end(curPos.get_x(), rayBot, curPos.get_z());
            math::Vec3 hPos;
            bool hit;
            {
                math::Vec3 hNorm(0.0f, 0.0f, 0.0f);
                hit = CheckSegmentFiltered(start, end, &hPos, &hNorm, &wallMask, filter);
            }
            if (__builtin_expect(!hit, 0)) {
                math::Vec3 p = curPos + CameraSideOffset(sideOff);
                start.set_x(p.get_x());
                start.set_z(p.get_z());
                end.set_x(p.get_x());
                end.set_z(p.get_z());
                math::Vec3 hNorm(0.0f, 0.0f, 0.0f);
                hit = CheckSegmentFiltered(start, end, &hPos, &hNorm, &wallMask, filter);
            }
            if (__builtin_expect(!hit, 0)) {
                math::Vec3 p = curPos + CameraSideOffset(-sideOff);
                start.set_x(p.get_x());
                start.set_z(p.get_z());
                end.set_x(p.get_x());
                end.set_z(p.get_z());
                math::Vec3 hNorm(0.0f, 0.0f, 0.0f);
                hit = CheckSegmentFiltered(start, end, &hPos, &hNorm, &wallMask, filter);
            }
            floatCheckHit = hit;
        }

        if (!(!CollisionParamAt<bool>(0x164) && notFlag6 && curPos.get_y() < riseTopY &&
              (hitCheckFlags & 0x200000u) == 0 && (hitCheckFlags & 0x100000u) == 0 && !floatCheckHit &&
              !hitFloatGround)) {
            f32 startYBase = std::max(curPos.get_y(), riseTopY);
            if (isKoops && koopsSweepHit) {
                startYBase = std::max(startYBase, koopsFloorY);
            }
            math::Vec3 baseSegBot(curPos.get_x(), curPos.get_y(), curPos.get_z());
            math::Vec3 baseSegTop(curPos.get_x(), startYBase, curPos.get_z());
            if ((hitCheckFlags & 0x300000u) == 0) {
                if (std::fabs(startYBase - curPos.get_y()) < 0.1f && grounded) {
                    f32 ext = std::max(chr->m_MoveSpeed * s_Tan45, probeOffsetY);
                    baseSegTop.set_y(startYBase + ext);
                    baseSegBot.set_y(curPos.get_y() - ext);
                } else if (!grounded && (prevHitResultFlags & 0x01000000u) == 0) {
                    baseSegTop.set_y(startYBase + probeOffsetY);
                    baseSegBot.set_y(curPos.get_y() - probeOffsetY);
                } else {
                    if (flag5) {
                        baseSegTop.set_y(startYBase + probeOffsetY);
                        if ((std::fabs(startYBase - curPos.get_y()) < 0.1f && !grounded) || isKoops) {
                            baseSegBot.set_y(curPos.get_y() - 0.1f);
                        }
                    } else {
                        baseSegTop.set_y(startYBase + 0.1f);
                    }
                }
            } else {
                f32 scale = checkUpper ? 0.5f : 0.95f;
                baseSegTop.set_y(startYBase + scale * chrHeight);
            }
            f32 sideW = (flag8OrParam13c && notFlag6) ? halfWidth : halfWidth * 0.5f;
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
            s32 maxProbes = (hitCheckFlags & 0x300000u) ? 1 : 3;
            s32 startProbe = ((hitCheckFlags & 0x300000u) == 0 && grounded && !flag5) ? 1 : 0;
            FaceFilter floorFilter = flag5 ? IsNotFloorFace : nullptr;

            f32 maxGroundY = -65536.0f;
            if (startProbe != maxProbes) {
                bool notMovedX = curPos.get_x() == prevPos.get_x();
                bool notMovedZ = curPos.get_z() == prevPos.get_z();
                bool retryPrev = false;
                s32 recordedCount = 0;
                math::Vec3 normals[3] = {};
                math::Vec3 bestProbeRel(0.0f, 0.0f, 0.0f);
                math::Vec3 prevProbeRel(0.0f, 0.0f, 0.0f);
                f32 secondMaxGroundY = -65536.0f;
                s32 bestGroundPart = -1;
                u32 bestGroundMat = 0;
                u64 bestGroundFlag = 0;
                f32 curProbeX = curPos.get_x();
                f32 curProbeZ = curPos.get_z();

                for (s32 i = startProbe; i < maxProbes; i++) {
                    bool tryCenter = (i == 0 && retryPrev);
                    math::Vec3 camOff = CameraSideOffset(probes[i].offsetX);
                    baseSegTop.set_x(curProbeX + camOff.get_x());
                    baseSegTop.set_z(curProbeZ + camOff.get_z());
                    baseSegBot.set_x(curProbeX + camOff.get_x());
                    baseSegBot.set_z(curProbeZ + camOff.get_z());
                    const math::Vec3& pA = tryCenter ? prevPos : baseSegTop;
                    const math::Vec3& pB = tryCenter ? curPos : baseSegBot;
                    math::Vec3 hPos;
                    math::Vec3 hNorm(0.0f, 0.0f, 0.0f);
                    bool hit = CheckSegmentFiltered(pA, pB, &hPos, &hNorm, &wallMask, floorFilter);

                    bool valid = hit;
                    if (isKoops && chr->m_GroundInfo != nullptr) {
                        const CollisionResult& last =
                            *reinterpret_cast<const CollisionResult*>(g_CollisionScene->m_Scene->m_LastResult);
                        bool doTrunc = static_cast<s16>(last.m_Hit.m_Material) < 0 ||
                                       (!(hNorm.get_y() >= 0.99f) &&
                                        *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(chr->m_GroundInfo) + 0x24) <= 0.0f);
                        if (doTrunc) {
                            f32 truncY = math::TruncateToPow2(hPos.get_y(), -16);
                            if (truncY < chr->m_Position.get_y() || !hit) {
                                valid = false;
                            }
                        }
                    }

                    if (!valid) {
                        if (i == 0 && !grounded) {
                            if (isKoops) {
                                i = 0;
                                continue;
                            }
                            if (!retryPrev && (!notMovedX || !notMovedZ)) {
                                retryPrev = true;
                                i = -1;
                                continue;
                            }
                            break;
                        }
                        continue;
                    }

                    if (!(hPos.get_y() < chrHeight + baseSegTop.get_y())) {
                        continue;
                    }
                    if (tryCenter) {
                        baseSegTop.set_y(std::max(baseSegTop.get_y(), hPos.get_y() + probeOffsetY));
                        curProbeX = hPos.get_x();
                        curProbeZ = hPos.get_z();
                        curPos.set_x(hPos.get_x());
                        curPos.set_z(hPos.get_z());
                    }

                    f32 truncHitY = math::TruncateToPow2(hPos.get_y(), -16);
                    probes[i].hitY = truncHitY;
                    if (recordedCount >= 1) {
                        if (hNorm.get_y() <= CollisionParamAt<f32>(0x84)) {
                            groundHit = true;
                            continue;
                        }
                        if (normals[0].get_y() <= CollisionParamAt<f32>(0x84)) {
                            recordedCount = 0;
                            bestGroundPart = 0;
                            maxGroundY = -65536.0f;
                        }
                    }
                    normals[recordedCount] = hNorm;
                    math::Vec3 rel(camOff.get_x(), hPos.get_y() - baseSegTop.get_y(), camOff.get_z());
                    if (maxGroundY < truncHitY) {
                        prevProbeRel = bestProbeRel;
                        bestProbeRel = rel;
                        secondMaxGroundY = maxGroundY;
                        maxGroundY = truncHitY;
                        const CollisionResult& last =
                            *reinterpret_cast<const CollisionResult*>(g_CollisionScene->m_Scene->m_LastResult);
                        s16 mat = static_cast<s16>(last.m_Hit.m_Material);
                        bestGroundPart = (mat < 0) ? -1 : static_cast<s32>(last.m_Hit.m_Material);
                        bestGroundMat = static_cast<u8>(last.m_Hit.m_Word28);
                        bestGroundFlag = last.m_Hit.m_Attribute;
                    } else {
                        if (secondMaxGroundY < truncHitY) {
                            secondMaxGroundY = truncHitY;
                        }
                        prevProbeRel = rel;
                    }
                    recordedCount++;
                    groundHit = true;
                }

                math::Vec3 groundNormal(0.0f, 1.0f, 0.0f);
                if (recordedCount == 1) {
                    groundNormal = normals[0];
                    goto apply_ground_hit;
                } else if (recordedCount == 2) {
                    groundNormal = normals[0] + normals[1];
                    SafeNormalize(groundNormal, math::Vec3(0.0f, 1.0f, 0.0f));
                } else if (recordedCount == 3) {
                    groundNormal = normals[1] + normals[2];
                    SafeNormalize(groundNormal, math::Vec3(0.0f, 1.0f, 0.0f));
                } else if (recordedCount <= 1) {
                    groundHit = false;
                    if (maxGroundY <= -65536.0f) {
                        maxGroundY = curPos.get_y();
                    }
                    goto after_ground_hit;
                }
                {
                    math::Vec3 slopeDiffVec = bestProbeRel - prevProbeRel;
                    f32 slopeLenSq;
                    slopeDiffVec._v = nn::util::neon::VectorNormalize(&slopeLenSq, slopeDiffVec._v);
                    if (slopeLenSq == 0.0f) {
                        slopeDiffVec.set_x(1.0f);
                    }
                    f32 slopeAbsX = std::fabs(slopeDiffVec.get_x());
                    f32 slopeDiff = std::fabs(slopeAbsX - groundNormal.get_y());
                    if (slopeDiff < CollisionParamAt<f32>(0x160)) {
                        if (isKoops) {
                            isKoops = true;
                            goto apply_ground_hit;
                        }
                    } else if (isKoops || (maxGroundY - secondMaxGroundY) >= probeOffsetY * 0.5f) {
                        goto apply_ground_hit;
                    }
                    if (!chr->m_UseFootNormal && (flag6 || isKpa || movedXZ)) {
                        isKoops = false;
                    } else {
                        isKoops = false;
                        maxGroundY = (secondMaxGroundY + maxGroundY) * 0.5f;
                    }
                }
            apply_ground_hit:
                {
                    if (maxGroundY <= -65536.0f) {
                        maxGroundY = curPos.get_y();
                    }
                    if (bestGroundPart >= 0) {
                        chr->setGroundPart(static_cast<u32>(bestGroundPart));
                    }
                    chr->m_HitFootMaterials[1] = bestGroundMat;
                    chr->m_HitFootMaterials[0] = bestGroundMat;
                    chr->m_HitFootFlag = bestGroundFlag;
                    chr->m_FootNormal = groundNormal;

                    collision::walker::HitContactData contact;
                    std::memcpy(&contact, g_CollisionScene->m_Scene->m_LastResult + 0x20, 0x18);
                    std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
                    tree->searchAndEntryMeshHit(chr, contact, static_cast<collision::hit::HitPlace>(0), *results);
                }
            after_ground_hit:;
            } else {
                groundHit = false;
                maxGroundY = curPos.get_y();
            }

            curPos.set_y(maxGroundY);
        }
    }

    // Section E: Water surface + Head ceiling + Final writeback
    math::Vec3 topPos(curPos.get_x(), curPos.get_y() + chrHeight, curPos.get_z());
    math::Vec3 botPos = (curPos.get_y() < chr->m_SetPos.get_y()) ? curPos : chr->m_SetPos;
    {
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        CFaceHitQuery query;
        query.m_Info.m_Mesh = -2;
        if (flag9) {
            HitSegmentMeshes(topPos, botPos, &query, tree->m_MeshData->m_Tree.get(),
                             tree->m_MeshData->m_Scene.get(), false, mask & ~0x80000000ULL, 0x80000000ULL, nullptr,
                             nullptr);
            if (query.m_Info.m_Mesh >= -1) {
                f32 depth = vgetq_lane_f32(query.m_Pos._v, 1) - curPos.get_y();
                math::Vec3 move(0.0f, 0.0f, 0.0f);
                if (query.m_Info.m_Mesh != -1) {
                    CCollisionScene* scene = tree->m_MeshData->m_Scene.get();
                    CMeshWiiU* mesh = scene->GetMesh(query.m_Info.m_Mesh);
                    if (const math::Mtx43* motion = static_cast<const math::Mtx43*>(mesh->GetWork())) {
                        move = scene->GetMesh(query.m_Info.m_Mesh)->m_Matrix.Transform(motion->get_axis_w());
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
                    chr->m_SurfaceMaterial = static_cast<u8>(query.m_Info.m_PartWord);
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

    if (!groundHit && checkUpper) {
        f32 scale = checkLower ? 0.5f : 0.05f;
        f32 upDist = ((hitCheckFlags & 0x300000u) != 0 || isKoops) ? scale * chrHeight : chrHeight;
        math::Vec3 upStart = curPos;
        upStart.set_y(prevPos.get_y() + upDist);
        math::Vec3 upEnd = curPos;
        upEnd.set_y(curPos.get_y() + chrHeight);
        if (upStart.get_y() < upEnd.get_y()) {
            math::Vec3 hitPos;
            if (CheckCeilingSegment(upStart, upEnd, &hitPos, &wallMask)) {
                curPos.set_y(math::TruncateToPow2(hitPos.get_y(), -16) - chrHeight);
                chr->m_HitResultFlags |= 0x80000u;
                hitCeiling = true;
            }
        }
    }

    if (hitWall || groundHit || hitWall2 || hitCeiling) {
        math::Vec3 finalPos = curPos - hitOffset + footOffset;
        if (isKoops) {
            finalPos.set_y(std::max(finalPos.get_y(), koopsFloorY));
        }
        chr->m_Position = finalPos;
        if (groundHit) {
            chr->m_DrawFlags |= 0x80;
        }
        if (hitWall) {
            chr->m_DrawFlags |= 0x100;
        }
        if (hitCeiling) {
            chr->m_DrawFlags |= 0x200;
        }
    }
    if (!checkLower) {
        chr->m_DrawFlags |= 0x80;
    }
    chr->m_HitMapSideMaterial = hitWallMat;
    chr->m_HitMapFlag = hitWallFlag;
    UpdateGroundFlags(chr, groundHit);
    chr->m_HitMapSidePos = math::Vec3(wallHitPos.get_x(), curPos.get_y() + chrHeight * 0.5f, wallHitPos.get_z());
    chr->m_HitMapSideNormal = wallNormal;
}

// The face check of the field's map along start-end with `filter`; `pos` and `normal` get the
// hit (zero when there is none), and the map keeps the whole result.
// 0x7100217bf0
// FAKE: noinline: main calls it at every site; ours, smaller by the result copy (main copies the
// CollisionResult member by member), is inlined at five of them.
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
            reinterpret_cast<const u64*>(&work), reinterpret_cast<const void*>(filter), *mask, 0);
        if (found) {
            CollisionResult* last = reinterpret_cast<CollisionResult*>(g_CollisionScene->m_Scene->m_LastResult);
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

// 0x7100218f7c
// FAKE: noinline until EntryPlayerAreaHit (18 calls in main) is written whole.
__attribute__((noinline)) static void EntryAreaHit(void* context, s32 type, const std::string& name) {
    void** args = static_cast<void**>(context);
    collision::hit::ResultAreaHit area;
    area.m_Name = name;
    area.m_Type = 3;
    wld::chr::Chr* chr = static_cast<wld::chr::Chr*>(args[1]);
    collision::hit::HitContact contact;
    contact.m_Self = reinterpret_cast<collision::object::ObjRoot*>(chr->m_HitShape)->FindShape(".");
    contact.m_Group = type;
    contact.m_Result = std::unique_ptr<util::DynamicTuple::DynamicTupleBase>(
        new util::DynamicTuple::DynamicTupleCore<collision::hit::ResultAreaHit>(area));
    static_cast<collision::hit::HitInfoList*>(args[0])->entry(contact);
    if (wld::fld::player::g_Manager->m_Param->isActionBalloon(contact.getName().c_str())) {
        contact.m_Group = 0xd;
        static_cast<collision::hit::HitInfoList*>(args[0])->entry(contact);
    }
}

// 0x7100217e40
// Draft (unbuilt): the area hits of the player (CollisionStep::run calls it for "mario" with the
// map's scene). Each probe point finds the map's shapes there (FindShapesAt, at most 8) and
// enters their names as area hits of a type, then tests the field map's shape objects of kind
// 0x200 against the same point (collision::hit::HitShapeObj) and enters those too.
// TODO: what the map's tree (third argument) is used for.
void EntryPlayerAreaHit(wld::chr::Chr* chr, CCollisionScene* scene, CTreeWiiU*) {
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
    bool barabara = inKind9 && chr->m_Jump.data != nullptr && strcmp(chr->m_Jump.data->name, "mario_jumpbarabara") == 0;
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

// a x b with w cleared (`mov v.s[3], wzr` after the fmls).
static inline math::Vec3 Cross(const math::Vec3& a, const math::Vec3& b) {
    return math::Vec3(vsetq_lane_f32(0.0f, nn::util::neon::VectorCross(a._v, b._v), 3));
}

// 0x710021b670
bool IntersectSegmentTriangle(const nn::util::Vector3fType* p, const nn::util::Vector3fType* q,
                              const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                              const nn::util::Vector3fType* c, f32* t) {
    // The edges are taken before the segment test (main loads b, then a, then c here and keeps
    // them across the call); after it the corners are read again through the pointers.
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

// 0x710021ba60
bool IntersectSegmentTriangle(const nn::util::Vector3fType* p, const nn::util::Vector3fType* q,
                              const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                              const nn::util::Vector3fType* c, const nn::util::Vector3fType* normal, f32* t) {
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

// The point `t` along the ray from `p` in `dir`, written lane by lane.
static inline void SetRayPoint(nn::util::Vector3fType* hit, const nn::util::Vector3fType* p,
                               const nn::util::Vector3fType* dir, f32 t) {
    math::Vec3* out = static_cast<math::Vec3*>(hit);
    out->set_x(p->_v[0] + dir->_v[0] * t);
    out->set_y(p->_v[1] + t * dir->_v[1]);
    out->set_z(p->_v[2] + t * dir->_v[2]);
}

// 0x710021b7e0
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

// 0x710021bbd0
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

// 0x710021bc50
// Shape taken from main: b and c are read inside both arms (main loads them per arm, no hoist), v0/v1
// are scalar lanes per arm (main extracts their y/z before the join) while v2 stays a vector, the
// box extent is read as one q load with lanes taken at their uses, the x/y/z min/max go through
// lambdas so both selects stay ahead of the test (main's fccmp), and each axis test computes min and
// max before its branch (main's one fcmp feeding both fcsels). Left: main splits the first edge-0
// axis test into two branches where ours makes an fccmp, plus register allocation.
bool TestAABBTriangle(const nn::util::Vector3fType* center, const f32* extent, const nn::util::Vector3fType* a,
                      const nn::util::Vector3fType* b, const nn::util::Vector3fType* c, f32* depth, f32* axis) {
    f32 v1x, v1y, v1z;
    float32x4_t va = a->_v;
    f32 v0x, v0y, v0z;
    float32x4_t v2;
    if (extent != nullptr) {
        float32x4_t boxCenter = reinterpret_cast<const nn::util::Vector3fType*>(extent)->_v;
        float32x4_t d0 = vsubq_f32(va, boxCenter);
        float32x4_t d1 = vsubq_f32(b->_v, boxCenter);
        v0x = vgetq_lane_f32(d0, 0);
        v0y = vgetq_lane_f32(d0, 1);
        v0z = vgetq_lane_f32(d0, 2);
        v1x = vgetq_lane_f32(d1, 0);
        v1y = vgetq_lane_f32(d1, 1);
        v1z = vgetq_lane_f32(d1, 2);
        v2 = vsubq_f32(c->_v, boxCenter);
    } else {
        float32x4_t vb = b->_v;
        v0x = vgetq_lane_f32(va, 0);
        v0y = vgetq_lane_f32(va, 1);
        v2 = c->_v;
        v0z = vgetq_lane_f32(va, 2);
        v1x = vgetq_lane_f32(vb, 0);
        v1y = vgetq_lane_f32(vb, 1);
        v1z = vgetq_lane_f32(vb, 2);
    }
    float32x4_t vb = b->_v;
    float32x4_t vc = c->_v;

    float32x4_t e = center->_v;

    auto min2 = [](f32 x, f32 y) { return x < y ? x : y; };
    auto max2 = [](f32 x, f32 y) { return x < y ? y : x; };
    auto lt = [](f32 x, f32 y) { return x < y ? x : y; };
    auto gt = [](f32 x, f32 y) { return x > y ? x : y; };

    {
        f32 lo = lt(vgetq_lane_f32(v2, 0), lt(v1x, v0x));
        f32 hi = gt(vgetq_lane_f32(v2, 0), gt(v1x, v0x));
        if (lo > vgetq_lane_f32(e, 0) || hi < -vgetq_lane_f32(e, 0)) {
            return false;
        }
    }
    {
        f32 lo = lt(vgetq_lane_f32(v2, 1), lt(v1y, v0y));
        f32 hi = gt(vgetq_lane_f32(v2, 1), gt(v1y, v0y));
        if (lo > vgetq_lane_f32(e, 1)) {
            return false;
        }
        if (hi < -vgetq_lane_f32(e, 1)) {
            return false;
        }
    }
    {
        f32 lo = lt(vgetq_lane_f32(v2, 2), lt(v1z, v0z));
        f32 hi = gt(vgetq_lane_f32(v2, 2), gt(v1z, v0z));
        if (lo > vgetq_lane_f32(e, 2) || hi < -vgetq_lane_f32(e, 2)) {
            return false;
        }
    }

    // Edge f0 = vb - va
    {
        float32x4_t f0 = vsubq_f32(vb, va);
        f32 f0y = vgetq_lane_f32(vb, 1) - vgetq_lane_f32(va, 1);
        f32 f0z = vgetq_lane_f32(vb, 2) - vgetq_lane_f32(va, 2);
        f32 fey = std::fabs(f0y);
        f32 fez = std::fabs(f0z);
        f32 f0x = vgetq_lane_f32(f0, 0);
        {
            f32 p0 = f0z * v0y - f0y * v0z;
            f32 p2 = vgetq_lane_f32(v2, 1) * f0z - f0y * vgetq_lane_f32(v2, 2);
            f32 r = fey * vgetq_lane_f32(e, 2) + fez * vgetq_lane_f32(e, 1);
            f32 mn = min2(p0, p2);
            f32 mx = max2(p0, p2);
            if (mn > r || mx < -r) {
                return false;
            }
        }
        f32 fex = std::fabs(f0x);
        {
            f32 p0 = f0x * v0z - f0z * v0x;
            f32 p2 = f0x * vgetq_lane_f32(v2, 2) - vgetq_lane_f32(v2, 0) * f0z;
            f32 r = fex * vgetq_lane_f32(e, 2) + fez * vgetq_lane_f32(e, 0);
            f32 mn = min2(p0, p2);
            f32 mx = max2(p0, p2);
            if (mn > r || mx < -r) {
                return false;
            }
        }
        {
            f32 p0 = f0y * v1x - f0x * v1y;
            f32 p2 = vgetq_lane_f32(v2, 0) * f0y - vgetq_lane_f32(v2, 1) * f0x;
            f32 r = fex * vgetq_lane_f32(e, 1) + fey * vgetq_lane_f32(e, 0);
            f32 mn = min2(p0, p2);
            f32 mx = max2(p0, p2);
            if (mn > r || mx < -r) {
                return false;
            }
        }
    }

    // Edge f1 = vc - vb
    {
        float32x4_t f1 = vsubq_f32(vc, vb);
        f32 f1y = vgetq_lane_f32(vc, 1) - vgetq_lane_f32(vb, 1);
        f32 f1z = vgetq_lane_f32(vc, 2) - vgetq_lane_f32(vb, 2);
        f32 fey = std::fabs(f1y);
        f32 fez = std::fabs(f1z);
        f32 f1x = vgetq_lane_f32(f1, 0);
        {
            f32 p2 = vgetq_lane_f32(v2, 1) * f1z - f1y * vgetq_lane_f32(v2, 2);
            f32 r = fez * vgetq_lane_f32(e, 1) + fey * vgetq_lane_f32(e, 2);
            f32 mn = min2(f1z * v0y - f1y * v0z, p2);
            f32 mx = max2(f1z * v0y - f1y * v0z, p2);
            if (mn > r || mx < -r) {
                return false;
            }
        }
        f32 fex = std::fabs(f1x);
        {
            f32 p0 = f1x * v0z - f1z * v0x;
            f32 p2 = f1x * vgetq_lane_f32(v2, 2) - vgetq_lane_f32(v2, 0) * f1z;
            f32 r = fez * vgetq_lane_f32(e, 0) + fex * vgetq_lane_f32(e, 2);
            f32 mn = min2(p0, p2);
            f32 mx = max2(p0, p2);
            if (mn > r || mx < -r) {
                return false;
            }
        }
        {
            f32 p0 = f1y * v0x - f1x * v0y;
            f32 p1 = f1y * v1x - f1x * v1y;
            f32 r = fey * vgetq_lane_f32(e, 0) + fex * vgetq_lane_f32(e, 1);
            f32 mn = min2(p0, p1);
            f32 mx = max2(p0, p1);
            if (mn > r || mx < -r) {
                return false;
            }
        }
    }

    // Edge f2 = va - vc
    {
        float32x4_t f2 = vsubq_f32(va, vc);
        f32 f2y = vgetq_lane_f32(va, 1) - vgetq_lane_f32(vc, 1);
        f32 f2z = vgetq_lane_f32(va, 2) - vgetq_lane_f32(vc, 2);
        f32 fey = std::fabs(f2y);
        f32 fez = std::fabs(f2z);
        f32 f2x = vgetq_lane_f32(f2, 0);
        {
            f32 p0 = f2z * v0y - f2y * v0z;
            f32 p1 = f2z * v1y - f2y * v1z;
            f32 r = fez * vgetq_lane_f32(e, 1) + fey * vgetq_lane_f32(e, 2);
            f32 mn = min2(p0, p1);
            f32 mx = max2(p0, p1);
            if (mn > r || mx < -r) {
                return false;
            }
        }
        f32 fex = std::fabs(f2x);
        {
            f32 p0 = f2x * v0z - f2z * v0x;
            f32 p1 = f2x * v1z - f2z * v1x;
            f32 r = fez * vgetq_lane_f32(e, 0) + fex * vgetq_lane_f32(e, 2);
            f32 mn = min2(p0, p1);
            f32 mx = max2(p0, p1);
            if (mn > r || mx < -r) {
                return false;
            }
        }
        {
            f32 p1 = f2y * v1x - f2x * v1y;
            f32 p2 = vgetq_lane_f32(v2, 0) * f2y - f2x * vgetq_lane_f32(v2, 1);
            f32 r = fey * vgetq_lane_f32(e, 0) + fex * vgetq_lane_f32(e, 1);
            f32 mn = min2(p1, p2);
            f32 mx = max2(p1, p2);
            if (mn > r || mx < -r) {
                return false;
            }
        }
    }

    const nn::util::Vector3fType* normal = reinterpret_cast<const nn::util::Vector3fType*>(depth);
    f32 d = vget_lane_f32(nn::util::neon::VectorDot(va, normal->_v), 0);
    return TestAABBPlane(d, center, reinterpret_cast<const nn::util::Vector3fType*>(extent), normal, axis);
}

// `v` projected onto `onto`; `v` itself when `onto` is zero. Writing through `out` keeps each
// branch's Vec3::operator= on the caller's zeroed vector until the branches meet, so the zero case
// builds x and y on zero lanes and the z and w stores are shared after the merge, as main has it.
static void ProjectOnto(math::Vec3& out, const math::Vec3& v, const math::Vec3& onto) {
    f32 ontoLenSq = onto.Dot(onto);
    if (ontoLenSq == 0.0f) {
        out = v;
    } else {
        out = onto * (v.Dot(onto) / ontoLenSq);
    }
}

// 0x710021a6ec
bool HitSphereTriangle(f32 radius, CapsuleTriangleHit* hit, const nn::util::Vector3fType* velocity,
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

    math::Vec3 startV = Load(velocity);
    math::Vec3 target = startV - dir * radius;
    nn::util::Vector3fType start = *velocity;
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
    math::Vec3 vel = Load(velocity);
    math::Vec3 da = va - vel;
    math::Vec3 db = vb - vel;
    math::Vec3 dc = vc - vel;
    math::Vec3 bc = Load(c) - Load(b);
    // Each crossing point starts from a fresh read of its corner (main reloads b and c after the
    // stores of the edge before); the third is taken back from c along ac.

    f32 rSq = radius * radius;
    bool found = false;

    if (da.get_y() * db.get_y() <= 0.0f) {
        math::Vec3 p = Load(a) + ab * (da.get_y() / (da.get_y() - db.get_y()));
        math::Vec3 d = p - Load(velocity);
        f32 dSq = d.Dot(d);
        if (dSq < rSq) {
            rSq = dSq;
            p._v = vsetq_lane_f32(0.0f, p._v, 3);
            hit->m_Hit = true;
            hit->m_Pos._v = p._v;
            found = true;
        }
    }
    // FAKE: see docs/FAKES.md (HitSphereTriangle).
    FAKE_BARRIER();
    if (db.get_y() * dc.get_y() <= 0.0f) {
        math::Vec3 p = bc * (db.get_y() / (db.get_y() - dc.get_y())) + Load(b);
        math::Vec3 d = p - Load(velocity);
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
        math::Vec3 d = p - Load(velocity);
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

// 0x710021aa80
// FAKE: noinline keeps HitSphereTriangle from inlining it as in main.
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

// 0x710021ac14
bool HitCapsuleTriangle(f32 radius, f32 height, CapsuleTriangleHit* hit, const nn::util::Vector3fType* velocity,
                        const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                        const nn::util::Vector3fType* c, const nn::util::Vector3fType* normal,
                        const nn::util::Vector3fType* up) {
    if (height == 0.0f) {
        return HitSphereTriangle(radius, hit, velocity, a, b, c, normal, up);
    }

    hit->m_Hit = false;
    hit->m_Time = 0.0f;

    const math::Vec3& p = *reinterpret_cast<const math::Vec3*>(velocity);
    f32 baseY = p.get_y();
    math::Vec3 va = Load(a);
    const math::Vec3* pb = reinterpret_cast<const math::Vec3*>(b);
    const math::Vec3* pc = reinterpret_cast<const math::Vec3*>(c);

    if (va.get_y() < baseY && pb->get_y() < baseY && pc->get_y() < baseY) {
        return false;
    }
    f32 topY = baseY + height;
    if (va.get_y() > topY && pb->get_y() > topY && pc->get_y() > topY) {
        return false;
    }

    math::Vec3 n = Load(normal);
    math::Vec3 diff = p - va;
    if (n.Dot(diff) <= 0.0f) {
        diff.set_y(diff.get_y() + height);
        if (n.Dot(diff) <= 0.0f) {
            return false;
        }
    }
    nn::util::Vector3fType topPos = *velocity;
    bool flatX = n.get_x() == 0.0f;
    bool flatZ = n.get_z() == 0.0f;
    reinterpret_cast<f32*>(&topPos)[1] += height;
    if (n.get_y() != 0.0f) {
        f32 t = 0.0f;
        if (IntersectSegmentTriangleTwoSided(velocity, &topPos, a, b, c, &t)) {
            const math::Vec3* vel = reinterpret_cast<const math::Vec3*>(velocity);
            math::Vec3* pos = reinterpret_cast<math::Vec3*>(&hit->m_Pos);
            pos->set_x(vel->get_x());
            pos->set_y(vel->get_y());
            pos->set_z(vel->get_z());
            pos->set_y(pos->get_y() + t * height);
            hit->m_Time = 0.0f;
            hit->m_Hit = true;
            hit->m_Push._v = math::Vec3::Zero()._v;
            return true;
        }
    }

    if (!hit->m_Hit) {
    f32 minDistSq = radius * radius;
    bool noEdgeHit = true;
    const nn::util::Vector3fType* verts[4] = {a, b, c, a};
    for (s32 i = 0; i < 3; i++) {
        math::Vec3 v0 = Load(verts[i]);
        math::Vec3 v1 = Load(verts[i + 1]);
        math::Vec3 s0 = v0;
        math::Vec3 s1 = v1;

        if (baseY <= v0.get_y()) {
            if (topY < v0.get_y() && topY < v1.get_y()) {
                continue;
            }
            if (v1.get_y() < baseY) {
                f32 t = std::fabs((v1.get_y() - baseY) / (v1.get_y() - v0.get_y()));
                s1 = v1 - (v1 - v0) * t;
            }
        } else if (baseY <= v1.get_y()) {
            if (topY < v0.get_y() && topY < v1.get_y()) {
                continue;
            }
            f32 t = std::fabs((v0.get_y() - baseY) / (v1.get_y() - v0.get_y()));
            s0 = v0 + (v1 - v0) * t;
        } else {
            continue;
        }

        f32 dy = v1.get_y() - v0.get_y();
        if (v0.get_y() <= topY) {
            if (topY < v1.get_y()) {
                f32 t = std::fabs((v1.get_y() - topY) / dy);
                s1 -= (v1 - v0) * t;
            }
        } else {
            f32 t = std::fabs((v0.get_y() - topY) / dy);
            s0 += (v1 - v0) * t;
        }

        f32 d0Sq = (s0.get_x() - p.get_x()) * (s0.get_x() - p.get_x()) +
                   (s0.get_z() - p.get_z()) * (s0.get_z() - p.get_z());
        f32 dx = s1.get_x() - s0.get_x();
        f32 dz = s1.get_z() - s0.get_z();
        f32 edgeDistSq = d0Sq;
        math::Vec3 best = s0;

        if (dx != 0.0f || dz != 0.0f) {
            math::Vec3 toP(p.get_x() - s0.get_x(), 0.0f, p.get_z() - s0.get_z());
            f32 lenSq = dx * dx + dz * dz;
            math::Vec3 proj(0.0f, 0.0f, 0.0f);
            if (lenSq == 0.0f) {
                proj = toP;
            } else {
                f32 scale = (dx * toP.get_x() + dz * toP.get_z()) / lenSq;
                proj = math::Vec3(dx * scale, 0.0f, dz * scale);
            }
            f32 d1Sq = (s1.get_x() - p.get_x()) * (s1.get_x() - p.get_x()) +
                       (s1.get_z() - p.get_z()) * (s1.get_z() - p.get_z());
            if (d0Sq <= d1Sq) {
                edgeDistSq = d0Sq;
                best = s0;
            } else {
                edgeDistSq = d1Sq;
                best = s1;
            }
            bool betweenX = (dx >= 0.0f) ? (0.0f < proj.get_x() && proj.get_x() < dx)
                                         : (dx < proj.get_x() && proj.get_x() < 0.0f);
            bool betweenZ = (dz >= 0.0f) ? (0.0f < proj.get_z() && proj.get_z() < dz)
                                         : (dz < proj.get_z() && proj.get_z() < 0.0f);
            if (betweenX || betweenZ) {
                f32 projDistSq = (proj - toP).LengthSquared();
                if (projDistSq < edgeDistSq) {
                    edgeDistSq = projDistSq;
                    f32 ratio = (std::fabs(dz) <= std::fabs(dx)) ? (proj.get_x() / dx) : (proj.get_z() / dz);
                    f32 t = std::fmin(std::fmax(std::fabs(ratio), 0.0f), 1.0f);
                    best = s0 + (s1 - s0) * t;
                }
            }
        }

        if (edgeDistSq <= minDistSq) {
            minDistSq = edgeDistSq;
            hit->m_Hit = true;
            noEdgeHit = false;
            hit->m_Pos._v = best._v;
            math::Vec3 diff = (best - p).XZ();
            math::Vec3 dir = diff;
            dir.Normalize();
            hit->m_Push._v = (diff - dir * radius)._v;
        }
    }

    if (!noEdgeHit) {
        hit->m_Time = std::sqrt(minDistSq) / radius;
    }
    }

    if (!(flatX && flatZ)) {
        math::Vec3 nXZ = Load(normal).XZ();
        const math::Vec3& zero = math::Vec3::Zero();
        if (nXZ.LengthSquared() == 0.0f) {
            nXZ = zero;
        } else {
            nXZ.Normalize();
        }
        math::Vec3 p1 = p - nXZ * radius;
        nn::util::Vector3fType q0;
        q0._v = p1._v;
        f32 t = 0.0f;
        if (IntersectSegmentTriangle(velocity, &q0, a, b, c, &t) && (!hit->m_Hit || t < hit->m_Time)) {
            hit->m_Time = t;
            hit->m_Hit = true;
            math::Vec3 pos = p + (p1 - p) * t;
            hit->m_Pos._v = pos._v;
            math::Vec3 diff = (pos - p).XZ();
            math::Vec3 dir = diff;
            dir.Normalize();
            hit->m_Push._v = (diff - dir * radius)._v;
        }

        math::Vec3 p1Top = p1 + math::Vec3(0.0f, height, 0.0f);
        nn::util::Vector3fType q1;
        q1._v = p1Top._v;
        if (IntersectSegmentTriangle(&topPos, &q1, a, b, c, &t) && (!hit->m_Hit || t < hit->m_Time)) {
            hit->m_Time = t;
            hit->m_Hit = true;
            math::Vec3 pTop = Load(&topPos);
            math::Vec3 pos = pTop + (p1Top - pTop) * t;
            hit->m_Pos._v = pos._v;
            math::Vec3 diff = (pos - p).XZ();
            math::Vec3 dir = diff;
            dir.Normalize();
            hit->m_Push._v = (diff - dir * radius)._v;
        }
    }

    return hit->m_Hit;
}
