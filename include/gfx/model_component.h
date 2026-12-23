#pragma once

// gfx::ModelComponent: an optional behaviour of a model (RTTI: about 50 gfx::*Component classes
// derive from it, each with a five-slot vtable). The model keeps its components in a map and
// creates them on demand (0x7100260558). Slots 2-4 are empty in the base (0x71003a96cc,
// 0x71003a96d0, 0x71003a96d4); their names describe how the overrides use them.

#include <arm_neon.h>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gfx/command_buffer.h"
#include "gfx/sharpen_shaders.h"
#include "gfx/uniform_buffer.h"
#include "math/vector.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

namespace models {
class DefaultObj;
}
namespace lct {
class Locator;
}
class Shader;
class ModelObj;

class ModelComponent {
public:
    virtual ~ModelComponent() {}
    // Per-frame update of the model's materials (slot 2, no arguments).
    virtual void calc() {}
    // DefaultObj::drawElement calls slots 3 and 4 around the draw of shape `shapeIndex`, passing
    // the shader type it resolved for the shape (DefaultObj::resolveShaderType; 0 for the
    // material's default) and the CollectType of the pass being drawn (its `type`, in the
    // ModelShaderType slot of the signature; AuroraFilmComponent tests it against 9).
    // Before the draw (slot 3): binds the component's states and shader parameters.
    virtual void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {}
    // After the draw (slot 4).
    virtual void endShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {}
};

// Components without members of their own: the destructors are empty.

class ReplaceAlbedoComponent : public ModelComponent {
public:
    // The key MonitorScene::update looks the component up by.
    static const u16 KIND = 9;

    ~ReplaceAlbedoComponent() override;  // 0x71003aa478

    // Binds `texture` to the "_a0" (albedo) samplers of shape m_ShapeIndex's material
    // (0x71003aa4a4; wld::GfxObj's virtual scenes).
    void setTexture(const nn::g3d::TextureRef& texture);
    // Binds m_Original back (0x71003aa5ec; EndVirtualScene).
    void restoreTexture();

    models::DefaultObj* m_Model = nullptr;  // 0x08
    nn::g3d::TextureRef m_Original = {};    // 0x10: the albedo the material had
    s32 m_ShapeIndex;                       // 0x20
    s32 m_State;                            // 0x24: the callers act only while it is 0
};
static_assert(sizeof(ReplaceAlbedoComponent) == 0x28, "ReplaceAlbedoComponent layout");
static_assert(offsetof(ReplaceAlbedoComponent, m_Model) == 0x8, "ReplaceAlbedoComponent layout");
static_assert(offsetof(ReplaceAlbedoComponent, m_State) == 0x24, "ReplaceAlbedoComponent layout");

// Clips the model at a height (key 0xf; chr::SetPlaneClipLessThan, SetPlaneClipGreaterThan).
class PlaneClipComponent : public ModelComponent {
public:
    static const u16 KIND = 0xf;

    ~PlaneClipComponent() override;  // 0x71003ad3e0

    // Binds the component to `model` (inlined into DefaultObj::getComponent).
    void attach(models::DefaultObj* model) { m_Model = model; }

    models::DefaultObj* m_Model = nullptr;  // 0x08
};
static_assert(sizeof(PlaneClipComponent) == 0x10, "PlaneClipComponent layout");
static_assert(offsetof(PlaneClipComponent, m_Model) == 0x8, "PlaneClipComponent layout");

// Clips the model at the ocean's surface (key 0x10; chr::ChangeDisplayTypeToOceanClip*).
class OceanClipComponent : public ModelComponent {
public:
    static const u16 KIND = 0x10;

    ~OceanClipComponent() override;  // 0x71003af724

    // Binds the component to `model` (inlined into DefaultObj::getComponent).
    void attach(models::DefaultObj* model) { m_Model = model; }

    models::DefaultObj* m_Model = nullptr;                       // 0x08
    nn::util::Vector3f m_FillColor = {{{1.0f, 1.0f, 1.0f, 0.0f}}};  // 0x10
    s32 m_Mode = 0;  // 0x20: 1 clipped, 2 clipped and filled, 0 off
};
static_assert(sizeof(OceanClipComponent) == 0x30, "OceanClipComponent layout");
static_assert(offsetof(OceanClipComponent, m_Model) == 0x8, "OceanClipComponent layout");
static_assert(offsetof(OceanClipComponent, m_Mode) == 0x20, "OceanClipComponent layout");

// Gives the shapes of the model's "Coating" materials their gradient.
class SparklyCoatingComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components (DefaultObj::_createComponents).
    static const u16 KIND = 0x15;
    // The render category of the shapes the component sets.
    static const s32 RENDER_CATEGORY = 0x12;

    ~SparklyCoatingComponent() override;  // 0x71003ae61c
    void calc() override;                 // 0x71003ae648
    // Binds the component to `model` and reads the gradient from the translations of the bones
    // whose "Coating" user data is "GradBegin" or "GradEnd" (0x71003ae738).
    void initialize(models::DefaultObj* model);

    models::DefaultObj* m_Model = nullptr;  // 0x08
    // The "GradBegin" and "GradEnd" user data of the coating material.
    nn::util::Vector3f m_GradBegin = {{{0.0f, 0.0f, 0.0f, 0.0f}}};  // 0x10
    nn::util::Vector3f m_GradEnd = {{{0.0f, 1.0f, 0.0f, 0.0f}}};    // 0x20
};
static_assert(sizeof(SparklyCoatingComponent) == 0x30, "SparklyCoatingComponent layout");
static_assert(offsetof(SparklyCoatingComponent, m_Model) == 0x8, "SparklyCoatingComponent layout");
static_assert(offsetof(SparklyCoatingComponent, m_GradEnd) == 0x20, "SparklyCoatingComponent layout");

class HighlightCoatingComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components (DefaultObj::_createComponents).
    static const u16 KIND = 0x16;
    ~HighlightCoatingComponent() override;  // 0x71003ae8fc
    // Writes m_BasePos, moved by the model's world matrix, to the effect parameters of the
    // shapes of render category RENDER_CATEGORY (0x71003ae928).
    void calc() override;
    // Binds the component to `model` and reads m_BasePos from the translation of the first bone
    // whose "Coating" user data is "HighlightBasePos" (0x71003aea34).
    void initialize(models::DefaultObj* model);

    static const s32 RENDER_CATEGORY = 0x13;

    models::DefaultObj* m_Model = nullptr;  // 0x08
    nn::util::Vector3f m_BasePos = {{{0.0f, 0.0f, 0.0f, 0.0f}}};  // 0x10
};
static_assert(sizeof(HighlightCoatingComponent) == 0x20, "HighlightCoatingComponent layout");
static_assert(offsetof(HighlightCoatingComponent, m_Model) == 0x8, "HighlightCoatingComponent layout");
static_assert(offsetof(HighlightCoatingComponent, m_BasePos) == 0x10, "HighlightCoatingComponent layout");

class ProbeTranslateComponent : public ModelComponent {
public:
    static const u16 KIND = 0x18;

    ~ProbeTranslateComponent() override;  // 0x7100965974
    // While the model is shown, moves the renderer's probe follow position: to zero in follow
    // mode 0, to the locator in mode 1 (0x71009659a0).
    void calc() override;

    // Takes the model (inlined into ModelObj::getComponent; chr::SetLctForProbe).
    void attach(models::DefaultObj* model) { m_Model = model; }

    models::DefaultObj* m_Model = nullptr;  // 0x08
    // The locator the model's light probe is sampled at (chr::SetLctForProbe).
    lct::Locator* m_Locator;                // 0x10
};
static_assert(sizeof(ProbeTranslateComponent) == 0x18, "ProbeTranslateComponent layout");
static_assert(offsetof(ProbeTranslateComponent, m_Model) == 0x8, "ProbeTranslateComponent layout");
static_assert(offsetof(ProbeTranslateComponent, m_Locator) == 0x10, "ProbeTranslateComponent layout");

class StarEffectComponent : public ModelComponent {
public:
    // m_State values.
    static const s32 STATE_NONE = 0;
    static const s32 STATE_RUN = 1;
    static const s32 STATE_RUN_RESET = 2;  // the model's display type is reset at the end

    ~StarEffectComponent() override;  // 0x7100965a04
    // Advances the effect and writes its cosine pulse to the first clip parameter of every
    // shape; at the end stops (0x7100965a30). Member names are invented (NAME_PROVENANCE.md).
    void calc() override;

    models::DefaultObj* m_Model;  // 0x08
    s32 m_State;                  // 0x10: STATE_*
    f32 m_Time;                   // 0x14
    f32 m_Duration;               // 0x18
    f32 m_Cycles;                 // 0x1c: pulses over m_Duration
    f32 m_Phase;                  // 0x20
    bool m_IsPaused;              // 0x24: m_Time stands still
    bool m_IsOff;                 // 0x25: the pulse is written as 0
};
static_assert(sizeof(StarEffectComponent) == 0x28, "StarEffectComponent layout");
static_assert(offsetof(StarEffectComponent, m_Model) == 0x8, "StarEffectComponent layout");
static_assert(offsetof(StarEffectComponent, m_IsOff) == 0x25, "StarEffectComponent layout");

// The extra emission of a model's colour (key 0x27; RTTI gfx::ExtraEmissionComponent). The member
// names follow chr::SetExEmissionParam.
class ExtraEmissionComponent : public ModelComponent {
public:
    static const u16 KIND = 0x27;

    ~ExtraEmissionComponent() override;  // 0x71009dec34
    // While enabled, writes the emission to every shape's effect parameters and to each shape's
    // material "emission" parameter (0x71009dec60).
    void calc() override;

    models::DefaultObj* m_Model = nullptr;  // 0x08
    bool m_Enable = false;      // 0x10
    u8 pad_11[0x14 - 0x11];
    f32 m_Emission = 0.0f;      // 0x14
    f32 m_ColorBlend = 0.0f;    // 0x18
};
static_assert(sizeof(ExtraEmissionComponent) == 0x20, "ExtraEmissionComponent layout");
static_assert(offsetof(ExtraEmissionComponent, m_Model) == 0x8, "ExtraEmissionComponent layout");
static_assert(offsetof(ExtraEmissionComponent, m_ColorBlend) == 0x18, "ExtraEmissionComponent layout");
// FIXME: the name the component had before its RTTI name was known.
typedef ExtraEmissionComponent ExEmissionComponent;

