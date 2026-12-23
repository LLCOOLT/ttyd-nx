#pragma once

// gfx::TracingPaperObj (RTTI names): draws the models made of tracing paper (model shader 0x22)
// layer by layer into the shared "full_r8g8b8a8" buffer and lights each layer from the front and
// the back. Parameter names come from the property set ("layerLighting"); the other member
// names are invented (NAME_PROVENANCE.md).

#include <stddef.h>
#include <map>
#include <memory>
#include <vector>

#include "gfx/element.h"
#include "gfx/models/default_obj.h"
#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/texture.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"

namespace gfx {

class ModelObj;
class SceneObj;

class TracingPaperObj : public ScreenSpaceObj, private UtilMixin {
public:
    // The most layers drawn in a frame.
    static const s32 LAYER_COUNT = 6;
    // The lights added to the front and the back light ("addLight_0", "addLight_1").
    static const s32 ADD_LIGHT_COUNT = 2;

    // The lights of every layer.
    enum {
        LIGHT_FRONT,
        LIGHT_BACK,
        LIGHT_COUNT,
    };

    // One light of the "layerLighting" parameters.
    struct Light {
        nn::util::Vector3fType m_Color = {{1.0f, 1.0f, 1.0f, 0.0f}};  // 0x00
        f32 m_Intensity = 0.0f;          // 0x10
        // "absorption" of the front light, "absorptionPower" of the back light, "addLightOffset_"
        // of the added lights.
        f32 m_Absorption = 0.0f;         // 0x14
        bool m_Enable = true;            // 0x18
        f32 m_AttenFactor[3] = {1.0f, 1.0f, 0.0f};  // 0x1c
    };

    // The lights of the scene constants: the front and back light, then the added ones.
    static const s32 SCENE_LIGHT_COUNT = LIGHT_COUNT + ADD_LIGHT_COUNT;

    // The constants every layer is drawn with (slot 11), as calc writes them.
    struct SceneConstants {
        f32 m_AlbedoMulColor[3];                      // 0x00: linear
        f32 m_AlphaTestThreshold;                     // 0x0c
        f32 m_LightColors[SCENE_LIGHT_COUNT][4];      // 0x10: colour, intensity (0 when off)
        f32 m_LightDirections[SCENE_LIGHT_COUNT][4];  // 0x50: -z, +z, -y, +y
        f32 m_LightAttens[SCENE_LIGHT_COUNT][4];      // 0x90: the attenuation factors, 0
        f32 m_MaxLayerAlpha;                          // 0xd0
        f32 m_LayerAlphaScale;                        // 0xd4
    };
    // The constants a layer is lit with (slot 12): where each light of the scene constants sits,
    // the middle of a face of the layer's bounds moved by the light's offset.
    struct LayerConstants {
        struct LightPosition {
            nn::util::Float3 m_Position;  // 0x00
            f32 m_W;                      // 0x0c: 1
        };
        LightPosition m_LightPositions[SCENE_LIGHT_COUNT];  // 0x00
    };

    // Each layer's buffer sits in a struct of its own (as UniformBuffer::Slot): the constructor then
    // takes a buffer's address again where it sets it up, apart from the member initialiser's.
    struct LayerBuffer {
        UniformBuffer m_Buffer;
    };

    explicit TracingPaperObj(Manager& manager);  // 0x71009cef28
    ~TracingPaperObj() override;                 // 0x71009cfdc4

    // Nothing to wait for: the caller may delete the object at once (0x71009d2a44).
    bool destroy() override;
    void calc() override;                       // 0x71009d00a8
    void draw(CommandBuffer& buffer) override;  // 0x71009d1368
    // Event 1 asks for a new drawing; only event 0 is reported as handled (0x71009d18d8).
    bool onEvent(s32 event, const void* arg) override;
    // The "layerLighting" parameters (0x71009d18f8).
    void exchangeParams(ParamArchive& archive) override;

    // Draws every tracing paper element as one layer (0x71009d1774).
    void _simpleDraw(CommandBuffer& buffer);
    // Draws the elements group by group, then those without a group (inlined into draw).
    // Draws them as one layer when no group has elements.
    void _groupDraw(CommandBuffer& buffer);
    // Binds the scene constants for the vertex and pixel shaders.
    void _setSceneBuffer(CommandBuffer& buffer) {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address;
        m_SceneBuffer.getGpuAddress(&address);
        nn::gfx::CommandBuffer& commands = buffer.m_Buffers[current];
        commands.SetConstantBuffer(11, nn::gfx::ShaderStage_Vertex, address, sizeof(SceneConstants));
        commands.SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, address, sizeof(SceneConstants));
    }
    // Draws the picked elements into the layer buffer (0x71009d2438).
    void _drawLayer(CommandBuffer& buffer);
    // Lights the layer buffer with the constants of `layer` (0x71009d2694).
    void _drawLighting(CommandBuffer& buffer, s32 layer);
    // Gives the tracing paper component of every model the shader (0x71009d2908).
    void _setShader(std::shared_ptr<Shader> shader);
    // Builds the sampler and the pipeline states (inlined into the constructor).
    void _initializeState();

