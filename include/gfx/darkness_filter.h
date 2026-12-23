#pragma once

// gfx::DarknessFilter (RTTI: `gfx::DarknessFilter : gfx::ScreenSpaceObj, private
// gfx::UtilMixin`): darkens the screen around a point for the darkness events, masking the shapes
// gfx::DarknessEventComponent marks. The states, samplers, mask passes and parameters are mapped;
// the rest is not yet. Member names are invented (NAME_PROVENANCE.md).

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace fs {
class File;
}

namespace gfx {

class SceneObj;
class Camera;

class DarknessFilter : public ScreenSpaceObj, private UtilMixin {
public:
    // A scrolling shadow layer of the filter or of the decal ("filterLayer_*", "decalLayer0_*").
    struct Layer {
        f32 m_Offset = 0.0f;       // 0x00
        f32 m_OffsetV = 0.0f;      // 0x04
        bool m_UseMirror = false;  // 0x08
    };

    // One of the two filter shadows ("filterShadow0_*").
    struct FilterShadow {
        s32 m_Type = 0;          // 0x00
        f32 m_TexScaleX = 4.0f;  // 0x04
        f32 m_TexScaleY = 2.5f;  // 0x08
    };

    // The wave of the filter or of the decal ("filterWave_*").
    struct Wave {
        f32 m_Offset = 0.5f;        // 0x00
        f32 m_Frequency = 1.0f;     // 0x04
        f32 m_Amplitude = 0.0f;     // 0x08
        f32 m_Speed = 0.0f;         // 0x0c
        f32 m_Gradation = 0.0f;     // 0x10
        f32 m_GradationExp = 1.0f;  // 0x14
        bool m_Enable = true;       // 0x18
    };

    // The range of a velocity factor ("filterMinMulVelocity", "filterMaxMulVelocity").
    struct MulVelocity {
        f32 m_Max = 1.0f;  // 0x00
        f32 m_Min = 1.0f;  // 0x04
    };

    static const s32 LAYER_COUNT = 3;
    static const s32 FILTER_SHADOW_COUNT = 2;

    // The filter's settings; the constructor fills two copies, the requested and the applied ones.
    // The members are named after the "darkness_filter" parameters exchangeParams reads them from.
    // Three components as a vector (main builds the default colours as constants).
    static nn::util::Vector3fType MakeColor(f32 r, f32 g, f32 b) {
        nn::util::Vector3fType color;
        color._v = nn::util::neon::VectorSet(r, g, b);
        return color;
    }
    struct Params {
        s32 m_Mode = 0;                               // 0x00
        bool m_EnableKeepTexAspect = true;            // 0x04
        bool m_MasksNearReceivers = true;             // 0x05: the near filter receivers get stencil mask 2
        f32 m_NormalCorrectDarknessExp = 4.0f;        // 0x08
        s32 m_TexAnimCount = 60;                      // 0x0c
        f32 m_TexRegionU = 0.8f;                      // 0x10
        f32 m_TexValueMin = 0.18f;                    // 0x14
        nn::util::Vector3fType m_ShadowMulColorDefault = MakeColor(0.12f, 0.06f, 0.12f);  // 0x20
        nn::util::Vector3fType m_ShadowMulColorPeraChara = MakeColor(0.2f, 0.12f, 0.2f);  // 0x30
        nn::util::Vector3fType m_ShadowMulColorBackground = MakeColor(0.12f, 0.06f, 0.12f);  // 0x40
        f32 m_ShadowCascadeSplit = 150.0f;            // 0x50
        nn::util::Vector3fType m_CascadeEyePosition = MakeColor(0.0f, 0.0f, 0.0f);  // 0x60
        bool m_EnableFixedEye = false;                // 0x70
        f32 m_DecalHShadowAngleDeg = 0.0f;            // 0x74
        f32 m_DecalHShadowHeight = 80.0f;             // 0x78
        f32 m_DecalHShadowTexScaleX = 28.0f;          // 0x7c
        f32 m_DecalHShadowTexScaleY = 56.0f;          // 0x80
        f32 m_DecalVShadowAngleDeg = 0.0f;            // 0x84: the vertical decal shadow's turn about z (not exchanged)
        f32 m_DecalVShadowTexScaleX = 28.0f;          // 0x88
        f32 m_DecalVShadowTexScaleY = 56.0f;          // 0x8c
        s32 m_DecalShadowTexAnimFrameOffset = 15;     // 0x90: 15 (the decal's twin of m_FilterShadowTexAnimFrameOffset)
        f32 m_DecalYNoiseIntensity = 0.0f;            // 0x94: 0 (the decal's twin of m_FilterYNoiseIntensity)
        f32 m_DecalShadowWaveParam[3] = {8.0f, 0.0f, 0.0f};  // 0x98
        FilterShadow m_FilterShadows[FILTER_SHADOW_COUNT];  // 0xa4
        s32 m_FilterShadowTexAnimFrameOffset = 15;    // 0xbc
        f32 m_FilterShadowWaveParam[3] = {8.0f, 0.0f, 0.0f};  // 0xc0
        Layer m_FilterLayers[1 + LAYER_COUNT];        // 0xcc
        Layer m_DecalLayers[1 + LAYER_COUNT];         // 0xfc
        s32 m_FilterLayerCount = 0;                   // 0x12c
        s32 m_DecalLayerCount = 0;                    // 0x130
        f32 m_FilterYNoiseIntensity = 0.0f;           // 0x134
        Wave m_FilterWave;                            // 0x138
        Wave m_DecalWave;                             // 0x154
        MulVelocity m_FilterMulVelocity;              // 0x170
        MulVelocity m_DecalMulVelocity;               // 0x178
        s32 m_ShadowCount = 2;                        // 0x180: 2 (provisional name)
    };