class PeraShadowComponent : public ModelComponent {
public:
    static const u16 KIND = 0x33;

    ~PeraShadowComponent() override;  // 0x71009ed9e0
    void calc() override;             // 0x71009eda0c
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;  // 0x71009ede00

    // Binds the component to `model` (inlined into DefaultObj::getComponent; the member
    // initializers are the inlined constructor's stores).
    void attach(models::DefaultObj* model) { m_Model = model; }

    // PeraObjShadow's light direction, turned about Y toward `reference` so that the two are at
    // most `maxAngle` degrees apart (0x71009eda10; name invented).
    nn::util::Vector3fType clampLightDirection(f32 maxAngle, const nn::util::Vector3fType& direction,
                                               const nn::util::Vector3fType& reference) const;
    // The view and projection of the model's shadow along `lightDir`, fitted to the light-space box
    // of the shapes that cast it (`lightRotation` is PeraObjShadow::calc's light frame, a pure
    // rotation: world p goes to (p.x, p.y, p.lightDir)). The near plane is `offset` before the box,
    // the far plane `depth` past it. *outHasShapes is cleared when no shape casts. Returns whether a
    // skinned (non-rigid) shape contributed (0x71009ede04; name invented).
    bool calcShadowMtxs(bool* outHasShapes, nn::util::MatrixRowMajor4x3fType* outView,
                        nn::util::MatrixRowMajor4x4fType* outProj,
                        const nn::util::MatrixRowMajor4x4fType& lightRotation, const nn::util::Vector3fType& lightDir,
                        f32 offset, f32 depth, f32 rayLength);
    // The same, fitted to the box between `corner0` and `corner1` (0x71009eeaf0; name invented,
    // written in part).
    bool calcShadowMtxsFromBounds(f32 offset, f32 depth, nn::util::MatrixRowMajor4x3fType* outView,
                                  nn::util::MatrixRowMajor4x4fType* outProj,
                                  const nn::util::Vector3fType& corner0, const nn::util::Vector3fType& corner1,
                                  const nn::util::MatrixRowMajor4x4fType& lightRotation,
                                  const nn::util::Vector3fType& lightDir);

    // The kind of model (m_Disabled).
    s32 kind() const { return static_cast<s32>(m_Disabled); }

    models::DefaultObj* m_Model = nullptr;  // 0x08
    u8 pad_10[0x50 - 0x10];
    // The kind of model: 0 from DefaultObj::enablePeraShadow(true) (the battle's paper models), 1 the
    // NPC kind, 2 from chr::EnablePeraShadow. PeraObjShadow::calc takes the kind to pick the shadow's
    // texture size and whether it casts without the limit break mode (the name is from the
    // enablePeraShadow argument it was first found by; see kind()).
    // The inlined constructor (DefaultObj::enablePeraShadow, chr::EnablePeraShadow) leaves it unset.
    u32 m_Disabled;            // 0x50
    bool m_CastShadow = true;  // 0x54 (chr::SetCastPeraShadowEnable)
    u8 pad_55[0x58 - 0x55];
    // The size (2 x the half sizes, in light-space world units) of the last shadow projection, and
    // the world point its camera looks from: the centre of the near plane (provisional names).
    f32 m_ShadowWidth = 0.0f;              // 0x58
    f32 m_ShadowHeight = 0.0f;             // 0x5c
    nn::util::Vector3fType m_ShadowCenter = {};  // 0x60
    s32 m_Channel = 0;      // 0x70 (chr::SetChannelPeraShadow; chr::EnablePeraShadow sets 1)
    // The box is fitted as a square of 0.8 x the farthest light-plane corner distance when every
    // casting shape is rigid; PeraObjShadow sets it for a component of m_Disabled 1 (provisional
    // name).
    bool m_FitsCircle = true;  // 0x74
    // Counted by PeraObjShadow::calc with the casters that have a shadow volume (not traced).
    bool m_Flag75 = false;     // 0x75: true from chr::EnablePeraShadow
    // With the channel's enableDarknessFade, PeraObjShadow::_drawCore picks the darkness-fade
    // variant of the receive program for this caster (chr::EnablePeraShadow's argument).
    bool m_UsesDarknessFade = true;  // 0x76
    // The far plane is pulled in to where the line along world X at height `rayLength`
    // (PeraObjShadow's channel thresholdCutY) crosses the box (provisional name).
    bool m_ClipsToRay = false;  // 0x77
    // Both inlined constructors allocate 0x80 bytes; nothing is known to use the tail.
    u8 pad_78[0x80 - 0x78];
};
static_assert(sizeof(PeraShadowComponent) == 0x80, "PeraShadowComponent layout");
static_assert(offsetof(PeraShadowComponent, m_Model) == 0x8, "PeraShadowComponent layout");
static_assert(offsetof(PeraShadowComponent, m_Channel) == 0x70, "PeraShadowComponent layout");
static_assert(offsetof(PeraShadowComponent, m_ClipsToRay) == 0x77, "PeraShadowComponent layout");

