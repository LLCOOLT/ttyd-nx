#pragma once

// The triangle mesh of the collision data (global-namespace classes from RTTI: CMeshT and the
// CMeshWiiU that reads the Wii U collision format). The mesh owns a vertex array and a face array.

#include <string>

#include "math/matrix.h"
#include "math/vector.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"

// The cursor of the collision file loaders (CCollisionSceneWiiU::Load passes its address to the
// mesh, model and shape loaders). Values are little endian and unaligned.
struct CCollisionReader {
    u32 ReadU32() {
        u32 value = m_Cursor[0] | m_Cursor[1] << 8 | m_Cursor[2] << 16 | (u32)m_Cursor[3] << 24;
        m_Cursor += 4;
        return value;
    }
    void Skip(u32 size) { m_Cursor += size; }
    // Copies the next sizeof(T) bytes into `dst`, a byte at a time (each byte is read before the
    // cursor moves on: main stores the cursor after every load, the skip before it included).
    template <typename T>
    void Read(T* dst) {
        u8* out = reinterpret_cast<u8*>(dst);
        for (u32 i = 0; i < sizeof(T); i++) {
            out[i] = *m_Cursor;
            m_Cursor++;
        }
    }
    // Three floats, as a vector with 0 in its w lane: x and y loaded as a pair, z as the low word
    // of the high half (main keeps x and y on the stack and builds z | 0 << 32 in a register).
    nn::util::Vector3fType ReadVec3() {
        nn::util::Float3 value;
        Read(&value);
        nn::util::Vector3fType vector;
        vector._v = vcombine_f32(vld1_f32(&value.x), vcreate_f32(*reinterpret_cast<const u32*>(&value.z)));
        return vector;
    }

    const u8* m_Start;
    const u8* m_Cursor;
};

class CMeshT {
public:
    static const u32 NAME_SIZE = 0x40;

    // 16 bytes per vertex (x, y, z, w), 32 per face: three vertex indices and the face normal.
    struct Vertex {
        f32 m_Pos[4];
    };
    struct Face {
        u32 m_Indices[3];
        u8 pad_0c[0x10 - 0x0c];
        f32 m_Normal[4];  // 0x10
    };

    virtual ~CMeshT();
    // Reads the mesh from collision data (CMeshWiiU: 0x710021012c).
    virtual void Load(const void* data) = 0;
    // Sets up the vertex and face arrays (slot 3; CMeshWiiU: 0x7100211900).
    virtual void Allocate(u32 vertexCount, u32 faceCount) {}
    // Frees the vertex and face arrays (CMeshWiiU: 0x7100211ad4).
    virtual void Free() {}
    virtual void SetName(const char* name);  // 0x710020f62c
    virtual const char* GetName() { return m_Name; }
    virtual void* GetWork() { return nullptr; }

    // Every member but the matrices starts cleared (the constructor main inlines into
    // CModelWiiU::Allocate, CollisionMap::createYLimit and the scene's).
    char m_Name[NAME_SIZE] = {};
    // The collision kinds of the mesh (tested against the queries' exclude and include masks).
    u64 m_Attribute = 0;  // 0x48
    // The part flags of the mesh; hit_obj copies the word into each face's part word.
    u32 m_Flags = 0;  // 0x50
    u32 m_VertexCount = 0;
    u32 m_VertexMax = 0;
    Vertex* m_Vertices = nullptr;
    u32 m_FaceCount = 0;
    u32 m_FaceMax = 0;
    Face* m_Faces = nullptr;
    // The bounds, matrices and flags below are CMeshT's too: main zeroes them in the same pass as the
    // members above (one MemCpyOpt scan, memsets placed before CMeshWiiU's vtable store), and only
    // m_Work and m_Str after it.
    u8 pad_78[0x80 - 0x78];
    // The bounding box of the vertices (read by CModel::CalcBounds).
    math::Vec3 m_Min;  // 0x80
    math::Vec3 m_Max;  // 0x90
    math::Vec3 m_Center;       // 0xa0: of the bounding box
    math::Vec3 m_HalfSize;     // 0xb0
    f32 m_Radius = 0.0f;       // 0xc0: the length of m_HalfSize
    u8 pad_c4[0xd0 - 0xc4];
    math::Vec3 m_WorldCenter;  // 0xd0: m_Center through m_Matrix
    // A move not yet applied to the vertices (ApplyTranslate).
    math::Vec3 m_Translate;    // 0xe0
    // The point the segment queries take as the mesh's centre (moved back by ApplyTranslate).
    math::Vec3 m_Origin;       // 0xf0
    // The third vector of the file's mesh header, after the move (CMeshWiiU::Load).
    math::Vec3 m_OriginExtra;  // 0x100
    math::Mtx43 m_InvMatrix;   // 0x110: the inverse of m_Matrix
    math::Mtx43 m_Matrix;      // 0x150
    // m_Matrix is neither the identity nor a scale (CCollisionScene::BuildFaceLists then bounds
    // the mesh by the sphere at m_WorldCenter instead of the box).
    bool m_IsTransformed = false;  // 0x190
    bool m_IsScaled = false;       // 0x191: m_Matrix is a scale only
    bool m_IsNonUniform = false;   // 0x192: with different scales per axis
    u8 pad_193;
    f32 m_Scale = 0.0f;            // 0x194: the largest scale

