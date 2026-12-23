#pragma once

// gfx::AuroraFilmRenderer (RTTI names): the aurora film, waterfall, pond and bubble blower
// surfaces. Only the slot 2 override and the parameters are decompiled so far; their names come
// from the property set ("aurora_film"), the rest of the members are not mapped yet.

#include <stddef.h>
#include <memory>
#include <vector>

#include "gfx/element.h"
#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util_mixin.h"
#include "nn/util/util_Vector.h"

namespace gfx {

class Camera;
class ModelObj;
class SceneObj;

class AuroraFilmRenderer : public RenderObj, private UtilMixin {
public:
    // The "aurora_film" parameters.
    struct Params {
        nn::util::Vector3fType m_DiffuseColor = {{0.0f, 0.0f, 0.0f, 0.0f}};   // 0x00
        nn::util::Vector3fType m_DirLightColor = {{1.0f, 1.0f, 1.0f, 0.0f}};  // 0x10
        f32 m_Altitude = 0.0f;                     // 0x20
        f32 m_Azimuth = 45.0f;                     // 0x24
        f32 m_SpecularIblIntensity = 1.0f;         // 0x28
        // Advanced by calc each frame unless m_IsPaused (not a property).
        f32 m_Time = 0.0f;                         // 0x2c
        f32 m_WaterFallDetailParams[2] = {1.0f, 1.0f};  // 0x30
        f32 m_BubbleBlowerWaterFallAnmScale = 1.0f;     // 0x38
        bool m_BubbleBlowerEnablesShaderScroll = false;  // 0x3c
        f32 m_PondDetailParams[2] = {1.0f, 1.0f};  // 0x40
        f32 m_PondAnmScale = 1.0f;                 // 0x48
        f32 m_AuroraRepeat = 1.0f;                 // 0x4c
        f32 m_BubbleBlowerPondStartScrollOffset = 0.0f;  // 0x50
        f32 m_BubbleBlowerColorNoise[2] = {1.0f, 1.0f};  // 0x54
        f32 m_BubbleBlowerShapeNoise[3] = {0.0f, 0.0f, 1.0f};  // 0x5c
        // Constants word 0x27; not a property, not written outside the constructor.
        f32 m_ExtraParam = 0.0f;                   // 0x68
        f32 m_BubbleBlowerAnmScale = 1.0f;         // 0x6c
        f32 m_BubbleBlowerRepeat = 1.0f;           // 0x70
        // Constants words 0x11 and 0x28 as 1 or 0; not properties (provisional names).
        bool m_ExtraFlag = false;                  // 0x74
        bool m_ExtraFlag2 = false;                 // 0x75
        // Constants words 0x29-0x2b; not properties (provisional names).
        f32 m_ExtraValues[3] = {1.0f, 0.5f, 0.04f};  // 0x78
    };

    // What m_Constants holds (0xb0 bytes, slot 12 of the vertex and pixel stages, bound by
    // AuroraFilmComponent::beginShape). The layout is read off calc's stores.
    struct Constants {
        nn::util::Float4 m_DiffuseColor;        // 0x00: w is the specular IBL intensity
        nn::util::Float4 m_DirLightDirection;   // 0x10: w is 0
        nn::util::Float4 m_DirLightColor;       // 0x20: w is 0
        nn::util::Float4 m_UsesUniqueDirLight;  // 0x30: waterfall, pond, bubble blower as 1 or 0
        nn::util::Float4 m_Time;                // 0x40: the time, m_ExtraFlag as 1 or 0, 0, 0
        // The waterfall's detail parameters, the shader scroll as 1 or 0, its animation scale.
        nn::util::Float4 m_WaterFall;           // 0x50
        // The pond's animation scale, the aurora's repeat, the pond's detail parameters.
        nn::util::Float4 m_Pond;                // 0x60
        nn::util::Float4 m_PondScroll;          // 0x70: the start scroll offset, 0, 0, 0
        // The bubble blower's colour noise, repeat and animation scale.
        nn::util::Float4 m_BubbleBlower;        // 0x80
        nn::util::Float4 m_ShapeNoise;          // 0x90: w is m_ExtraParam
        nn::util::Float4 m_Extra;               // 0xa0: m_ExtraFlag2 as 1 or 0, m_ExtraValues 0, 2, 1
    };