// Lights a map's model as it opens: writes the colour, alpha and emission of every shape
// (member names invented).
class MapOpenComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components (DefaultObj::_createComponents).
    static const u16 KIND = 0x36;
    ~MapOpenComponent() override;  // 0x71009f0a58
    // Writes the effect parameters and the linear colour of every shape and, while enabled, the
    // materials' "emission" (0x71009f0a84).
    void calc() override;

    models::DefaultObj* m_Model = nullptr;  // 0x08
    nn::util::Vector3fType m_Color = {};    // 0x10: sRGB, written linear
    f32 m_Alpha = 4.0f;                     // 0x20
    bool m_IsEnabled = false;               // 0x24
    f32 m_EmissionScale = 1.0f;             // 0x28: effect parameter y while enabled
    f32 m_EmissionOffset = 0.0f;            // 0x2c: effect parameter z while enabled
};
static_assert(sizeof(MapOpenComponent) == 0x30, "MapOpenComponent layout");
static_assert(offsetof(MapOpenComponent, m_Model) == 0x8, "MapOpenComponent layout");
static_assert(offsetof(MapOpenComponent, m_EmissionOffset) == 0x2c, "MapOpenComponent layout");

// The model's fade in and out (key 6). Only the callbacks chr::ShadowOffOnModelFade installs
// are mapped; what calls each is not traced.
class ModelFadeComponent : public ModelComponent {
public:
    static const u16 KIND = 6;

    ModelFadeComponent();
    ~ModelFadeComponent() override;  // 0x71003a9f80
    // Takes the model and gives the constants their buffers, zeroed (inlined into
    // ModelObj::getComponent; chr::ForceEnableFollowFade).
    void attach(models::DefaultObj* model);
    // Binds the fade's constants for the draws with variant 0xb or 0xc (0x71003aa404).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    models::DefaultObj* m_Model;  // 0x08
    UniformBuffer m_Constants;    // 0x10
    std::function<void(models::DefaultObj*)> m_OnFadeInEnd;     // 0xb0: shadow back on
    std::function<void(models::DefaultObj*)> m_OnFadeOutEnd;    // 0xe0: shadow off if on
    std::function<void(models::DefaultObj*)> m_OnFadeOutStart;  // 0x110: shadow off
    // FIXME: one member each under two names (gfx::CalcModelAlpha reads the second ones).
    union {
        f32 m_Rate;       // 0x140: the fade's current value
        f32 m_FadeFrame;  // 0x140: frames into the fade
    };
    union {
        f32 m_Step;        // 0x144: added each frame (0.12 from DefaultObj::startFade)
        f32 m_FadeLength;  // 0x144: frames the fade takes
    };
    bool m_IsFadeType4;  // 0x148: the model's fade type is 4 (written to the constants)

    // Steps the fade by `frameRate` frames, runs the callbacks at its ends and writes the
    // constants and the shapes' flags (0x71003aa180; called by the models' update).
    void calcFade(f32 frameRate);
};
static_assert(offsetof(ModelFadeComponent, m_Model) == 0x8, "ModelFadeComponent layout");
static_assert(offsetof(ModelFadeComponent, m_Rate) == 0x140, "ModelFadeComponent layout");
static_assert(offsetof(ModelFadeComponent, m_IsFadeType4) == 0x148, "ModelFadeComponent layout");

// The settings of a model's reflection drawn after the scene (RTTI gfx::AfterReflectionCore, the
// object AfterReflectionComponent shares with its copies). Members named after the chr and
// btl::unit natives that set them.
struct AfterReflectionCore {
    // What the reflection is drawn through (the classes are not mapped).
    struct Link {
        struct Target {
            u8 pad_0[0x1a];
            bool m_SsrImageShading;  // 0x1a: follows the renderer's "after_ref" switch
            u8 pad_1b[0x3c - 0x1b];
            // The image's height and base: ReflectionObj::calc takes base + height / 2 as the
            // character's height when the setting gives none.
            f32 m_ImageHeight;  // 0x3c
            u8 pad_40[0x44 - 0x40];
            f32 m_ImageBaseY;   // 0x44
            u8 pad_48[0x50 - 0x48];
            // The matrix the image is placed with (ReflectionObj::calc inverts it for the rays).
            nn::util::Float4 m_ImageMatrix[4];  // 0x50
            bool m_IsImageMirrored;  // 0x90: the image's bounds are mirrored in x
            u8 pad_91[0x9c - 0x91];
            bool m_Show;             // 0x9c
            u8 pad_9d[0x130 - 0x9d];
            nn::gfx::DescriptorSlot m_ImageSlot;  // 0x130: the image's texture, invalid while none
            u8 pad_138[0x164 - 0x138];
            // Hides the reflection: off, filtered out by its category, or covered (calc).
            bool m_Enable;  // 0x164: follows m_Enable (chr::SetAfterReflectionEnable)
        };
        u8 pad_0[0x8];
        Target* m_Target;  // 0x8
    };
    // What AfterReflectionComponent::attach makes a setting from (chr::SetupAfterReflection).
    struct InitArg {
        Link* m_Link;        // 0x00
        bool m_Flag;         // 0x08
        std::string_view m_Kind;  // 0x10: "player", "npc", "item" or another
        s32 m_Flags;              // 0x20
        f32 m_Priority;           // 0x24
    };

