#pragma once

// gfx::CaptureFloor (RTTI name): captures the floor into four pairs of 128x128 textures. The members are
// named after the texture formats.

#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util_mixin.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

class CaptureFloor : public RenderObj, private UtilMixin {
public:
    static const s32 BUFFER_COUNT = 2;

    explicit CaptureFloor(Manager& manager);
    ~CaptureFloor() override;

    /** Nothing to wait for: the caller may delete the object at once. */
    bool destroy() override;
    /** Steps the capture of each floor: camera down at it, wait, copy (draw), camera back. */
    void calc() override;
    void draw(CommandBuffer& buffer) override;
    /**
     * Finds the turning floors ("クルリン床通常", "クルリン床金属") among the map's objects and keeps their positions and
     * rotations, and the size of the first one.
     */
    void findFloorMobjs();
    /** Works the captured textures into their final form and binds them to the floors' materials. */
    void initializeTextures();

    // 1 once findFloorMobjs found a floor.
    s32 m_State = 0;        // 0x5b0
    s32 m_FloorCount = 0;   // 0x5b4: of the "クルリン床" map objects found, at most 2
    s32 m_BufferIndex = 0;  // 0x5b8: of the texture pair drawn into
    u8 pad_5bc[0x5c0 - 0x5bc];
    enum TextureKind {
        TEXTURE_COLOR = 0,         // 0x5c0: R8G8B8A8
        TEXTURE_MASK = 1,          // 0x6f0: R8G8
        TEXTURE_SECOND_COLOR = 2,  // 0x820: R8G8B8A8
        TEXTURE_THIRD_COLOR = 3,   // 0x950: R8G8B8A8
        TEXTURE_KIND_COUNT = 4,
    };
    // The textures of each kind, one per buffer.
    util::TextureSet m_Textures[TEXTURE_KIND_COUNT][BUFFER_COUNT];  // 0x5c0
    static const s32 FLOOR_COUNT = 2;
    nn::util::Vector3fType m_FloorSize;                   // 0xa80: of the first floor's bounding box
    nn::util::Vector3fType m_FloorPositions[FLOOR_COUNT];  // 0xa90
    nn::util::Vector3fType m_FloorRotations[FLOOR_COUNT];  // 0xab0: in radians
};
static_assert(sizeof(CaptureFloor) == 0xad0, "CaptureFloor layout");
static_assert(offsetof(CaptureFloor, m_State) == 0x5b0, "CaptureFloor layout");
static_assert(offsetof(CaptureFloor, m_FloorRotations) == 0xab0, "CaptureFloor layout");

}  // namespace gfx
