#pragma once

// gfx::OffScreenShadowObj (RTTI name; gfx::ScreenSpaceObj, private gfx::UtilMixin at 0x618): the
// drop shadow drawn from an off-screen view. Only the parameters are decompiled so far; their
// names come from the property set ("drop_shadow"), the rest of the members are not mapped yet.

#include <stddef.h>
#include <memory>

#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"

namespace gfx {

class GaussianFilter;
class SceneObjOffscreen;

class OffScreenShadowObj : public ScreenSpaceObj, private UtilMixin {
public:
    // The "drop_shadow" parameters.
    struct Params {
        // FAKE: a user-provided constructor makes Params non-POD, so its assignment copies only
        // the data size. The default member initialisers are the constructor's stores.
        Params() {}

        s32 m_BlurSamplingCount = 10;           // 0x00
        // Not properties: handed to the Gaussian filter's two passes by calc (provisional name).
        s32 m_BlurTaps[2] = {8, 8};             // 0x04
        f32 m_BlurIntensity = 1.0f;             // 0x0c
        f32 m_BlurBias = 0.0f;                  // 0x10
        s32 m_ResolutionLevel = 1;              // 0x14
        f32 m_Azimuth = 180.0f;                 // 0x18: "m_azimuth"
        f32 m_Altitude = 0.0f;                  // 0x1c: "m_altitude"
        f32 m_DropShadowDarkness = 1.0f;        // 0x20
        f32 m_MaxShadowDarknessCorrection = 0.6f;  // 0x24
        f32 m_DropShadowAmount = 0.0f;          // 0x28
        f32 m_Near = 800.0f;                    // 0x2c
        f32 m_Far = 1584.0f;                    // 0x30
        bool m_UsesDistanceFade = false;        // 0x34: "useDistanceFade"
        f32 m_FadeStartDistance = 0.0f;         // 0x38
        f32 m_FadeEndDistance = 10.0f;          // 0x3c
        f32 m_LightingBlendRate = 1.0f;         // 0x40
        f32 m_CameraOffset = 0.0f;              // 0x44
        bool m_UsesSceneShadowOffset = false;   // 0x48: "useSceneShadowOffset"
        u8 pad_49[0x50 - 0x49];
        nn::util::Vector3fType m_ShadowColor = {{0.0f, 0.0f, 0.0f, 0.0f}};  // 0x50
        bool m_UsesDistanceBlurFade = false;    // 0x60: "useDistanceBlurFade"
        f32 m_BlurFadeStartDistance = 0.0f;     // 0x64
        f32 m_BlurFadeEndDistance = 10.0f;      // 0x68
        f32 m_MaxBlurIntensity = 1.0f;          // 0x6c
        f32 m_MaxBlurBias = 0.0f;               // 0x70
        bool m_EnablesShadow = true;            // 0x74: "enableShadow"
        bool m_EnablesFrameBufferShadow = true; // 0x75: "enableFrameBufferShadow"
        bool m_UsesRangeCheck = true;           // 0x76: "useRangeCheck"
        bool m_UsesHalfBlur = true;             // 0x77: "useHalfBlur"
    };

    explicit OffScreenShadowObj(Manager& manager);  // 0x71009d663c
    ~OffScreenShadowObj() override;                 // 0x71009d7558
    // Works out the frame's parameters, the off-screen view and the blur weights, and hands the
    // light to the renderer (0x71009d7c50).
    void calc() override;
    // Draws the casters from the off-screen view, blurs them and lays the shadow over the scene
    // (0x71009d8a74).
    void draw(CommandBuffer& buffer) override;
    // A full-screen blur pass from `source`'s colours (with `fromDepth`, its depth in place of
    // colour 0) into `target`, cleared first; at half size with `half`, as a strip with `strip`
    // (0x71009d98e0).
    static void _drawBlurPass(CommandBuffer& buffer, FrameBuffer* source, FrameBuffer* target,
                              const util::Sampler& sampler, bool strip, bool fromDepth, bool half);
    // Event 0 ends the overwrite of the parameters (0x71009d9c80).
    bool onEvent(s32 event, const void* arg) override;
    // The "drop_shadow" parameters, then applies them (0x71009d9c94).
    void exchangeParams(ParamArchive& archive) override;

