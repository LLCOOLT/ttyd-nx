#pragma once

// gfx::DepthShadowObj (RTTI names): the cascaded depth shadow of the dynamic objects. Only the
// members the decompiled code reads are mapped; their names are invented (NAME_PROVENANCE.md).

#include <cfloat>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "gfx/cam/viewproj.h"
#include "gfx/gaussian_filter.h"
#include "gfx/render_obj.h"
#include "gfx/shadow/shadow.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "nn/g3d/g3d_Bounding.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "nn/os/os_LightEvent.h"
#include "nn/os/os_Thread.h"
#include "nn/os/os_ThreadLocalStorage.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

namespace element {
class Manager;
}

class Camera;
class Renderer;
class SceneObj;

class DepthShadowObj : public RenderObj {
public:
    static const s32 CASCADE_COUNT = 2;

    // Hands the object to the manager's delayed deletion (0x710091a028).
    bool destroy() override;

    // `mapFlags` becomes m_MapFlags (wld::GfxObj passes 7: moment maps, blurred); the map size
    // preset starts at 6 (1024 for every cascade).
    DepthShadowObj(Manager& manager, int mapFlags);  // 0x7100915f00
    ~DepthShadowObj() override;                     // 0x71009174d4
    // Fits the cascades to the camera and the casters (slot 3, 0x7100917fd0).
    void calc() override;

    // What each recording thread is started with (provisional names).
    struct RecordThreadArg {
        s32 m_Index;              // 0x00: the cascade
        DepthShadowObj* m_Owner;  // 0x08
    };
    // The entry of the recording threads: records cascade `arg`'s map each time draw signals its
    // start event, until m_IsRecording is cleared (0x710091a0f0).
    static void recordThread(void* arg);
    // Nothing was drawn into the maps, or both kinds of casters were and every cascade is done
    // (ShadowReceiver::drawEx, 0x710091adb8).
    bool isFullyDrawn() const;

    // Resets the statistics and lets the casters of each cascade drawn this frame collect their
    // elements (slot 8, 0x7100918fc8).
    void prepareDraw() override;
    // Draws both cascades' maps (slot 9, 0x71009190dc).
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;
    // Event 0 (the map size preset changed): resizes the cascades' maps, the caster frames and
    // the blur textures (0x7100919898).
    bool onEvent(s32 event, const void* arg) override;
    // The map size preset in use: the object's or the manager's for the console mode, whichever
    // is the smaller map. Only inlined copies exist.
    s32 getMapSizePreset() const;
    // The side of the blur textures: half the first cascade's map, 256 at least. Only inlined
    // copies exist.
    s32 getBlurMapSize() const;
    // The side cascade `index`'s own maps are created with. Only inlined copies exist.
    s32 getCascadeMapSize(s32 index, s32 size, s32 blurSize) const;
    // Writes the shadow's constants for the receivers into the renderer; the arguments are the
    // automatic split's distances. Only an inlined copy exists (calc).
    void updateReceiverParams(f32 split0, f32 split1, f32 split2);
    // Resizes everything that follows the map of cascade `index`. Only an inlined copy exists.
    void resizeCascade(s32 index);
    // Tells the renderer whether anything was drawn into the maps (slot 10, 0x71009197f0).
    void drawPost(CommandBuffer& buffer) override;
    // Draws the maps, from the cascade threads' command buffers when the manager records them
    // on threads (0x7100918b00).
    void draw(CommandBuffer& buffer) override;
    // Records each cascade's map into its own command buffer and calls them from `buffer`
    // (0x7100918c9c).
    void drawCascades(CommandBuffer& buffer);

    // Cascade `index` is drawn this frame: the renderer and the object draw the depth shadow and
    // the cascade is one of the m_UseCascadeCount used. Only inlined copies exist.
    bool isCascadeDrawn(s32 index) const;
    // Draws the map of cascade `index`, or only marks it done when it is not drawn this frame. Only inlined
    // copies exist.
    void drawCascade(CommandBuffer& buffer, s32 index);

    // Draws the shadow casters of cascade `index` into its depth map, unless `skips` is set
    // (0x7100919248; main's callers pass nothing for the last argument, which it does not read).
    void _drawCommon(CommandBuffer& buffer, int index, bool skips, bool);
    // Blurs the depth map of cascade `index` once something was drawn into it (0x710091a280).
    void _drawBlur(CommandBuffer& buffer, int index, bool drawn, bool late, bool);

    // Switches to the shadow preset `name` (0x710091aae8).
    void changePreset(const char* name);

