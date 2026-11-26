#pragma once

// Render objects that the gfx natives look up by name in the renderer (gfx::Renderer::find) and
// set directly. The class names and bases are RTTI's; only the members the natives use are mapped,
// and their names follow the natives (NAME_PROVENANCE.md). Each class declares its destructor out
// of line: the classes are defined in units not decompiled yet, which hold their vtables and
// typeinfo.

#include <memory>

#include "gfx/house_door_filter.h"
#include "gfx/scene_obj.h"
#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util_mixin.h"
#include "math/vector.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

// "EventFilter": the event scripts' full-screen filter (fills, masks and the dark frame).
class EventFilter : public ScreenSpaceObj {
public:
    // A lit circle in the dark frame.
    struct DarkFrame {
        nn::util::Float3 m_Position;  // 0x00
        f32 m_Radius;                 // 0x0c
    };
    // How a layer fills the screen.
    enum FillType {
        FILL_NONE = 0,
        FILL_COLOR = 1,
        FILL_BG = 2,
    };
    // One of the two layers of the filter.
    struct Layer {
        f32 m_Brightness;                 // 0x00
        u8 pad_04[0x10 - 0x04];
        nn::util::Vector3fType m_Color;   // 0x10
        f32 m_Alpha;                      // 0x20
        u8 pad_24[0x28 - 0x24];
        s32 m_FillType;                   // 0x28: a FillType
        u8 pad_2c[0x30 - 0x2c];
    };
    static const s32 LAYER_COUNT = 2;
    static const s32 DARK_FRAME_MAX = 256;

    ~EventFilter() override;
    // Draws the filter in the stage m_DrawStage names (0x7100398a08; name from its lambdas).
    void drawCore(CommandBuffer& buffer);

    u8 pad_614[0xb90 - 0x614];
    DarkFrame m_DarkFrames[DARK_FRAME_MAX];      // 0x0b90
    nn::util::Vector3fType m_SpecialDarkColor;    // 0x1b90
    f32 m_SpecialDarkAlpha;                       // 0x1ba0
    bool m_UsesSpecialDarkFrame;                  // 0x1ba4
    s32 m_DarkFrameCount;                         // 0x1ba8: the index of the last one added
    u8 pad_1bac[0x1bb0 - 0x1bac];
    Layer m_Layers[LAYER_COUNT];                  // 0x1bb0
    s32 m_MaskMode;                               // 0x1c10
    s32 m_PassMode;                               // 0x1c14
    // What drawCore draws: 0 after the post-processing and over the forward effects, 1 over the
    // opaque scene, 2 in the filter's own place (draw).
    s32 m_DrawStage;                              // 0x1c18
    bool m_NoDepthTestWhenMask;                   // 0x1c1c
    u8 pad_1c1d[0x1d40 - 0x1c1d];
    s32 m_LayerCount;                             // 0x1d40
};

// The stencil shadows of the map (the world's graphics object keeps one).
class StencilShadowObj : public RenderObj {
public:
    ~StencilShadowObj() override;  // 0x710036bfc8

    u8 pad_598[0xff0 - 0x598];
    f32 m_Darkness;  // 0xff0
};

// "OceanFog": a fog shaped by a mesh.
class ShapedFog : public ScreenSpaceObj {
public:
    // The fog's modes; the alphas are set only in MODE_ALPHA.
    static const s32 MODE_DEFAULT = 0;
    static const s32 MODE_ALPHA = 1;

    ~ShapedFog() override;

    u8 pad_614[0xc80 - 0x614];
    s32 m_Mode;               // 0xc80
    u8 pad_c84[0xda0 - 0xc84];
    f32 m_Alpha;              // 0xda0
    f32 m_HeightAlphaBegin;   // 0xda4
    f32 m_HeightAlphaEnd;     // 0xda8
    f32 m_HeightAlphaBase;    // 0xdac
};

// "CaptureImage": copies the scene into an image that a model's material can show.
class CaptureImage : public ScreenSpaceObj, private UtilMixin {
public:
    ~CaptureImage() override;

    // Captures the scene at the next frame, `copyType` choosing what is copied.
    void requestCapture(s32 copyType) {
        m_CopyType = copyType;
        if (!m_IsCaptureRequested) {
            if (m_IsCaptured) {
                m_IsCaptured = false;
            }
            m_CreateMaskType = 0;
            m_ExtMaskType = 0;
            m_IsCaptureRequested = true;
            m_CaptureIndex = m_StackIndex;
        }
    }

