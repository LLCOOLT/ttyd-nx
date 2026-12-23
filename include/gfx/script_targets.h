#pragma once

// Render objects that the gfx natives look up by name in the renderer (gfx::Renderer::find) and
// set directly. The class names and bases are RTTI's; only the members the natives use are mapped,
// and their names follow the natives (NAME_PROVENANCE.md). Each class declares its destructor out
// of line: the classes are defined in units not decompiled yet, which hold their vtables and
// typeinfo.

#include <cstddef>
#include <functional>
#include <memory>
#include <vector>

#include "gfx/darkness_filter.h"
#include "gfx/house_door_filter.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/texture.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util/state.h"
#include "gfx/util_mixin.h"
#include "math/vector.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

enum SpecialMaskFlag : s32;
enum CollectType : u64;
class Camera;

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
        // The scene in monochrome at m_FillStrength (Ms. Mowz's mono_main).
        FILL_MONO = 3,
    };
    // One of the two layers of the filter.
    struct Layer {
        f32 m_Brightness = 0.0f;          // 0x00
        u8 pad_04[0x10 - 0x04];
        nn::util::Vector3fType m_Color = nn::util::Vector3f::ConstantZero;  // 0x10
        f32 m_Alpha = 0.0f;               // 0x20
        f32 m_FillStrength = 0.0f;        // 0x24: 0 to 1
        s32 m_FillType = FILL_NONE;       // 0x28: a FillType
        // Set when m_FillType was changed by the last write.
        bool m_FillTypeChanged = false;   // 0x2c
        u8 pad_2d[0x30 - 0x2d];
    };
    static const s32 LAYER_COUNT = 2;
    static const s32 DARK_FRAME_MAX = 256;

    explicit EventFilter(Manager& manager);  // 0x7100396d30
    ~EventFilter() override;                 // 0x7100397c78
    // Writes the layers' and the dark frame's constant buffers (0x710039813c).
    void calc() override;
    // Draws the filter in its own place unless the pass mode draws it elsewhere (0x71003989e8).
    void draw(CommandBuffer& buffer) override;
    // Event 1 resets the filter and hides it (0x7100399d94).
    bool onEvent(s32 event, const void* arg) override;
    // Clears the layers, the masks and the dark frames (inlined into onEvent's event 1, the
    // BeginFilter natives and ChuchurinaMonoCaptureEvent).
    void reset() {
        for (Layer& layer : m_Layers) {
            layer.m_Brightness = 0.0f;
            layer.m_Color = nn::util::Vector3f::ConstantZero;
            layer.m_Alpha = 0.0f;
            layer.m_FillStrength = 0.0f;
            layer.m_FillType = FILL_NONE;
            layer.m_FillTypeChanged = false;
        }
        m_MaskMode = 0;
        m_PassMode = 0;
        m_DrawStage = 0;
        m_LayerCount = 1;
        m_UsesSpecialDarkFrame = false;
        // FAKE: __builtin_annotation(m_DarkFrames): keeps &m_DarkFrames[0] materialized before
        // m_SpecialDarkColor so GreedyRA assigns m_EventFilter and ConstantZero to main's registers
        // and PostGenericScheduler keeps add before str.
        DarkFrame* dark = reinterpret_cast<DarkFrame*>(
            __builtin_annotation(reinterpret_cast<uintptr_t>(m_DarkFrames), "fake"));
        m_SpecialDarkColor = nn::util::Vector3f::ConstantZero;
        m_SpecialDarkAlpha = 1.0f;
        m_DarkFrameCount = -1;
        // Kept (possibly original): unroll_count(4): main's loop is unrolled by 4 from the first frame's
        // address; the default unroll forms the addresses from the last one.
#pragma clang loop unroll_count(4)
        for (s32 i = 0; i < DARK_FRAME_MAX; i++) {
            // The position and the radius are stored as one vector (as AddDarkFrameData).
            nn::util::VectorStore(reinterpret_cast<nn::util::Float4*>(&dark[i]),
                                  math::Vec4(0.0f, 0.0f, 0.0f, -1.0f));
        }
        m_NoDepthTestWhenMask = false;
    }
    // Draws the filter in the stage m_DrawStage names (0x7100398a08; name from its lambdas).
    void drawCore(CommandBuffer& buffer);
    // Marks the stencil where the masking elements are; returns whether there are any (inlined into drawCore;
    // RTTI names it).
    bool _writeStencilOnDrawMask(CommandBuffer& buffer);
    // Marks the stencil where the elements of layer `layer` are (inlined into drawCore).
    void _writeStencilOnLayerMask(CommandBuffer& buffer, s32 layer);

    // The size of the constant buffers.
    static const size_t LAYER_PARAMS_SIZE = 0x10;
    static const size_t LAYER_ALPHA_SIZE = 4;
    static const size_t LAYER_EXTRA_SIZE = 0x1f0;
    static const size_t DARK_FRAME_BUFFER_SIZE = 0x414;

    u8 pad_614[0x618 - 0x614];
    SceneObj* m_Scene;  // 0x618: whose elements the masks are drawn from
    Camera* m_Camera;   // 0x620
    std::shared_ptr<Shader> m_BrightnessShader;     // 0x628: "filter"/"brightness"
    std::shared_ptr<Shader> m_ColorShader;          // 0x638: "filter"/"event_color"
    std::shared_ptr<Shader> m_GrayscaleShader;      // 0x648: "filter"/"grayscale"
    std::shared_ptr<Shader> m_DarknessFrameShader;  // 0x658: "filter"/"darkness_frame"
    // Each layer's constant buffers: its brightness or colour, its alpha, and the rest.
    UniformBuffer m_LayerParams[LAYER_COUNT];  // 0x668
    UniformBuffer m_LayerAlphas[LAYER_COUNT];  // 0x7a8
    UniformBuffer m_LayerExtras[LAYER_COUNT];  // 0x8e8
    UniformBuffer m_DarkFrameBuffer;           // 0xa28
    nn::gfx::BlendState m_Blend;                // 0xac8: opaque
    nn::gfx::DepthStencilState m_MaskTest;      // 0xaf0: $_6, the stencil equal to 0
    nn::gfx::DepthStencilState m_MaskWrite;     // 0xb0c: $_3, 1 into the stencil bits 0-2
    // $_4 and $_5: the stencil bits 1-2 cleared where a layer's elements are, with the depth test
    // and without it (m_NoDepthTestWhenMask).
    nn::gfx::DepthStencilState m_LayerMaskWrite;         // 0xb28
    nn::gfx::DepthStencilState m_LayerMaskWriteNoDepth;  // 0xb44
    nn::gfx::BlendState m_AlphaBlend;           // 0xb60
    u8 pad_b88[0xb90 - 0xb88];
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
    u8 pad_1c1d[0x1c60 - 0x1c1d];
    std::function<void(CommandBuffer&)> m_DrawMaskCallback;  // 0x1c60
    std::function<bool()> m_MaskCallback;                    // 0x1c90
    nn::gfx::Sampler m_Sampler;              // 0x1cc0: $_7, linear filtering
    nn::gfx::DescriptorSlot m_SamplerSlot;   // 0x1d38
    s32 m_LayerCount;                             // 0x1d40
};
static_assert(sizeof(EventFilter) == 0x1d50, "EventFilter layout");
static_assert(offsetof(EventFilter, m_Scene) == 0x618, "EventFilter layout");
static_assert(offsetof(EventFilter, m_LayerAlphas) == 0x7a8, "EventFilter layout");
static_assert(offsetof(EventFilter, m_AlphaBlend) == 0xb60, "EventFilter layout");
static_assert(offsetof(EventFilter, m_MaskMode) == 0x1c10, "EventFilter layout");
static_assert(offsetof(EventFilter, m_LayerCount) == 0x1d40, "EventFilter layout");
static_assert(sizeof(EventFilter::DarkFrame) == 0x10, "EventFilter::DarkFrame layout");
static_assert(offsetof(EventFilter::DarkFrame, m_Radius) == 0xc, "EventFilter::DarkFrame layout");
static_assert(sizeof(EventFilter::Layer) == 0x30, "EventFilter::Layer layout");
static_assert(offsetof(EventFilter::Layer, m_FillTypeChanged) == 0x2c, "EventFilter::Layer layout");

