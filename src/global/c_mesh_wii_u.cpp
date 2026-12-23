#include "global/c_mesh_wii_u.h"

#include "global/c_model.h"
#include "global/collision_reader.h"
#include "mem/manager.h"
#include "fake.h"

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

/** Copies `name`, cut to the length the mesh has room for. */
void CMeshT::SetName(const char* name) {
    for (u32 i = 0; i < NAME_SIZE - 1; i++) {
        if (name[i] == '\0') {
            break;
        }
        m_Name[i] = name[i];
        m_Name[i + 1] = '\0';
    }
}

/** Makes room for the vertices and faces. */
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
}

/** Frees the vertices and faces. */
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

/** The identity the matrix setters compare with (a function-local copy). */
static const math::Mtx43& GetIdentity() {
    return math::Mtx43::Identity();
}

/** The off-diagonal terms of the rotation part are all zero (z.y is checked by the caller). */
static bool IsDiagonal(const math::Vec3& x, const math::Vec3& y, const math::Vec3& z) {
    return x.get_y() == 0.0f && x.get_z() == 0.0f && y.get_x() == 0.0f && y.get_z() == 0.0f && z.get_x() == 0.0f;
}

/** Sets m_Matrix and the flags and inverse made from it. */
void CMeshWiiU::SetMatrix(const math::Mtx43& mtx) {
    m_IsTransformed = false;
    m_IsScaled = false;
    m_IsNonUniform = false;
    m_Scale = 1.0f;
    math::Vec3 x = mtx.get_axis_x();
    m_Matrix.set_axis_x(x);
    math::Vec3 y = mtx.get_axis_y();
    m_Matrix.set_axis_y(y);
    math::Vec3 z = mtx.get_axis_z();
    m_Matrix.set_axis_z(z);
    m_Matrix.set_axis_w(math::Vec3(0.0f, 0.0f, 0.0f));
    if (m_Matrix == GetIdentity()) {
        m_InvMatrix = GetIdentity();
        m_WorldCenter = m_Center;
        return;
    }
    if (IsDiagonal(x, y, z)) {
        // Only a scale on the diagonal: a mirrored one (a product not above zero) is kept as a scale.
        f32 sz = z.get_z();
        m_IsTransformed = z.get_y() != 0.0f;
        f32 xy = x.get_x() * y.get_y();
        // FAKE: keeps z first in `sz * xy` (Reassociate ranks z's load above the product otherwise).
        FAKE_VALUE_FP(xy);
        if (!m_IsTransformed && !(m_IsTransformed = sz * xy > 0.0f)) {
            m_IsScaled = true;
            m_IsNonUniform = x.get_x() != y.get_y() || x.get_x() != sz;
            f32 scale = x.get_x() < y.get_y() ? y.get_y() : x.get_x();
            m_Scale = scale < sz ? sz : scale;
            m_InvMatrix = GetIdentity();
            m_WorldCenter = m_Matrix.Transform(m_Center);
            return;
        }
    } else {
        // A rotation: each axis that is not of unit length marks the matrix scaled and is made one.
        m_IsTransformed = true;
    }
    math::Vec3 axes[3];
    axes[0] = m_Matrix.get_axis_x();
    axes[1] = m_Matrix.get_axis_y();
    axes[2] = m_Matrix.get_axis_z();
    f32 lengthSq[3];
    for (u32 i = 0; i < 3; i++) {
        f32 lengthSquared = axes[i].LengthSquared();
        lengthSq[i] = lengthSquared;
        if (lengthSquared > 1.01f || lengthSquared < 0.99f) {
            m_IsScaled = true;
            if (lengthSquared < 0.0001f) {
                axes[i] = math::Vec3(i == 0 ? 1.0f : 0.0f, i == 1 ? 1.0f : 0.0f, i == 2 ? 1.0f : 0.0f);
            } else {
                axes[i].set_z(vgetq_lane_f32(m_Matrix._m.val[i], 2));
                axes[i].Normalize();
            }
        }
    }
    if (m_IsScaled) {
        f32 diffY = std::fabs(lengthSq[0] - lengthSq[1]);
        f32 diffZ = std::fabs(lengthSq[0] - lengthSq[2]);
        m_IsNonUniform = diffY > 0.001f || diffZ > 0.001f;
    } else {
        math::Vec3 cross;
        cross = axes[0].Cross(axes[1]);  // assigned through operator=, which clears w
        if (cross.Dot(axes[2]) < 0.0f) {
            // A mirrored rotation counts as a non-uniform scale.
            m_IsScaled = true;
            m_IsNonUniform = true;
        }
    }
    if (m_IsScaled) {
        f32 maxSq = lengthSq[1] > lengthSq[0] ? lengthSq[1] : lengthSq[0];
        m_Scale = maxSq < lengthSq[2] ? lengthSq[2] : maxSq;
        m_Scale = std::sqrt(m_Scale);
    }
    m_InvMatrix.Set(axes[0], axes[1], axes[2], math::Vec3(0.0f, 0.0f, 0.0f));
    m_WorldCenter = m_Matrix.Transform(m_Center);
}

