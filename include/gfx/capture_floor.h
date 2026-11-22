#pragma once

// gfx::CaptureFloor (RTTI names): captures the floor into four pairs of 128x128 textures. Only the
// slot 2 override and the constructor's texture lambdas are decompiled so far; the member names
// are invented after the texture formats (NAME_PROVENANCE.md).

#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util_mixin.h"
#include "types.h"

namespace gfx {

class CaptureFloor : public RenderObj, private UtilMixin {
public:
    static const s32 BUFFER_COUNT = 2;

    explicit CaptureFloor(Manager& manager);  // 0x7100949e00
    ~CaptureFloor() override;                 // 0x710094a460

    // Nothing to wait for: the caller may delete the object at once (0x710094cbc0).
    bool destroy() override;
    void calc() override;                       // 0x710094a690 (not decompiled yet)
    void draw(CommandBuffer& buffer) override;  // 0x710094b920

    u8 pad_5b0[0x5c0 - 0x5b0];
    util::TextureSet m_Colors[BUFFER_COUNT];        // 0x5c0: R8G8B8A8
    util::TextureSet m_Masks[BUFFER_COUNT];         // 0x6f0: R8G8
    util::TextureSet m_SecondColors[BUFFER_COUNT];  // 0x820: R8G8B8A8
    util::TextureSet m_ThirdColors[BUFFER_COUNT];   // 0x950: R8G8B8A8
};

}  // namespace gfx