    void exchangeParams(ParamArchive& archive) override;  // 0x710091af44

    // The extra casters of a cascade: three functions each, 0x90 bytes a cascade from 0xbb0
    // (m_ExtraCasters[0] is cascade 0's second).
    static const s32 EXTRA_CASTER_COUNT = 3;
    std::function<bool(CommandBuffer&)>& extraCaster(s32 cascade, s32 kind) {
        return m_ExtraCasters[cascade][kind];
    }

    // Takes the settings of the preset m_Params.m_CascadePreset names: automatic splits over its
    // range. Only inlined copies exist (exchangeParams, changePreset).
    void applyCascadePreset();

    // The distances between which the cascades are split automatically.
    struct SplitRange {
        f32 m_Near;
        f32 m_Far;
    };

    // The cascade settings of a "flags" preset (the table at 0x7100d43a1c).
    struct CascadePreset {
        char m_Name[16];              // 0x00
        f32 m_VolumeExtrudeDist;      // 0x10
        SplitRange m_CascadeAutoSplit;  // 0x14
        f32 m_CascadeAutoSplitRate;   // 0x1c
        bool m_UsesReceiverBias;      // 0x20
        bool m_FitsSceneAabb;         // 0x21
        bool m_FitsCasterAabb;        // 0x22
        bool m_UsesMapAabbForSceneAabb;  // 0x23
    };

    struct Aabb {
        nn::util::Vector3fType m_Center;  // 0x00
        nn::util::Vector3fType m_Size;    // 0x10
    };

    // A box the cascades cover in place of the scene's (s_FixedSceneAabbs).
    struct FixedSceneAabb {
        std::string m_Name;  // 0x00
        Aabb m_Aabb;         // 0x20
    };

    // The cascade parameters ("flags", "params" and the scene box of "depthShadow"): the ones
    // being set and the ones applied.
    struct Params {
        f32 m_VolumeExtrudeDist = 0.0f;      // 0x00: "params" w
        bool m_SplitsManually = true;        // 0x04: "flags" y (provisional name)
        bool m_AutoSplitsCascade = false;    // 0x05: "flags" z
        SplitRange m_CascadeAutoSplit{5.0f, 200.0f};  // 0x08: "params" x and y
        f32 m_CascadeAutoSplitRate = 0.5f;   // 0x10: "params" z (provisional name)
        bool m_UsesReceiverBias = true;      // 0x14: "bias3" w (provisional name)
        bool m_FitsSceneAabb = true;         // 0x15 (provisional name)
        bool m_FitsCasterAabb = false;       // 0x16 (provisional name)
        bool m_UsesMapAabbForSceneAabb = false;  // 0x17
        bool m_UsesFixedSceneAabb = false;   // 0x18
        s32 m_FixedSceneAabbPreset = 0;      // 0x1c: index into s_FixedSceneAabbs
        s32 m_CascadePreset = 0;             // 0x20: "flags" w, index into the preset table (0 is manual)
    };

    // The boxes "fixedSceneAabbPreset" picks: "Manual" and "Battle" (0x7102603560).
    // Kept (possibly original): hidden visibility: main reads the vector's data pointer directly
    // (adrp+ldr) from other units, not through the GOT.
    __attribute__((visibility("hidden"))) static std::vector<FixedSceneAabb> s_FixedSceneAabbs;