    // Shows the captured image on material `material` (all of them when null) of model `model`
    // in scene `scene` (0x71009cdeac).
    void setToModel(const char* model, const char* scene, const char* material, const char* suffix,
                    bool useStackTex);

    u8 pad_630[0x860 - 0x630];
    s32 m_CopyType;             // 0x860
    u8 pad_864[0x868 - 0x864];
    s32 m_CreateMaskType;       // 0x868
    s32 m_ExtMaskType;          // 0x86c
    s32 m_StackIndex;           // 0x870: 0 or 1
    s32 m_CaptureIndex;         // 0x874
    bool m_IsCaptureRequested;  // 0x878
    bool m_IsCaptured;          // 0x879
    u8 pad_87a[0x880 - 0x87a];
    math::Vec4 m_Viewport;      // 0x880: x, y, width, height
    u8 pad_890[0x8a0 - 0x890];
    bool m_IsCleared;           // 0x8a0
    u8 pad_8a1[0xa29 - 0x8a1];
    bool m_UsesViewport;        // 0xa29
};

// "CaptureImageUI": the capture of the 2D layer (src/gfx/capture_image_ui.cpp).
class CaptureImageUI : public ScreenSpaceObj, private UtilMixin {
public:
    ~CaptureImageUI() override;                 // 0x710094cf28
    void calc() override;                       // 0x710094d0d8
    // Draws the scene's elements collected with flag 0x80 into the "CaptureImage" target
    // (0x710094d110).
    void draw(CommandBuffer& buffer) override;

    SceneObj* m_Scene;          // 0x630: the 2D layer's scene
    u8 pad_638[0x640 - 0x638];
    bool m_IsCaptureRequested;  // 0x640
};

// "OverWriteColor": paints the scene over with a colour that blends in along a direction.
class OverWriteColor : public ScreenSpaceObj, private UtilMixin {
public:
    ~OverWriteColor() override;
    // Paints the scene over (0x71009eb8ec; name from its lambda, the flag is not traced).
    void _drawCore(CommandBuffer& buffer, bool afterReflection);

    u8 pad_630[0x730 - 0x630];
    nn::util::Vector3fType m_Position;    // 0x730
    f32 m_Azimuth;                  // 0x740
    f32 m_Altitude;                 // 0x744
    f32 m_BlendWidth;               // 0x748
    f32 m_BlendPower;               // 0x74c
    f32 m_WaveFrequency;            // 0x750
    f32 m_WaveAmplitude;            // 0x754
    f32 m_WaveSpeed;                // 0x758
    u8 pad_75c[0x760 - 0x75c];
    nn::util::Vector3fType m_SeedOffset;  // 0x760
    f32 m_PositionOffset;           // 0x770
    bool m_EnablesAxisZBlend;       // 0x774
    u8 pad_775[0x780 - 0x775];
    bool m_EnablesBlendEX;          // 0x780
    bool m_EnablesBlendTexture;     // 0x781
    bool m_IsFillMode;              // 0x782
};

// "EventFeedbackBlurFilter": the blur the envBlur natives switch on for a time.
class EventFeedbackBlurFilter : public ScreenSpaceObj {
public:
    // How long the blur lasts.
    static const s32 MODE_CONTINUOUS = 0;
    static const s32 MODE_ONCE = 1;

    ~EventFeedbackBlurFilter() override;  // 0x7100950bdc

    u8 pad_614[0x620 - 0x614];
    std::shared_ptr<Shader> m_Shader;       // 0x620: "filter"/"event_feedbackblur"
    nn::gfx::DescriptorSlot m_SamplerSlot;  // 0x630
    nn::gfx::Sampler m_Sampler;             // 0x638
    u8 pad_6b0[0x6b8 - 0x6b0];
    UniformBuffer m_UniformBuffer;          // 0x6b8
    s32 m_Msec;           // 0x758
    s32 m_Mode;           // 0x75c
    f32 m_Elapsed;        // 0x760: in msec
    bool m_IsActive;      // 0x764
    bool m_IsCaptured;    // 0x765
    bool m_IsStarting;    // 0x766
};