// The stencil shadows of the map (the world's graphics object keeps one).
class StencilShadowObj : public ScreenSpaceObj {
public:
    explicit StencilShadowObj(Manager& manager);  // 0x710036a85c
    ~StencilShadowObj() override;  // 0x710036bfc8
    // Gathers the shadow casters and fills the skeleton blocks (0x710036ca14).
    void calc() override;
    void draw(CommandBuffer& buffer) override;          // 0x710036de50
    // Handles event 0 only (0x710036ed1c).
    bool onEvent(s32 event, const void* arg) override;
    // Builds the states the shadow volumes are drawn with (inlined into the constructor; main
    // names its lambdas).
    void _initializeVolumePrimitive();

    // The caster kinds (bone user data ShadowType 3, 4, 2 and 5). draw goes box, ellipse, circle,
    // richbox.
    enum Kind {
        KIND_BOX = 0,
        KIND_CIRCLE = 1,
        KIND_ELLIPSE = 2,
        KIND_RICHBOX = 3,
        KIND_COUNT = 4,
    };
    // The box kind's skeleton block holds 0x400 instances, the others 0x200.
    static const s32 BOX_SKELETON_SIZE = 0x10000;
    static const s32 RICH_SKELETON_SIZE = 0xc000;

    // The casters of one kind: their per-instance constants and their count.
    struct VolumeInstances {
        UniformBuffer m_Skeleton;  // 0x00
        s32 m_Count = 0;           // 0xa0
    };

