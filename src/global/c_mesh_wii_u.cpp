#include "global/c_mesh_wii_u.h"

#include "global/c_model.h"
#include "mem/manager.h"

#include <cmath>
#include <string.h>

CMeshT::~CMeshT() {
    if (m_Vertices != nullptr) {
        delete[] m_Vertices;
        m_Vertices = nullptr;
        m_VertexCount = 0;
        m_VertexMax = 0;
    }
    if (m_Faces != nullptr) {
        delete[] m_Faces;
        m_FaceCount = 0;
        m_FaceMax = 0;
        m_Faces = nullptr;
    }
}

void CMeshT::SetName(const char* name) {
    for (u32 i = 0; i < NAME_SIZE - 1; i++) {
        if (name[i] == '\0') {
            break;
        }
        m_Name[i] = name[i];
        m_Name[i + 1] = '\0';
    }
}

void CMeshWiiU::Allocate(u32 vertexCount, u32 faceCount) {
    m_VertexCount = vertexCount;
    m_VertexMax = vertexCount;
    m_FaceCount = faceCount;
    m_FaceMax = faceCount;
    m_Vertices = new Vertex[vertexCount];
    m_Faces = new Face[faceCount];
}

CMeshWiiU::~CMeshWiiU() {
    Free();
    if (m_OwnsBuffer && m_Buffer != nullptr) {
        delete[] m_Buffer;
    }
}

void CMeshWiiU::Free() {
    delete[] m_Vertices;
    m_Vertices = nullptr;
    delete[] m_Faces;
    m_VertexCount = 0;
    m_VertexMax = 0;
    m_FaceCount = 0;
    m_FaceMax = 0;
    m_Faces = nullptr;
}

// The identity the matrix setters compare with (a function-local copy, 0x7102505180).
static const math::Mtx43& GetIdentity() {
    static const math::Mtx43 s_Identity = math::Mtx43::Identity();
    return s_Identity;
}

// 0x710020f654
void CMeshWiiU::SetMatrix(const math::Mtx43& mtx) {
    m_IsTransformed = false;
    m_IsScaled = false;
    m_IsNonUniform = false;
    m_Scale = 1.0f;
    m_Matrix = mtx;
    if (m_Matrix == GetIdentity()) {
        m_InvMatrix = GetIdentity();
        m_WorldCenter = m_Center;
        return;
    }
    math::Vec3 x = mtx.get_axis_x();
    math::Vec3 y = mtx.get_axis_y();
    math::Vec3 z = mtx.get_axis_z();
    math::Vec3 w = mtx.get_axis_w();
    if (x.get_y() == 0.0f && x.get_z() == 0.0f && y.get_x() == 0.0f && y.get_z() == 0.0f && z.get_x() == 0.0f) {
        // No rotation: a scale (and a move) only.
        m_IsTransformed = z.get_y() != 0.0f;
        if (m_IsTransformed || (m_IsTransformed = (z.get_z() * (x.get_x() * y.get_y())) > 0.0f)) {
            m_IsScaled = true;
            f32 scale = y.get_y() <= x.get_x() ? x.get_x() : y.get_y();
            m_IsNonUniform = x.get_x() != y.get_y() || x.get_x() != z.get_z();
            m_Scale = z.get_z() <= scale ? scale : z.get_z();
            m_InvMatrix = GetIdentity();
            m_WorldCenter = m_Matrix.Transform(m_Center);
            return;
        }
    }
    // A rotation: each axis that is not of unit length marks the matrix scaled and is made one.
    m_IsTransformed = true;
    math::Vec3 axes[3] = {x, y, z};
    f32 lengthSq[3];
    for (u32 i = 0; i < 3; i++) {
        f32 lengthSquared = axes[i].LengthSquared();
        lengthSq[i] = lengthSquared;
        if (lengthSquared > 1.01f || lengthSquared < 0.99f) {
            m_IsScaled = true;
            if (lengthSquared >= 0.0001f) {
                axes[i].Normalize();
            } else {
                axes[i] = math::Vec3(i == 0 ? 1.0f : 0.0f, i == 1 ? 1.0f : 0.0f, i == 2 ? 1.0f : 0.0f);
            }
        }
    }
    m_IsNonUniform = std::fabs(lengthSq[0] - lengthSq[1]) > 0.001f || std::fabs(lengthSq[0] - lengthSq[2]) > 0.001f;
    f32 maxSq = lengthSq[1] > lengthSq[0] ? lengthSq[1] : lengthSq[0];
    if (lengthSq[2] > maxSq) {
        maxSq = lengthSq[2];
    }
    m_Scale = std::sqrt(maxSq);
    m_InvMatrix.Set(axes[0], axes[1], axes[2], math::Vec3(0.0f, 0.0f, 0.0f));
    m_WorldCenter = m_Matrix.Transform(m_Center);
}

