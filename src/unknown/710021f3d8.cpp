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

// FAKE: second definitions of wld/chr/hit_obj_walk.h's HitFaceCollect and HitFaceBounds.
// collectFaces clears and fills the members itself, in an order the class's constructor and member
// initialisers don't give, so this copy has none. The functions below take the class by name.
struct HitFaceCollect {
    HitFaceCollect() {}

    void setMesh(CTreeWiiU* tree, CCollisionSceneWiiU* scene) {
        m_Tree = tree;
        m_Scene = scene;
    }

    union {
        math::Vec3 m_Start;
    };
    union {
        math::Vec3 m_End;
    };
    union {
        math::Vec3 m_Start2;
    };
    union {
        math::Vec3 m_End2;
    };
    u64 m_Unk40[4];
    CTreeWiiU* m_Tree;
    CCollisionSceneWiiU* m_Scene;
    u64 m_Unk70[2];
    u64 m_Mask;
    u64 m_Unk88;
    bool m_UseBounds;  // 0x90
    bool m_Unk91;
    bool m_Unk92;
    bool m_NoBoxTest;  // 0x93
    bool m_SlopeTest;  // 0x94
    u8 pad_95[0x98 - 0x95];
    u32 m_Found;
    u32 m_Unk9c;
};

// wld/chr/hit_obj_walk.h's HitFaceBounds (four Vec3s and four flags, 0x50 bytes).
struct alignas(16) HitFaceBounds {
    u8 m_Data[0x44];
    u8 m_Pad[0x50 - 0x44];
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
    CMeshT* sceneMesh = &scene->m_Mesh;
    const math::Vec3& end = segment.m_End;
    CFaceList faces;
    SegmentHit hit;
    bool found;
    if (*filter == 0) {
        found = HitSegmentMeshes(&segment.m_Start, &end, reinterpret_cast<CFaceHitQuery*>(&hit),
                                 m_MeshData->m_Tree.get(), m_MeshData->m_Scene.get(), false, mask, exclude, nullptr,
                                 reinterpret_cast<FaceFilter>(const_cast<void*>(ignore)));
    } else {
        const CFaceList* src = reinterpret_cast<const CFaceList*>(*filter);
        faces.m_Faces = src->m_Faces;
        faces.m_Count = src->m_Count;
        found = HitSegmentFaceList(segment.m_Start, end, reinterpret_cast<CFaceHitQuery*>(&hit),
                                   &faces, false, mask, reinterpret_cast<FaceFilter>(const_cast<void*>(ignore)),
                                   exclude);
    }
    if (!found || !(hit.m_Distance < result->m_Distance)) {
        return false;
    }
    f32 distance = (hit.m_Pos - segment.m_Start).Length();

    const char* object = sceneMesh->GetName();
    const char* shape;
    CCollisionSceneWiiU* meshes = m_MeshData->m_Scene.get();
    if (static_cast<u16>(hit.m_Mesh) == 0xffff) {
        shape = meshes->GetFacePartName(hit.m_Face);
    } else if (hit.m_Mesh < 0) {
        shape = nullptr;
    } else {
        shape = meshes->GetMesh(hit.m_Mesh)->GetName();
    }
    if (hit.m_Mesh >= 0) {
        CMeshWiiU* mesh = m_MeshData->m_Scene.get()->GetMesh(hit.m_Mesh);
        object = reinterpret_cast<const std::string*>(reinterpret_cast<const u8*>(mesh) + 0x1b0)->c_str();
    }
    std::memcpy(&result->m_Hit.m_Attribute, &hit, sizeof(CFaceHitQuery::FaceInfo));
    result->m_Hit.m_HitDistance = hit.m_Distance;
    result->m_Hit.m_Normal = hit.m_Normal;
    result->m_Hit.m_Pos = hit.m_Pos;
    result->m_Hit.m_Contact = hit.m_Contact;
    result->m_Shape = shape;
    result->m_Object = object;
    result->m_Distance = distance;
    return true;
}

// 0x710021f664
std::unique_ptr<FaceHitList, FaceHitListDeleter> collision::hit::CheckCTree::collectFaces(const math::Vec3& start,
                                                                                         const math::Vec3& end,
                                                                                         u64 mask, u32 max) const {
    FaceHitList* list = new FaceHitList;
    list->m_Max = max;
    list->m_Found = 0;
    CFaceHitQuery::Face* faces = new CFaceHitQuery::Face[static_cast<s32>(max)]();
    list->m_Buffer = faces;
    list->m_Faces = faces;
    list->m_FaceCount = max;

    wld::chr::HitFaceBounds bounds;
    wld::chr::HitFaceCollect collect;
    CFaceList faceList;
    math::Vec3 endV(end);
    math::Vec3 startV(start);
    faceList.m_Faces = faces;
    CTreeWiiU* tree = m_MeshData->m_Tree.get();
    CCollisionSceneWiiU* scene = m_MeshData->m_Scene.get();
    faceList.m_Count = max;
    // FAKE: a volatile access, so that it stays where it is.
    *reinterpret_cast<volatile u64*>(reinterpret_cast<u8*>(&collect) + 0x8d) = 0;
    *reinterpret_cast<volatile bool*>(&collect.m_UseBounds) = false;
    math::Vec3 endVal;
    endVal = endV;
    collect.m_Found = 0;
    collect.m_Unk9c = 0;
    std::memset(collect.m_Unk70, 0, sizeof(collect.m_Unk70));
    std::memset(collect.m_Unk40, 0, sizeof(collect.m_Unk40));
    collect.m_Mask = mask;
    collect.m_Unk88 = 0;
    collect.setMesh(tree, scene);
    std::memset(&bounds, 0, 0x44);
    math::Vec3 startVal;
    startVal = startV;
#if MATCHING
    // FAKE: __builtin_annotation on endVal's w lane keeps main's second `mov v0.s[3], wzr` without
    // INLINEASM scheduling interference in PostRAScheduler.
    uint32x4_t endU32 = vreinterpretq_u32_f32(endVal._v);
    endU32 = vsetq_lane_u32(__builtin_annotation(vgetq_lane_u32(endU32, 3), "fake"), endU32, 3);
    endVal._v = vreinterpretq_f32_u32(endU32);
#endif
    collect.m_End = endVal;
    collect.m_Start = startVal;
    collect.m_End2 = endVal;
    collect.m_Start2 = startVal;
    wld::chr::CollectSceneFaces(&collect, &faceList, &bounds);
    wld::chr::CollectModelFaces(&collect, &faceList, &bounds);

    u32 found = collect.m_Found;
    if (found < max) {
        // The face after the last one ends the list.
        CFaceHitQuery::Face& end = faces[static_cast<s32>(found)];
        end.m_Normal._v = vsetq_lane_f32(2.0f, end.m_Normal._v, 0);
        end.m_Info.m_Mesh = -2;
        // FAKE: an empty asm that counts as a write to memory, so that values are read again after it.
        FAKE_CLOBBER();
        found = collect.m_Found;
    }
    list->m_Found = found;
    if (found == 0) {
        std::unique_ptr<FaceHitList, FaceHitListDeleter> result;
        list->m_Buffer = nullptr;
        delete[] faces;
        delete list;
        return result;
    }
    list->m_Faces = faces;
    list->m_FaceCount = static_cast<s32>(found) < static_cast<s32>(max) ? found : max;
    return std::unique_ptr<FaceHitList, FaceHitListDeleter>(list);
}