    // A value an event animates between two times ("<name>_useLock", "_s", "_e", "_id").
    struct EventParam {
        bool m_UseLock = true;  // 0x00
        f32 m_Start = 0.0f;     // 0x04
        f32 m_End = 0.0f;       // 0x08
        s32 m_Id = 0;           // 0x0c: only "subRenderParamsChange" has one
    };

    // A darkness event ("eventData<n>"): the values it animates, by parameter name.
    struct Event {
        f32 m_BeginTime = 0.0f;                       // 0x00
        f32 m_EndTime = 0.0f;                         // 0x04
        std::map<std::string, EventParam> m_Params;   // 0x08
    };

    // How far one animated value has come: the frames since its event began, the change per
    // frame and the value it started from.
    struct EventTrack {
        f32 m_Elapsed = 0.0f;  // 0x00
        f32 m_Slope = 0.0f;    // 0x04
        f32 m_Start = 0.0f;    // 0x08

        // The line from `start` at `begin` to `end` at `endTime`, seen at `frame`.
        void set(f32 frame, f32 begin, f32 endTime, f32 start, f32 end) {
            m_Start = start;
            m_Elapsed = std::max(frame - begin, 0.0f);
            m_Slope = (end - start) / (endTime - begin);
        }
    };

    // What the event player reports each frame (0x48 bytes).
    struct EventState {
        s32 m_TexFrame = 0;                           // 0x00: the frame within the texture animation
        f32 m_Frame = 0.0f;                           // 0x04: the player's frame
        f32 m_DecalVProgress = 0.0f;                  // 0x08
        f32 m_DecalHProgress = 0.0f;                  // 0x0c
        f32 m_FilterShadowProgress[FILTER_SHADOW_COUNT] = {};  // 0x10
        EventTrack m_FilterShadowTracks[FILTER_SHADOW_COUNT];  // 0x18
        EventTrack m_DecalHTrack;                     // 0x30
        EventTrack m_DecalVTrack;                     // 0x3c
    };

