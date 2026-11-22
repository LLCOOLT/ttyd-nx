#pragma once

// gfx::HouseDoorFilter (RTTI: gfx::ScreenSpaceObj, private gfx::UtilMixin at 0x618): blends the
// "CaptureImage" render object's picture over the scene through a stencil mask of the house-door
// shapes ("housedoor"/"blend_capture" shader). Only the members that decompiled code uses are
// mapped; their names are invented (NAME_PROVENANCE.md).

#include <memory>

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

class HouseDoorFilter : public ScreenSpaceObj, private UtilMixin {
public:
    // The constant buffer of the shader (not mapped yet).
    struct Params {
        f32 m_Values[2];
    };

    explicit HouseDoorFilter(Manager& manager);  // 0x7100a794b4
    ~HouseDoorFilter() override;                 // 0x7100a79a48

    void draw(CommandBuffer& buffer) override;  // 0x7100a7a00c

    // Writes the stencil mask where the scene's elements of shader type 13 are (inlined into draw).
    void _writeStencilMask(CommandBuffer& buffer);

    SceneObj* m_Scene;                    // 0x630: the scene whose elements make the mask
    std::shared_ptr<Shader> m_Shader;     // 0x638
    void* pad_648;                        // 0x648: zeroed, not read by the decompiled functions
    util::Sampler m_Sampler;              // 0x650: linear filters
    nn::gfx::BlendState m_Blend;          // 0x6d0
    UniformBuffer m_UniformBuffer;        // 0x6f8
    bool m_IsEnabled;                     // 0x798: draw does nothing without it
    u8 pad_799[0x7f4 - 0x799];
    nn::gfx::DepthStencilState m_MaskWrite;    // 0x7f4: writes stencil 1 where the depth test passes
    nn::gfx::DepthStencilState m_MaskEqual;    // 0x810: draws where the stencil is 1, clearing it
    nn::gfx::DepthStencilState m_MaskNotEqual; // 0x82c: draws where the stencil is not 1, clearing it
    u8 pad_848[0x850 - 0x848];
};

}  // namespace gfx
