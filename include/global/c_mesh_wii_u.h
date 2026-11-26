#pragma once

// The triangle mesh of the collision data (global-namespace classes from RTTI: CMeshT and the
// CMeshWiiU that reads the Wii U collision format). The mesh owns a vertex array and a face array.

#include "math/vector.h"
#include "types.h"

class CMeshT {
public:
    static const u32 NAME_SIZE = 0x40;

    // 16 bytes per vertex, 32 per face; neither is read by the code decompiled so far.
    struct Vertex {
        u8 pad_00[0x10];
    };
    struct Face {
        u8 pad_00[0x20];
    };

    virtual ~CMeshT();
    // Reads the mesh from collision data (CMeshWiiU: 0x710021012c).
    virtual void Load(const void* data) = 0;
    // Sets up the vertex and face arrays (CMeshWiiU: 0x7100211900).
    virtual void Allocate(u32 vertexCount, u32 faceCount) {}
    // Frees the vertex and face arrays (CMeshWiiU: 0x7100211ad4).
    virtual void Free() {}
    virtual void SetName(const char* name);  // 0x710020f62c
    virtual const char* GetName() { return m_Name; }
    virtual void* GetWork() { return nullptr; }

    char m_Name[NAME_SIZE];
    u8 pad_48[0xC];
    u32 m_VertexCount;
    u32 m_VertexMax;
    Vertex* m_Vertices;
    u32 m_FaceCount;
    u32 m_FaceMax;
    Face* m_Faces;
};

class CMeshWiiU : public CMeshT {
public:
    virtual ~CMeshWiiU();
    virtual void Load(const void* data);
    virtual void Allocate(u32 vertexCount, u32 faceCount);
    virtual void Free();
    virtual void* GetWork() { return m_Work; }

    u8 pad_78[0x80 - 0x78];
    // The bounding box of the vertices (read by CModel::CalcBounds).
    math::Vec3 m_Min;  // 0x80
    math::Vec3 m_Max;  // 0x90
    u8 pad_a0[0x198 - 0xa0];
    // The collision group the mesh belongs to (CCollisionScene's group table).
    u16 m_Group;  // 0x198
    u8 pad_19a[0x19c - 0x19a];
    // Set while the mesh's collision is switched off (the default mesh starts with it set).
    u32 m_Disabled : 1;  // 0x19c
    u32 pad_19c : 31;
    u8 pad_1a0[0x1a8 - 0x1a0];
    void* m_Work;
    bool m_OwnsBuffer : 1;
    u8 pad_1b1[0xF];
    u8* m_Buffer;
    u8 pad_1c8[0x8];
};