    SceneObj* m_Scene = nullptr;                // 0x618
    Camera* m_Camera = nullptr;                 // 0x620
    UniformBuffer m_ParamBuffer;                // 0x628
    // Each kind's "shadow/stencil_*" programs and its casters. Shader pass 0 draws the volume faces,
    // which only mark the stencil; pass 1 is the box kind's full-screen resolve and the other kinds'
    // shaded back faces.
    std::shared_ptr<Shader> m_BoxStencilShader;       // 0x6c8
    std::shared_ptr<Shader> m_BoxShadeShader;         // 0x6d8
    VolumeInstances m_Box;                            // 0x6e8
    std::shared_ptr<Shader> m_CircleStencilShader;    // 0x790
    std::shared_ptr<Shader> m_CircleShadeShader;      // 0x7a0
    VolumeInstances m_Circle;                         // 0x7b0
    std::shared_ptr<Shader> m_EllipseStencilShader;   // 0x858
    std::shared_ptr<Shader> m_EllipseShadeShader;     // 0x868
    VolumeInstances m_Ellipse;                        // 0x878
    std::shared_ptr<Shader> m_RichBoxStencilShader;   // 0x920
    std::shared_ptr<Shader> m_RichBoxShadeShader;     // 0x930
    VolumeInstances m_RichBox;                        // 0x940
    std::shared_ptr<Shader> m_CopyShader;       // 0x9e8: filter/copy, the composite onto the lit buffer
    std::shared_ptr<Shader> m_PassShader;       // 0x9f8: filter/pass (built, not drawn with)
    models::CalcViewArg m_CasterArgs[KIND_COUNT];     // 0xa10
    nn::gfx::Sampler m_Sampler;                       // 0xd50
    nn::gfx::DescriptorSlot m_SamplerSlot;            // 0xdc8
    nn::gfx::BlendState m_VolumeBlendState;           // 0xdd0
    // The volume passes' rasterizer; draw switches its cull face per pass.
    nn::gfx::RasterizerState m_Rasterizer;         // 0xdf8
    nn::gfx::RasterizerState m_VolumeRasterizer;   // 0xe28: $_6, back faces culled, depth clip on; never bound
    // The volume passes' states: box $_7-$_9 and rich kinds $_10-$_12 ([2] of each is never
    // bound), $_13 the clear.
    nn::gfx::DepthStencilState m_VolumeStates[3];     // 0xe58
    util::VertexLayout m_VertexLayout;                // 0xeb0
    nn::gfx::Buffer m_VertexBuffer;                   // 0xee8
    nn::gfx::Buffer m_IndexBuffer;                    // 0xf30
    s32 m_VertexCount;                                // 0xf78
    s32 m_IndexCount;                                 // 0xf7c
    nn::gfx::DepthStencilState m_VolumeStates2[3];    // 0xf80
    math::Vec4 m_Color;                               // 0xfe0
    f32 m_Darkness = 0.0f;                            // 0xff0
    ColorBuffer* m_ShadowTexture;                     // 0xff8
    nn::gfx::BlendState m_DarkenBlendState;           // 0x1000
    nn::gfx::DepthStencilState m_ClearState;          // 0x1028
    u8 pad_1044[0x1050 - 0x1044];
};
static_assert(sizeof(StencilShadowObj::VolumeInstances) == 0xa8, "StencilShadowObj::VolumeInstances layout");
static_assert(offsetof(StencilShadowObj, m_Box) == 0x6e8, "StencilShadowObj layout");
static_assert(offsetof(StencilShadowObj, m_RichBox) == 0x940, "StencilShadowObj layout");
static_assert(offsetof(StencilShadowObj, m_CopyShader) == 0x9e8, "StencilShadowObj layout");
static_assert(offsetof(StencilShadowObj, m_SamplerSlot) == 0xdc8, "StencilShadowObj layout");
static_assert(offsetof(StencilShadowObj, m_VolumeRasterizer) == 0xe28, "StencilShadowObj layout");
static_assert(offsetof(StencilShadowObj, m_VolumeStates2) == 0xf80, "StencilShadowObj layout");
static_assert(offsetof(StencilShadowObj, m_ClearState) == 0x1028, "StencilShadowObj layout");
static_assert(sizeof(StencilShadowObj) == 0x1050, "StencilShadowObj layout");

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
static_assert(sizeof(ShapedFog) == 0xdb0, "ShapedFog layout");
static_assert(offsetof(ShapedFog, m_Mode) == 0xc80, "ShapedFog layout");
static_assert(offsetof(ShapedFog, m_HeightAlphaBase) == 0xdac, "ShapedFog layout");

