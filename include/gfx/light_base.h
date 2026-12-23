#pragma once

// gfx::LightBase (RTTI name) and the lights deriving from it (AmbientLight, DirectionalLight,
// PointLight, SpotLight), with the helpers of their unit. A light object is a handle: it keeps a
// weak reference to the light's data, which the light group owns, and a pointer to that data for
// the setters. Only what other code calls is declared so far; the names are invented
// (NAME_PROVENANCE.md).

#include "as/string.h"
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

namespace models {
class DefaultObj;
}  // namespace models

class LightBase;

// The unit vector a directional light shines along, from its azimuth and altitude in degrees
// (0x7100375230).
nn::util::Vector3fType CalcLightDirection(f32 azimuth, f32 altitude);

// The data of one light (0x120 bytes): the point and spot lights a light group owns
// (std::shared_ptr<gfx::LightInfo> in RTTI) and the renderer's own lights (OwnedLight). It is
// changed through the LightBase handles and DefaultObj::forEachLight. Members not named here are
// unmapped.
struct alignas(16) LightInfo {
    // The kinds of light (m_Type).
    enum Type {
        TYPE_POINT = 1,
        TYPE_SPOT = 2,
        TYPE_DIRECTIONAL = 3,
        TYPE_AMBIENT = 4,
    };

    // The defaults (inlined into std::make_shared<LightInfo>: 0x7100347da4,
    // LightGroup::createPointLight and createSpotLight).
    // Out of line (src/gfx/omni_shadow.cpp): inlined only at link time, as in main.
    LightInfo();

    // Whether the light is called `name`.
    bool isNamed(const as::basic_string& name) const;

    void setName(const char* name) {
        strncpy(m_Name, name, sizeof(m_Name));
        m_Name[sizeof(m_Name) - 1] = '\0';
    }

    s32 m_Type;                          // 0x00 (Type)
    u8 pad_04[0x10 - 0x04];
    nn::util::Vector3fType m_Direction;  // 0x10: of a directional or spot light
    nn::util::Vector3fType m_Color;      // 0x20
    nn::util::Vector3fType m_Position;   // 0x30
    f32 m_OuterConeAngle;                // 0x40: of a spot light
    f32 m_InnerConeAngle;                // 0x44
    f32 m_OuterRadius;                   // 0x48: the far end of a spot light
    f32 m_InnerRadius;                   // 0x4c: the near end of a spot light
    bool m_Visible;                      // 0x50
    u8 pad_51[0x54 - 0x51];
    f32 m_Azimuth;                       // 0x54: of a directional or spot light
    f32 m_Altitude;                      // 0x58
    // The factor the light's own animation or fade puts on its intensity (0 to 1 for a fade,
    // 0 to 100 from a light animation's position x), 1 by default. A lamp with 0 is skipped.
    // DefaultObj::calcAnim steps the fade, LightAnimSet::applyTo writes the animated value.
    f32 m_AnimIntensity;                 // 0x5c
    // The script's multiplier (SetLightIntensitySubMul), 1 by default.
    f32 m_IntensitySubMul;               // 0x60
    f32 m_Intensity;                     // 0x64: the file's intensity
    // Two values from the light's "LightParams" (entries 10 and 11 of a point light, 9 and 10 of
    // a spot light) that TileBasedObj hands the lighting shader unread: 1, 1 by default.
    f32 m_ShaderParams[2];               // 0x68
    // The radii follow the bone's scale while set (chr::EnableLightRadiusScale).
    bool m_RadiusScale;                  // 0x70
    u8 pad_71[0x74 - 0x71];
    // The largest axis scale of the bone the light is on (1 when m_RadiusScale is off);
    // DefaultObj::calcAttachments writes it, the radii are multiplied by it.
    f32 m_RadiusScaleFactor;             // 0x74
    u8 pad_78[0x80 - 0x78];
    // The bone matrix the light follows while m_UsesMatrix is set (LightBase::setMatrix).
    nn::util::MatrixRowMajor4x3fType m_Matrix;  // 0x80
    s32 m_BoneIndex;                     // 0xc0
    s32 m_UsesMatrix;                    // 0xc4
    // The "LightParams" entry 5 of a point light times 10 (0 for a spot light); TileBasedObj
    // hands it to the lighting shader unread.
    s32 m_Param5Tenths;                  // 0xc8
    bool m_CastShadow;                   // 0xcc
    bool m_DefaultCastShadow;            // 0xcd: what SetLightCastShadowToDefault restores
    // The colour is scaled by the probes' light scale even when no probe header is loaded (set
    // for the lights of a model's bones, clear for those of a light file; the effect manager
    // passes its own flag on to the lights of a new effect).
    bool m_ScaleWithoutProbes;           // 0xce
    // The model drives the light: DefaultObj::calcAttachments moves it to its bone and
    // DefaultObj::calcAnim fades it. True by default.
    bool m_ModelControlled;              // 0xcf
    bool pad_d0;                         // 0xd0: false (unmapped)
    // The model's light animation writes the light (LightAnimSet::applyTo). True by default.
    bool m_Animated;                     // 0xd1
    // The colour is scaled by the probe header's light scale over its reference (the light's
    // "LightParams" entry 6 of a point light or 7 of a spot light, above 0). True by default.
    bool m_ScalesWithProbes;             // 0xd2
    bool m_ApplyBackSurface;             // 0xd3
    // What TileBasedObj::calcPost hands the lighting shader (names for the use, not the meaning):
    // the back colour's flag, no diffuse, and two values it passes on unread by the CPU.
    // m_ParamD6 and m_ParamD8 are the "LightParams" entries 9 and 7 of a point light, 8 and 0 of
    // a spot light.
    bool m_BackFlag;                     // 0xd4
    bool m_DiffuseOff;                   // 0xd5
    u8 m_ParamD6;                        // 0xd6
    u8 pad_d7;
    s32 m_ParamD8;                       // 0xd8: TileBasedObj's m_HasAltFalloffLights
    char m_Name[0x40];                   // 0xdc: "light<n>" for a group's lights
    u8 pad_11c[0x120 - 0x11c];
};
static_assert(sizeof(LightInfo) == 0x120, "LightInfo layout");
static_assert(offsetof(LightInfo, m_Visible) == 0x50, "LightInfo layout");
static_assert(offsetof(LightInfo, m_RadiusScale) == 0x70, "LightInfo layout");
static_assert(offsetof(LightInfo, m_ModelControlled) == 0xcf, "LightInfo layout");
static_assert(offsetof(LightInfo, m_Name) == 0xdc, "LightInfo layout");
typedef LightInfo LightData;