    Renderer* m_Renderer;             // 0x598: the manager's
    std::unique_ptr<shadow::Shadow> m_Cascades[CASCADE_COUNT];  // 0x5a0: one depth map each
    // The frame buffers the cascades' casters are drawn into (provisional name).
    std::unique_ptr<FrameBuffer> m_CasterFrames[CASCADE_COUNT];  // 0x5b0
    std::unique_ptr<element::Manager> m_Elements[CASCADE_COUNT];  // 0x5c0: what each cascade draws
    // The scene whose models cast the shadow (provisional name).
    SceneObj* m_CasterScene = nullptr;  // 0x5d0
    // The camera the cascades are fitted to (provisional name).
    const Camera* m_Camera = nullptr;   // 0x5d8
    s32 m_UseCascadeCount = CASCADE_COUNT;  // 0x5e0
    bool m_IncludesHiddenShapes = false;    // 0x5e4: also draws the shapes that hide their depth shadow ("ignoreNonBase")
    bool m_DisablesBase = false;            // 0x5e5
    bool m_DisablesNonBase = false;         // 0x5e6
    u8 pad_5e7[0x5e8 - 0x5e7];
    // The command buffers each cascade's map is recorded into (provisional name).
    CommandBuffer* m_CascadeBuffers[CASCADE_COUNT];  // 0x5e8
    RecordThreadArg m_RecordThreadArgs[CASCADE_COUNT];  // 0x5f8
    std::unique_ptr<u8[]> m_RecordThreadStacks[CASCADE_COUNT];  // 0x618
    // The threads that record each cascade's map (recordThread; provisional name). Main has them
    // at 0x628 and 0x7e8, 8-byte aligned. FIXME: our ThreadType is 16-byte aligned; the SDK's
    // alignment is not checked, so this member alone lowers it.
    typedef nn::os::ThreadType RecordThreadType __attribute__((aligned(8)));
    RecordThreadType m_RecordThreads[CASCADE_COUNT];  // 0x628
    // Start the recording of each cascade on its thread, and tell that it is recorded
    // (provisional names).
    nn::os::LightEventType m_RecordStartEvents[CASCADE_COUNT];  // 0x9a8
    nn::os::LightEventType m_RecordDoneEvents[CASCADE_COUNT];   // 0x9c0
    bool m_IsRecording = false;       // 0x9d8: the recording threads keep running (provisional name)
    nn::os::TlsSlot m_CascadeSlot;    // 0x9dc: each recording thread's cascade (provisional name)
    // The colour the shadow is handed over with when no event shadow light is on (white; w
    // becomes 1; provisional name).
    nn::util::Vector4fType m_ShadowColor;  // 0x9e0
    // The cascades' far distances ("far"); the natives set them one by one.
    union {
        nn::util::Vector4fType m_CascadeFar;  // 0x9f0
        struct {
            f32 m_CascadeSplitNearMiddle;   // 0x9f0
            f32 m_CascadeSplitMiddleFar;    // 0x9f4
            u8 pad_9f8[0x9fc - 0x9f8];
            f32 m_CascadeSplitFarFadeOut;   // 0x9fc
        };
    };
    // One over each cascade's map side (of the map size preset in use; provisional name).
    nn::util::Vector4fType m_TexelSizes;  // 0xa00
    nn::util::Vector4fType m_Bias;  // 0xa10: "bias3"; w is read as m_UsesReceiverBias
    // Each cascade's light view-projection, as calcMatrices leaves it (provisional name).
    nn::util::MatrixRowMajor4x4fType m_CascadeViewProj[CASCADE_COUNT];  // 0xa20

    // What the cascades are fitted around, handed to shadow::Shadow::calcMatrices (its last
    // argument). The names are provisional.
    struct CasterVolume {
        s32 m_Kind = 1;         // 0x00: 1 from the constructor
        // m_Min and m_Max hold a box; when clear the cascades follow the camera only.
        bool m_HasBox = false;  // 0x04
        u8 pad_05[0x10 - 0x05];
        nn::util::Vector3fType m_Min;  // 0x10
        nn::util::Vector3fType m_Max;  // 0x20
        // Values calc carries over through calcView (same vector layout as models::CalcViewArg).
        std::vector<nn::g3d::Aabb> m_Boxes;                       // 0x30
        std::vector<nn::util::MatrixRowMajor4x3fType> m_BoxMtxs;  // 0x48
        std::vector<f32> m_BoxShapes;                             // 0x60
        std::vector<f32> m_BoxDarkness;                           // 0x78
        std::vector<f32> m_BoxBlurs;                              // 0x90
        std::vector<f32> m_BoxRadii;                              // 0xa8
        f32 m_ExtrudeDist = 0.0f;    // 0xc0: m_Params.m_VolumeExtrudeDist, how far the casters reach towards the light
        bool m_IsActive = false;     // 0xc4: set by calc
        bool m_SkipsNegativeLayers = false;  // 0xc5: m_SkipsNegativeLayers
        u8 pad_c6[0xd0 - 0xc6];

