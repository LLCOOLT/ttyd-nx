// gfx::LightBase, the script's handle to a light, and gfx::LightGroup, which owns the lights of a
// scene (see include/gfx/light_base.h).

#include "gfx/light_base.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "fs/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/models/default_obj.h"
#include "nn/util/util_MathEst.h"

namespace gfx {

LightBase::LightBase() : m_Light(nullptr) {}

LightBase::LightBase(const LightBase& other) : m_Data(other.m_Data), m_Light(other.m_Light) {}

LightBase::~LightBase() {
    m_Data.reset();
}

/** The light still exists (the script's isValid). */
bool LightBase::isValid() const {
    std::shared_ptr<LightData> data = m_Data.lock();
    return data != nullptr;
}

/** The setters of a model's bone lights. */
void LightBase::setColor(const nn::util::Vector3fType& color) {
    if (isValid()) {
        m_Light->m_Color = color;
    }
}

/** Sets how far the light reaches: full strength up to `inner`, none beyond `outer`. */
void LightBase::setRadius(f32 outer, f32 inner) {
    if (isValid()) {
        m_Light->m_OuterRadius = outer;
        m_Light->m_InnerRadius = inner;
    }
}

/** Sets the distance up to which the light has its full strength. */
void LightBase::setInnerRadius(f32 radius) {
    if (isValid()) {
        m_Light->m_InnerRadius = radius;
    }
}

/** Sets the distance beyond which the light has no effect. */
void LightBase::setOuterRadius(f32 radius) {
    if (isValid()) {
        m_Light->m_OuterRadius = radius;
    }
}

/** Sets the inner and outer cone angles of a spot light. */
void LightBase::setConeAngles(f32 inner, f32 outer) {
    if (isValid()) {
        m_Light->m_InnerConeAngle = inner;
        m_Light->m_OuterConeAngle = outer;
    }
}

/** Switches the light's shadows on or off, also as the default that scripts return to. */
void LightBase::setCastShadow(bool cast) {
    if (isValid()) {
        m_Light->m_CastShadow = cast;
        m_Light->m_DefaultCastShadow = cast;
    }
}

/** Names the light, for finding it later. */
void LightBase::setName(const char* name) {
    if (isValid()) {
        snprintf(m_Light->m_Name, sizeof(m_Light->m_Name), "%s", name);
    }
}

/** Moves the light. */
void LightBase::setPosition(const nn::util::Vector3fType& position) {
    if (isValid()) {
        m_Light->m_Position = position;
    }
}

/** Sets the light's strength. */
void LightBase::setIntensity(f32 intensity) {
    if (isValid()) {
        m_Light->m_Intensity = intensity;
    }
}

/** Sets the factor of the light's strength that light animations and fades change. */
void LightBase::setAnimIntensity(f32 intensity) {
    if (isValid()) {
        m_Light->m_AnimIntensity = intensity;
    }
}

/** Sets whether the light's colour follows the brightness of the map's light probes. */
void LightBase::setScalesWithProbes(bool enable) {
    if (isValid()) {
        m_Light->m_ScalesWithProbes = enable;
    }
}

/** Sets whether the light also shines on the back of surfaces. */
void LightBase::setApplyBackSurface(bool enable) {
    if (isValid()) {
        m_Light->m_ApplyBackSurface = enable;
    }
}

/** The unit vector a directional light shines along, from its azimuth and altitude in degrees. */
nn::util::Vector3fType CalcLightDirection(f32 azimuth, f32 altitude) {
    f32 sinAzimuth, cosAzimuth;
    nn::util::SinCosEst(&sinAzimuth, &cosAzimuth, nn::util::DegreeToRadian(azimuth));
    f32 sinAltitude, cosAltitude;
    nn::util::SinCosEst(&sinAltitude, &cosAltitude, nn::util::DegreeToRadian(altitude));
    f32 lengthSquared;
    nn::util::Vector3fType direction;
    direction._v = nn::util::neon::VectorNormalize(
        &lengthSquared,
        nn::util::neon::VectorSetLanes(-sinAzimuth * cosAltitude, -sinAltitude, cosAzimuth * cosAltitude));
    return direction;
}

/**
 * Places the light at the translation of `mtx` and points it along its row 2, keeping the matrix while the
 * light follows a bone (DefaultObj::calcAttachments).
 */
void LightBase::setMatrix(const nn::util::MatrixRowMajor4x3fType& mtx) {
    if (!isValid()) {
        return;
    }
    m_Light->m_Position._v = mtx._m.val[3];

    // The light points along the matrix's z axis.
    float32x4_t axis = nn::util::neon::VectorTransformNormal(nn::util::neon::VectorSet(0.0f, 0.0f, 1.0f), mtx._m);
    f32 x = vgetq_lane_f32(axis, 0);
    f32 y = vgetq_lane_f32(axis, 1);
    f32 z = vgetq_lane_f32(axis, 2);
    f32 horizontal = std::sqrt(x * x + z * z);
    long double altitudeRad = std::atan2(static_cast<long double>(y), static_cast<long double>(horizontal));
    f32 pi = nn::util::FloatPi;
    f32 azimuth = static_cast<f32>(std::atan2(static_cast<long double>(x), static_cast<long double>(-z)) * 180.0L / pi);
    if (azimuth < 0.0f) {
        azimuth += 360.0f;
    }
    f32 altitude = static_cast<f32>(altitudeRad * 180.0L / pi);
    setDirection(azimuth, altitude);

    if (m_Light->m_UsesMatrix != 0) {
        m_Light->m_Matrix = mtx;
    }
}

LightGroup::LightGroup(const char* name) : m_NextLightId(0), m_IsEnabled(true), reserved_58(0) {
    char* dst = m_Name;
    const char* src = name;
    for (size_t i = 0; i < sizeof(m_Name) - 1 && *src != '\0'; i++) {
        *dst++ = *src++;
    }
    *dst = '\0';
    while (*src != '\0') {
        src++;
    }
}

LightGroup::~LightGroup() {
    clear();
}

namespace {

/** A new light of `type` with the defaults (LightInfo::LightInfo). */
std::shared_ptr<LightInfo> MakeLightInfo(s32 type) {
    std::shared_ptr<LightInfo> info = std::make_shared<LightInfo>();
    info->m_Type = type;
    return info;
}

}  // namespace

/** A new point light, named "light<n>". */
PointLight LightGroup::createPointLight() {
    std::shared_ptr<LightInfo> info = MakeLightInfo(LightInfo::TYPE_POINT);
    std::string name = std::string("light") + std::to_string(m_NextLightId++);
    info->setName(name.c_str());
    m_Lights.emplace_back(info);
    PointLight light;
    light.m_Data = info;
    light.m_Light = info.get();
    return light;
}

/** A new spot light, named "light<n>". */
SpotLight LightGroup::createSpotLight() {
    std::shared_ptr<LightInfo> info = MakeLightInfo(LightInfo::TYPE_SPOT);
    std::string name = std::string("light") + std::to_string(m_NextLightId++);
    info->setName(name.c_str());
    m_Lights.emplace_back(info);
    SpotLight light;
    light.m_Data = info;
    light.m_Light = info.get();
    return light;
}

/** Removes the light from the group. */
void LightGroup::destroyLight(const LightBase& light) {
    LightInfo* target = light.m_Light;
    m_Lights.erase(std::remove_if(m_Lights.begin(), m_Lights.end(),
                                  [target](const std::shared_ptr<LightInfo>& info) { return info.get() == target; }),
                   m_Lights.end());
}

/** Records that `model` takes its lights from `setting` and makes them. */
void LightGroup::addLightAnim(models::DefaultObj* model, LightSetting* setting) {
    m_LightAnims.push_back(std::make_pair(model, setting));
    model->createLights(*setting);
}

/** Frees the light animations of `model`, forgets it and releases their file. */
void LightGroup::removeLightAnim(models::DefaultObj* model) {
    LightAnimSet* anims = model->m_LightAnim;
    fs::File* file = anims->m_File;
    model->m_LightAnim.reset();
    m_LightAnims.erase(std::remove_if(m_LightAnims.begin(), m_LightAnims.end(),
                                      [model](const std::pair<models::DefaultObj*, LightSetting*>& entry) {
                                          return entry.first == model;
                                      }),
                       m_LightAnims.end());
    file->m_Manager->release(file);
}

/** The number of lights in the group. */
size_t LightGroup::getLightCount() const {
    return m_Lights.size();
}

/** Whether the light is called `name`. */
bool LightInfo::isNamed(const as::basic_string& name) const {
    return name == m_Name;
}

// FAKE: GetLightOuterRadius and GetLightInnerRadius are invented helpers of SceneObjAfterPP::calc, in this file so
// that they are inlined at the link only. A lamp's outer radius; one that follows its bone's scale is kept
// within a range.
f32 GetLightOuterRadius(const LightInfo& light) {
    if (!light.m_RadiusScale) {
        return light.m_OuterRadius;
    }
    f32 limit = light.m_Type == LightInfo::TYPE_SPOT ? 1000.0f : 200.0f;
    f32 radius = std::max(light.m_OuterRadius * light.m_RadiusScaleFactor, 0.02f);
    return radius > limit ? limit : radius;
}

/** A lamp's inner radius, kept inside the outer one in the same case. */
f32 GetLightInnerRadius(const LightInfo& light) {
    if (!light.m_RadiusScale) {
        return light.m_InnerRadius;
    }
    f32 radius = light.m_InnerRadius * light.m_RadiusScaleFactor;
    f32 limit = GetLightOuterRadius(light) - 0.01f;
    radius = std::max(radius, 0.01f);
    return radius > limit ? limit : radius;
}

}  // namespace gfx