    // The events and their playback (0x58 bytes).
    struct EventPlayer {
        std::vector<Event> m_Events;  // 0x00
        // The sub render params the events last switched to, and the value that blended them.
        std::string m_SubRenderName;  // 0x18
        f32 m_SubRenderValue = 0.0f;  // 0x30
        u8 pad_34[0x38 - 0x34];
        // Per animated value: an event has left it unlocked this frame (provisional names).
        bool m_UnlocksFilterShadow0 = false;  // 0x38
        bool m_UnlocksFilterShadow1 = false;  // 0x39
        bool m_UnlocksDecalH = false;         // 0x3a
        bool m_UnlocksDecalV = false;         // 0x3b
        s32 m_Frame = 0;                      // 0x3c
        s32 m_StartFrame = 0;                 // 0x40
        s32 m_EndFrame = 1000;                // 0x44
        s32 m_RestartFrame = 0;               // 0x48 (provisional name)
        bool m_IsPlaying = false;             // 0x4c
        bool m_IsPaused;                      // 0x4d
        bool m_IsEnded = false;               // 0x4e
        bool m_IsPreviewing = false;          // 0x4f (provisional name)
        bool m_Loops = false;                 // 0x50 (provisional name)
        u8 pad_51[0x58 - 0x51];

        // Waits paused; stored last, main's order in DarknessFilter's constructor depends on it.
        EventPlayer() { m_IsPaused = true; }

        // Plays the events again from m_StartFrame (inlined into StartDarknessFilter).
        void restart() {
            m_IsEnded = false;
            m_Frame = m_StartFrame;
            m_IsPlaying = true;
            m_IsPaused = false;
        }

        // Steps the events and writes the values they animate into `state`; the texture animation
        // length comes from `params` (0x71003b0990; called with nulls to skip ahead).
        void play(Params* params, EventState* state);
        // The end of play: reports the frame and steps it (inlined into play).
        void finishFrame(Params* params, EventState* state);
    };

    // The texture file the filter loads (the darkness hand textures) and the descriptor slots of
    // its textures once it is ready (0x28 bytes).
    struct LoadedFile {
        fs::File* m_File = nullptr;  // 0x00: released by destroy
        bool m_IsSetUp = false;      // 0x08: m_Contents was filled (provisional name)
        std::vector<nn::gfx::DescriptorSlot> m_Contents;  // 0x10: bound from slot 2 on

        // Whether every texture has its descriptor slot (not without any texture).
        bool isReady() const {
            bool ready = false;
            for (const nn::gfx::DescriptorSlot& slot : m_Contents) {
                ready = slot.IsValid();
                if (!ready) {
                    break;
                }
            }
            return ready;
        }
        // Whether `index` lies within `count` textures (main's bound lets the count itself through). Only
        // copies inlined at link time exist: compiled together with the loop the test would be folded.
        static bool isInRange(size_t count, size_t index);
    };


