#pragma once

// gfx::ModelComponent: an optional behaviour of a model (RTTI: about 50 gfx::*Component classes
// derive from it, each with a five-slot vtable). The model keeps its components in a map and
// creates them on demand (0x7100260558). Slots 2-4 are empty in the base (0x71003a96cc,
// 0x71003a96d0, 0x71003a96d4); their names describe how the overrides use them.

#include <functional>

#include "gfx/command_buffer.h"
#include "math/vector.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

namespace models {
class DefaultObj;
}

class ModelComponent {
public:
    virtual ~ModelComponent() {}
    // Per-frame update of the model's materials (slot 2, no arguments).
    virtual void calc() {}
    // Sets the component's shader parameters for a draw with `type` (slot 3).
    virtual void setupShader(CommandBuffer& buffer, ModelShaderType type) {}
    // Sets per-shape state before shape `shapeIndex` is drawn with `type` (slot 4).
    virtual void setupShape(CommandBuffer& buffer, s32 pass, ModelShaderType type, s32 shapeIndex) {}
};

// Components without members of their own: the destructors are empty.

class ReplaceAlbedoComponent : public ModelComponent {
public:
    ~ReplaceAlbedoComponent() override;  // 0x71003aa478
};

class PlaneClipComponent : public ModelComponent {
public:
    ~PlaneClipComponent() override;  // 0x71003ad3e0
};

class OceanClipComponent : public ModelComponent {
public:
    ~OceanClipComponent() override;  // 0x71003af724
};

class SparklyCoatingComponent : public ModelComponent {
public:
    ~SparklyCoatingComponent() override;  // 0x71003ae61c
    void calc() override;                 // 0x71003ae648
};

class HighlightCoatingComponent : public ModelComponent {
public:
    ~HighlightCoatingComponent() override;  // 0x71003ae8fc
    void calc() override;                   // 0x71003ae928
};

class ProbeTranslateComponent : public ModelComponent {
public:
    ~ProbeTranslateComponent() override;  // 0x7100965974
    void calc() override;                 // 0x71009659a0
};

class StarEffectComponent : public ModelComponent {
public:
    ~StarEffectComponent() override;  // 0x7100965a04
    void calc() override;             // 0x7100965a30
};

class ExtraEmissionComponent : public ModelComponent {
public:
    ~ExtraEmissionComponent() override;  // 0x71009dec34
    void calc() override;                // 0x71009dec60
};

class PeraShadowComponent : public ModelComponent {
public:
    static const u16 KIND = 0x33;

    ~PeraShadowComponent() override;  // 0x71009ed9e0
    void calc() override;             // 0x71009eda0c
    void setupShader(CommandBuffer& buffer, ModelShaderType type) override;  // 0x71009ede00

    u8 pad_8[0x54 - 0x8];
    bool m_CastShadow;  // 0x54 (chr::SetCastPeraShadowEnable)
    u8 pad_55[0x70 - 0x55];
    s32 m_Channel;      // 0x70 (chr::SetChannelPeraShadow)
};

class MapOpenComponent : public ModelComponent {
public:
    ~MapOpenComponent() override;  // 0x71009f0a58
    void calc() override;          // 0x71009f0a84
};

// The model's fade in and out (key 6). Only the callbacks chr::ShadowOffOnModelFade installs
// are mapped; what calls each is not traced.
class ModelFadeComponent : public ModelComponent {
public:
    static const u16 KIND = 6;

    u8 pad_8[0xb0 - 0x8];
    std::function<void(models::DefaultObj*)> m_OnFadeInEnd;     // 0xb0: shadow back on
    std::function<void(models::DefaultObj*)> m_OnFadeOutEnd;    // 0xe0: shadow off if on
    std::function<void(models::DefaultObj*)> m_OnFadeOutStart;  // 0x110: shadow off
};

// The settings of a model's reflection drawn after the scene (AfterReflectionComponent's object;
// the class is not mapped). Members named after the chr and btl::unit natives that set them.
struct AfterReflectionSetting {
    u8 pad_0[0x30];
    bool m_Enable;               // 0x30
    bool m_IgnoreCategoryFlag;   // 0x31
    u8 pad_32;
    bool m_DisableTexture;       // 0x33
};

// The model's reflection drawn after the scene (key 0x38).
class AfterReflectionComponent : public ModelComponent {
public:
    static const u16 KIND = 0x38;

    AfterReflectionSetting* m_Setting;  // 0x08
};

// A colour drawn over the model (key 0x2d; vtable 0x7100efa9b0). The member names follow the
// chr natives that set them (SetAlbedoAndEmission, SetBlendType_OverWriteColor).
class OverWriteColorComponent : public ModelComponent {
public:
    static const u16 KIND = 0x2d;

    models::DefaultObj* m_Model;  // 0x08
    s32 m_BlendType;              // 0x10
    u8 pad_14[0xc0 - 0x14];
    nn::util::Vector3f m_Albedo;  // 0xc0
    f32 m_Alpha;                  // 0xd0
    f32 m_Emission;               // 0xd4
    f32 m_EmissionAlpha;          // 0xd8: 0 while m_Emission is not set
    bool m_Enable;                // 0xdc
    bool m_EnableToTargetNode;    // 0xdd: cleared with m_Enable
    u8 pad_de[0xe0 - 0xde];
};

class EventFilterComponent : public ModelComponent {
public:
    ~EventFilterComponent() override;  // 0x71009f3aec
    void setupShader(CommandBuffer& buffer, ModelShaderType type) override;  // 0x71009f3b18
};

// The component of a layout shown on a monitor (key 0x25; RTTI gfx::MonitorComponent). The
// member name follows ui::model::SetTargetMonitorID.
class MonitorComponent : public ModelComponent {
public:
    static const u16 KIND = 0x25;

    u8 pad_8[0x80 - 0x8];
    s32 m_TargetMonitorId;  // 0x80
};

// The component that renders a model into a texture (key 0x28; RTTI gfx::OffscreenComponent).
// The member names follow the ui::model::Offscreen* natives.
class OffscreenComponent : public ModelComponent {
public:
    static const u16 KIND = 0x28;

    // Updates the clip from m_ClipPos and m_ClipScale (0x71009df7d0).
    void updateClip();

    u8 pad_8[0xa8 - 0x8];
    math::Vec2 m_UvScale;     // 0xa8
    math::Vec2 m_ModelScale;  // 0xb0
    f32 m_ModelScaleZ;        // 0xb8
    u8 pad_bc[0x1a8 - 0xbc];
    s32 m_RenderType;     // 0x1a8
    s32 m_DepthCompType;  // 0x1ac
    u8 pad_1b0[0x200 - 0x1b0];
    math::Vec2 m_SettingSize;    // 0x200
    math::Vec2 m_SettingCenter;  // 0x208: 960 x 540 once the size is set
    // The blend rate of the capture taken before (index 0) and after (index 1) the frame.
    f32 m_BlendRate[2];  // 0x210
    bool m_BlendRateSet;  // 0x218
    bool m_BlendToFrameBuffer;  // 0x219
    u8 pad_21a[0x21c - 0x21a];
    s32 m_BlendPixelPattern;       // 0x21c
    s32 m_NonBlendPixelAlphaType;  // 0x220
    u8 pad_224[0x230 - 0x224];
    struct Clip {
        nn::util::Vector3f m_Pos;    // the centre of the clip box
        nn::util::Vector3f m_Scale;  // its size
        bool m_EveryTime;            // updateClip runs every frame
        bool m_Dirty;
    };
    Clip m_Clip;  // 0x230
};

}  // namespace gfx