// 0x710020fd10
void CMeshWiiU::GetNormalMatrix(math::Mtx43* out) const {
    if (m_IsScaled) {
        // The inverse transpose of the rotation and scale.
        *out = m_Matrix;
        out->InverseTranspose();
        out->set_axis_w(math::Vec3(0.0f, 0.0f, 0.0f));
        return;
    }
    *out = math::Mtx43::MakeTranspose(m_InvMatrix);
    out->set_axis_w(math::Vec3(0.0f, 0.0f, 0.0f));
}

// The box's centre through the matrix, half size and radius.
inline void CMeshWiiU::UpdateBounds() {
    math::Vec3 center;
    center.set_x((m_Min.get_x() + m_Max.get_x()) * 0.5f);
    center.set_y((m_Min.get_y() + m_Max.get_y()) * 0.5f);
    center.set_z((m_Min.get_z() + m_Max.get_z()) * 0.5f);
    m_Center = center;
    if (m_IsTransformed || m_IsScaled) {
        m_WorldCenter = m_Matrix.Transform(center);
    } else {
        m_WorldCenter = center;
    }
    math::Vec3 half((m_Max.get_x() - m_Min.get_x()) * 0.5f, (m_Max.get_y() - m_Min.get_y()) * 0.5f,
                    (m_Max.get_z() - m_Min.get_z()) * 0.5f);
    m_HalfSize = math::Vec3(std::fabs(half.get_x()), std::fabs(half.get_y()), std::fabs(half.get_z()));
    m_Radius = m_HalfSize.Length();
}

// 0x710020feb0
void CMeshWiiU::SetBounds(const math::Vec3& min, const math::Vec3& max) {
    m_Min = min;
    m_Max = max;
    UpdateBounds();
}

// 0x710020ffc8
void CMeshWiiU::ApplyTranslate() {
    if (m_Translate.get_x() == 0.0f && m_Translate.get_y() == 0.0f && m_Translate.get_z() == 0.0f) {
        return;
    }
    for (u32 i = 0; i < m_VertexCount; i++) {
        float32x4_t pos = vld1q_f32(m_Vertices[i].m_Pos);
        vst1q_f32(m_Vertices[i].m_Pos, vaddq_f32(m_Translate._v, pos));
    }
    math::Vec3 move = m_Translate;
    m_Translate = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Min = move + m_Min;
    m_Max = move + m_Max;
    m_Origin -= move;
    UpdateBounds();
}

namespace {

// Unmapped CMeshWiiU::m_OriginExtra (+0x100) and file header structs kept local to avoid header changes.
struct MeshHeaderV1 {
    u32 version;
    u16 group;
    u32 attribute;
    char name[CMeshT::NAME_SIZE];
    s32 kind;
    u32 vertexCount;
    u32 faceCount;
    nn::util::Vector3f center;
    nn::util::Vector3f translate;
    nn::util::Vector3f originExtra;
    nn::util::Vector3f min;
    nn::util::Vector3f max;
};

struct MeshHeaderV2 {
    u32 version;
    u16 group;
    u32 attribute;
    u32 flags;
    char name[CMeshT::NAME_SIZE];
    s32 kind;
    u32 vertexCount;
    u32 faceCount;
    nn::util::Vector3f center;
    nn::util::Vector3f translate;
    nn::util::Vector3f originExtra;
    nn::util::Vector3f min;
    nn::util::Vector3f max;
};

struct MeshHeaderV3 {
    u32 version;
    u16 group;
    u64 attribute;
    u32 flags;
    u32 pad_14;
    char name[CMeshT::NAME_SIZE];
    s32 kind;
    u32 vertexCount;
    u32 faceCount;
    nn::util::Vector3f center;
    nn::util::Vector3f translate;
    nn::util::Vector3f originExtra;
    nn::util::Vector3f min;
    nn::util::Vector3f max;
};

inline void ApplyHeaderFlags(CMeshWiiU*, const MeshHeaderV1&) {}

template <typename H>
inline void ApplyHeaderFlags(CMeshWiiU* mesh, const H& hdr) {
    mesh->m_Flags = hdr.flags;
}

/// Reads a single element into @p vec via CCollisionReader::ReadVec3.
inline void ReadVector(CCollisionReader* reader, nn::util::Vector3f& vec) {
    vec._v = reader->ReadVec3()._v;
}

/// Reads the trailing fields shared across v1/v2/v3 headers and applies them to @p mesh.
template <typename H>
inline void ReadCommonTailAndApply(CMeshWiiU* mesh, CCollisionReader* reader, H& hdr) {
    reader->Read(&hdr.name);
    reader->Read(&hdr.kind);
    reader->Read(&hdr.vertexCount);
    reader->Read(&hdr.faceCount);
    ReadVector(reader, hdr.center);
    ReadVector(reader, hdr.translate);
    ReadVector(reader, hdr.originExtra);
    ReadVector(reader, hdr.min);
    ReadVector(reader, hdr.max);
    mesh->m_Group = hdr.group;
    mesh->SetName(hdr.name);
    mesh->m_Attribute = hdr.attribute;
    ApplyHeaderFlags(mesh, hdr);
    mesh->m_Kind = hdr.kind;
    mesh->m_VertexCount = hdr.vertexCount;
    mesh->m_FaceCount = hdr.faceCount;
    mesh->m_Translate = math::Vec3(hdr.translate);
    mesh->m_Origin = mesh->m_Translate;
    *reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(mesh) + 0x100) = math::Vec3(hdr.originExtra);
    mesh->m_Min = math::Vec3(hdr.min);
    mesh->m_Max = math::Vec3(hdr.max);
}

}  // namespace

