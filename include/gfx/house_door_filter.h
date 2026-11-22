#pragma once

// gfx::HouseDoorFilter (RTTI: gfx::ScreenSpaceObj, private gfx::UtilMixin at 0x618): blends the
// "CaptureImage" render object's picture over the scene through a stencil mask of the house-door
// shapes ("housedoor"/"blend_capture" shader). Only the members that decompiled code uses are
// mapped; their names are invented (NAME_PROVENANCE.md).

#include <memory>
#include <string>
#include <vector>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class SceneObj;
namespace models {
class DefaultObj;
}

class HouseDoorFilter : public ScreenSpaceObj, private UtilMixin {
public:
    // The constant buffer of the shader (not mapped yet).
    struct Params {
        f32 m_Values[2];
    };

    // A fade of the filter's alpha from m_BeginAlpha to m_EndAlpha (0x14 bytes; end() resets
    // both with a fresh one).
    struct Fade {
        f32 m_BeginAlpha = 0.0f;  // 0x00
        f32 m_EndAlpha = 1.0f;    // 0x04
        f32 m_Time = 0.0f;        // 0x08: in seconds
        f32 m_Elapsed = 0.0f;     // 0x0c
        bool m_IsActive = false;  // 0x10
    };

    // The fades of m_FadeType.
    static const s32 FADE_NORMAL = 1;
    static const s32 FADE_BAKE = 2;

    explicit HouseDoorFilter(Manager& manager);  // 0x7100a794b4
    ~HouseDoorFilter() override;                 // 0x7100a79a48

    void draw(CommandBuffer& buffer) override;  // 0x7100a7a00c

    // Shows the whole map again (0x7100a7ab24).
    void showMapAll();
    // Hides the map shapes outside the capture mask (0x7100a7ac88).
    void hideMapShapeNotCaptureMask();
    // Ends the filter: the fades are reset, the map shown again and the bake fades of
    // m_BakeFadeModel undone (0x7100a7a9f0).
    void end();

    // Writes the stencil mask where the scene's elements of shader type 13 are (inlined into draw).
    void _writeStencilMask(CommandBuffer& buffer);

    SceneObj* m_Scene;                    // 0x630: the scene whose elements make the mask
    std::shared_ptr<Shader> m_Shader;     // 0x638
    void* pad_648;                        // 0x648: zeroed, not read by the decompiled functions
    util::Sampler m_Sampler;              // 0x650: linear filters
    nn::gfx::BlendState m_Blend;          // 0x6d0
    UniformBuffer m_UniformBuffer;        // 0x6f8
    bool m_IsFading;                      // 0x798: draw does nothing without it
    u8 pad_799[0x79c - 0x799];
    Fade m_Fade;              // 0x79c: FADE_NORMAL's
    Fade m_BakeFade;          // 0x7b0: FADE_BAKE's
    s32 m_FadeType;           // 0x7c4
    // The model whose materials m_BakeFadeMaterials are bake-faded, and those materials' names.
    models::DefaultObj* m_BakeFadeModel;            // 0x7c8
    std::vector<std::string> m_BakeFadeMaterials;   // 0x7d0
    // The model of the door, null for the whole map.
    models::DefaultObj* m_DoorShape;      // 0x7e8
    s32 m_StencilMaskMode;                // 0x7f0
    nn::gfx::DepthStencilState m_MaskWrite;    // 0x7f4: writes stencil 1 where the depth test passes
    nn::gfx::DepthStencilState m_MaskEqual;    // 0x810: draws where the stencil is 1, clearing it
    nn::gfx::DepthStencilState m_MaskNotEqual; // 0x82c: draws where the stencil is not 1, clearing it
    f32 m_ExtAlphaExponent;               // 0x848
    bool m_UsesExtAlphaFade;              // 0x84c
};

}  // namespace gfx