    // User-provided, so that make_shared does not zero the object first (m_Priority is left to
    // attach).
    AfterReflectionCore() {}

    Link* m_Link = nullptr;      // 0x00
    bool m_Flag = false;         // 0x08
    std::string m_Kind;          // 0x10: picks the renderer's category switch
    s32 m_Flags = 0;             // 0x28
    f32 m_Priority;              // 0x2c: set by attach, not by the constructor
    bool m_Enable = false;       // 0x30
    bool m_IgnoreCategoryFlag = false;  // 0x31
    bool m_Hidden = false;       // 0x32: set by calc
    bool m_DisableTexture = false;  // 0x33
};
static_assert(sizeof(AfterReflectionCore) == 0x38, "AfterReflectionCore layout");
static_assert(offsetof(AfterReflectionCore, m_DisableTexture) == 0x33, "AfterReflectionCore layout");
static_assert(sizeof(AfterReflectionCore::Link) == 0x10, "AfterReflectionCore::Link layout");
static_assert(offsetof(AfterReflectionCore::Link, m_Target) == 0x8, "AfterReflectionCore::Link layout");
static_assert(sizeof(AfterReflectionCore::Link::Target) == 0x168, "AfterReflectionCore::Link::Target layout");
static_assert(offsetof(AfterReflectionCore::Link::Target, m_Enable) == 0x164,
              "AfterReflectionCore::Link::Target layout");
static_assert(sizeof(AfterReflectionCore::InitArg) == 0x28, "AfterReflectionCore::InitArg layout");
static_assert(offsetof(AfterReflectionCore::InitArg, m_Priority) == 0x24, "AfterReflectionCore::InitArg layout");
// The name the natives' code uses.
using AfterReflectionSetting = AfterReflectionCore;

// The model's reflection drawn after the scene (key 0x38).
class AfterReflectionComponent : public ModelComponent {
public:
    static const u16 KIND = 0x38;

    // FAKE: out of line, so that the vtable keeps its direct references in the destructors
    // (main has it inline; LTO inlines this one into DefaultObj::_createComponents).
    AfterReflectionComponent();
    ~AfterReflectionComponent() override;  // 0x7100a8ca14
    // Decides whether the reflection shows this frame (slot 2, 0x7100a8cbb0).
    void calc() override;
    // Binds the component to `model`, sharing `source`'s setting or making one from `arg`
    // (0x7100a8ce1c).
    void attach(models::DefaultObj* model, const AfterReflectionComponent* source,
                const AfterReflectionSetting::InitArg& arg);
    // Adds shape `shapeIndex` to m_Shapes, or to m_AlternateShapes (0x7100a8cf84).
    void addShape(s32 shapeIndex, bool alternate);
    // Whether shape `shapeIndex` is drawn into the reflection (0x7100a8d16c).
    bool isShapeDrawn(s32 shapeIndex) const;
    // Whether the reflection is on and its category is drawn (0x7100a8d1c0).
    bool isEnabled() const;
    // FAKE: out-of-line so per-TU -O3 keeps std::sort comparators opaque until ThinLTO inlines it.
    s32 getFlags() const;

    std::shared_ptr<AfterReflectionSetting> m_Setting;  // 0x08
    std::vector<s32> m_Shapes;           // 0x18 (chr::AddAfterReflectionShape)
    std::vector<s32> m_AlternateShapes;  // 0x30
    models::DefaultObj* m_Model = nullptr;      // 0x48
    AfterReflectionSetting::Link* m_Link = nullptr;  // 0x50
};
static_assert(sizeof(AfterReflectionComponent) == 0x58, "AfterReflectionComponent layout");
static_assert(offsetof(AfterReflectionComponent, m_Setting) == 0x8, "AfterReflectionComponent layout");
static_assert(offsetof(AfterReflectionComponent, m_Link) == 0x50, "AfterReflectionComponent layout");

// A colour drawn over the model (key 0x2d; vtable 0x7100efa9b0). The member names follow the
// chr natives that set them (SetAlbedoAndEmission, SetBlendType_OverWriteColor).
class OverWriteColorComponent : public ModelComponent {
public:
    // How the colour is drawn (RTTI gfx::OverWriteColorComponent::BlendType: the model's draw element
    // points to the value). The names of the values are invented.
    enum BlendType : s32 {
        BLEND_TYPE_SHADER_18 = 0,  // with shader type 0x18 only
        BLEND_TYPE_SHADER_19 = 1,  // with shader type 0x19 only
        BLEND_TYPE_OPAQUE = 2,     // with every shader type, without the alpha
    };

    static const u16 KIND = 0x2d;
    // The size of the constants of the colour's draw.
    static const size_t CONSTANTS_SIZE = 0x20;

    // Binds the component to `model` and gives it its constants (inlined into
    // DefaultObj::getComponent).
    inline void attach(models::DefaultObj* model);

