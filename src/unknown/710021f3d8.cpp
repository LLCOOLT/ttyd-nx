// The segment tests of a map's octree (collision::hit::CheckCTree) against its mesh data's scene
// (0x710021f3d8-0x710021f864).

#include <cstring>
#include <memory>
#include <string>

#include "collision/hit/check_c_tree.h"
#include "global/c_collision_scene.h"
#include "math/vector.h"
#include "mem/manager.h"
#include "script/game.h"

namespace wld {
namespace chr {

struct HitFaceCollect {
    math::Vec3 m_Start;
    math::Vec3 m_End;
    math::Vec3 m_Start2;
    math::Vec3 m_End2;
    u64 m_Unk40[4] = {};
    CTreeWiiU* m_Tree;
    CCollisionSceneWiiU* m_Scene;
    u64 m_Unk70[2] = {};
    u64 m_Mask;
    u64 m_Unk88 = 0;
    u8 m_Unk90[8] = {};
    u32 m_Found = 0;
    u32 m_Unk9c = 0;
};

struct HitFaceBounds {
    u8 m_Data[0x44] = {};
    u8 m_Pad[0x60 - 0x44];
};

void CollectSceneFaces(HitFaceCollect* collect, CFaceList* faces, HitFaceBounds* bounds);
void CollectModelFaces(HitFaceCollect* collect, CFaceList* faces, HitFaceBounds* bounds);

}  // namespace chr
}  // namespace wld

// 0x710021f3d8
bool collision::hit::CheckCTree::checkSegmentScene(const CollisionSegment& segment, CollisionResult* result,
                                                   const u64* filter, const void* ignore, u64 mask,
                                                   u64 exclude) const {
    CCollisionScene* scene = m_MeshData->m_Scene.get();
    SegmentHit hit;
    bool found;
    if (*filter == 0) {
        found = HitSegmentMeshes(segment.m_Start, segment.m_End, reinterpret_cast<CFaceHitQuery*>(&hit),
                                 m_MeshData->m_Tree.get(), m_MeshData->m_Scene.get(), false, mask, exclude, nullptr,
                                 reinterpret_cast<FaceFilter>(const_cast<void*>(ignore)));
    } else {
        CFaceList faces;
        std::memcpy(&faces, reinterpret_cast<const void*>(*filter), 12);
        found = HitSegmentFaceList(segment.m_Start, segment.m_End, reinterpret_cast<CFaceHitQuery*>(&hit),
                                   &faces, false, mask, reinterpret_cast<FaceFilter>(const_cast<void*>(ignore)),
                                   exclude);
    }
    if (!found || !(hit.m_Distance < result->m_Distance)) {
        return false;
    }
    f32 distance = (hit.m_Pos - segment.m_Start).Length();

    CMeshT* sceneMesh = &scene->m_Mesh;
    const char* object = sceneMesh->GetName();
    const char* shape;
    if (hit.m_Mesh == -1) {
        shape = m_MeshData->m_Scene.get()->GetFacePartName(hit.m_Face);
    } else if (hit.m_Mesh < -1) {
        shape = nullptr;
    } else {
        shape = m_MeshData->m_Scene.get()->GetMesh(hit.m_Mesh)->GetName();
    }
    if (hit.m_Mesh >= 0) {
        CMeshWiiU* mesh = m_MeshData->m_Scene.get()->GetMesh(hit.m_Mesh);
        object = reinterpret_cast<const std::string*>(reinterpret_cast<const u8*>(mesh) + 0x1b0)->c_str();
    }
    result->m_Shape = shape;
    result->m_Object = object;
    result->m_Distance = distance;
    std::memcpy(&result->m_Hit.m_Attribute, &hit, sizeof(CFaceHitQuery::FaceInfo));
    result->m_Hit.m_HitDistance = hit.m_Distance;
    result->m_Hit.m_Normal = hit.m_Normal;
    result->m_Hit.m_Pos = hit.m_Pos;
    result->m_Hit.m_Contact = hit.m_Contact;
    return true;
}

// 0x710021f664
std::unique_ptr<FaceHitList, FaceHitListDeleter> collision::hit::CheckCTree::collectFaces(const math::Vec3& start,
                                                                                         const math::Vec3& end,
                                                                                         u64 mask, u32 max) const {
    FaceHitList* list = new FaceHitList;
    list->m_Max = max;
    list->m_Found = 0;
    CFaceHitQuery::Face* faces = new CFaceHitQuery::Face[static_cast<s32>(max)];
    for (u32 i = 0; i < max; i++) {
        faces[i] = CFaceHitQuery::Face();
    }
    list->m_Buffer = faces;
    list->m_Faces = faces;
    list->m_FaceCount = max;

    CFaceList faceList;
    faceList.m_Faces = faces;
    faceList.m_Count = max;

    wld::chr::HitFaceCollect collect;
    collect.m_Start = start;
    collect.m_End = end;
    collect.m_Start2 = start;
    collect.m_End2 = end;
    collect.m_Tree = m_MeshData->m_Tree.get();
    collect.m_Scene = m_MeshData->m_Scene.get();
    collect.m_Mask = mask;

    wld::chr::HitFaceBounds bounds;
    wld::chr::CollectSceneFaces(&collect, &faceList, &bounds);
    wld::chr::CollectModelFaces(&collect, &faceList, &bounds);

    u32 found = collect.m_Found;
    if (found < max) {
        // The face after the last one ends the list.
        faces[found].m_Info.m_Mesh = -2;
        faces[found].m_Normal._v = vsetq_lane_f32(2.0f, faces[found].m_Normal._v, 0);
        found = collect.m_Found;
    }
    list->m_Found = found;
    if (found == 0) {
        list->m_Buffer = nullptr;
        delete[] faces;
        delete list;
        return std::unique_ptr<FaceHitList, FaceHitListDeleter>();
    }
    list->m_Faces = faces;
    list->m_FaceCount = static_cast<s32>(found) < static_cast<s32>(max) ? found : max;
    return std::unique_ptr<FaceHitList, FaceHitListDeleter>(list);
}
