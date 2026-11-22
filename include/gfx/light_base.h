#pragma once

// gfx::LightBase (RTTI name) and the lights deriving from it (AmbientLight, DirectionalLight,
// PointLight, SpotLight), with the helpers of their unit. A light object is a handle: it keeps a
// weak reference to the light's data, which the light group owns, and a pointer to that data for
// the setters. Only what other code calls is declared so far; the names are invented
// (NAME_PROVENANCE.md).

#include <cstring>
#include <memory>

#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

class LightBase;

// The settings of one of a model's lights that the character natives change through
// DefaultObj::forEachLight (RTTI name, from the std::function signature).
struct LightInfo {
    u8 pad_0[0x50];
    bool m_Visible;  // 0x50
    u8 pad_51[0x60 - 0x51];
    f32 m_IntensitySubMul;  // 0x60
    u8 pad_64[0x70 - 0x64];
    bool m_RadiusScale;  // 0x70 (chr::EnableLightRadiusScale)
    u8 pad_71[0xcc - 0x71];
    bool m_CastShadow;  // 0xcc
    u8 pad_cd[0xd3 - 0xcd];
    bool m_ApplyBackSurface;  // 0xd3
};

// The unit vector a directional light shines along, from its azimuth and altitude in degrees
// (0x7100375230).
nn::util::Vector3fType CalcLightDirection(f32 azimuth, f32 altitude);

// The data of one light, owned by its light group (std::shared_ptr). Only the members the script
// natives set are mapped.
struct LightData {
    void setName(const char* name) {
        strncpy(m_Name, name, sizeof(m_Name));
        m_Name[sizeof(m_Name) - 1] = '\0';
    }

    u8 pad_0[0x10];
    nn::util::Vector3fType m_Direction;  // 0x10: of a directional or spot light
    nn::util::Vector3fType m_Color;      // 0x20
    nn::util::Vector3fType m_Position;   // 0x30
    f32 m_OuterConeAngle;                // 0x40: of a spot light
    f32 m_InnerConeAngle;                // 0x44
    f32 m_OuterRadius;                   // 0x48: the far end of a spot light
    f32 m_InnerRadius;                   // 0x4c: the near end of a spot light
    bool m_IsVisible;                    // 0x50
    u8 pad_51[0x54 - 0x51];
    f32 m_Azimuth;                       // 0x54: of a directional or spot light
    f32 m_Altitude;                      // 0x58
    u8 pad_5c[0x64 - 0x5c];
    f32 m_Intensity;                     // 0x64
    u8 pad_68[0xdc - 0x68];
    char m_Name[0x40];                   // 0xdc
};

class LightBase {
public:
    LightBase();
    LightBase(const LightBase& other);
    LightBase& operator=(const LightBase& other) = default;
    virtual ~LightBase();  // 0x7100375104

    // The light still exists (0x71003751b8; the script's isValid).
    bool isValid() const;

    std::weak_ptr<LightData> m_Data;  // 0x08
    LightData* m_Light;               // 0x18: what m_Data refers to
};

// The script type gfx::PointLight (0x20 bytes).
class PointLight : public LightBase {
public:
    ~PointLight() override;  // complete 0x7100375104 (LightBase's), deleting 0x710026f270

    void setVisible(bool visible) {
        if (isValid()) {
            m_Light->m_IsVisible = visible;
        }
    }
};

// The script type gfx::SpotLight (0x20 bytes).
class SpotLight : public LightBase {
public:
    ~SpotLight() override;  // complete 0x7100375104 (LightBase's), deleting 0x710026f2dc

    void setVisible(bool visible) {
        if (isValid()) {
            m_Light->m_IsVisible = visible;
        }
    }
};

// The global (directional) light of a scene, held by the renderer.
class DirectionalLight : public LightBase {
public:
    ~DirectionalLight() override;  // complete 0x7100375104 (LightBase's), deleting 0x7100352e64
};

// The ambient light of a scene (RTTI name).
class AmbientLight : public LightBase {
public:
    ~AmbientLight() override;  // complete 0x7100375104 (LightBase's), deleting 0x7100352ed0
};

// The point and spot lights of one scene (std::shared_ptr<gfx::LightGroup> in RTTI).
class LightGroup {
public:
    // A new point light (0x7100375b10).
    PointLight createPointLight();
    // A new spot light (0x7100375f98).
    SpotLight createSpotLight();
    // Removes the light from the group (0x7100376254).
    void destroyLight(const LightBase& light);
};

}  // namespace gfx