    OverWriteColorComponent();
    ~OverWriteColorComponent() override;  // 0x71009ec7b0
    // Writes the colour to the constants (0x71009ec8a8).
    void calc() override;
    // Binds the constants for the colour's draw: blend type 0 draws with variant 0x18, 1 with
    // 0x19, the others with every variant (0x71009ec93c).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    models::DefaultObj* m_Model = nullptr;  // 0x08
    BlendType m_BlendType = BLEND_TYPE_SHADER_18;  // 0x10
    UniformBuffer m_UniformBuffer;          // 0x18
    u8 pad_b8[0xc0 - 0xb8];
    nn::util::Vector3f m_Albedo = {{{1.0f, 1.0f, 1.0f, 0.0f}}};  // 0xc0
    f32 m_Alpha = 0.0f;                     // 0xd0
    f32 m_Emission = 0.0f;                  // 0xd4
    f32 m_EmissionAlpha = 1.0f;             // 0xd8: 0 while m_Emission is not set
    bool m_Enable = false;                  // 0xdc
    bool m_EnableToTargetNode = false;      // 0xdd: cleared with m_Enable
    u8 pad_de[0xe0 - 0xde];
};
static_assert(sizeof(OverWriteColorComponent) == 0xe0, "OverWriteColorComponent layout");
static_assert(offsetof(OverWriteColorComponent, m_Model) == 0x8, "OverWriteColorComponent layout");
static_assert(offsetof(OverWriteColorComponent, m_EnableToTargetNode) == 0xdd, "OverWriteColorComponent layout");

// Puts the model in a layer of gfx::EventFilter (key 0x3d; chr::SetEventFilterLayer).
class EventFilterComponent : public ModelComponent {
public:
    static const u16 KIND = 0x3d;

    ~EventFilterComponent() override;  // 0x71009f3aec
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;  // 0x71009f3b18

    // Nothing to set up (DefaultObj::getComponent).
    void attach(models::DefaultObj* model) {}

    s32 m_LayerId = 0;  // 0x08
};
static_assert(sizeof(EventFilterComponent) == 0x10, "EventFilterComponent layout");
static_assert(offsetof(EventFilterComponent, m_LayerId) == 0x8, "EventFilterComponent layout");

// Key 0x25 (chr::EntryVirtualScene, ui::model::SetTargetMonitorID) is gfx::VirtualRenderComponent
// (gfx/virtual_render_component.h): its constructor is 0x71009dda34.

// The reflection map of a model's shapes (key 0x23 as chr::SetEnableReflectionMap looks it up;
// RTTI gfx::ReflectionMapComponent).
// (Also declared through gfx/reflection_map_component.h, which includes this header.)
class ReflectionMapComponent : public ModelComponent {
public:
    static const u16 KIND = 0x23;

    // The map's kinds (Type=Cube, Plane).
    static const s32 TYPE_CUBE = 0;
    static const s32 TYPE_PLANE = 1;
    // The targets (Target=Base, Coating, ...); a shape starts with Base and Coating.
    static const u32 TARGET_BASE = 0x1;
    static const u32 TARGET_COATING = 0x2;
    static const u32 TARGET_REFLECTION_FACE = 0x4;
    static const u32 TARGET_SSR_STOP = 0x8;
    static const u32 TARGET_SSR_END = 0x10;
    static const u32 TARGET_SSR_IMAGE = 0x20;
    // The options (m_Options).
    static const u32 OPTION_BAKE_SHADOW = 0x1;
    static const u32 OPTION_DYNAMIC_SHADOW = 0x2;
    static const u32 OPTION_SSR_ADD_IMAGE = 0x4;
    static const u32 OPTION_VIEW_CULLING = 0x8;

    // A shape the map is drawn on (0x78 bytes), from the "ReflectionMap" user data of its bone.
    struct Shape {
        s32 m_ShapeIndex = 0;     // 0x00
        s32 m_Type = 0;           // 0x04: TYPE_*
        u32 m_Targets = 0;        // 0x08: TARGET_*
        u32 m_Options = 0;        // 0x0c: OPTION_*
        s32 m_Face = 0;           // 0x10: Front 0, Back 1, Both 2
        s32 m_Range = 0;          // 0x14: 0, Short 1, NoFade 2
        s32 m_CaptureBone = -1;   // 0x18: TYPE_CUBE: the sibling bone called "...CapturePoint...", or -1
        s32 m_ParentBone = -1;    // 0x1c: TYPE_CUBE: the parent of the shape's bone
        s32 m_SamplerIndex = -1;  // 0x20: TYPE_PLANE: the material's "_a0" sampler, or -1
        std::string m_TextureNames[3];  // 0x28: Specular, Diffuse, Metal
        bool m_IsCulled = false;        // 0x70: set by calc
    };
    // FIXME: the earlier name of Shape.
    typedef Shape Entry;

    ~ReflectionMapComponent() override;  // 0x7100a7de9c
    // Culls the shapes with OPTION_VIEW_CULLING outside the scene camera's view (0x7100a7f1e8).
    void calc() override;
    // Adds shape `shapeIndex` of `model` with the "ReflectionMap" user data of the shape's bone (only
    // the TYPE_PLANE "_a0" sampler is looked up in its material) (0x7100a7e10c).
    void addShape(models::DefaultObj* model, s32 shapeIndex);
    // The position of the shape's capture bone (xyz) and the angle between it and its parent
    // bone about y (w) (0x7100a7f2b0).
    float32x4_t getCapturePoint(const Shape& shape) const;