// "CaptureImage": copies the scene into an image that a model's material can show.
class CaptureImage : public ScreenSpaceObj, private UtilMixin {
public:
    // What m_CopyType picks: the copy inside the stencil mask, outside it, or the whole screen.
    enum {
        COPY_TYPE_MASKED,
        COPY_TYPE_UNMASKED,
        COPY_TYPE_FULL,
    };

    // A capture's texture view and its descriptor slot.
    struct StackTexture {
        const nn::gfx::TextureView* m_View = nullptr;  // 0x00
        nn::gfx::DescriptorSlot m_Slot;      // 0x08
    };

    explicit CaptureImage(Manager& manager);  // 0x71009cc56c
    ~CaptureImage() override;                 // 0x71009ccfb4
    // Starts a requested capture while m_HoldsCapture is set, follows the screen size and gives
    // the monitor components of the scene's models the viewport (0x71009cd21c).
    void calc() override;
    // Clears the captures when asked, then copies the frame into the capture (0x71009cd484).
    void draw(CommandBuffer& buffer) override;
    // Event 1 ends the viewport (0x71009ce278).
    bool onEvent(s32 event, const void* arg) override;
    // Writes the stencil mask of the scene's elements of model shader 0xd (0x71009cdbc0; name
    // from its lambda's RTTI).
    void _writeStencilMask(CommandBuffer& buffer);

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
    // Draws the captured image over the scene, inside the stencil mask when `masked` is set
    // (0x71009ce29c; provisional name).
    void drawBlend(CommandBuffer& buffer, bool masked);

    SceneObj* m_Scene = nullptr;    // 0x630: whose models and elements the capture uses
    Camera* m_Camera = nullptr;     // 0x638: the view the stencil mask is drawn from
    // Write the stencil mask with and without the depth test (m_CreateMaskType 0 and 1).
    nn::gfx::DepthStencilState m_MaskDepthStencil;        // 0x640
    nn::gfx::DepthStencilState m_MaskNoDepthStencil;      // 0x65c
    // Copy inside and outside the stencil mask (COPY_TYPE_MASKED and COPY_TYPE_UNMASKED).
    nn::gfx::DepthStencilState m_InsideMaskDepthStencil;   // 0x678
    nn::gfx::DepthStencilState m_OutsideMaskDepthStencil;  // 0x694
    // Destroyed with the object; nothing in the unit sets them (types not traced).
    std::function<void()> m_Callback;   // 0x6b0
    std::function<void()> m_Callback2;  // 0x6e0
    // "filter"/"copy", by m_FlipType: v_flip 0 and 1.
    std::shared_ptr<Shader> m_CopyShaders[2];  // 0x710
    // The two captures (m_StackIndex picks the newest; provisional name).
    ColorBuffer* m_StackBuffers[2];  // 0x730: "capture_r10g10b10a2" and "capture_r10g10b10a2-1"
    StackTexture m_StackTextures[2];  // 0x740: the captures' first views
    util::Sampler m_LinearSampler;    // 0x760
    util::Sampler m_Sampler;          // 0x7e0: the sampler the captures are read with
    s32 m_CopyType;             // 0x860
    u32 m_FlipType;             // 0x864: picks m_CopyShaders
    s32 m_CreateMaskType;       // 0x868
    s32 m_ExtMaskType;          // 0x86c
    s32 m_StackIndex;           // 0x870: 0 or 1
    s32 m_CaptureIndex;         // 0x874
    bool m_IsCaptureRequested;  // 0x878
    bool m_IsCaptured;          // 0x879
    // Cleared when a model fade with a filter animation ends (fade::FadeSubModel::exec;
    // provisional name).
    bool m_HoldsCapture;        // 0x87a
    u8 pad_87b[0x880 - 0x87b];
    // A plain vector: the constructor does not clear it before setting it.
    nn::util::Vector4f m_Viewport;  // 0x880: x, y, width, height
    // The screen size m_Viewport is given in (1600 x 900).
    f32 m_ViewportScreen[2];    // 0x890
    u8 pad_898[0x8a0 - 0x898];
    bool m_IsCleared;           // 0x8a0
    std::shared_ptr<Shader> m_BlendShader;  // 0x8a8: "housedoor"/"blend_capture"
    util::Sampler m_BlendSampler;           // 0x8b8
    nn::gfx::BlendState m_BlendState;       // 0x938: drawBlend's
    UniformBuffer m_BlendConstants;         // 0x960: 8 bytes, zero, slot 4 of drawBlend's stages
    // The alpha-only blend the masked capture's second copy is drawn with.
    nn::gfx::BlendState m_AlphaBlend;       // 0xa00
    // _writeStencilMask draws the mask only while it is set (provisional name).
    bool m_WritesStencilMask;   // 0xa28
    bool m_UsesViewport;        // 0xa29
};
static_assert(sizeof(CaptureImage) == 0xa30, "CaptureImage layout");
static_assert(offsetof(CaptureImage, m_Scene) == 0x630, "CaptureImage layout");
static_assert(offsetof(CaptureImage, m_CopyShaders) == 0x710, "CaptureImage layout");
static_assert(offsetof(CaptureImage, m_CopyType) == 0x860, "CaptureImage layout");
static_assert(offsetof(CaptureImage, m_IsCleared) == 0x8a0, "CaptureImage layout");
static_assert(offsetof(CaptureImage, m_UsesViewport) == 0xa29, "CaptureImage layout");
static_assert(sizeof(CaptureImage::StackTexture) == 0x10, "CaptureImage::StackTexture layout");
static_assert(offsetof(CaptureImage::StackTexture, m_Slot) == 0x8, "CaptureImage::StackTexture layout");

