// The segment tests of CollisionWorld against the scene's mesh (0x710021f3d8-0x710021f864).

#include <cmath>
#include <memory>

#include "global/c_collision_scene.h"
#include "math/vector.h"
#include "mem/manager.h"
#include "script/game.h"

// 0x710021f3d8
bool CollisionWorld::checkSegmentScene(const CollisionSegment& segment, CollisionResult* result, const u64* filter,
                                       const void* ignore, u64 mask, u64 exclude) {
    CCollisionScene* scene = m_Scene->m_CollisionScene;
    SegmentHit hit;
    bool found = false;
    if (*filter == 0) {
        // TODO: main tests the segment against the scene's octree with 0x710020a6f0 (not named
        // yet): (&segment.m_Start, &segment.m_End, &hit, m_Scene->m_Tree, scene, 0, mask,
        // exclude, 0, ignore).
    } else {
        // TODO: main copies the 12 bytes (a u64 and a u32) that *filter points at and tests
        // those faces with 0x710020ba00 (not named yet): (&segment.m_Start, &segment.m_End, &hit,
        // &copy, 0, mask, ignore, exclude).
    }
    (void)ignore;
    (void)mask;
    (void)exclude;
    if (!found || result->m_Distance <= hit.m_Distance) {
        return false;
    }
    // FAKE: main sums all four lanes of the squared difference.
    math::Vec3 offset = hit.m_Pos - segment.m_Start;
    f32 distance = std::sqrt(offset.Dot(offset));

    const char* object = scene->m_Mesh.GetName();
    const char* shape;
    if (hit.m_Mesh == -1) {
        shape = scene->GetFacePartName(hit.m_Face);
    } else if (hit.m_Mesh < -1) {
        shape = nullptr;
    } else {
        shape = scene->GetMesh(hit.m_Mesh)->GetName();
        // TODO: the object is then the c_str of the mesh's std::string at CMeshWiiU + 0x1b0
        // (not mapped yet).
    }
    result->m_Shape = shape;
    result->m_Object = object;
    result->m_Distance = distance;
    result->m_Attribute = hit.m_Attribute;
    result->m_Word28 = hit.m_Word08;
    result->m_Face = hit.m_Face;
    result->m_Material = hit.m_Mesh;
    result->m_HitDistance = hit.m_Distance;
    result->m_Normal = hit.m_Normal;
    result->m_Pos = hit.m_Pos;
    result->m_Contact = hit.m_Contact;
    return true;
}

// 0x710021f664
std::unique_ptr<FaceHitList, FaceHitListDeleter> CollisionWorld::collectFaces(const math::Vec3& start,
                                                                              const math::Vec3& end, u64 mask,
                                                                              u32 max) {
    FaceHitList* list = static_cast<FaceHitList*>(mem::g_Manager->Alloc(sizeof(FaceHitList), 0x10, 0));
    list->m_Max = max;
    list->m_Found = 0;
    CFaceHitQuery::Face* faces =
        static_cast<CFaceHitQuery::Face*>(mem::g_Manager->Alloc(sizeof(CFaceHitQuery::Face) * max, 0x10, 0));
    for (u32 i = 0; i < max; i++) {
        faces[i] = CFaceHitQuery::Face();
    }
    list->m_Buffer = faces;
    list->m_Faces = faces;
    list->m_FaceCount = max;

    u32 found = 0;
    // TODO: main builds a walker of the segment start-end over m_Scene's scene and tree (0x160
    // bytes on the stack, `mask` among them) and runs 0x7100905a78 and 0x71009060c8 (not named
    // yet) with { faces, max }, which leave the number of faces found in the walker's state.
    (void)start;
    (void)end;
    (void)mask;

    if (found < max) {
        // The face after the last one ends the list.
        faces[found].m_Info.m_Word10 = 0xfffe;
        faces[found].m_Normal._v = vsetq_lane_f32(2.0f, faces[found].m_Normal._v, 0);
    }
    list->m_Found = found;
    if (found == 0) {
        list->m_Buffer = nullptr;
        mem::g_Manager->Free(faces);
        mem::g_Manager->Free(list);
        return std::unique_ptr<FaceHitList, FaceHitListDeleter>();
    }
    list->m_Faces = faces;
    list->m_FaceCount = static_cast<s32>(found) < static_cast<s32>(max) ? found : max;
    return std::unique_ptr<FaceHitList, FaceHitListDeleter>(list);
}