/** The matrix that takes the faces' normals to the world. */
void CMeshWiiU::GetNormalMatrix(math::Mtx43* out) const {
    if (m_IsScaled) {
        float32x4_t r0 = m_Matrix._m.val[0];
        out->_m.val[0] = r0;
        float32x4_t r1 = m_Matrix._m.val[1];
        out->_m.val[1] = r1;
        float32x4x4_t m;
        m.val[0] = r0;
        m.val[1] = r1;
        m.val[2] = m_Matrix._m.val[2];
        f32 det;
        out->_m = nn::util::neon::MatrixInverse4x3(&det, m);
        out->set_axis_w(math::Vec3(0.0f, 0.0f, 0.0f));
        return;
    }
    float32x4_t r0 = m_InvMatrix._m.val[0];
    out->_m.val[0] = r0;
    float32x4_t r1 = m_InvMatrix._m.val[1];
    out->_m.val[1] = r1;
    float32x4_t r2 = m_InvMatrix._m.val[2];
    nn::util::neon::MatrixTranspose4x3(&out->_m, r0, r1, r2);
    out->set_axis_w(math::Vec3(0.0f, 0.0f, 0.0f));
}

/** The box's centre through the matrix, half size and radius. */
inline void CMeshWiiU::UpdateBounds() {
    m_Center.set_x((m_Min.get_x() + m_Max.get_x()) * 0.5f);
    m_Center.set_y((m_Min.get_y() + m_Max.get_y()) * 0.5f);
    m_Center.set_z((m_Min.get_z() + m_Max.get_z()) * 0.5f);
    math::Vec3 center = m_Center;
    if (m_IsTransformed || m_IsScaled) {
        m_WorldCenter = m_Matrix.Transform(center);
    } else {
        m_WorldCenter = center;
    }
    m_HalfSize = math::Vec3(std::fabs((m_Max.get_x() - m_Min.get_x()) * 0.5f),
                            std::fabs((m_Max.get_y() - m_Min.get_y()) * 0.5f),
                            std::fabs((m_Max.get_z() - m_Min.get_z()) * 0.5f));
    m_Radius = m_HalfSize.Length();
}

/** Sets the bounding box and what is made from it. */
void CMeshWiiU::SetBounds(const math::Vec3& min, const math::Vec3& max) {
    m_Min = min;
    m_Max = max;
    UpdateBounds();
}

/** Moves the vertices and bounds by m_Translate and clears it. */
void CMeshWiiU::ApplyTranslate() {
    if (m_Translate.get_x() == 0.0f && m_Translate.get_y() == 0.0f && m_Translate.get_z() == 0.0f) {
        return;
    }
    for (u32 i = 0; i < m_VertexCount; i++) {
        float32x4_t pos = vld1q_f32(m_Vertices[i].m_Pos);
        vst1q_f32(m_Vertices[i].m_Pos, vaddq_f32(m_Translate._v, pos));
    }
    math::Vec3 move = m_Translate;
    m_Min = move + m_Min;
    m_Max = move + m_Max;
    m_Translate = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Origin -= move;
    UpdateBounds();
}

namespace {

/** The file header structs, local to the loader. */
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

/** / Reads a single element into @p vec via CCollisionReader::ReadVec3. */
inline void ReadVector(CCollisionReader* reader, nn::util::Vector3f& vec) {
    vec._v = reader->ReadVec3()._v;
}

/** / Reads the trailing fields shared across v1/v2/v3 headers and applies them to @p mesh. */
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
    mesh->m_OriginExtra = math::Vec3(hdr.originExtra);
    mesh->m_Min = math::Vec3(hdr.min);
    mesh->m_Max = math::Vec3(hdr.max);
}

}  // namespace

/**
 * Reads a v1/v2/v3 Wii U collision mesh, updates bounds, allocates and fills vertices/faces, and resets
 * the transform matrices to identity.
 */
void CMeshWiiU::Load(const void* data) {
    CCollisionReader* reader = const_cast<CCollisionReader*>(static_cast<const CCollisionReader*>(data));
    u8 b[4];
    reader->Read(&b);
    // FAKE: keeps main's or-tree for the version, ((b3 << 24 | b2 << 16) | b1 << 8) | b0 (lsl, bfi,
    // bfi, orr); Reassociate re-sorts it by load order otherwise (as in CModelWiiU::Load).
    u32 hi = __builtin_annotation((static_cast<u32>(b[3]) << 24) | (static_cast<u32>(b[2]) << 16), "fake");
    u32 version = __builtin_annotation(hi | (static_cast<u32>(b[1]) << 8), "fake") | static_cast<u32>(b[0]);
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

/** Copies the next `size` bytes of the collision data into `dst`. */
void ReadBytes(CCollisionReader* reader, void* dst, u32 size) {
    u8* bytes = static_cast<u8*>(dst);
    for (u32 i = 0; i < size; i++) {
        bytes[i] = *reader->m_Cursor;
        reader->m_Cursor++;
    }
}
