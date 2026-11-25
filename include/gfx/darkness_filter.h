#pragma once

// gfx::DarknessFilter (RTTI: `gfx::DarknessFilter : gfx::ScreenSpaceObj, private
// gfx::UtilMixin`): darkens the screen around a point for the darkness events, masking the shapes
// gfx::DarknessEventComponent marks. The states, samplers, mask passes and parameters are mapped;
// the rest is not yet. Member names are invented (NAME_PROVENANCE.md).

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
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace fs {
class File;
}

namespace gfx {

class SceneObj;

class DarknessFilter : public ScreenSpaceObj, private UtilMixin {
public:
    // A scrolling shadow layer of the filter or of the decal ("filterLayer_*", "decalLayer0_*").
    struct Layer {
        f32 m_Offset;       // 0x00
        f32 m_OffsetV;      // 0x04
        bool m_UseMirror;   // 0x08
    };

    // One of the two filter shadows ("filterShadow0_*").
    struct FilterShadow {
        s32 m_Type;         // 0x00
        f32 m_TexScaleX;    // 0x04
        f32 m_TexScaleY;    // 0x08
    };

    // The wave of the filter or of the decal ("filterWave_*").
    struct Wave {
        f32 m_Offset;        // 0x00
        f32 m_Frequency;     // 0x04
        f32 m_Amplitude;     // 0x08
        f32 m_Speed;         // 0x0c
        f32 m_Gradation;     // 0x10
        f32 m_GradationExp;  // 0x14
        bool m_Enable;       // 0x18
    };

    // The range of a velocity factor ("filterMinMulVelocity", "filterMaxMulVelocity").
    struct MulVelocity {
        f32 m_Max;  // 0x00
        f32 m_Min;  // 0x04
    };

    static const s32 LAYER_COUNT = 3;
    static const s32 FILTER_SHADOW_COUNT = 2;

    // The filter's settings; the constructor fills two copies, the requested and the applied ones.
    // The members are named after the "darkness_filter" parameters exchangeParams reads them from.
    struct Params {
        s32 m_Mode;                                  // 0x00
        bool m_EnableKeepTexAspect;                  // 0x04
        bool m_MasksNearReceivers;                   // 0x05: the near filter receivers get stencil mask 2
        f32 m_NormalCorrectDarknessExp;              // 0x08
        s32 m_TexAnimCount;                          // 0x0c
        f32 m_TexRegionU;                            // 0x10
        f32 m_TexValueMin;                           // 0x14
        nn::util::Vector3fType m_ShadowMulColorDefault;     // 0x20
        nn::util::Vector3fType m_ShadowMulColorPeraChara;   // 0x30
        nn::util::Vector3fType m_ShadowMulColorBackground;  // 0x40
        f32 m_ShadowCascadeSplit;                    // 0x50
        nn::util::Vector3fType m_CascadeEyePosition;  // 0x60
        bool m_EnableFixedEye;                       // 0x70
        f32 m_DecalHShadowAngleDeg;                  // 0x74
        f32 m_DecalHShadowHeight;                    // 0x78
        f32 m_DecalHShadowTexScaleX;                 // 0x7c
        f32 m_DecalHShadowTexScaleY;                 // 0x80
        u8 pad_84[0x88 - 0x84];
        f32 m_DecalVShadowTexScaleX;                 // 0x88
        f32 m_DecalVShadowTexScaleY;                 // 0x8c
        u8 pad_90[0x98 - 0x90];
        f32 m_DecalShadowWaveParam[3];               // 0x98
        FilterShadow m_FilterShadows[FILTER_SHADOW_COUNT];  // 0xa4
        s32 m_FilterShadowTexAnimFrameOffset;        // 0xbc
        f32 m_FilterShadowWaveParam[3];              // 0xc0
        Layer m_FilterLayer;                         // 0xcc
        Layer m_FilterLayers[LAYER_COUNT];           // 0xd8
        Layer m_DecalLayer;                          // 0xfc
        Layer m_DecalLayers[LAYER_COUNT];            // 0x108
        s32 m_FilterLayerCount;                      // 0x12c
        s32 m_DecalLayerCount;                       // 0x130
        f32 m_FilterYNoiseIntensity;                 // 0x134
        Wave m_FilterWave;                           // 0x138
        Wave m_DecalWave;                            // 0x154
        MulVelocity m_FilterMulVelocity;             // 0x170
        MulVelocity m_DecalMulVelocity;              // 0x178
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

    // The events and their playback (0x58 bytes; only the list is mapped).
    struct EventPlayer {
        std::vector<Event> m_Events;  // 0x00
        u8 pad_18[0x58 - 0x18];
    };

    // A file the filter loads and what was read from it (0x28 bytes; the contents' type is not
    // traced).
    struct LoadedFile {
        fs::File* m_File = nullptr;  // 0x00: released by destroy
        bool m_IsSetUp = false;      // 0x08 (provisional name)
        std::vector<u8> m_Contents;  // 0x10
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
        m_FadeScale = 1.0f;
    }
    // Draws the darkness models (inlined into draw).
    void _drawDarknessModel(CommandBuffer& buffer);

    Params m_Params;                                     // 0x630
    u8 pad_7b0[0x808 - 0x7b0];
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
    void* pad_b80 = nullptr;                             // 0xb80
    ColorBuffer* m_LdrBuffer = nullptr;                  // 0xb88: "full_r8g8b8a8"
    ColorBuffer* m_R10G10B10A2Buffer = nullptr;          // 0xb90: "full_r10g10b10a2"
    nn::gfx::DepthStencilState m_DepthTest;              // 0xb98: tests, does not write
    nn::gfx::DepthStencilState m_NoDepth;                // 0xbb4
    nn::gfx::BlendState m_Blend;                         // 0xbd0: blend mode 10
    u8 pad_bf8[0xc00 - 0xbf8];
    Params m_Applied;                                    // 0xc00
    u8 pad_d80[0xd90 - 0xd80];
    s32 m_TexAnimFrame;                                  // 0xd90
    u8 pad_d94[0xd98 - 0xd94];
    f32 m_DecalVShadowProgress;                          // 0xd98
    f32 m_DecalHShadowProgress;                          // 0xd9c
    f32 m_FilterShadowProgress[FILTER_SHADOW_COUNT];     // 0xda0
    u8 pad_da8[0xe20 - 0xda8];
    bool m_CustomFadeEnable;                             // 0xe20
    f32 m_FadeWidth;                                     // 0xe24
    f32 m_FadeExp;                                       // 0xe28
    f32 m_FadeScale;                                     // 0xe2c: 1 after the events are reset (provisional name)
    bool m_EnableSpecialLightIntensity;                  // 0xe30
    s32 m_SpecialMaterialId;                             // 0xe34
    f32 m_SpecialLightIntensity;                         // 0xe38
    EventPlayer* m_EventPlayer;                          // 0xe40
    std::unique_ptr<LoadedFile> m_LoadedFile;            // 0xe48
    bool m_IsEventReady;                                 // 0xe50: cleared with the events (provisional name)
    u8 pad_e51[0x1060 - 0xe51];
    bool m_KeepsMode;                                    // 0x1060: "mode" is not written (provisional name)
    u8 pad_1061[0x1068 - 0x1061];
};

}  // namespace gfx