        // Empties the box and every list (models::CalcViewArg::reset's order).
        void reset() {
            m_HasBox = false;
            m_Boxes.clear();
            m_BoxMtxs.clear();
            m_Min._v = nn::util::neon::VectorSet(FLT_MAX, FLT_MAX, FLT_MAX, 0.0f);
            m_Max._v = nn::util::neon::VectorSet(-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f);
            m_BoxShapes.clear();
            m_BoxDarkness.clear();
            m_BoxBlurs.clear();
            m_BoxRadii.clear();
        }
    };
    CasterVolume m_CasterVolume;    // 0xaa0
    // The object's switch beside Renderer::m_EnablesDepthShadow (provisional name).
    bool m_IsEnabled = true;        // 0xb70
    u8 pad_b71[0xb78 - 0xb71];
    // Bit n is handed to cascade n's calcMatrices; the constructor sets bits 0 and 1
    // (provisional name).
    u64 m_CascadeFlags = 0;         // 0xb78
    // Gives the box the shadow cascades cover (wld::GfxObj sets one from the map's collision).
    std::function<bool(nn::util::Vector3f&, nn::util::Vector3f&)> m_GetCastBox;  // 0xb80
    // Draw other shadow casters into the map, true when something was drawn (three slots per
    // cascade from 0xbb0; wld::GfxObj sets cascade 0 slots 1 & 2 and cascade 1 slot 2).
    std::function<bool(CommandBuffer&)> m_ExtraCasters[4][EXTRA_CASTER_COUNT];  // 0xbb0
    // The statistics of the last draw, by cascade (the third slot is never seen written;
    // provisional names). prepareDraw clears all but m_CasterCounts.
    s32 m_DrawnElementCounts[3];  // 0xdf0
    s32 m_CasterCounts[3];        // 0xdfc: set by calc
    s32 m_DrawnNonBaseCounts[3];  // 0xe08
    bool m_IsDrawn[3];            // 0xe14
    bool m_IsBaseDrawn[3];        // 0xe17
    bool m_IsNonBaseDrawn[3];     // 0xe1a
    u8 pad_e1d[0xe20 - 0xe1d];
    // The natives set the members of m_Params by these names.
    union {
        Params m_Params{};  // 0xe20
        struct {
            f32 m_VolumeExtrudeDist;        // 0xe20
            u8 pad_e24[0xe25 - 0xe24];
            bool m_AutoSplitsCascade;       // 0xe25
            u8 pad_e26[0xe28 - 0xe26];
            f32 m_CascadeAutoSplitNear;     // 0xe28
            f32 m_CascadeAutoSplitFar;      // 0xe2c
        };
    };
    Params m_AppliedParams;         // 0xe44: m_Params as last read
    // m_AppliedParams while a battle runs (wld::GfxObj::beginBattle saves it, endBattle restores).
    Params m_SavedParams;           // 0xe68
    bool m_HasSavedParams = false;  // 0xe8c

