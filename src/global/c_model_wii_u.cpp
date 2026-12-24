// CModelWiiU: the meshes of a map's collision model.

#include "global/c_model_wii_u.h"

#include "global/c_mesh_wii_u.h"
#include "global/c_model.h"

#include <cmath>

/** Makes room for `count` meshes. */
void CModelWiiU::Allocate(u32 count) {
    m_MeshCount = count;
    if (count != 0) {
        m_Meshes = new CMeshWiiU[count];
    }
}

/** Reads the meshes of a collision file. */
void CModelWiiU::Load(void* stream) {
    CCollisionReader* reader = static_cast<CCollisionReader*>(stream);
    reader->Skip(8);
    u8 b[4];
    reader->Read(&b);
    reader->Skip(0x24 - 0xc);
    // FAKE: the annotations keep the order in which the bytes of the count are put together.
    u32 hi = __builtin_annotation((static_cast<u32>(b[3]) << 24) | (static_cast<u32>(b[2]) << 16), "fake");
    u32 count = __builtin_annotation(hi | (static_cast<u32>(b[1]) << 8), "fake") | static_cast<u32>(b[0]);
    Allocate(count);
    for (u32 i = 0; i < m_MeshCount; i++) {
        m_Meshes[i].Load(reader);
    }
    CalcCounts();
}

/** A stand-in mesh called "DummyMesh", which is disabled. */
CMeshT* CModelWiiU::GetMesh() {
    static CMeshWiiU s_Dummy;
    if (!s_Dummy.m_Disabled) {
        s_Dummy.SetName("DummyMesh");
        s_Dummy.m_Disabled = 1;
        s_Dummy.m_Kind = CMeshT::KIND_SHARED;
        s_Dummy.m_ObjectName = "";
    }
    return &s_Dummy;
}

/** The last virtual function; it does nothing. */
void CModelWiiU::Reserved() {}

// The correction of the octant approximation per half degree, as in the GC version.
static const f32 angleABTBL[] = {
    1.0f,
    1.273187f,
    1.27303f,
    1.272768f,
    1.272402f,
    1.271932f,
    1.271358f,
    1.270681f,
    1.269902f,
    1.269021f,
    1.268038f,
    1.266956f,
    1.265774f,
    1.2644939f,
    1.263116f,
    1.2616431f,
    1.260075f,
    1.258413f,
    1.256659f,
    1.254815f,
    1.2528811f,
    1.250859f,
    1.248752f,
    1.24656f,
    1.244285f,
    1.2419291f,
    1.239494f,
    1.236981f,
    1.234393f,
    1.2317311f,
    1.228997f,
    1.226192f,
    1.22332f,
    1.220382f,
    1.217379f,
    1.2143151f,
    1.211189f,
    1.208006f,
    1.204766f,
    1.201471f,
    1.1981241f,
    1.1947269f,
    1.191281f,
    1.1877871f,
    1.18425f,
    1.180669f,
    1.177047f,
    1.173386f,
    1.169687f,
    1.165952f,
    1.162184f,
    1.158384f,
    1.1545531f,
    1.1506931f,
    1.146806f,
    1.142893f,
    1.138957f,
    1.134998f,
    1.131018f,
    1.127019f,
    1.1230021f,
    1.118969f,
    1.11492f,
    1.110858f,
    1.106783f,
    1.102697f,
    1.098601f,
    1.094496f,
    1.090384f,
    1.086266f,
    1.082142f,
    1.078014f,
    1.0738831f,
    1.06975f,
    1.065616f,
    1.061482f,
    1.057348f,
    1.053216f,
    1.049087f,
    1.04496f,
    1.040838f,
    1.036721f,
    1.0326101f,
    1.028504f,
    1.024406f,
    1.020316f,
    1.016234f,
    1.0121599f,
    1.0080971f,
    1.004043f,
    1.0f,
};

/** Rounds half away from zero (the GC version's roundi). */
static inline s32 roundi(f32 x) {
    if (x >= 0.0f) {
        return (s32)(x + 0.5f);
    }
    return -(s32)(0.5f - x);
}

/**
 * The angle in degrees (0 at -y, turning towards +x) of the line from (x1, y1) to (x2, y2): the GC
 * version's system.c function, with its correction table.
 */
f32 angleABf(f32 x1, f32 y1, f32 x2, f32 y2) {
    f32 xdiff = x2 - x1;
    f32 ydiff = y2 - y1;
    f32 xabs = std::fabs(xdiff);
    f32 yabs = std::fabs(ydiff);
    f32 corrected;
    if (!(xabs > yabs)) {
        if (ydiff == 0.0f) {
            return 0.0f;
        }
        f32 approx = (xabs / yabs) * 45.0f;
        corrected = approx * angleABTBL[roundi(approx + approx)];
        if (ydiff >= 0.0f) {
            if (xdiff >= 0.0f) {
                return 180.0f - corrected;
            }
            return corrected + 180.0f;
        }
        if (xdiff >= 0.0f) {
            return corrected;
        }
        return 360.0f - corrected;
    }
    f32 approx = (yabs / xabs) * 45.0f;
    corrected = approx * angleABTBL[roundi(approx + approx)];
    if (xdiff >= 0.0f) {
        if (ydiff >= 0.0f) {
            return corrected + 90.0f;
        }
        return 90.0f - corrected;
    }
    if (ydiff >= 0.0f) {
        return 270.0f - corrected;
    }
    return corrected + 270.0f;
}