// "DarknessFilter": darkness with a lit circle around a point.
class DarknessFilter : public ScreenSpaceObj, private UtilMixin {
public:
    ~DarknessFilter() override;

    u8 pad_630[0xe2c - 0x630];
    f32 m_LightIntensity;                 // 0xe2c
    u8 pad_e30[0xe60 - 0xe30];
    nn::util::Vector3fType m_LightPosition;  // 0xe60
    f32 m_LightRadius;                    // 0xe70
};

// "PlayerSilhouette" and the other silhouettes of characters behind the map.
namespace filters {
class Silhouette : public ScreenSpaceObj {
public:
    ~Silhouette() override;  // 0x7100368be8

    // The fix modes of FixPlayerSilhouette.
    static const s32 FIX_RELEASED = 2;
    static const s32 FIX_FIXED = 3;

    void setThreshold(f32 threshold) {
        m_ThresholdBegin = threshold;
        m_ThresholdEnd = threshold + 0.01f;
    }

    u8 pad_614[0x70c - 0x614];
    f32 m_FadeAlpha;       // 0x70c
    f32 m_FadeTime;        // 0x710
    f32 m_FadeElapsed;     // 0x714
    u8 pad_718[0x71c - 0x718];
    f32 m_ThresholdBegin;  // 0x71c
    f32 m_ThresholdEnd;    // 0x720
    s32 m_FadeState;       // 0x724
    u8 pad_728[0x7f0 - 0x728];
    // Called before the silhouette is drawn (wld::GfxObj draws the deferred effects with it; the
    // name is provisional).
    std::function<void(CommandBuffer&)> m_PreDraw;  // 0x7f0
    u8 pad_820[0x8e0 - 0x820];
    // Gives the screen position the silhouette is centred on (provisional name).
    std::function<void(s32&, s32&)> m_GetScreenPos;  // 0x8e0
    u8 pad_910[0x990 - 0x910];
    s32 m_FixMode;         // 0x990
};

// "FXAA": the anti-aliasing pass, which also applies the sepia filter.
class Fxaa : public ScreenSpaceObj {
public:
    ~Fxaa() override;  // 0x710025595c
    // Writes the next constant buffer: the texel size of the screen, the luma weights and the
    // sepia colour (0x7100255ab4).
    void calc() override;
    void draw(CommandBuffer& buffer) override;  // 0x7100255c70

    u8 pad_614[0x618 - 0x614];
    // The pass without and with the sepia filter (picked by m_SepiaAlpha != 0).
    std::shared_ptr<Shader> m_Shaders[2];  // 0x618
    UniformBuffer m_Uniform;               // 0x638: the pass's constants
    f32 m_TexelScaleX;                     // 0x6d8: times the texel width of the screen
    f32 m_TexelScaleY;                     // 0x6dc
    u8 pad_6e0[0x6e8 - 0x6e0];
    nn::gfx::Sampler m_Sampler;            // 0x6e8
    u8 pad_760[0x761 - 0x760];
    bool m_UsesBt709Luma;                  // 0x761: else the BT.601 weights
    u8 pad_762[0x770 - 0x762];
    nn::util::Float3 m_SepiaColor;         // 0x770
    u8 pad_77c[0x780 - 0x77c];
    f32 m_SepiaAlpha;  // 0x780
};
}  // namespace filters

// "fldForwardDefault": the field's forward-rendered scene.
class SceneObjForwardDefault : public SceneObj {
public:
    explicit SceneObjForwardDefault(Manager& manager);          // 0x7100331a18
    ~SceneObjForwardDefault() override;                         // 0x7100331c14
    void draw(CommandBuffer& buffer) override;                  // 0x7100331d9c
    s32 _pickupCore(const element::Manager* manager) override;  // 0x7100331cd4
    // Draws the post-draw elements (shader 13) after the scene (inlined into draw).
    void _postDraw(CommandBuffer& buffer, int taskIndex);

    // In the tail padding of SceneObj.
    bool m_DrawsScene = true;           // 0x6e5: set by the constructor (provisional name)
    bool m_EnablesPostDraw = false;     // 0x6e6: the SetEnablePostDraw_ForwardDefault native
    // The scene picks the elements whose flag 0x10000 equals this (provisional name).
    bool m_PicksLateElements = false;   // 0x6e7
    nn::gfx::DepthStencilState m_DepthStencil;  // 0x6e8
};

}  // namespace gfx
