// CCollisionScene, the collision scene of a map (0x710021c044-0x710021c5b0).

#include "global/c_collision_scene.h"

#include <algorithm>
#include <cmath>
#include <vector>

CCollisionScene::~CCollisionScene() {
    m_Parts.Free();
    delete[] m_FaceInfo;
    m_FaceInfo = nullptr;
    delete[] m_FaceWords;
    m_FaceWords = nullptr;
    delete[] m_FaceWork;
    m_FaceWork = nullptr;
    DeleteFaceLists();
    if (m_Model.m_Meshes != nullptr) {
        delete[] m_Model.m_Meshes;
        m_Model.m_Meshes = nullptr;
    }
    m_Model.m_MeshCount = 0;
    m_Model.m_ExtraMeshes.clear();
    m_Mesh.Free();
    delete[] m_GroupNodes;
    m_GroupNodes = nullptr;
    m_GroupNodeCount = 0;
}

void CCollisionScene::DeleteFaceLists() {
    delete m_FaceLists;
    m_FaceLists = nullptr;
}

// 0x710021c5b0
void CCollisionScene::CreateFaceLists(u32 dimension) {
    DeleteFaceLists();
    m_FaceLists = new FaceLists();
    m_FaceLists->m_Dimension = dimension == 2 ? 2 : dimension == 1;
    m_FaceLists->m_Depth = 4;
    m_FaceLists->m_Resolution = 0x10;
    m_FaceLists->m_Max = m_Mesh.m_Max;
    m_FaceLists->m_Min = m_Mesh.m_Min;
    m_FaceLists->m_Size = m_FaceLists->m_Max - m_FaceLists->m_Min;
    // One list per cell of the five levels: 1 + 4 + 16 + 64 + 256.
    m_FaceLists->m_Lists.resize(0x155);
    for (std::vector<FaceLists::List>::iterator it = m_FaceLists->m_Lists.begin();
         it != m_FaceLists->m_Lists.end(); ++it) {
        it->clear();
    }
}

// 0x710020bf20
// Draft (unbuilt): written from the disassembly of 0x710020bf20.
bool CFaceHitQuery::HitCapsule(f32 radius, f32 height, const math::Vec3& pos, const math::Mtx43& mtx, u64 exclude) {
    std::vector<Hit, MemAllocator<Hit>> hits;
    // The constant at 0x7100c372c0; its value was not read (the unit Y vector is a guess).
    nn::util::Vector3fType up;
    up._v = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f);
    nn::util::Vector3fType velocity;
    velocity._v = nn::util::neon::VectorZero();

    Face* faces = m_Faces;
    u32 count = m_FaceCount;

    // The middle of the capsule and the radius of the sphere around it.
    float32x4_t center = pos._v;
    f32 reach = radius;
    if (height > 0.0f) {
        f32 half = height * 0.5f;
        float32x4_t offset = nn::util::neon::VectorTransformNormal(nn::util::neon::VectorSet(0.0f, half, 0.0f), mtx._m);
        reach = half + radius;
        center = vaddq_f32(center, vsetq_lane_f32(0.0f, offset, 3));
    }

    // The matrix into the capsule's space.
    float32x4x4_t inverse;
    nn::util::neon::MatrixTranspose4x3(&inverse, mtx._m.val[0], mtx._m.val[1], mtx._m.val[2]);

    for (s32 i = 0; i != (s32)count; i++) {
        u64 attribute = faces[i].m_Info.m_Attribute;
        if ((attribute & exclude) != 0) {
            continue;
        }
        if (m_Mask != 0 && (m_Mask & attribute) == 0) {
            continue;
        }
        CapsuleTriangleHit result;
        result.m_Hit = false;
        result.m_Time = 0.0f;
        result.m_Pos._v = nn::util::neon::VectorZero();
        result.m_Work[0] = 0;
        result.m_Work[1] = 0;

        const Face& face = faces[i];
        // Skip the faces whose plane is out of the capsule's reach.
        float32x4_t product = vmulq_f32(face.m_Normal._v, vsubq_f32(face.m_Vertices[0]._v, center));
        float32x2_t sum = vadd_f32(vget_high_f32(product), vget_low_f32(product));
        if (std::fabs(vget_lane_f32(vpadd_f32(sum, sum), 0)) > reach) {
            continue;
        }

        nn::util::Vector3fType a;
        nn::util::Vector3fType b;
        nn::util::Vector3fType c;
        a._v = vsubq_f32(face.m_Vertices[0]._v, pos._v);
        b._v = vsubq_f32(face.m_Vertices[1]._v, pos._v);
        c._v = vsubq_f32(face.m_Vertices[2]._v, pos._v);
        nn::util::Vector3fType normal = face.m_Normal;
        a._v = vsetq_lane_f32(0.0f, nn::util::neon::VectorTransformNormal(a._v, inverse), 3);
        b._v = vsetq_lane_f32(0.0f, nn::util::neon::VectorTransformNormal(b._v, inverse), 3);
        c._v = vsetq_lane_f32(0.0f, nn::util::neon::VectorTransformNormal(c._v, inverse), 3);
        normal._v = vsetq_lane_f32(0.0f, nn::util::neon::VectorTransformNormal(normal._v, inverse), 3);

        if (HitCapsuleTriangle(radius, height, &result, &velocity, &a, &b, &c, &normal, &up)) {
            Hit hit;
            hit.m_Face = i;
            hit.m_Time = result.m_Time;
            hit.m_Pos = result.m_Pos;
            hit.m_Normal = normal;
            float32x4_t d = vmulq_f32(a._v, normal._v);
            hit.m_Distance = vgetq_lane_f32(d, 0) + vgetq_lane_f32(d, 1) + vgetq_lane_f32(d, 2);
            hit.m_Valid = true;
            hits.push_back(hit);
        }
    }

    std::sort(hits.begin(), hits.end());

    auto first = std::find_if(hits.begin(), hits.end(), [](const Hit& hit) { return hit.m_Valid; });
    if (first == hits.end() || first != hits.begin()) {
        return false;
    }

    const Hit& hit = hits.front();
    const Face& face = faces[hit.m_Face];
    m_Info = face.m_Info;
    m_Time = hit.m_Time;
    m_Normal._v = vsetq_lane_f32(vgetq_lane_f32(face.m_Normal._v, 0), m_Normal._v, 0);
    m_Normal._v = vsetq_lane_f32(vgetq_lane_f32(face.m_Normal._v, 1), m_Normal._v, 1);
    m_Normal._v = vsetq_lane_f32(vgetq_lane_f32(face.m_Normal._v, 2), m_Normal._v, 2);
    m_Normal._v = vsetq_lane_f32(0.0f, m_Normal._v, 3);
    m_Pos._v = vsetq_lane_f32(vgetq_lane_f32(hit.m_Pos._v, 0), m_Pos._v, 0);
    m_Pos._v = vsetq_lane_f32(vgetq_lane_f32(hit.m_Pos._v, 1), m_Pos._v, 1);
    m_Pos._v = vsetq_lane_f32(vgetq_lane_f32(hit.m_Pos._v, 2), m_Pos._v, 2);
    m_Pos._v = vsetq_lane_f32(0.0f, m_Pos._v, 3);
    // Back into the world.
    m_Pos._v = vsetq_lane_f32(0.0f, nn::util::neon::VectorTransformNormal(m_Pos._v, mtx._m), 3);
    m_Work[0] = 0;
    m_Work[1] = 0;
    m_Pos._v = vaddq_f32(pos._v, m_Pos._v);
    return true;
}