// "CaptureImageUI": the capture of the 2D layer (src/gfx/capture_image_ui.cpp).
class CaptureImageUI : public ScreenSpaceObj, private UtilMixin {
public:
    // Inlined into wld::GfxObj::initialize ("CaptureImageUI").
    CaptureImageUI(Manager& manager, const InitArg& arg)
        : ScreenSpaceObj(manager, arg),
          m_Scene(nullptr),
          m_Camera(nullptr),
          m_IsCaptureRequested(false),
          m_IsCaptureKept(false) {}
    ~CaptureImageUI() override;                 // 0x710094cf28
    void calc() override;                       // 0x710094d0d8
    // Draws the scene's elements collected with flag 0x80 into the "CaptureImage" target
    // (0x710094d110).
    void draw(CommandBuffer& buffer) override;

    SceneObj* m_Scene;          // 0x630: the 2D layer's scene
    Camera* m_Camera;           // 0x638: whose constants the capture draws take
    bool m_IsCaptureRequested;  // 0x640: draw captures once and clears it
    bool m_IsCaptureKept;       // 0x641: draw captures while it is set; nothing seen sets it
};
static_assert(sizeof(CaptureImageUI) == 0x650, "CaptureImageUI layout");
static_assert(offsetof(CaptureImageUI, m_Scene) == 0x630, "CaptureImageUI layout");
static_assert(offsetof(CaptureImageUI, m_IsCaptureKept) == 0x641, "CaptureImageUI layout");

// "OverWriteColor": paints the scene over with a colour that blends in along a direction.
class OverWriteColor : public ScreenSpaceObj, private UtilMixin {
public:
    explicit OverWriteColor(Manager& manager);  // 0x71009ea934
    ~OverWriteColor() override;                 // 0x71009eb0a4
    // Follows the screen size and writes the parameters to m_UniformBuffer (0x71009eb314).
    void calc() override;
    // Paints the scene over, then, with m_EnablesBlendEX, blends the "owc_mask" decals and the
    // blend-type 1 and 2 elements in (0x71009eb430).
    void draw(CommandBuffer& buffer) override;
    // Event 1 puts back the default parameters (0x71009ebbe0).
    bool onEvent(s32 event, const void* arg) override;
    // Paints the scene over (0x71009eb8ec; name from its lambda, the flag is not traced).
    void _drawCore(CommandBuffer& buffer, bool afterReflection);
    // The blend pass of draw (name from its lambdas; inlined into draw).
    void _drawCoreExBlend(CommandBuffer& buffer, bool afterReflection);

    // The constants of constant buffer slot 12 (0x40 bytes).
    struct Params {
        nn::util::Float3 m_Position;   // 0x00: m_Position + m_SeedOffset
        f32 m_BlendWidth;              // 0x0c
        nn::util::Float3 m_Direction;  // 0x10: from m_Azimuth and m_Altitude
        f32 m_BlendPower;              // 0x1c
        f32 m_WaveFrequency;           // 0x20
        f32 m_WaveAmplitude;           // 0x24
        f32 m_WaveSpeed;               // 0x28
        f32 m_PositionOffset;          // 0x2c
        f32 m_AxisZBlend;              // 0x30: 1 or 0
        f32 m_FillMode;                // 0x34: 1 or 0
        u32 m_Reserved[2];             // 0x38
    };