    std::unique_ptr<element::Manager> m_ElementManager;  // 0x630: "OffScreenShadow"
    s32 m_PickedCount = 0;   // 0x638: what draw's pickup chose
    s32 m_BufferIndex = 1;   // 0x63c: which of each buffer pair is drawn this frame
    // The shadow casters' view: colour 0 cleared to 0, colour 1 to 1, and a depth buffer.
    std::unique_ptr<FrameBuffer> m_ShadowBuffers[2];  // 0x640
    // Reset by the destructor, never built (provisional name).
    std::unique_ptr<FrameBuffer> m_SpareBuffers[2];   // 0x650
    // The two blur targets the passes ping-pong between (provisional names).
    std::unique_ptr<FrameBuffer> m_BlurBuffers[2];    // 0x660
    std::unique_ptr<FrameBuffer> m_BlurImagesA[2];    // 0x670: written by the compute blur
    std::unique_ptr<FrameBuffer> m_BlurImagesB[2];    // 0x680: written by the compute blur
    // The off-screen view's eye and the light direction calc works out (provisional names).
    nn::util::Float3 m_LightPos;        // 0x690
    nn::util::Vector3fType m_LightDir;  // 0x6a0
    // Set to Params::m_Far's default by the constructor; no reader found (provisional name).
    f32 m_DefaultFar = 1584.0f;  // 0x6b0
    u8 pad_6b4[0x6c0 - 0x6b4];
    Params m_Params;         // 0x6c0
    Params m_AppliedParams;  // 0x740: the parameters as last exchanged
    // What calc makes of m_Params and the scene's capture parameters each frame; draw reads it
    // (m_FrameParams.m_UsesDistanceFade picks the "use_distance_fade" variation,
    // m_FrameParams.m_EnablesFrameBufferShadow the receiver pass).
    Params m_FrameParams;    // 0x7c0
    // Cleared by the constructor with m_ReversesLightDir; no reader found (provisional names).
    s32 m_ReservedWord = 0;           // 0x840
    bool m_ReversesLightDir = false;  // 0x844: the OffscreenShadow_SetReverseLightDir native
    bool m_ReservedFlag = false;      // 0x845
    bool m_ReservedFlag2 = false;     // 0x846
    u8 pad_847;
    std::unique_ptr<GaussianFilter> m_GaussianFilter;  // 0x848
    SceneObjOffscreen* m_Scene = nullptr;        // 0x850: "offScreenScene", set by wld::GfxObj
    UniformBuffer m_Constants;                   // 0x858: 0x30 bytes, slot 12 of the vertex and pixel stages
    nn::gfx::BlendState m_ReceiverBlend;              // 0x8f8
    nn::gfx::DepthStencilState m_CasterDepthStencil;  // 0x920
    nn::gfx::DepthStencilState m_BlurDepthStencil;    // 0x93c
    nn::gfx::DepthStencilState m_ReceiverDepthStencil;  // 0x958
    nn::gfx::RasterizerState m_CasterRasterizer;      // 0x974
    util::Sampler m_ShadowSampler;   // 0x9a8: colour 0 of the shadow view, texture 0x18
    util::Sampler m_ShadowSampler2;  // 0xa28: colour 1 of the shadow view, texture 0x19
    util::Sampler m_BlurSampler;     // 0xaa8: what the blur passes read with
    util::Sampler m_ImageSampler;    // 0xb28: what the compute blur reads with
    std::shared_ptr<Shader> m_ReceiverShader;      // 0xba8: "receive_shadow"
    std::shared_ptr<Shader> m_ReceiverFadeShader;  // 0xbb8: "receive_shadow", use_distance_fade
    bool m_IsEnabled;         // 0xbc8: OffscreenShadow_SetEnabled
    bool m_OverwritesParams;  // 0xbc9: OffscreenShadow_EnableOverwriteParams
    bool m_TightClipsFar;     // 0xbca: OffscreenShadow_TightClipFar
    // Set by the constructor: calc fits the off-screen view to the scene camera's field of view
    // instead of looking from the origin along the light (provisional name).
    bool m_FitsCameraView;    // 0xbcb
    // draw skips the blur and shadow passes, leaving only the receiver (provisional name).
    bool m_SkipsBlur;         // 0xbcc
};
static_assert(sizeof(OffScreenShadowObj) == 0xbd0, "OffScreenShadowObj layout");
static_assert(offsetof(OffScreenShadowObj, m_ElementManager) == 0x630, "OffScreenShadowObj layout");
static_assert(offsetof(OffScreenShadowObj, m_LightPos) == 0x690, "OffScreenShadowObj layout");
static_assert(offsetof(OffScreenShadowObj, m_Scene) == 0x850, "OffScreenShadowObj layout");
static_assert(offsetof(OffScreenShadowObj, m_BlurSampler) == 0xaa8, "OffScreenShadowObj layout");
static_assert(offsetof(OffScreenShadowObj, m_SkipsBlur) == 0xbcc, "OffScreenShadowObj layout");
static_assert(sizeof(OffScreenShadowObj::Params) == 0x80, "OffScreenShadowObj::Params layout");
static_assert(offsetof(OffScreenShadowObj::Params, m_DropShadowAmount) == 0x28, "OffScreenShadowObj::Params layout");
static_assert(offsetof(OffScreenShadowObj::Params, m_UsesDistanceBlurFade) == 0x60,
              "OffScreenShadowObj::Params layout");
static_assert(offsetof(OffScreenShadowObj::Params, m_UsesHalfBlur) == 0x77, "OffScreenShadowObj::Params layout");

}  // namespace gfx
