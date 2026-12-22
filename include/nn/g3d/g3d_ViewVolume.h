#pragma once

// NintendoWare g3d's view volume (statically linked into main): the frustum or box a camera sees,
// for culling. 0xf0 bytes: a box and six planes (the setters work them out). The setters take the view-to-world
// matrix last (the inverse view matrix).

#include "nn/g3d/g3d_Bounding.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace nn {
namespace g3d {

class ViewVolume {
public:
    // A frustum from the vertical field of view (radians) and the aspect ratio (0x71001f2d0c).
    void SetPerspective(float fovy, float aspect, float zNear, float zFar,
                        const nn::util::MatrixRowMajor4x3fType& viewToWorld);
    // A box (0x71001f33f4).
    void SetOrtho(float top, float bottom, float left, float right, float zNear, float zFar,
                  const nn::util::MatrixRowMajor4x3fType& viewToWorld);
    // A frustum from its sides at the near plane (0x71001f2d9c).
    void SetFrustum(float top, float bottom, float left, float right, float zNear, float zFar,
                    const nn::util::MatrixRowMajor4x3fType& viewToWorld);

    // The plane at the near side (the third of the six), as gfx::cam::Viewproj::calcScreenPosForMessage
    // reads it: a normal (with a w the point's w is multiplied by) and the distance (names invented).
    const nn::util::Vector4fType& GetNearPlaneNormal() const { return m_Planes[NEAR_PLANE].normal; }
    float GetNearPlaneDistance() const { return m_Planes[NEAR_PLANE].distance; }
    // The sphere or the box is at least partly inside the volume (0x71001f3a54, 0x71001f3acc).
    bool TestIntersection(const Sphere& sphere) const;
    bool TestIntersection(const Aabb& aabb) const;

    // Sets the box and the six planes a light's or a shadow's volume is made of from the eight
    // corners of its cube (the near face first, then the far one, each from the top left and
    // round), and the plane count to 6. The box is the callers' (each computes its own). The planes
    // are those of the sides, in this order: 0/1/4, 3/7/2, 0/3/1 (near), 7/4/5, 4/7/3, 1/2/6.
    void SetBoxAndPlanes(const Aabb& box, const nn::util::Vector3fType corners[8]) {
        m_Box = box;
        SetPlanes(corners);
        m_PlaneCount = 6;
    }
    // The parts of SetBoxAndPlanes, for a caller that sets the count first (gfx::PeraObjShadow::calc).
    void SetBox(const Aabb& box) { m_Box = box; }
    void SetPlaneCount(u64 count) { m_PlaneCount = count; }
    void SetPlanes(const nn::util::Vector3fType corners[8]) {
        m_Planes[0].Set(corners[0], corners[1], corners[4]);
        m_Planes[1].Set(corners[3], corners[7], corners[2]);
        m_Planes[2].Set(corners[0], corners[3], corners[1]);
        m_Planes[3].Set(corners[7], corners[4], corners[5]);
        m_Planes[4].Set(corners[4], corners[7], corners[3]);
        m_Planes[5].Set(corners[1], corners[2], corners[6]);
    }

private:
    static constexpr int NEAR_PLANE = 2;

    Aabb m_Box;           // 0x00 (names invented)
    Plane m_Planes[6];    // 0x20
    u64 m_PlaneCount;     // 0xe0
    u8 pad_e8[0xf0 - 0xe8];

    // The planes follow the box (0x20) and the count follows the six planes (0xe0).
    static_assert(sizeof(Aabb) == 0x20 && sizeof(Plane) == 0x20);
};
static_assert(sizeof(ViewVolume) == 0xf0);

}  // namespace g3d
}  // namespace nn