    SceneObj* m_Scene;                          // 0x630: whose elements are painted
    Camera* m_Camera;                           // 0x638
    std::unique_ptr<element::Manager> m_Elements;  // 0x640: not created by the constructor
    UniformBuffer m_UniformBuffer;              // 0x648: Params
    ColorBuffer* m_LdrBuffer;                   // 0x6e8: "full_r8g8b8a8"
    ColorBuffer* m_CaptureBuffer;               // 0x6f0: "full_r10g10b10a2"
    std::shared_ptr<Shader> m_Shader;           // 0x6f8: not created by the constructor
    // "filter"/"overwrite_color_blend_ex" with option "mode" 0 and 1.
    std::shared_ptr<Shader> m_BlendExShaders[2];  // 0x708
    u8 pad_728[0x730 - 0x728];
    struct Settings {
        nn::util::Vector3fType m_Position = {};    // 0x00 (0x730)
        f32 m_Azimuth = 180.0f;                    // 0x10 (0x740)
        f32 m_Altitude = 0.0f;                     // 0x14 (0x744)
        f32 m_BlendWidth = 0.0f;                   // 0x18 (0x748)
        f32 m_BlendPower = 1.0f;                   // 0x1c (0x74c)
        f32 m_WaveFrequency = 1.0f;                // 0x20 (0x750)
        f32 m_WaveAmplitude = 0.0f;                // 0x24 (0x754)
        f32 m_WaveSpeed = 0.0f;                    // 0x28 (0x758)
        nn::util::Vector3fType m_SeedOffset = {};  // 0x30 (0x760)
        f32 m_PositionOffset = 0.0f;               // 0x40 (0x770)
        bool m_EnablesAxisZBlend = false;          // 0x44 (0x774)
    };
    Settings m_Settings;  // 0x730
    bool m_EnablesBlendEX;          // 0x780
    bool m_EnablesBlendTexture;     // 0x781
    bool m_IsFillMode;              // 0x782
    u8 pad_783[0x788 - 0x783];
    nn::gfx::BlendState m_DecalBlend;      // 0x788: mode 0, handed to the decal renderer
    nn::gfx::BlendState m_CoreBlend;       // 0x7b0: mode 6, blending target 1
    nn::gfx::BlendState m_ExBlend;         // 0x7d8: mode 7, target 0 writes RGB
    nn::gfx::BlendState m_ExBlendOpaque;   // 0x800: mode 7, target 0 replaces RGB
    nn::gfx::DepthStencilState m_StencilWrite;  // 0x828: depth test, stencil 1 written
    nn::gfx::DepthStencilState m_DepthEqual;    // 0x844: depth equal, no writes
    util::Sampler m_LinearSampler;              // 0x860
};
static_assert(sizeof(OverWriteColor) == 0x8e0, "OverWriteColor layout");
static_assert(offsetof(OverWriteColor, m_Scene) == 0x630, "OverWriteColor layout");
static_assert(offsetof(OverWriteColor, m_EnablesBlendEX) == 0x780, "OverWriteColor layout");
static_assert(offsetof(OverWriteColor, m_LinearSampler) == 0x860, "OverWriteColor layout");
static_assert(sizeof(OverWriteColor::Params) == 0x40, "OverWriteColor::Params layout");
static_assert(offsetof(OverWriteColor::Params, m_BlendPower) == 0x1c, "OverWriteColor::Params layout");
static_assert(offsetof(OverWriteColor::Params, m_FillMode) == 0x34, "OverWriteColor::Params layout");
static_assert(sizeof(OverWriteColor::Settings) == 0x50, "OverWriteColor::Settings layout");
static_assert(offsetof(OverWriteColor::Settings, m_WaveFrequency) == 0x20, "OverWriteColor::Settings layout");
static_assert(offsetof(OverWriteColor::Settings, m_EnablesAxisZBlend) == 0x44, "OverWriteColor::Settings layout");

// "EventFeedbackBlurFilter": the blur the envBlur natives switch on for a time.
class EventFeedbackBlurFilter : public ScreenSpaceObj {
public:
    // How long the blur lasts.
    static const s32 MODE_CONTINUOUS = 0;
    static const s32 MODE_ONCE = 1;

    explicit EventFeedbackBlurFilter(Manager& manager);  // 0x7100950924
    ~EventFeedbackBlurFilter() override;  // 0x7100950bdc
    // Follows the screen size and, while the blur runs, writes its strength (0x7100950cf0).
    void calc() override;
    // Blends the last capture over the frame, then captures the frame (0x7100950e44).
    void draw(CommandBuffer& buffer) override;
    bool onEvent(s32 event, const void* arg) override;  // 0x710095125c: handles none
    // Stops the blur and hides the filter when reading (0x7100951264).
    void exchangeParams(ParamArchive& archive) override;

    // The strength of the blend of the last capture.
    struct Params {
        f32 m_Rate;  // 0x00
    };

