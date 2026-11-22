#pragma once

// gfx::PeraObjShadow (RTTI names). Only the delayed deletion is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class PeraObjShadow : public RenderObj, private UtilMixin {
public:
    // Hands the object to the manager's delayed deletion (0x71009e43a0).
    bool destroy() override;
    // Draws the shadows (0x71009e6f10; name from its lambdas, the flag is not traced).
    void _drawCore(CommandBuffer& buffer, s32 taskIndex, bool afterReflection);

    // The shadow settings of one channel (the pera shadow natives' `channel`).
    struct Channel {
        u8 pad_0[0x14];
        s32 m_Darkness;                     // 0x14
        u8 pad_18[0x1c - 0x18];
        f32 m_SunShadowToOcclusion;         // 0x1c
        u8 pad_20[0x34 - 0x20];
        bool m_UsesDir;                     // 0x34
        u8 pad_35[0x38 - 0x35];
        f32 m_Azimuth;                      // 0x38
        f32 m_Altitude;                     // 0x3c
        u8 pad_40[0x70 - 0x40];
    };

    u8 pad_5b0[0x8920 - 0x5b0];
    static const s32 CHANNEL_COUNT = 2;
    Channel m_Channels[CHANNEL_COUNT];      // 0x8920
    u8 pad_8a00[0x8a16 - 0x8a00];
    bool m_UsesHighQualityForNpc;           // 0x8a16
};

}  // namespace gfx