// Reads a v1/v2/v3 Wii U collision mesh, updates bounds, allocates and fills vertices/faces, and
// resets the transform matrices to identity (0x710021012c).
// 0x710021012c
void CMeshWiiU::Load(const void* data) {
    CCollisionReader* reader = const_cast<CCollisionReader*>(static_cast<const CCollisionReader*>(data));
    u32 version;
    reader->Read(&version);
    m_Flags = 0;
    if (version == 1) {
        MeshHeaderV1 hdr = {};
        reader->Read(&hdr.group);
        reader->Skip(2);
        reader->Read(&hdr.attribute);
        ReadCommonTailAndApply(this, reader, hdr);
    } else if (version == 2) {
        MeshHeaderV2 hdr = {};
        reader->Read(&hdr.group);
        reader->Skip(2);
        reader->Read(&hdr.attribute);
        reader->Read(&hdr.flags);
        ReadCommonTailAndApply(this, reader, hdr);
    } else if (version == 3) {
        MeshHeaderV3 hdr = {};
        reader->Read(&hdr.group);
        reader->Skip(2);
        reader->Read(&hdr.attribute);
        reader->Read(&hdr.flags);
        reader->Skip(4);
        ReadCommonTailAndApply(this, reader, hdr);
    }

    UpdateBounds();

    u32 vertexCount = m_VertexCount;
    if (vertexCount != 0) {
        Vertex* vertices = static_cast<Vertex*>(mem::g_Manager->Alloc(vertexCount * sizeof(Vertex), 0x10, 0));
        m_Vertices = vertices;
        for (u32 i = 0; i < vertexCount; i++) {
            *reinterpret_cast<nn::util::Vector3fType*>(vertices[i].m_Pos) = reader->ReadVec3();
        }
    } else {
        m_Vertices = nullptr;
    }

    u32 faceCount = m_FaceCount;
    if (faceCount != 0) {
        Face* faces = static_cast<Face*>(mem::g_Manager->Alloc(faceCount * sizeof(Face), 0x10, 0));
        m_Faces = faces;
        for (u32 i = 0; i < faceCount; i++) {
            reader->Read(&faces[i].m_Indices);
            *reinterpret_cast<nn::util::Vector3fType*>(faces[i].m_Normal) = reader->ReadVec3();
        }
    } else {
        m_Faces = nullptr;
    }

    m_InvMatrix = GetIdentity();
    m_Matrix = GetIdentity();
    m_IsTransformed = false;
    m_IsScaled = false;
    m_IsNonUniform = false;
    m_Scale = 1.0f;
}

// 0x7100211b6c
void CModelWiiU::Allocate(u32 count) {
    m_MeshCount = count;
    if (count != 0) {
        m_Meshes = new CMeshWiiU[count];
    }
}

// 0x7100211c58
void CModelWiiU::Load(void* stream) {
    CCollisionReader* reader = static_cast<CCollisionReader*>(stream);
    reader->Skip(8);
    u32 count;
    reader->Read(&count);
    reader->Skip(0x24 - 0xc);
    Allocate(count);
    for (u32 i = 0; i < m_MeshCount; i++) {
        m_Meshes[i].Load(reader);
    }
    CalcCounts();
}

// 0x7100211d20
CMeshT* CModelWiiU::GetMesh(u32 index) {
    static CMeshWiiU s_Dummy;
    if (!s_Dummy.m_Disabled) {
        strcpy(s_Dummy.m_Name, "DummyMesh");
        s_Dummy.m_Disabled = 1;
        s_Dummy.m_Kind = 1;
        // TODO: the std::string at 0x1b0 of the mesh is assigned here too (see CMeshWiiU's header).
    }
    return &s_Dummy;
}

void CModelWiiU::Reserved() {}