// A file of light settings (DefaultObj::createLights reads the header at 0x430, its count at +4,
// and the 0x60-byte records from 0x438). Not mapped.
class LightSetting;

class LightBase {
public:
    LightBase();
    LightBase(const LightBase& other);
    LightBase& operator=(const LightBase& other) = default;
    virtual ~LightBase();  // 0x7100375104

    // The light still exists (0x71003751b8; the script's isValid).
    bool isValid() const;
    // Places the light at the translation of `mtx` and points it along its row 2, keeping the
    // matrix while the light follows a bone (0x710037545c; DefaultObj::calcAttachments).
    void setMatrix(const nn::util::MatrixRowMajor4x3fType& mtx);

    // Sets the direction of a directional or spot light from its azimuth and altitude (inlined).
    void setDirection(f32 azimuth, f32 altitude) {
        if (isValid()) {
            m_Light->m_Azimuth = azimuth;
            m_Light->m_Altitude = altitude;
            m_Light->m_Direction = CalcLightDirection(azimuth, altitude);
        }
    }

    // The setters of a model's bone lights. Main has no copies of them: each is inlined into
    // DefaultObj's constructor, with its argument values computed before the validity test, as
    // functions of another file are (src/gfx/light_base.cpp).
    void setColor(const nn::util::Vector3fType& color);
    void setRadius(f32 outer, f32 inner);
    void setInnerRadius(f32 radius);
    void setOuterRadius(f32 radius);
    void setConeAngles(f32 inner, f32 outer);
    void setCastShadow(bool cast);
    void setName(const char* name);
    void setPosition(const nn::util::Vector3fType& position);
    void setIntensity(f32 intensity);
    void setAnimIntensity(f32 intensity);
    void setScalesWithProbes(bool enable);
    void setApplyBackSurface(bool enable);

    std::weak_ptr<LightData> m_Data;  // 0x08
    LightData* m_Light;               // 0x18: what m_Data refers to
};
static_assert(sizeof(LightBase) == 0x20, "LightBase layout");
static_assert(offsetof(LightBase, m_Light) == 0x18, "LightBase layout");

// The script type gfx::PointLight (0x20 bytes).
class PointLight : public LightBase {
public:
    // Out of line with the destructor, so that the vtable stays local to its file.
    PointLight();
    PointLight(const PointLight& other);
    // FAKE: the copy inline in the caller's file, for eft::EmitterLight's copies (main inlines it
    // there before LightBase's copy; the plain copy stays out of line for ModelLight and
    // DefaultObj).
    struct InlineCopy {};
    PointLight(const PointLight& other, InlineCopy) : LightBase(other) {}
    PointLight& operator=(const PointLight& other) = default;
    ~PointLight() override;  // complete 0x7100375104 (LightBase's), deleting 0x710026f270