    // The collision group the mesh belongs to (CCollisionScene's group table).
    u16 m_Group = 0;  // 0x198
    u8 pad_19a[0x19c - 0x19a];
    // Set while the mesh's collision is switched off (the default mesh starts with it set).
    // FAKE: union reads the full 32-bit word while writes update bit 0 (matches
    // HitObj::checkMeshPassThrough, SetDisableMeshCollision, and CollisionMap::createYLimit).
    struct DisabledFlag {
        union {
            u32 raw = 0;
            struct {
                u32 bit : 1;
                u32 pad : 31;
            };
        };
        explicit operator bool() const { return raw != 0; }
        bool operator!() const { return raw == 0; }
        DisabledFlag& operator=(u32 value) {
            bit = value;
            return *this;
        }
    };
    DisabledFlag m_Disabled;  // 0x19c
    // 1 for a mesh that CollisionMap::addMesh moves into the field's model.
    s32 m_Kind = 0;  // 0x1a0
    u8 pad_1a4[0x1a8 - 0x1a4];
};
static_assert(sizeof(CMeshT) == 0x1b0, "CMeshT layout");
static_assert(offsetof(CMeshT, m_Radius) == 0xc0, "CMeshT layout");
static_assert(offsetof(CMeshT, m_IsTransformed) == 0x190, "CMeshT layout");
static_assert(offsetof(CMeshT, m_Kind) == 0x1a0, "CMeshT layout");
static_assert(sizeof(CMeshT::Vertex) == 0x10, "CMeshT::Vertex layout");
static_assert(sizeof(CMeshT::Face) == 0x20, "CMeshT::Face layout");
static_assert(offsetof(CMeshT::Face, m_Normal) == 0x10, "CMeshT::Face layout");

class CMeshWiiU : public CMeshT {
public:
    // Inlined. The body's second clear of the two arrays is main's: m_Faces cuts the base's memset of
    // [0x60,0x78) to 16 bytes and m_Vertices stays as its own store after it.
    CMeshWiiU() {
        m_Vertices = nullptr;
        m_Faces = nullptr;
    }
    virtual ~CMeshWiiU();
    virtual void Load(const void* data);
    virtual void Allocate(u32 vertexCount, u32 faceCount);
    virtual void Free();
    virtual void* GetWork() { return m_Work; }

    // Sets m_Matrix and the flags and inverse made from it (0x710020f654).
    void SetMatrix(const math::Mtx43& mtx);
    // The matrix that takes the faces' normals to the world (0x710020fd10).
    void GetNormalMatrix(math::Mtx43* out) const;
    // Sets the bounding box and what is made from it (0x710020feb0).
    void SetBounds(const math::Vec3& min, const math::Vec3& max);
    // Moves the vertices and bounds by m_Translate and clears it (0x710020ffc8).
    void ApplyTranslate();
    // m_Center, m_WorldCenter, m_HalfSize and m_Radius from the box (inlined in the two above).
    void UpdateBounds();

    void* m_Work = nullptr;
    std::string m_Str;  // 0x1b0: assigned "" in CModelWiiU::GetMesh's dummy mesh
    u8 pad_1c8[0x8];
};
static_assert(sizeof(CMeshWiiU) == 0x1d0, "CMeshWiiU layout");
static_assert(offsetof(CMeshWiiU, m_Str) == 0x1b0, "CMeshWiiU layout");