    explicit AuroraFilmRenderer(Manager& manager);  // 0x71009d544c
    ~AuroraFilmRenderer() override;                 // 0x71009d5850
    // Refills the constants and gives them to the aurora film component of every shown model
    // of m_Scene (0x71009d5a00).
    void calc() override;
    // Draws the elements of model shader 0x23 (0x71009d5dd0).
    void draw(CommandBuffer& buffer) override;

    // Nothing to wait for: the caller may delete the object at once (0x71009d6458).
    bool destroy() override;
    // Handles no event (0x71009d6054).
    bool onEvent(s32 event, const void* arg) override;
    // The "aurora_film" parameters (0x71009d605c).
    void exchangeParams(ParamArchive& archive) override;

    SceneObj* m_Scene = nullptr;    // 0x5b0: set by wld::GfxObj::initialize
    Camera* m_Camera = nullptr;     // 0x5b8: set by wld::GfxObj::initialize
    UniformBuffer m_Constants;      // 0x5c0: Constants
    // The struct ends at the light direction: m_Models is at 0x708, so these flags are members of
    // the renderer (a 16-byte aligned struct holding them would take 0xb0 bytes).
    Params m_Params;                            // 0x660
    nn::util::Vector3fType m_DirLightDirection = {{0.0f, 0.0f, 0.0f, 0.0f}};  // 0x6f0
    bool m_WaterFallUsesUniqueDirLight = false;     // 0x700: "waterFall_UseUniqueDirLight"
    bool m_PondUsesUniqueDirLight = false;          // 0x701
    bool m_BubbleBlowerUsesUniqueDirLight = false;  // 0x702
    std::vector<ModelObj*> m_Models;                     // 0x708: the models with the component
    std::unique_ptr<element::Manager> m_ElementManager;  // 0x720
    nn::gfx::BlendState m_Blend;                         // 0x728
    bool m_IsPaused = false;                             // 0x750: stops m_Params.m_Time
};
static_assert(sizeof(AuroraFilmRenderer) == 0x760, "AuroraFilmRenderer layout");
static_assert(offsetof(AuroraFilmRenderer, m_Scene) == 0x5b0, "AuroraFilmRenderer layout");
static_assert(offsetof(AuroraFilmRenderer, m_WaterFallUsesUniqueDirLight) == 0x700, "AuroraFilmRenderer layout");
static_assert(offsetof(AuroraFilmRenderer, m_IsPaused) == 0x750, "AuroraFilmRenderer layout");
static_assert(sizeof(AuroraFilmRenderer::Params) == 0x90, "AuroraFilmRenderer::Params layout");
static_assert(offsetof(AuroraFilmRenderer::Params, m_BubbleBlowerWaterFallAnmScale) == 0x38,
              "AuroraFilmRenderer::Params layout");
static_assert(offsetof(AuroraFilmRenderer::Params, m_BubbleBlowerShapeNoise) == 0x5c,
              "AuroraFilmRenderer::Params layout");
static_assert(offsetof(AuroraFilmRenderer::Params, m_ExtraValues) == 0x78, "AuroraFilmRenderer::Params layout");
static_assert(sizeof(AuroraFilmRenderer::Constants) == 0xb0, "AuroraFilmRenderer::Constants layout");
static_assert(offsetof(AuroraFilmRenderer::Constants, m_WaterFall) == 0x50, "AuroraFilmRenderer::Constants layout");
static_assert(offsetof(AuroraFilmRenderer::Constants, m_Extra) == 0xa0, "AuroraFilmRenderer::Constants layout");

}  // namespace gfx