    // What the darkness shaders read from m_ParamBuffer (slot 4, 0x260 bytes), named after the
    // "darkness_filter" parameters they come from.
    struct ParamBlock {
        // A rotation of a filter shadow's texture: two rows of four.
        struct TexRotate {
            f32 m_Row0[4];
            f32 m_Row1[4];
        };
        f32 m_ShadowMulColorDefault[4];     // 0x00: w is 1
        f32 m_ShadowMulColorPeraChara[4];   // 0x10
        f32 m_ShadowMulColorBackground[4];  // 0x20
        f32 m_CascadeEyePosition[4];        // 0x30
        f32 m_ShadowCascadeSplitSquared;    // 0x40
        f32 m_FilterShadow0Progress;        // 0x44
        f32 m_FilterShadow1Progress;        // 0x48
        f32 m_Frame;                        // 0x4c: the event player's frame
        f32 m_FilterShadow0TexScale[2];     // 0x50
        f32 m_FilterShadow1TexScale[2];     // 0x58
        TexRotate m_FilterShadow0TexRotate;  // 0x60
        TexRotate m_FilterShadow1TexRotate;  // 0x80
        f32 m_DecalHShadowViewProj[16];     // 0xa0: transposed
        f32 m_DecalVShadowViewProj[16];     // 0xe0: transposed
        f32 m_DecalHShadowHeight;           // 0x120
        f32 m_DecalShadowWaveParam[3];      // 0x124
        f32 m_DecalHShadowInvTexScaleX;     // 0x130
        f32 m_DecalHShadowInvTexScaleY;     // 0x134
        f32 m_DecalVShadowInvTexScaleX;     // 0x138
        f32 m_DecalVShadowInvTexScaleY;     // 0x13c
        f32 m_TexFrame;                     // 0x140: the texture animation frame, within texAnimCount
        f32 m_DecalShadowTexAnimFrameOffset;  // 0x144
        f32 m_FilterShadowTexAnimFrameOffset;  // 0x148
        f32 m_TexAnimCount;                 // 0x14c
        f32 m_TexRegionU;                   // 0x150
        f32 m_DecalYNoiseIntensity;         // 0x154
        f32 m_TexValueMin;                  // 0x158
        f32 m_NormalCorrectDarknessExp;     // 0x15c
        f32 m_FilterShadowWaveParam[3];     // 0x160
        f32 pad_16c;                        // 0x16c
        f32 m_FilterLayer0Offset;           // 0x170
        f32 m_FilterLayer0UseMirror;        // 0x174
        f32 m_FilterLayer1Offset;           // 0x178
        f32 m_FilterLayer1UseMirror;        // 0x17c
        f32 m_FilterLayerCount;             // 0x180
        f32 m_ShadowCount;                  // 0x184
        f32 m_FilterYNoiseIntensity;        // 0x188
        f32 m_FilterWaveGradation;          // 0x18c
        f32 m_FilterWaveOffset;             // 0x190
        f32 m_FilterWaveFrequency;          // 0x194
        f32 m_FilterWaveAmplitude;          // 0x198
        f32 m_FilterWaveSpeed;              // 0x19c
        f32 m_FilterWaveGradationExp;       // 0x1a0
        f32 m_FilterLayerOffset;            // 0x1a4
        f32 m_FilterLayerUseMirror;         // 0x1a8
        f32 m_DecalLayerOffset;             // 0x1ac
        f32 m_DecalLayer0Offset;            // 0x1b0
        f32 m_DecalLayer0UseMirror;         // 0x1b4
        f32 m_DecalLayer1Offset;            // 0x1b8
        f32 m_DecalLayer1UseMirror;         // 0x1bc
        f32 m_DecalLayerCount;              // 0x1c0
        f32 m_DecalWaveOffset;              // 0x1c4
        f32 m_DecalWaveFrequency;           // 0x1c8
        f32 m_DecalWaveAmplitude;           // 0x1cc
        f32 m_DecalWaveSpeed;               // 0x1d0
        f32 m_DecalWaveGradation;           // 0x1d4
        f32 m_DecalWaveGradationExp;        // 0x1d8
        f32 m_DecalLayerUseMirror;          // 0x1dc
        f32 m_FilterShadow0Elapsed;         // 0x1e0: the event track of filter shadow 0
        f32 m_FilterShadow0Slope;           // 0x1e4
        f32 m_FilterMaxMulVelocity;         // 0x1e8
        f32 m_FilterMinMulVelocity;         // 0x1ec
        f32 m_FilterShadow1Elapsed;         // 0x1f0
        f32 m_FilterShadow1Slope;           // 0x1f4
        f32 m_FilterMaxMulVelocity2;        // 0x1f8: again
        f32 m_FilterMinMulVelocity2;        // 0x1fc
        f32 m_DecalHShadowElapsed;          // 0x200
        f32 m_DecalHShadowSlope;            // 0x204
        f32 m_DecalMaxMulVelocity;          // 0x208
        f32 m_DecalMinMulVelocity;          // 0x20c
        f32 m_DecalVShadowElapsed;          // 0x210
        f32 m_DecalVShadowSlope;            // 0x214
        f32 m_DecalMaxMulVelocity2;         // 0x218: again
        f32 m_DecalMinMulVelocity2;         // 0x21c
        f32 m_FilterWaveEnable;             // 0x220
        f32 m_DecalWaveEnable;              // 0x224
        f32 m_EnableKeepTexAspect;          // 0x228
        f32 pad_22c;                        // 0x22c
        f32 m_FilterLayer2Offset;           // 0x230
        f32 m_FilterLayer2UseMirror;        // 0x234
        f32 m_DecalLayer2Offset;            // 0x238
        f32 m_DecalLayer2UseMirror;         // 0x23c
        f32 m_FilterLayerOffsetV;           // 0x240
        f32 m_FilterLayer0OffsetV;          // 0x244
        f32 m_FilterLayer1OffsetV;          // 0x248
        f32 m_FilterLayer2OffsetV;          // 0x24c
        f32 m_DecalLayerOffsetV;            // 0x250
        f32 m_DecalLayer0OffsetV;           // 0x254
        f32 m_DecalLayer1OffsetV;           // 0x258
        f32 m_DecalLayer2OffsetV;           // 0x25c
    };