    u8 pad_614[0x618 - 0x614];
    SceneObj* m_Scene = nullptr;            // 0x618: as EventMonitorFilter's; only cleared here
    std::shared_ptr<Shader> m_Shader;       // 0x620: "filter"/"event_feedbackblur"
    nn::gfx::DescriptorSlot m_SamplerSlot;  // 0x630
    nn::gfx::Sampler m_Sampler;             // 0x638
    ColorBuffer* m_Capture;                 // 0x6b0: the manager's "capture_r10g10b10a2"
    UniformBuffer m_UniformBuffer;          // 0x6b8
    s32 m_Msec = 0;            // 0x758
    s32 m_Mode = 0;            // 0x75c
    f32 m_Elapsed = 0.0f;      // 0x760: in msec
    bool m_IsActive = false;   // 0x764
    bool m_IsCaptured = false; // 0x765
    bool m_IsStarting = false; // 0x766
};
static_assert(sizeof(EventFeedbackBlurFilter) == 0x770, "EventFeedbackBlurFilter layout");
static_assert(offsetof(EventFeedbackBlurFilter, m_Scene) == 0x618, "EventFeedbackBlurFilter layout");
static_assert(offsetof(EventFeedbackBlurFilter, m_Msec) == 0x758, "EventFeedbackBlurFilter layout");
static_assert(offsetof(EventFeedbackBlurFilter, m_IsStarting) == 0x766, "EventFeedbackBlurFilter layout");
static_assert(sizeof(EventFeedbackBlurFilter::Params) == 0x4, "EventFeedbackBlurFilter::Params layout");

// "DarknessFilter" (darkness with a lit circle around a point) is in gfx/darkness_filter.h.

// "PlayerSilhouette" and the other silhouettes of characters behind the map.
namespace filters {
class Silhouette : public ScreenSpaceObj {
public:
    // Draws the elements collected as `collectType` whose mask flag is `maskFlag` as a silhouette
    // where they are behind the map; `stencilMask` picks the stencil bits tested (0 for none)
    // (0x7100368318; the parameter names are invented).
    Silhouette(Manager& manager, CollectType collectType, SpecialMaskFlag maskFlag,
               SpecialMaskFlag hiddenMaskFlag, s32 stencilMask, bool drawsFill);
    ~Silhouette() override;  // 0x7100368be8
    // Follows the screen size and runs the fade (0x7100368efc).
    void calc() override;
    void draw(CommandBuffer& buffer) override;          // 0x71003692dc
    // Event 1 (a scene change) releases the fix and resets the threshold (0x710036a090).
    bool onEvent(s32 event, const void* arg) override;
    // Adds a mask id to the ones draw lets through (0x7100369f68).
    void addMaskId(s32 id);

    // The fix modes of FixPlayerSilhouette.
    static const s32 FIX_RELEASED = 2;
    static const s32 FIX_FIXED = 3;

    void setThreshold(f32 threshold) {
        m_ThresholdBegin = threshold;
        m_ThresholdEnd = threshold + 0.01f;
    }