    bool m_UsesChangedPreset = false;  // 0xe8d: changePreset replaced the cascade settings read (provisional name)
    u8 pad_e8e[0xe90 - 0xe8e];
    bool m_UsesCustomLightDir = false;   // 0xe90
    f32 m_CustomLightAzimuth = 170.0f;   // 0xe94
    f32 m_CustomLightAltitude = 40.0f;   // 0xe98
    bool m_UsesExtNewMethod = false;     // 0xe9c
    f32 m_ShadowCloseReceiverOffset = 0.0f;  // 0xea0
    // Handed to the cascades beside m_ShadowCloseReceiverOffset; never set in the traced code
    // (provisional name).
    f32 m_ReceiverParam = 1.0f;          // 0xea4
    f32 m_ExtShadowBias = 0.0f;          // 0xea8
    // Bit 0 picks the cascades' other map format, bits 0 and 2 together the colour map
    // (provisional name).
    u32 m_MapFlags;                      // 0xeac
    std::unique_ptr<GaussianFilter> m_GaussianFilter;  // 0xeb0
    // The program of the blur passes that do not go through m_GaussianFilter (provisional name).
    std::shared_ptr<Shader> m_BlurShader;  // 0xeb8
    // A square texture of the blur map size: the pre-filtered or up-scaled map (provisional name).
    util::TextureSet m_BlurMap;  // 0xec8
    // The first blur pass's target (square, the blur map size), then the one-row textures, a pair by cascade
    // for each of four kinds: two as wide as the cascade's map, two as wide as the blur map (provisional name).
    util::TextureSet m_PassMaps[9];  // 0xf60
    // Row texture `kind` (0 to 3) of cascade `cascade`.
    util::TextureSet& rowMap(s32 kind, s32 cascade) { return m_PassMaps[1 + kind * CASCADE_COUNT + cascade]; }
    nn::gfx::DepthStencilState m_NoDepth;  // 0x14b8: no depth test or write
    nn::gfx::RasterizerState m_BlurRasterizer;  // 0x14d4
    u8 pad_1504[0x1508 - 0x1504];
    util::Sampler m_BorderLinearSampler;  // 0x1508
    util::Sampler m_BorderPointSampler;   // 0x1588
    // The side of the blur textures: half the first cascade's map when they were made
    // (provisional name).
    s32 m_BlurMapSize;              // 0x1608
    s32 m_Preset;                   // 0x160c: the row of the map size table
    s32 m_BlurSamplingCount = 4;    // 0x1610: "vsmBlurParams" x (provisional name)
    f32 m_BlurIntensity = 1.5f;     // 0x1614
    f32 m_BlurBias = 0.6f;          // 0x1618
    f32 m_CascadeBorderBlendBand = 3.0f;   // 0x161c
    f32 m_DepthDiffDarknessThresholdMin = 0.0f;     // 0x1620
    f32 m_DepthDiffDarknessThresholdMax = 0.0f;     // 0x1624
    f32 m_DepthDiffDarknessDepthCorrection = 0.0f;  // 0x1628
    f32 m_LightBlindingAmount = 0.0f;               // 0x162c
    // The depth map is filtered into m_BlurMap before the two blur passes (provisional name).
    bool m_PreFilters = true;       // 0x1630
    u8 pad_1631[0x1634 - 0x1631];
    s32 m_UseUpScale = -1;          // 0x1634
    // A shader option of the blur passes; with m_PreFilters it also picks m_BlurShader for the
    // filter (provisional name).
    bool m_BlurOption = false;              // 0x1638
    bool m_SkipsNegativeLayers = false;     // 0x1639: elements of a negative layer cast no shadow ("baseMeshIsReceiver")
    u8 pad_163a[0x1640 - 0x163a];
    Aabb m_FixedShadowVolume{};       // 0x1640: the box the cascades cover with m_UsesFixedSceneAabb
};
static_assert(sizeof(DepthShadowObj) == 0x1660, "DepthShadowObj layout");
static_assert(offsetof(DepthShadowObj, m_Renderer) == 0x598, "DepthShadowObj layout");
static_assert(offsetof(DepthShadowObj, m_RecordDoneEvents) == 0x9c0, "DepthShadowObj layout");
static_assert(offsetof(DepthShadowObj, m_ExtraCasters) == 0xbb0, "DepthShadowObj layout");
static_assert(offsetof(DepthShadowObj, m_HasSavedParams) == 0xe8c, "DepthShadowObj layout");
static_assert(offsetof(DepthShadowObj, m_BorderPointSampler) == 0x1588, "DepthShadowObj layout");
static_assert(offsetof(DepthShadowObj, m_FixedShadowVolume) == 0x1640, "DepthShadowObj layout");
static_assert(sizeof(DepthShadowObj::RecordThreadArg) == 0x10, "DepthShadowObj::RecordThreadArg layout");
static_assert(offsetof(DepthShadowObj::RecordThreadArg, m_Owner) == 0x8, "DepthShadowObj::RecordThreadArg layout");
static_assert(sizeof(DepthShadowObj::CascadePreset) == 0x24, "DepthShadowObj::CascadePreset layout");
static_assert(offsetof(DepthShadowObj::CascadePreset, m_UsesMapAabbForSceneAabb) == 0x23,
              "DepthShadowObj::CascadePreset layout");
static_assert(sizeof(DepthShadowObj::Aabb) == 0x20, "DepthShadowObj::Aabb layout");
static_assert(offsetof(DepthShadowObj::Aabb, m_Size) == 0x10, "DepthShadowObj::Aabb layout");
static_assert(sizeof(DepthShadowObj::FixedSceneAabb) == 0x40, "DepthShadowObj::FixedSceneAabb layout");
static_assert(offsetof(DepthShadowObj::FixedSceneAabb, m_Aabb) == 0x20, "DepthShadowObj::FixedSceneAabb layout");
static_assert(sizeof(DepthShadowObj::Params) == 0x24, "DepthShadowObj::Params layout");
static_assert(offsetof(DepthShadowObj::Params, m_CascadeAutoSplitRate) == 0x10, "DepthShadowObj::Params layout");
static_assert(offsetof(DepthShadowObj::Params, m_CascadePreset) == 0x20, "DepthShadowObj::Params layout");
static_assert(sizeof(DepthShadowObj::CasterVolume) == 0xd0, "DepthShadowObj::CasterVolume layout");
static_assert(offsetof(DepthShadowObj::CasterVolume, m_BoxShapes) == 0x60, "DepthShadowObj::CasterVolume layout");
static_assert(offsetof(DepthShadowObj::CasterVolume, m_SkipsNegativeLayers) == 0xc5,
              "DepthShadowObj::CasterVolume layout");

}  // namespace gfx
