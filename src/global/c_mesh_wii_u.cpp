#include "global/c_mesh_wii_u.h"

#include "global/c_model.h"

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
    if (x.get_y() == 0.0f && x.get_z() == 0.0f && y.get_x() == 0.0f && y.get_z() == 0.0f && z.get_x() == 0.0f &&
        z.get_y() == 0.0f) {
        // No rotation: a scale (and a move) only.
        m_IsTransformed = w.get_x() != 0.0f;
        if (!m_IsTransformed) {
            f32 volume = z.get_z() * x.get_x() * y.get_y();
            m_IsTransformed = volume > 0.0f;
            if (volume <= 0.0f) {
                m_IsScaled = true;
                f32 scale = y.get_y() <= x.get_x() ? x.get_x() : y.get_y();
                m_IsNonUniform = x.get_x() != y.get_y() || x.get_x() != z.get_z();
                m_Scale = z.get_z() <= scale ? scale : z.get_z();
                m_InvMatrix = GetIdentity();
                m_WorldCenter = m_Matrix.Transform(m_Center);
                return;
            }
        }
    }
    // A rotation: each axis that is not of unit length marks the matrix scaled and is made one.
    math::Vec3 axes[3] = {x, y, z};
    for (u32 i = 0; i < 3; i++) {
        f32 lengthSquared = axes[i].LengthSquared();
        if (lengthSquared > 1.01f || lengthSquared < 0.99f) {
            m_IsScaled = true;
            if (lengthSquared >= 0.0001f) {
                axes[i].Normalize();
            } else {
                axes[i] = math::Vec3(i == 0 ? 1.0f : 0.0f, i == 1 ? 1.0f : 0.0f, i == 2 ? 1.0f : 0.0f);
            }
        }
    }
    m_IsTransformed = true;
    // TODO: the inverse is built from the unit axes (their transpose and the turned move) with
    // NEON code that is not followed exactly here.
    math::Mtx43 rotation;
    rotation.Set(axes[0], axes[1], axes[2], w);
    m_InvMatrix = rotation;
    m_InvMatrix.Inverse();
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

// 0x710021012c
void CMeshWiiU::Load(const void* data) {
    CCollisionReader* reader = const_cast<CCollisionReader*>(static_cast<const CCollisionReader*>(data));
    u32 version = reader->ReadU32();
    m_FaceCount = 0;
    if (version == 1) {
        // TODO: version 1 (0x710021012c-0x7100210b00): the flags, the 0x40-byte name, the
        // attribute, the vertex and face counts, then the vertices (Allocate) and the faces
        // with their normals, the bounds (SetBounds) and the matrix (SetMatrix).
    } else {
        // TODO: the later versions (the rest of the 6 KB function) add the group, the kind and
        // per-face attributes to the same layout.
    }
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