    // A lit circle: a dark flame's position and radius, as the shaders read it.
    struct Light {
        nn::util::Vector3fType m_Position;  // 0x00
        f32 m_Radius;                       // 0x10
        u8 pad_14[0x20 - 0x14];
    };
    static const s32 LIGHT_COUNT = 16;

    // What the darkness shaders read from m_ModelBuffer (slot 0xb, 0x124 bytes).
    struct ModelBlock {
        f32 m_Lights[LIGHT_COUNT][4];      // 0x00: position and radius
        f32 m_CustomFadeEnable;            // 0x100
        f32 m_FadeWidth;                   // 0x104
        f32 m_FadeExp;                     // 0x108
        f32 m_LightIntensity;              // 0x10c
        f32 m_EnableSpecialLightIntensity;  // 0x110
        f32 m_SpecialMaterialId;           // 0x114
        f32 m_SpecialLightIntensity;       // 0x118
        f32 pad_11c;                       // 0x11c
        s32 m_LightCount;                  // 0x120
    };

    explicit DarknessFilter(Manager& manager);  // 0x71003b1884
    ~DarknessFilter() override;                 // 0x71003b27fc

    bool destroy() override;                            // 0x71003b5be8
    void calc() override;                               // 0x71003b2e08
    void draw(CommandBuffer& buffer) override;          // 0x71003b4324
    bool onEvent(s32 event, const void* arg) override;  // 0x71003b5cc8
    void exchangeParams(ParamArchive& archive) override;  // 0x71003b5d48

    // Writes the stencil mask of the marked shapes (inlined into draw).
    void _writeStencilMask(CommandBuffer& buffer);
    // Forgets the events (inlined into onEvent and exchangeParams).
    void _resetEvents() {
        std::vector<Event>& events = m_EventPlayer->m_Events;
        m_IsEventReady = false;
        events.clear();
        m_KeepsMode = false;
        m_LightIntensity = 1.0f;
    }
    // Draws the darkness models (inlined into draw).
    void _drawDarknessModel(CommandBuffer& buffer);
    // Draws the shadow layers over a copy of the colour buffer (inlined into draw).
    void _drawShadowLayers(CommandBuffer& buffer);

