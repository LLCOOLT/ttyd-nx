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

class Camera;
class SceneObj;
namespace models {
class DefaultObj;
}

class HouseDoorFilter : public ScreenSpaceObj, private UtilMixin {
public:
    // The constant buffer of the shader (not mapped yet).
    struct Params {
        f32 m_Unused;  // 0x00
        f32 m_Alpha;   // 0x04: multiplied into the alpha of the captured picture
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

    // What m_StencilMaskMode picks: the picture is drawn where the mask is, where it is not, or
    // over the whole screen (the mask is not written then).
    static const s32 STENCIL_MASK_INSIDE = 0;
    static const s32 STENCIL_MASK_OUTSIDE = 1;
    static const s32 STENCIL_MASK_NONE = 2;

    // The fades of m_FadeType.
    static const s32 FADE_NORMAL = 1;
    static const s32 FADE_BAKE = 2;

    explicit HouseDoorFilter(Manager& manager);  // 0x7100a794b4
    ~HouseDoorFilter() override;                 // 0x7100a79a48

    void draw(CommandBuffer& buffer) override;  // 0x7100a7a00c
    // Advances the fades and writes the alpha to the constants (0x7100a79dc0).
    void calc() override;
    // EVENT_RESET ends the filter at once (without showing the map again) (0x7100a79cf4).
    bool onEvent(s32 event, const void* arg) override;

    // The render object event onEvent handles.
    static const s32 EVENT_RESET = 1;

    // Bake-fades the materials of `model` whose shader has "use_bake_blend" (0x7100a7a710).
    void setBakeFadeModel(models::DefaultObj* model);
    // Shows the shapes of `model` bound to the bone `bone` or a bone under it (all of them for
    // the root); nothing when either is null, and `this` is not read (0x7100a7ad9c).
    void showBoneShapes(models::DefaultObj* model, const char* bone);
    // Shows the shapes of the bone `bone` on the map model `mapModel` and then on the door
    // (script HouseDoorFilterShowMapShape; inlined there).
    void showMapShape(models::DefaultObj* mapModel, const char* bone);
    // Shows the whole map again (0x7100a7ab24).
    void showMapAll();
    // Hides the map shapes outside the capture mask (0x7100a7ac88).
    void hideMapShapeNotCaptureMask();
    // Ends the filter: the fades are reset, the map shown again and the bake fades of
    // m_BakeFadeModel undone (0x7100a7a9f0).
    void end();

    // Writes the stencil mask where the scene's elements of shader type 13 are (inlined into draw).
    void _writeStencilMask(CommandBuffer& buffer);

    SceneObj* m_Scene = nullptr;          // 0x630: the scene whose elements make the mask
    Camera* m_Camera = nullptr;           // 0x638: the view the mask is drawn from
    std::shared_ptr<Shader> m_Shader;     // 0x640: "housedoor"/"blend_capture"
    util::Sampler m_Sampler;              // 0x650: linear filters
    nn::gfx::BlendState m_Blend;          // 0x6d0
    UniformBuffer m_UniformBuffer;        // 0x6f8
    bool m_IsFading = false;              // 0x798: draw does nothing without it
    u8 pad_799[0x79c - 0x799];
    Fade m_Fade;              // 0x79c: FADE_NORMAL's
    Fade m_BakeFade;          // 0x7b0: FADE_BAKE's
    s32 m_FadeType = 3;       // 0x7c4
    // The model whose materials m_BakeFadeMaterials are bake-faded, and those materials' names.
    models::DefaultObj* m_BakeFadeModel;            // 0x7c8
    std::vector<std::string> m_BakeFadeMaterials;   // 0x7d0
    // The model of the door, null for the whole map.
    models::DefaultObj* m_DoorShape = nullptr;      // 0x7e8
    s32 m_StencilMaskMode = STENCIL_MASK_NONE;      // 0x7f0
    nn::gfx::DepthStencilState m_MaskWrite;    // 0x7f4: writes stencil 1 where the depth test passes
    nn::gfx::DepthStencilState m_MaskEqual;    // 0x810: draws where the stencil is 1, clearing it
    nn::gfx::DepthStencilState m_MaskNotEqual; // 0x82c: draws where the stencil is not 1, clearing it
    f32 m_ExtAlphaExponent = 1.0f;        // 0x848
    bool m_UsesExtAlphaFade = false;      // 0x84c
    bool m_Unk84d = true;                 // 0x84d
};
static_assert(sizeof(HouseDoorFilter) == 0x850, "HouseDoorFilter layout");
static_assert(offsetof(HouseDoorFilter, m_Scene) == 0x630, "HouseDoorFilter layout");
static_assert(offsetof(HouseDoorFilter, m_FadeType) == 0x7c4, "HouseDoorFilter layout");
static_assert(offsetof(HouseDoorFilter, m_UsesExtAlphaFade) == 0x84c, "HouseDoorFilter layout");
static_assert(sizeof(HouseDoorFilter::Params) == 0x8, "HouseDoorFilter::Params layout");
static_assert(offsetof(HouseDoorFilter::Params, m_Alpha) == 0x4, "HouseDoorFilter::Params layout");
static_assert(sizeof(HouseDoorFilter::Fade) == 0x14, "HouseDoorFilter::Fade layout");
static_assert(offsetof(HouseDoorFilter::Fade, m_IsActive) == 0x10, "HouseDoorFilter::Fade layout");

}  // namespace gfx