    models::DefaultObj* m_Model = nullptr;  // 0x08
    std::vector<Shape> m_Shapes;  // 0x10
};
static_assert(sizeof(ReflectionMapComponent) == 0x28, "ReflectionMapComponent layout");
static_assert(offsetof(ReflectionMapComponent, m_Model) == 0x8, "ReflectionMapComponent layout");
static_assert(offsetof(ReflectionMapComponent, m_Shapes) == 0x10, "ReflectionMapComponent layout");
static_assert(sizeof(ReflectionMapComponent::Shape) == 0x78, "ReflectionMapComponent::Shape layout");
static_assert(offsetof(ReflectionMapComponent::Shape, m_Range) == 0x14, "ReflectionMapComponent::Shape layout");
static_assert(offsetof(ReflectionMapComponent::Shape, m_IsCulled) == 0x70, "ReflectionMapComponent::Shape layout");

// The component of a model shown as a monitor, with its filter (key 0x26; RTTI
// gfx::MonitorComponent, vtable 0x7100ef9690). The member names follow the chr::SetMonitorId and
// *MonitorFilter* natives; the shaders are "forward"/"monitor" with the material's options.
class MonitorComponent : public ModelComponent {
public:
    static const u16 KIND = 0x26;

    MonitorComponent();
    ~MonitorComponent() override;  // 0x71009de304
    // Writes the filter to shape m_ShapeIndex's parameters and m_ScreenParams to the constants
    // (0x71009de464).
    void calc() override;
    // Loads the shader for the filter and the target, and binds the constants to slot 11 of the
    // vertex and pixel stages, for shape m_ShapeIndex (0x71009de670).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;
    // Binds the component to shape `shapeIndex` of `model` and creates its shaders from the
    // options of the shape's material (0x71009de750; DefaultObj::_createComponents).
    void initialize(models::DefaultObj* model, s32 shapeIndex);

    UniformBuffer m_Constants;                       // 0x08: 0x10 bytes
    f32 m_ScreenParams[4] = {1.0f, 1.0f, 0.0f, 0.0f};  // 0xa8: copied to the constants
    std::shared_ptr<Shader> m_TargetUiShader;        // 0xb8: "target_ui"
    std::shared_ptr<Shader> m_FilterShader;          // 0xc8: "enable_filter"
    std::shared_ptr<Shader> m_TargetUiFilterShader;  // 0xd8: both
    models::DefaultObj* m_Model = nullptr;           // 0xe8
    math::Vec3 m_FilterColor;  // 0xf0: sRGB, converted to linear by calc
    f32 m_FilterBrightness = 0.0f;  // 0x100: in stops (exp2)
    f32 m_FilterBlend = 0.0f;       // 0x104
    bool m_FilterEnable = false;    // 0x108
    u8 pad_109[0x10c - 0x109];
    s32 m_ShapeIndex = -1;          // 0x10c
    bool m_TargetUi = false;        // 0x110: draws with the "target_ui" shaders
    u8 pad_111[0x114 - 0x111];
    s32 m_MonitorId = 0;            // 0x114
};
static_assert(sizeof(MonitorComponent) == 0x120, "MonitorComponent layout");
static_assert(offsetof(MonitorComponent, m_Constants) == 0x8, "MonitorComponent layout");
static_assert(offsetof(MonitorComponent, m_Model) == 0xe8, "MonitorComponent layout");
static_assert(offsetof(MonitorComponent, m_MonitorId) == 0x114, "MonitorComponent layout");
// FIXME: the name the component had before its RTTI name was known.
typedef MonitorComponent MonitorScreenComponent;

// The component that renders a model into a texture (key 0x28; RTTI gfx::OffscreenComponent).
// The member names follow the ui::model::Offscreen* natives.
class OffscreenComponent : public ModelComponent {
public:
    static const u16 KIND = 0x28;

    // The draw states of m_RenderType (the RTTI vtable 0x7100ef9730).
    OffscreenComponent();            // 0x71009deffc
    ~OffscreenComponent() override;  // 0x71009df460
    // Updates the clip and writes the constants (0x71009df614).
    void calc() override;
    // Binds the constants, the states and the shader of m_RenderType for the shape's material,
    // and the "CaptureImage" captures bound to the shape (0x71009dfa24).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;
    // Takes the model drawn off screen, one capture binding per shape and the constants
    // (0x71009e059c).
    void initialize(models::DefaultObj* model);
    // Calls `func` with each shape that follows node `node` (every shape for an empty name)
    // (0x71009e0690).
    void forEachNodeShape(const std::string& node, const std::function<void(s32)>& func);
    // Whether shape `shapeIndex` is drawn with `type`: only visible "offscreen" materials, by
    // m_RenderType (0x71009e0874).
    bool isShapeVisible(s32 shapeIndex, ModelShaderType type);