    u8 pad_614[0x618 - 0x614];
    // The scene whose elements are drawn and the camera they are viewed with (set by the owner).
    SceneObj* m_Scene = nullptr;                      // 0x618
    Camera* m_Camera = nullptr;                       // 0x620
    // "filter"/"silhouette" without and with ignore_by_material_id (draw indexes them).
    // Spelled out: a default-initialised array is zeroed through a loop.
    std::shared_ptr<Shader> m_Shaders[2] = {nullptr, nullptr};  // 0x628
    std::shared_ptr<Shader> m_FillShader;             // 0x648: "filter"/"fill_color"
    UniformBuffer m_Uniform;                          // 0x658: 16 bytes
    bool m_DrawsFill;                                 // 0x6f8
    s32 m_Color[3];                                   // 0x6fc: 0-255 sRGB, 45, 30, 20
    f32 m_Alpha;                                      // 0x708: 0.75
    f32 m_FadeAlpha;       // 0x70c
    f32 m_FadeTime;        // 0x710
    f32 m_FadeElapsed;     // 0x714
    f32 m_FadeRate;        // 0x718: 0.2, scales the frame step of the fade
    f32 m_ThresholdBegin;  // 0x71c
    f32 m_ThresholdEnd;    // 0x720
    s32 m_FadeState;       // 0x724
    CollectType m_CollectType;                        // 0x728
    SpecialMaskFlag m_MaskFlag;                       // 0x730: draw's second element filter
    SpecialMaskFlag m_HiddenMaskFlag;                 // 0x734: draw's first element filter
    s32 m_StencilMask;                                // 0x738
    u8 pad_73c[0x740 - 0x73c];
    nn::gfx::BlendState m_Blend2;                     // 0x740
    u64 m_FillBlendTargetMemory;                      // 0x768
    nn::gfx::BlendState m_FillBlend;                  // 0x770
    nn::gfx::DepthStencilState m_MaskWrite;           // 0x798
    nn::gfx::DepthStencilState m_MaskTest;            // 0x7b4
    nn::gfx::DepthStencilState m_StencilTest;         // 0x7d0
    u8 pad_7ec[0x7f0 - 0x7ec];
    // Called before the silhouette is drawn (wld::GfxObj draws the deferred effects with it; the
    // name is provisional).
    std::function<void(CommandBuffer&)> m_PreDraw;  // 0x7f0
    UniformBuffer m_FillUniform;                      // 0x820: 4 bytes
    std::vector<s32> m_MaskIds;                       // 0x8c0: addMaskId
    u8 pad_8d8[0x8e0 - 0x8d8];
    // Gives the screen position the silhouette is centred on (provisional name).
    std::function<void(s32&, s32&)> m_GetScreenPos;  // 0x8e0
    nn::gfx::Sampler m_Sampler;                       // 0x910
    nn::gfx::DescriptorSlot m_SamplerSlot;            // 0x988
    s32 m_FixMode;         // 0x990
    u8 pad_994[0x998 - 0x994];
    RenderObj* m_LinkedObj;                           // 0x998: while it is hidden the silhouette fills plain
    bool m_IsInBattle;                                // 0x9a0: draw skips the mask ids
    // What wld::GfxObj::beginBattle saved for endBattle.
    bool m_SavedIsVisible;                            // 0x9a1
    u8 pad_9a2[0x9a4 - 0x9a2];
    s32 m_SavedFixMode;                               // 0x9a4
    f32 m_SavedThresholdBegin;                        // 0x9a8
    f32 m_SavedThresholdEnd;                          // 0x9ac
};
static_assert(sizeof(Silhouette) == 0x9b0, "Silhouette layout");
static_assert(offsetof(Silhouette, m_Scene) == 0x618, "Silhouette layout");
static_assert(offsetof(Silhouette, m_Alpha) == 0x708, "Silhouette layout");
static_assert(offsetof(Silhouette, m_FillBlendTargetMemory) == 0x768, "Silhouette layout");
static_assert(offsetof(Silhouette, m_GetScreenPos) == 0x8e0, "Silhouette layout");
static_assert(offsetof(Silhouette, m_SavedThresholdEnd) == 0x9ac, "Silhouette layout");

// "FXAA": the anti-aliasing pass, which also applies the sepia filter.
class Fxaa : public ScreenSpaceObj {
public:
    // Builds both passes' shaders, the constants and the sampler (0x7100255490).
    explicit Fxaa(Manager& manager);
    ~Fxaa() override;  // 0x710025595c
    // Writes the next constant buffer: the texel size of the screen, the luma weights and the
    // sepia colour (0x7100255ab4).
    void calc() override;
    void draw(CommandBuffer& buffer) override;  // 0x7100255c70

    u8 pad_614[0x618 - 0x614];
    // The pass without and with the sepia filter (picked by m_SepiaAlpha != 0).
    std::shared_ptr<Shader> m_Shaders[2];  // 0x618
    UniformBuffer m_Uniform;               // 0x638: the pass's constants
    // Main sets these by member initialisers: the scale is stored before the sampler's constructor.
    f32 m_TexelScaleX = 1.0f;              // 0x6d8: times the texel width of the screen
    f32 m_TexelScaleY = 1.0f;              // 0x6dc
    nn::gfx::DescriptorSlot m_SamplerSlot;  // 0x6e0
    nn::gfx::Sampler m_Sampler;            // 0x6e8
    u8 pad_760[0x761 - 0x760];
    bool m_UsesBt709Luma = false;          // 0x761: else the BT.601 weights
    u8 pad_762[0x770 - 0x762];
    // A vector (w 0): the constructor stores all 16 bytes from one constant.
    nn::util::Vector3fType m_SepiaColor = {{1.3f, 1.0f, 0.65f, 0.0f}};  // 0x770
    f32 m_SepiaAlpha = 0.0f;  // 0x780
};
static_assert(sizeof(Fxaa) == 0x790, "Fxaa layout");
static_assert(offsetof(Fxaa, m_Shaders) == 0x618, "Fxaa layout");
static_assert(offsetof(Fxaa, m_SepiaAlpha) == 0x780, "Fxaa layout");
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
static_assert(sizeof(SceneObjForwardDefault) == 0x710, "SceneObjForwardDefault layout");
static_assert(offsetof(SceneObjForwardDefault, m_DrawsScene) == 0x6e5, "SceneObjForwardDefault layout");
static_assert(offsetof(SceneObjForwardDefault, m_DepthStencil) == 0x6e8, "SceneObjForwardDefault layout");

}  // namespace gfx