    void setVisible(bool visible) {
        if (isValid()) {
            m_Light->m_Visible = visible;
        }
    }
};
static_assert(sizeof(PointLight) == 0x20, "PointLight layout");

// The script type gfx::SpotLight (0x20 bytes).
class SpotLight : public LightBase {
public:
    // Out of line with the destructor, so that the vtable stays local to its file.
    SpotLight();
    SpotLight(const SpotLight& other);
    // FAKE: the copy inline in the caller's file, as PointLight's.
    struct InlineCopy {};
    SpotLight(const SpotLight& other, InlineCopy) : LightBase(other) {}
    SpotLight& operator=(const SpotLight& other) = default;
    ~SpotLight() override;  // complete 0x7100375104 (LightBase's), deleting 0x710026f2dc

    void setVisible(bool visible) {
        if (isValid()) {
            m_Light->m_Visible = visible;
        }
    }

    // LightBase::setDirection, with the light read once (DefaultObj::createLights).
    void setDirection(f32 azimuth, f32 altitude) {
        if (isValid()) {
            LightInfo* light = m_Light;
            light->m_Azimuth = azimuth;
            light->m_Altitude = altitude;
            light->m_Direction = CalcLightDirection(azimuth, altitude);
        }
    }
};
static_assert(sizeof(SpotLight) == 0x20, "SpotLight layout");

// The global (directional) light of a scene, held by the renderer.
class DirectionalLight : public LightBase {
public:
    static const s32 TYPE = LightData::TYPE_DIRECTIONAL;

    ~DirectionalLight() override;  // complete 0x7100375104 (LightBase's), deleting 0x7100352e64
};

// The ambient light of a scene (RTTI name).
class AmbientLight : public LightBase {
public:
    static const s32 TYPE = LightData::TYPE_AMBIENT;

    ~AmbientLight() override;  // complete 0x7100375104 (LightBase's), deleting 0x7100352ed0
};

// A light that owns its data rather than leaving it to a light group: the renderer's global,
// event and effect lights (0x30 bytes each, from 0x60 in gfx::Renderer). The name is invented.
// The light and the pointer that owns its data sit side by side (no class of its own with a
// vtable): the renderer's constructor stores the light's own vtable, builds the light before
// clearing the pointer, and its destructor stores no other vtable, as in main.
template <class T>
struct OwnedLight {
    // Makes new data of the light's type called `name` and points the light at it
    // (0x7100347da4 for DirectionalLight, 0x7100347fac for AmbientLight).
    void create(const char* name);

    T m_Handle;                          // 0x00
    std::shared_ptr<LightData> m_Owner;  // 0x20
};

// The point and spot lights of one scene (std::shared_ptr<gfx::LightGroup> in RTTI).
class LightGroup {
public:
    // An empty group called `name`, at most 31 characters kept (0x71003756a4;
    // Renderer::createLightGroup makes them).
    explicit LightGroup(const char* name);
    ~LightGroup();  // 0x71003759c0

    // A new point light, named "light<n>" (0x7100375b10).
    PointLight createPointLight();
    // A new spot light, named "light<n>" (0x7100375f98).
    SpotLight createSpotLight();
    // Removes the light from the group (0x7100376254).
    void destroyLight(const LightBase& light);

    // Records that `model` takes its lights from `setting` and makes them (0x710037640c).
    void addLightAnim(models::DefaultObj* model, LightSetting* setting);
    // Frees the light animations of `model`, forgets it and releases their file (0x7100376534).
    void removeLightAnim(models::DefaultObj* model);

    // The number of lights in the group.
    size_t getLightCount() const;

    // Drops every light and restarts the numbering of their names.
    void clear() {
        m_Lights.clear();
        m_NextLightId = 0;
    }

    std::vector<std::shared_ptr<LightInfo>> m_Lights;  // 0x00
    // The models whose lights come from a light setting.
    std::vector<std::pair<models::DefaultObj*, LightSetting*>> m_LightAnims;  // 0x18
    char m_Name[0x20];   // 0x30
    s32 m_NextLightId;   // 0x50: the number of the next light's name
    bool m_IsEnabled;    // 0x54: true after construction (readers not traced)
    u8 pad_55[0x58 - 0x55];
    s32 pad_58;          // 0x58: 0 after construction (unmapped)
    u8 pad_5c[0x60 - 0x5c];  // std::make_shared<LightGroup> allocates 0x78 bytes
};
static_assert(sizeof(LightGroup) == 0x60, "LightGroup layout");
static_assert(offsetof(LightGroup, m_IsEnabled) == 0x54, "LightGroup layout");

}  // namespace gfx