    Params m_Params;                                     // 0x630
    EventState m_RequestedState;                         // 0x7c0 (provisional name)
    std::array<std::shared_ptr<Shader>, 10> m_Shaders;   // 0x808: "darkness" with "mode" 0 to 9
    nn::gfx::DepthStencilState m_ForceFarMask;           // 0x8a8: writes 1 where the far shapes are
    nn::gfx::DepthStencilState m_ForceFarTest;           // 0x8c4: passes where the stencil is not 1
    nn::gfx::DepthStencilState m_ForceFarClear;          // 0x8e0: clears the 1s
    nn::gfx::DepthStencilState m_NearReceiverMask;       // 0x8fc: writes 2 where the receivers are
    nn::gfx::DepthStencilState m_NearReceiverClear;      // 0x918: clears the 2s
    u8 pad_934[0x938 - 0x934];
    UniformBuffer m_ParamBuffer;                         // 0x938
    UniformBuffer m_ModelBuffer;                         // 0x9d8
    util::Sampler m_LinearSampler;                       // 0xa78
    util::Sampler m_ClampSampler;                        // 0xaf8: clamped vertically
    SceneObj* m_Scene = nullptr;                         // 0xb78: whose elements are masked
    // The camera the filter is drawn from (wld::GfxObj::initialize sets it through pad_b80).
    union {
        Camera* m_Camera = nullptr;                      // 0xb80
        void* pad_b80;
    };
    ColorBuffer* m_LdrBuffer = nullptr;                  // 0xb88: "full_r8g8b8a8"
    ColorBuffer* m_R10G10B10A2Buffer = nullptr;          // 0xb90: "full_r10g10b10a2"
    nn::gfx::DepthStencilState m_DepthTest;              // 0xb98: tests, does not write
    nn::gfx::DepthStencilState m_NoDepth;                // 0xbb4
    nn::gfx::BlendState m_Blend;                         // 0xbd0: blend mode 10
    u8 pad_bf8[0xc00 - 0xbf8];
    Params m_Applied;                                    // 0xc00
    EventState m_ParamState;                             // 0xd90: the state the parameters hold
    EventState m_EventState;                             // 0xdd8: what the event player reports
    bool m_CustomFadeEnable;                             // 0xe20
    f32 m_FadeWidth;                                     // 0xe24
    f32 m_FadeExp;                                       // 0xe28
    // The lit circle's intensity (SetLightnessIntensity_DarknssFilter); 1 after the events are
    // reset.
    f32 m_LightIntensity;                                // 0xe2c
    bool m_EnableSpecialLightIntensity;                  // 0xe30
    s32 m_SpecialMaterialId;                             // 0xe34
    f32 m_SpecialLightIntensity;                         // 0xe38
    bool m_IsStarted;                                    // 0xe3c: set by StartDarknessFilter (provisional name)
    std::unique_ptr<EventPlayer> m_EventPlayer;          // 0xe40
    std::unique_ptr<LoadedFile> m_LoadedFile;            // 0xe48
    bool m_IsEventReady;                                 // 0xe50: cleared with the events (provisional name)
    // Draw only the passes whose values an event has unlocked (true after construction; provisional
    // name).
    bool m_ChecksUnlocked;                               // 0xe51
    u8 pad_e52[0xe60 - 0xe52];
    // The lit circles: calc clears them and fills them with the dark flames of the light groups.
    // The first one is what SetLightnessPosition_DarknssFilter and SetLightnessRadius_DarknssFilter
    // write.
    Light m_Lights[LIGHT_COUNT];                         // 0xe60
    bool m_KeepsMode;                                    // 0x1060: "mode" is not written (provisional name)
    u8 pad_1061[0x1068 - 0x1061];
};
static_assert(sizeof(DarknessFilter) == 0x1070, "DarknessFilter layout");
static_assert(offsetof(DarknessFilter, m_Params) == 0x630, "DarknessFilter layout");
static_assert(offsetof(DarknessFilter, m_ModelBuffer) == 0x9d8, "DarknessFilter layout");
static_assert(offsetof(DarknessFilter, m_Blend) == 0xbd0, "DarknessFilter layout");
static_assert(offsetof(DarknessFilter, m_SpecialMaterialId) == 0xe34, "DarknessFilter layout");
static_assert(offsetof(DarknessFilter, m_KeepsMode) == 0x1060, "DarknessFilter layout");
static_assert(sizeof(DarknessFilter::Layer) == 0xc, "DarknessFilter::Layer layout");
static_assert(offsetof(DarknessFilter::Layer, m_UseMirror) == 0x8, "DarknessFilter::Layer layout");
static_assert(sizeof(DarknessFilter::FilterShadow) == 0xc, "DarknessFilter::FilterShadow layout");
static_assert(offsetof(DarknessFilter::FilterShadow, m_TexScaleY) == 0x8, "DarknessFilter::FilterShadow layout");
static_assert(sizeof(DarknessFilter::Wave) == 0x1c, "DarknessFilter::Wave layout");
static_assert(offsetof(DarknessFilter::Wave, m_Enable) == 0x18, "DarknessFilter::Wave layout");
static_assert(sizeof(DarknessFilter::MulVelocity) == 0x8, "DarknessFilter::MulVelocity layout");
static_assert(offsetof(DarknessFilter::MulVelocity, m_Min) == 0x4, "DarknessFilter::MulVelocity layout");
static_assert(sizeof(DarknessFilter::Params) == 0x190, "DarknessFilter::Params layout");
static_assert(offsetof(DarknessFilter::Params, m_ShadowMulColorBackground) == 0x40, "DarknessFilter::Params layout");
static_assert(offsetof(DarknessFilter::Params, m_DecalVShadowTexScaleX) == 0x88, "DarknessFilter::Params layout");
static_assert(offsetof(DarknessFilter::Params, m_DecalLayers) == 0xfc, "DarknessFilter::Params layout");
static_assert(offsetof(DarknessFilter::Params, m_ShadowCount) == 0x180, "DarknessFilter::Params layout");
static_assert(sizeof(DarknessFilter::EventParam) == 0x10, "DarknessFilter::EventParam layout");
static_assert(offsetof(DarknessFilter::EventParam, m_Id) == 0xc, "DarknessFilter::EventParam layout");
static_assert(sizeof(DarknessFilter::Event) == 0x20, "DarknessFilter::Event layout");
static_assert(offsetof(DarknessFilter::Event, m_Params) == 0x8, "DarknessFilter::Event layout");
static_assert(sizeof(DarknessFilter::EventTrack) == 0xc, "DarknessFilter::EventTrack layout");
static_assert(offsetof(DarknessFilter::EventTrack, m_Start) == 0x8, "DarknessFilter::EventTrack layout");
static_assert(sizeof(DarknessFilter::EventState) == 0x48, "DarknessFilter::EventState layout");
static_assert(offsetof(DarknessFilter::EventState, m_DecalVTrack) == 0x3c, "DarknessFilter::EventState layout");
static_assert(sizeof(DarknessFilter::EventPlayer) == 0x58, "DarknessFilter::EventPlayer layout");
static_assert(offsetof(DarknessFilter::EventPlayer, m_StartFrame) == 0x40, "DarknessFilter::EventPlayer layout");
static_assert(offsetof(DarknessFilter::EventPlayer, m_Loops) == 0x50, "DarknessFilter::EventPlayer layout");
static_assert(sizeof(DarknessFilter::LoadedFile) == 0x28, "DarknessFilter::LoadedFile layout");
static_assert(offsetof(DarknessFilter::LoadedFile, m_Contents) == 0x10, "DarknessFilter::LoadedFile layout");
static_assert(sizeof(DarknessFilter::ParamBlock) == 0x260, "DarknessFilter::ParamBlock layout");
static_assert(offsetof(DarknessFilter::ParamBlock, m_DecalHShadowInvTexScaleX) == 0x130,
              "DarknessFilter::ParamBlock layout");
static_assert(offsetof(DarknessFilter::ParamBlock, m_FilterYNoiseIntensity) == 0x188,
              "DarknessFilter::ParamBlock layout");
static_assert(offsetof(DarknessFilter::ParamBlock, m_DecalWaveAmplitude) == 0x1cc, "DarknessFilter::ParamBlock layout");
static_assert(offsetof(DarknessFilter::ParamBlock, m_DecalVShadowSlope) == 0x214, "DarknessFilter::ParamBlock layout");
static_assert(offsetof(DarknessFilter::ParamBlock, m_DecalLayer2OffsetV) == 0x25c, "DarknessFilter::ParamBlock layout");
static_assert(sizeof(DarknessFilter::Light) == 0x20, "DarknessFilter::Light layout");
static_assert(offsetof(DarknessFilter::Light, m_Radius) == 0x10, "DarknessFilter::Light layout");
static_assert(sizeof(DarknessFilter::ModelBlock) == 0x124, "DarknessFilter::ModelBlock layout");
static_assert(offsetof(DarknessFilter::ModelBlock, m_LightCount) == 0x120, "DarknessFilter::ModelBlock layout");

}  // namespace gfx
