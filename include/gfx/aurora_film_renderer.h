#pragma once

// gfx::AuroraFilmRenderer (RTTI names): the aurora film, waterfall, pond and bubble blower
// surfaces. Only the slot 2 override and the parameters are decompiled so far; their names come
// from the property set ("aurora_film"), the rest of the members are not mapped yet.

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
        nn::util::Vector3fType m_DiffuseColor;     // 0x00
        nn::util::Vector3fType m_DirLightColor;    // 0x10
        f32 m_Altitude;                            // 0x20
        f32 m_Azimuth;                             // 0x24
        f32 m_SpecularIblIntensity;                // 0x28
        // Advanced by calc each frame unless m_IsPaused (not a property).
        f32 m_Time;                                // 0x2c
        f32 m_WaterFallDetailParams[2];            // 0x30
        f32 m_BubbleBlowerWaterFallAnmScale;       // 0x38
        bool m_BubbleBlowerEnablesShaderScroll;    // 0x3c
        f32 m_PondDetailParams[2];                 // 0x40
        f32 m_PondAnmScale;                        // 0x48
        f32 m_AuroraRepeat;                        // 0x4c
        f32 m_BubbleBlowerPondStartScrollOffset;   // 0x50
        f32 m_BubbleBlowerColorNoise[2];           // 0x54
        f32 m_BubbleBlowerShapeNoise[3];           // 0x5c
        // Constants word 0x27; not a property, not written outside the constructor.
        f32 m_ExtraParam;                          // 0x68
        f32 m_BubbleBlowerAnmScale;                // 0x6c
        f32 m_BubbleBlowerRepeat;                  // 0x70
        // Constants words 0x11 and 0x28 as 1 or 0; not properties (provisional names).
        bool m_ExtraFlag;                          // 0x74
        bool m_ExtraFlag2;                         // 0x75
        // Constants words 0x29-0x2b; not properties (provisional names).
        f32 m_ExtraValues[3];                      // 0x78
        u8 pad_84[0x90 - 0x84];
        // The light direction from the azimuth and altitude.
        nn::util::Vector3fType m_DirLightDirection;  // 0x90
        bool m_WaterFallUsesUniqueDirLight;        // 0xa0: "waterFall_UseUniqueDirLight"
        bool m_PondUsesUniqueDirLight;             // 0xa1
        bool m_BubbleBlowerUsesUniqueDirLight;     // 0xa2
    };

    // What m_Constants holds (0xb0 bytes, slot 12 of the vertex and pixel stages, bound by
    // AuroraFilmComponent::beginShape). The layout is read off calc's stores.
    struct Constants {
        f32 m_DiffuseColor[3];         // 0x00
        f32 m_SpecularIblIntensity;    // 0x0c
        f32 m_DirLightDirection[4];    // 0x10: w is 0
        f32 m_DirLightColor[4];        // 0x20: w is 0
        f32 m_UsesUniqueDirLight[4];   // 0x30: waterfall, pond, bubble blower as 1 or 0
        f32 m_Time;                    // 0x40
        f32 m_ExtraFlag;               // 0x44
        f32 pad_48[2];                 // 0x48
        f32 m_WaterFallDetailParams[2];   // 0x50
        f32 m_EnablesShaderScroll;     // 0x58
        f32 m_WaterFallAnmScale;       // 0x5c
        f32 m_PondAnmScale;            // 0x60
        f32 m_AuroraRepeat;            // 0x64
        f32 m_PondDetailParams[2];     // 0x68
        f32 m_PondStartScrollOffset;   // 0x70
        f32 pad_74[3];                 // 0x74
        f32 m_ColorNoise[2];           // 0x80
        f32 m_BubbleBlowerRepeat;      // 0x88
        f32 m_BubbleBlowerAnmScale;    // 0x8c
        f32 m_ShapeNoise[3];           // 0x90
        f32 m_ExtraParam;              // 0x9c
        f32 m_ExtraFlag2;              // 0xa0
        f32 m_ExtraValues[3];          // 0xa4: m_ExtraValues 0, 2, 1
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
    Params m_Params;                // 0x660
    u8 pad_703[0x708 - 0x703];
    std::vector<ModelObj*> m_Models;                     // 0x708: the models with the component
    std::unique_ptr<element::Manager> m_ElementManager;  // 0x720
    nn::gfx::BlendState m_Blend;                         // 0x728
    bool m_IsPaused = false;                             // 0x750: stops m_Params.m_Time
};

}  // namespace gfx