    // Updates the clip from m_ClipPos and m_ClipScale (0x71009df7d0).
    void updateClip();
    // Binds capture `captureIndex` (the one before the frame when `isBeforeTex`) to the shapes
    // of node `node`, and shows or hides them; both are inlined into the ui::model natives
    // (their lambdas are gfx::OffscreenComponent::bindCaptureTex(...)::$_2 and setVisible::$_3).
    void bindCaptureTex(const std::string& node, s32 captureIndex, bool isBeforeTex) {
        forEachNodeShape(node, [this, captureIndex, isBeforeTex](s32 shapeIndex) {
            m_ShapeCaptures[shapeIndex].m_CaptureIndex[!isBeforeTex] = captureIndex;
        });
    }
    // Kept (possibly original): hidden visibility keeps the inlined lambda's __func vtable PC-relative across units.
    __attribute__((visibility("hidden"))) void setVisible(const std::string& node, bool isVisible) {
        forEachNodeShape(node, [this, isVisible](s32 shapeIndex) {
            m_ShapeCaptures[shapeIndex].m_Visible = isVisible;
        });
    }

    // The constants of the draw (0x88 bytes; calc writes them).
    struct Constants {
        f32 m_Transform[3][4];      // 0x00: the clip scale times the model scale, moved by m_Translate
        math::Vec2 m_UvScale;       // 0x30: m_UvScale times the clip scale
        math::Vec2 m_TranslateRate; // 0x38
        f32 m_BlendRate[2];         // 0x40
        f32 m_BlendRateSet;         // 0x48: 1 or 0
        f32 m_BlendToFrameBuffer;   // 0x4c: 1 or 0
        f32 m_MulColor[4];          // 0x50: w 1
        f32 m_AddColor[4];          // 0x60: w 1
        f32 m_EdgeParams[4];        // 0x70
        s32 m_BlendPixelPattern;       // 0x80
        s32 m_NonBlendPixelAlphaType;  // 0x84
    };
    // The captures bound to a shape (OffScreenBindCaptureTex) and its visibility
    // (OffScreenSetVisible).
    struct ShapeCapture {
        s32 m_CaptureIndex[2] = {-1, -1};  // before and after the frame; -1 for none
        bool m_Visible = true;
    };

    UniformBuffer m_Constants;  // 0x08
    // FAKE: each Vec2 in an anonymous union: main's constructor leaves them unset until its body
    // assigns them (no zeroing stores up front, as Vec2's constructor would give).
    union { math::Vec2 m_UvScale; };     // 0xa8
    union { math::Vec2 m_ModelScale; };  // 0xb0
    f32 m_ModelScaleZ;        // 0xb8
    // Where the clip is moved on screen (OffscreenClip_Translate): in screen fractions and in
    // pixels from the centre of a 1920 x 1080 screen.
    union { math::Vec2 m_TranslateRate; };  // 0xbc
    union { math::Vec2 m_Translate; };      // 0xc4
    // The size of the clip on screen against m_SettingSize (updateClip).
    f32 m_ClipScale[3];          // 0xcc
    f32 m_MulColor[3];           // 0xd8: 1, 1, 1 (the setters are not traced; invented names)
    f32 m_AddColor[3];           // 0xe4: 1, 1, 1
    f32 m_EdgeParams[4];         // 0xf0: 0.04, 0.1, 0, 1
    // The model drawn off screen; SceneObjOffscreen looks its capture parameters up by the name
    // of its resource (provisional name).
    ModelObj* m_TargetModel;  // 0x100
    std::vector<ShapeCapture> m_ShapeCaptures;  // 0x108: one per shape
    nn::gfx::BlendState m_AlphaBlend;           // 0x120: mode 0, alpha channel only
    nn::gfx::BlendState m_FrameBufferBlend;     // 0x148: mode 1 (m_BlendToFrameBuffer)
    nn::gfx::DepthStencilState m_DepthTest;     // 0x170: m_DepthCompType 1
    nn::gfx::DepthStencilState m_DepthAlways;   // 0x18c: m_DepthCompType 2
    s32 m_RenderType;     // 0x1a8
    s32 m_DepthCompType;  // 0x1ac
    // "ui"/"offscreen_overwrite_alpha": overWriteAlpha 0, then overWriteAlpha 1 with types 0-3.
    static const s32 SHADER_COUNT = SharpenShaders::SHADER_COUNT;
    SharpenShaders m_Shaders;  // 0x1b0
    // FAKE: the union drops Vec2's clearing from the constructor, as for m_UvScale.
    union { math::Vec2 m_SettingSize; };    // 0x200
    union { math::Vec2 m_SettingCenter; };  // 0x208: 960 x 540 once the size is set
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
static_assert(sizeof(OffscreenComponent) == 0x260, "OffscreenComponent layout");
static_assert(offsetof(OffscreenComponent, m_Constants) == 0x8, "OffscreenComponent layout");
static_assert(offsetof(OffscreenComponent, m_EdgeParams) == 0xf0, "OffscreenComponent layout");
static_assert(offsetof(OffscreenComponent, m_SettingSize) == 0x200, "OffscreenComponent layout");
static_assert(offsetof(OffscreenComponent, m_Clip) == 0x230, "OffscreenComponent layout");
static_assert(sizeof(OffscreenComponent::Constants) == 0x88, "OffscreenComponent::Constants layout");
static_assert(offsetof(OffscreenComponent::Constants, m_BlendRateSet) == 0x48, "OffscreenComponent::Constants layout");
static_assert(offsetof(OffscreenComponent::Constants, m_NonBlendPixelAlphaType) == 0x84,
              "OffscreenComponent::Constants layout");

}  // namespace gfx
