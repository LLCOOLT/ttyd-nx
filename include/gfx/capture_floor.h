#pragma once

// gfx::CaptureFloor: captures the floor into four pairs of 128x128 textures. The members are
// named after the texture formats.

#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util_mixin.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

/** Captures the floor into small textures, which other materials show. */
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

    /** The steps in which one floor after the other is captured (calc). */
    enum State {
        STATE_IDLE = 0,
        STATE_LOOK_DOWN = 1,    // points the camera down at the current floor; the first step
        STATE_WAIT_CAMERA = 2,  // waits until the camera is there
        STATE_COPY = 3,         // draw copies the frame
        STATE_NEXT = 4,         // brings the camera back and goes on to the next floor
    };
    s32 m_State = STATE_IDLE;  // 0x5b0
    s32 m_FloorCount = 0;   // 0x5b4: of the "クルリン床" map objects found, at most 2
    s32 m_BufferIndex = 0;  // 0x5b8: of the texture pair drawn into
    u8 pad_5bc[0x5c0 - 0x5bc];
    /** The textures a floor is shown with. */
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