    // The bounds of each tracing paper group (TracingPaperComponent::m_Layer), gathered by calc
    // (the nodes are freed by 0x71009d2a84).
    std::map<s32, models::CalcViewArg> m_Groups;         // 0x630
    SceneObj* m_Scene = nullptr;                         // 0x648: whose models calc looks through
    void* m_Spare = nullptr;                             // 0x650: zeroed by the constructor, not used
    ColorBuffer* m_LayerBuffer = nullptr;                // 0x658: "full_r8g8b8a8"
    std::shared_ptr<Shader> m_LightingShader;            // 0x660: not traced
    std::shared_ptr<Shader> m_LayerShader;               // 0x670: "layerd_tracing_paper"
    std::vector<ModelObj*> m_Models;                     // 0x680
    UniformBuffer m_SceneBuffer;                         // 0x698
    LayerBuffer m_LayerBuffers[LAYER_COUNT];             // 0x738
    std::unique_ptr<element::Manager> m_ElementManager;  // 0xaf8
    nn::gfx::BlendState m_LayerBlend;                    // 0xb00
    nn::gfx::BlendState m_LightingBlend;                 // 0xb28
    nn::gfx::DepthStencilState m_LayerDepthStencil;      // 0xb50
    nn::gfx::RasterizerState m_LayerRasterizer;          // 0xb6c
    util::Sampler m_Sampler;                             // 0xba0
    s32 m_Layer = 0;                                     // 0xc20: the group being drawn
    nn::util::Vector3fType m_AlbedoMulColor;             // 0xc30
    Light m_Lights[SCENE_LIGHT_COUNT];                   // 0xc40: front, back, then the added ones
    bool m_IsDebug = false;                              // 0xd00: not traced
    f32 m_LayerAlphaScale;                               // 0xd04
    f32 m_MaxLayerAlpha;                                 // 0xd08
    f32 m_AlphaTestThreshold;                            // 0xd0c
    bool m_UsesGroups;                                   // 0xd10
    bool m_UsesLighting;                                 // 0xd11: set by the constructor, not traced
    s32 m_DebugLayer = 0;                                // 0xd14: the group drawn with m_IsDebugLayer
    bool m_IsDebugLayer = false;                         // 0xd18
    bool m_IsDirty = true;                               // 0xd19: the models are collected again
    s32 m_DrawCount = 0;                                 // 0xd1c: elements drawn by the last draw
    bool m_HasGroups = false;                            // 0xd20: a group had elements
    bool m_HasUngrouped = false;                         // 0xd21: an element has no group
    s32 m_LastEmptyLayer = -1;                           // 0xd24
    bool m_IsSimple = false;                             // 0xd28: no group had elements
    bool m_IsMixed = false;                              // 0xd29: grouped and ungrouped elements
    bool m_IsEnabled = true;                             // 0xd2a: not traced
    bool m_IsPaused = false;                             // 0xd2b: not traced
};
static_assert(sizeof(TracingPaperObj) == 0xd30, "TracingPaperObj layout");
static_assert(offsetof(TracingPaperObj, m_Groups) == 0x630, "TracingPaperObj layout");
static_assert(offsetof(TracingPaperObj, m_LayerBuffers) == 0x738, "TracingPaperObj layout");
static_assert(offsetof(TracingPaperObj, m_Lights) == 0xc40, "TracingPaperObj layout");
static_assert(offsetof(TracingPaperObj, m_IsDirty) == 0xd19, "TracingPaperObj layout");
static_assert(offsetof(TracingPaperObj, m_IsPaused) == 0xd2b, "TracingPaperObj layout");
static_assert(sizeof(TracingPaperObj::Light) == 0x30, "TracingPaperObj::Light layout");
static_assert(offsetof(TracingPaperObj::Light, m_AttenFactor) == 0x1c, "TracingPaperObj::Light layout");
static_assert(sizeof(TracingPaperObj::SceneConstants) == 0xd8, "TracingPaperObj::SceneConstants layout");
static_assert(offsetof(TracingPaperObj::SceneConstants, m_LayerAlphaScale) == 0xd4,
              "TracingPaperObj::SceneConstants layout");
static_assert(sizeof(TracingPaperObj::LayerConstants) == 0x40, "TracingPaperObj::LayerConstants layout");
static_assert(sizeof(TracingPaperObj::LayerConstants::LightPosition) == 0x10,
              "TracingPaperObj::LayerConstants::LightPosition layout");
static_assert(offsetof(TracingPaperObj::LayerConstants::LightPosition, m_W) == 0xc,
              "TracingPaperObj::LayerConstants::LightPosition layout");

}  // namespace gfx
