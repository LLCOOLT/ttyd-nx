// gfx::PeraObjShadow.

#include "gfx/pera_obj_shadow.h"

#include <cfloat>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/gaussian_filter.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/shadow_receiver.h"
#include "gfx/util/model.h"
#include "gfx/util/texture.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

namespace {
void InitShadowSampler(nn::gfx::SamplerInfo& info) {
    info.SetDefault();
    info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipPoint);
    info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
    info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
    info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
}
}  // namespace

// 0x71009e1e9c
PeraObjShadow::PeraObjShadow(Manager& manager)
    : RenderObj(manager),
      m_ElementManager(nullptr),
      m_CasterScene(nullptr),
      m_Camera(nullptr),
      m_BlurSamplingCount(2),
      m_BlurIntensity(1.0f),
      m_BlurBias(1.0f),
      m_MaxCasterCount(MAX_CASTERS),
      m_ShadowTexture(nullptr),
      m_CasterCount(0),
      m_Flag75CasterCount(0),
      m_MaxChannelCount(CHANNEL_COUNT),
      m_SunShadowToOcclusion(0),
      m_LimitBreakMode(false),
      m_UsesHighQualityForNpc(false),
      m_UsesSmallTexture(false),
      m_DisableScaleOffsetVolumeForNpc(false) {
    CommandBuffer::InitArg cbArg;
    cbArg.m_Name = "PeraObjShadow";
    cbArg.m_Type = nn::gfx::CommandBufferType_Direct;
    cbArg.m_CommandSize = 0x100000;
    cbArg.m_ControlSize = 0x100000;
    CommandBuffer* cb = new CommandBuffer(&manager, cbArg);
    manager.addCommandBuffer(cb);

    element::Manager::InitArg elemArg;
    elemArg.m_Name = "PeraObjShadow";
    m_ElementManager = new element::Manager(elemArg);

    for (s32 i = 0; i < MAX_CASTERS; i++) {
        m_SlotConstants[i] = new UniformBuffer();
        m_SlotConstants[i]->initialize(manager.m_BufferMemory, sizeof(VolumeConstants));
        m_ReceiveConstants[i].initialize(manager.m_BufferMemory, sizeof(ReceiveConstants));
        m_CasterConstants[i].initialize(manager.m_BufferMemory, sizeof(CasterConstants));
        m_BlurScaleConstants[i].initialize(manager.m_BufferMemory, sizeof(f32) * 4);
    }

    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Channel& ch = m_Channels[i];
        std::memset(&ch, 0, sizeof(Channel));
        ch.m_UsesDarkness = false;
        ch.m_Darkness = 50;
        ch.m_SunShadowToOcclusion = 0.0f;
        ch.m_UsesDir = false;
        ch.m_Azimuth = 0.0f;
        ch.m_Altitude = 45.0f;
    }

    m_Gaussian128.reset(new GaussianFilter(manager));
    m_Gaussian64.reset(new GaussianFilter(manager));
    m_Gaussian256.reset(new GaussianFilter(manager));
    m_Gaussian512.reset(new GaussianFilter(manager));

    m_ShadowSampler.initialize(InitShadowSampler);
}

// 0x71009e3b30
PeraObjShadow::~PeraObjShadow() {
    m_Casters.clear();
    // TODO: main then finalizes the eight texture sets at 0x880, 0x918, 0x9c0, 0xa58, 0xb00,
    // 0xb98, 0xc40 and 0xcd8 (sampler, then color buffer) and runs the finalizer's callbacks;
    // the rest is the members' destructors.
}

namespace {

// The shadow maps come in four sizes (PeraObjShadow::TEXTURE_SIZES: 128, 64, 256 and 512 texels
// square); calc picks one per caster by its index.
const s32 SMALL_TEXTURE_INDEX = 1;
const s32 MIDDLE_TEXTURE_INDEX = 2;
const s32 LARGE_TEXTURE_INDEX = 3;

// Casters of the field kind (PeraShadowComponent kind 2) are sized by the area of their shadow
// volume: a small one gets the 128 map, a large one the 512 map.
const f32 SMALL_VOLUME_AREA = 75.0f;
const f32 LARGE_VOLUME_AREA = 4900.0f;

// The corners of clip space the shadow volume is the world image of (depth 0 to 1): the near face
// from the top left and round, then the far one (the order g3d's volume planes are built in).
const f32 VOLUME_CORNERS[8][3] = {
    {-1.0f, 1.0f, 0.0f}, {-1.0f, -1.0f, 0.0f}, {1.0f, -1.0f, 0.0f}, {1.0f, 1.0f, 0.0f},
    {-1.0f, 1.0f, 1.0f}, {-1.0f, -1.0f, 1.0f}, {1.0f, -1.0f, 1.0f}, {1.0f, 1.0f, 1.0f},
};

// The mesh the shadow volume is drawn with (m_Mesh) is the cube from -0.5 to 0.5; this places it
// on the light's view volume: twice as wide and high (the map's cross-section), and its depth
// (0.5 to -0.5) onto light depth 0 to 100, so the volume runs from the shadow camera's eye down the
// light for 100 times the far distance.
const float32x4x4_t VOLUME_MESH_TO_CLIP = {{
    {2.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 2.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, -100.0f, 0.0f},
    {0.0f, 0.0f, 50.0f, 1.0f},
}};

// The weights of the blur of the shadow maps: a Gaussian of variance `bias` over `count` taps (the
// middle one counts once, the others twice), normalized. The filter hands `intensity` and `bias` on
// to its shader as they are.
void SetBlur(GaussianFilter* filter, s32 count, f32 intensity, f32 bias, f32 mapSize) {
    for (s32 i = 0; i < GaussianFilter::WEIGHT_COUNT; i++) {
        filter->m_Weights[i] = 0.0f;
    }
    filter->m_Param3d0 = intensity;
    filter->m_Param3d4 = bias;
    filter->m_Spread = count;
    if (count > 0) {
        f32 sum = 0.0f;
        for (s32 i = 0; i < count; i++) {
            f32 weight = std::exp(static_cast<f64>(i * i) * -0.5 / static_cast<f64>(bias));
            filter->m_Weights[i] = weight;
            sum += i == 0 ? weight : weight + weight;
        }
        f32 scale = 1.0f / sum;
        for (s32 i = 0; i < count; i++) {
            filter->m_Weights[i] *= scale;
        }
    }
    filter->updateParams(mapSize, mapSize);
}

// Turns the look-at frame (z toward the light) into the light frame of calcShadowMtxs: z flipped,
// so that light depth grows along the light's travel.
const float32x4x4_t LOOK_AT_TO_LIGHT = {{
    {1.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, -1.0f, 0.0f},
    {-0.0f, -0.0f, -0.0f, 1.0f},
}};

// The light frame the casters' boxes are fitted in: x = normalize(cross(Y, -lightDir)),
// y = cross(-lightDir, x) and z = lightDir, with no translation, so a world point p goes to
// (p.x, p.y, p.lightDir). A pure rotation.
nn::util::MatrixRowMajor4x4fType MakeLightRotation(const nn::util::Vector3fType& lightDir) {
    f32 lengthSquared;
    float32x4_t zero = vdupq_n_f32(0.0f);
    float32x4_t zAxis = nn::util::neon::VectorNormalize(&lengthSquared, vsubq_f32(zero, lightDir._v));
    float32x4_t xAxis = nn::util::neon::VectorNormalize(
        &lengthSquared, nn::util::neon::VectorCross(nn::util::Vector3f::ConstantUnitY._v, zAxis));
    float32x4_t yAxis = nn::util::neon::VectorCross(zAxis, xAxis);
    // The look-at's translation, -dot(axis, eye), with the eye at the origin.
    float32x4_t negEye = vdupq_n_f32(-0.0f);
    xAxis = vsetq_lane_f32(vget_lane_f32(nn::util::neon::VectorDot(xAxis, negEye), 0), xAxis, 3);
    yAxis = vsetq_lane_f32(vget_lane_f32(nn::util::neon::VectorDot(yAxis, negEye), 0), yAxis, 3);
    zAxis = vsetq_lane_f32(vget_lane_f32(nn::util::neon::VectorDot(zAxis, negEye), 0), zAxis, 3);
    float32x4x4_t lookAt;
    nn::util::neon::MatrixTranspose4x3(&lookAt, xAxis, yAxis, zAxis);
    nn::util::MatrixRowMajor4x4fType rotation;
    rotation._m = nn::util::neon::MatrixMultiply4x3(lookAt, LOOK_AT_TO_LIGHT);
    return rotation;
}

}  // namespace

const s32 PeraObjShadow::TEXTURE_SIZES[PeraObjShadow::TEXTURE_SIZE_COUNT] = {128, 64, 256, 512};

// 0x71009e4468
// Every frame the paper characters' shadows are rebuilt from nothing. A caster is made for each
// model of the caster scene that has a PeraShadowComponent that casts (at most 64); its light
// direction, its light-space camera and its constants are worked out here, and _drawCore draws the
// maps afterwards.
// Not matching (10324 bytes); the planes of each caster's view and its slot constants are still
// a TODO.
void PeraObjShadow::calc() {
    m_CasterCount = 0;
    m_Flag75CasterCount = 0;
    m_MaxCasterCount = MAX_CASTERS;
    m_ElementManager->m_ElementCount = 0;
    m_Casters.clear();
    m_CasterScene->waitUpdateTask();

    // The casters, in the order the scene lists their models.
    for (ModelObj* model : m_CasterScene->m_Models) {
        if (static_cast<s32>(m_Casters.size()) >= m_MaxCasterCount) {
            break;
        }
        if (model->isHidden()) {
            continue;
        }
        PeraShadowComponent* component = FindComponent<PeraShadowComponent>(model);
        if (component == nullptr || !component->m_CastShadow) {
            continue;
        }
        // The NPC kind (and any kind but 0 and 2) casts only in limit break mode.
        bool isMainKind = (component->kind() & ~2) == 0;
        if (!isMainKind && !m_LimitBreakMode) {
            continue;
        }
        // A model of the mass-instanced kind (ExtObj, like the Moamoa crowd) gathers its bounds
        // through the caster's bounds instead of its shapes.
        bool isMassInstanced = std::strstr(model->m_Name, "ExtObj") != nullptr;

        s32 slot = static_cast<s32>(m_Casters.size());
        Caster& caster = m_Casters[model->m_Name];
        caster.m_State = 0xc;
        caster.m_Bounds.min = {{FLT_MAX, FLT_MAX, FLT_MAX, 0.0f}};
        caster.m_Bounds.max = {{-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f}};
        caster.m_Slot = slot;
        caster.m_Index = slot;
        caster.m_Enable = true;
        caster.m_IsMainKind = isMainKind;
        caster.m_Kind = component->kind();
        caster.m_Channel = component->m_Channel;
        caster.m_Flag228 = component->m_Flag75;
        caster.m_UsesDarknessFade = component->m_UsesDarknessFade;
        caster.m_IsMassInstanced = isMassInstanced;
        caster.m_Model = model;
        if (isMassInstanced) {
            // The model adds the boxes of its instances to the caster's bounds.
            model->calcView(&caster);
        }
    }

    // The blur of each size of map, from the shared "pera_shadow" settings.
    SetBlur(m_Gaussian128.get(), m_BlurSamplingCount, m_BlurIntensity, m_BlurBias, 128.0f);
    SetBlur(m_Gaussian64.get(), m_BlurSamplingCount, m_BlurIntensity, m_BlurBias, 64.0f);
    SetBlur(m_Gaussian256.get(), m_BlurSamplingCount, m_BlurIntensity, m_BlurBias, 256.0f);
    SetBlur(m_Gaussian512.get(), m_BlurSamplingCount, m_BlurIntensity, m_BlurBias, 512.0f);

    Renderer* renderer = m_Manager->m_Renderer;
    ShadowReceiver* receiver = renderer->find<ShadowReceiver>("ShadowReceiver");

    // The light the channels follow unless they have their own direction: the event's shadow
    // light, else the baked sun, else the global sun when it replaces the baked one.
    const DirectionalLight& sceneLight = renderer->m_EventShadowLightEnable ? renderer->m_EventShadowLight
                                         : renderer->m_ManualSunEnable      ? renderer->m_GlobalLight
                                                                            : renderer->m_BakeSunLight;

    for (std::map<std::string, Caster>::iterator it = m_Casters.begin(); it != m_Casters.end(); ++it) {
        Caster& caster = it->second;
        Channel& channel = m_Channels[caster.m_Channel];
        PeraShadowComponent* component = FindComponent<PeraShadowComponent>(caster.m_Model);

        // The direction the shadow is cast along: the channel's own azimuth and altitude, or the
        // scene's light, normalized.
        nn::util::Vector3fType lightDir = channel.m_UsesDir ? CalcLightDirection(channel.m_Azimuth, channel.m_Altitude)
                                                            : sceneLight.m_Light->m_Direction;
        f32 lengthSquared;
        lightDir._v = nn::util::neon::VectorNormalize(&lengthSquared, lightDir._v);

        if (!caster.m_IsMassInstanced) {
            // A model outside the camera's view (or without a bounding sphere) casts nothing this
            // frame: its sphere is tested against the camera's view, copied into view 11.
            renderer->m_Views[11] = m_Camera->m_RenderView;
            const models::DefaultObj* model = static_cast<const models::DefaultObj*>(caster.m_Model);
            caster.m_Enable = model->m_HasWorldSphere && model->m_Renderer->m_Views[11].TestIntersection(model->m_WorldSphere);
            if (!caster.m_Enable) {
                continue;
            }
        }
        if (channel.m_UseOffsetLightDir) {
            // The light may turn only so far (m_ThresholdAngleDeg) from the camera's line of sight.
            math::Vec3 eye;
            math::Vec3 viewDir;
            m_Camera->m_View->getEyeAndDir(&eye, &viewDir);
            nn::util::Vector3fType reference = viewDir;
            lightDir = component->clampLightDirection(channel.m_ThresholdAngleDeg, lightDir, reference);
        }

        // The shadow camera, looking along the light with Y up: calcShadowMtxs* fit it to the
        // caster's box in the light frame and fill the view and the orthographic projection.
        nn::util::MatrixRowMajor4x4fType lightRotation = MakeLightRotation(lightDir);
        nn::util::MatrixRowMajor4x3fType view = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
        nn::util::MatrixRowMajor4x4fType proj = nn::util::MatrixRowMajor4x4f::ConstantIdentity;
        component->m_ClipsToRay = channel.m_EnableCutY;
        if (component->kind() == 1) {
            // The NPC kind fits its volume as a circle unless the parameters turn that off.
            component->m_FitsCircle = !m_DisableScaleOffsetVolumeForNpc;
        }
        bool hasShapes = false;
        if (caster.m_IsMassInstanced) {
            caster.m_HasSkinnedShape = component->calcShadowMtxsFromBounds(
                m_NearOffset, m_FarDepth, &view, &proj, caster.m_Bounds.max, caster.m_Bounds.min, lightRotation,
                lightDir);
        } else {
            caster.m_HasSkinnedShape = component->calcShadowMtxs(m_NearOffset, m_FarDepth, channel.m_ThresholdCutY,
                                                                 &hasShapes, &view, &proj, lightRotation, lightDir);
            if (!hasShapes) {
                caster.m_Enable = false;
                continue;
            }
        }
        m_CasterCount++;
        if (caster.m_Flag228) {
            m_Flag75CasterCount++;
        }
        nn::util::Float3 center = component->m_ShadowCenter;
        // The light's view-projection and its inverse.
        float32x4x4_t viewProj = nn::util::neon::MatrixMultiply4x3(view._m, proj._m);
        f32 determinant;
        float32x4x4_t inverse = nn::util::neon::MatrixInverse4x4(&determinant, viewProj);
        // The eight corners of the light's volume in the world, their box and the six sides: the
        // caster's view volume (what the camera tests the caster against).
        nn::util::Vector3fType corners[8];
        nn::g3d::Aabb box;
        box.min._v = vdupq_n_f32(FLT_MAX);
        box.max._v = vdupq_n_f32(-FLT_MAX);
        box.min._v = vsetq_lane_f32(0.0f, box.min._v, 3);
        box.max._v = vsetq_lane_f32(0.0f, box.max._v, 3);
        for (s32 i = 0; i < 8; i++) {
            corners[i]._v = nn::util::neon::VectorTransformCoord(
                nn::util::neon::VectorSet(VOLUME_CORNERS[i][0], VOLUME_CORNERS[i][1], VOLUME_CORNERS[i][2], 0.0f),
                inverse);
            box.min._v = vminq_f32(box.min._v, corners[i]._v);
            box.max._v = vmaxq_f32(box.max._v, corners[i]._v);
        }
        caster.m_View.SetBoxAndPlanes(box, corners);

        // The slot's volume constants: the cube mesh placed on the light's view volume, and the
        // inverse. The world matrix takes the mesh through the projection's inverse and the
        // view's inverse.
        {
            f32 projectionDeterminant;
            f32 viewDeterminant;
            f32 worldDeterminant;
            float32x4x4_t projectionInverse = nn::util::neon::MatrixInverse4x4(&projectionDeterminant, proj._m);
            float32x4x4_t viewInverse = nn::util::neon::MatrixInverse4x3(&viewDeterminant, view._m);
            nn::util::MatrixRowMajor4x3fType world;
            world._m = nn::util::neon::MatrixMultiply4x3(
                nn::util::neon::MatrixMultiply4x4(VOLUME_MESH_TO_CLIP, projectionInverse), viewInverse);
            nn::util::MatrixRowMajor4x3fType worldInverse;
            worldInverse._m = nn::util::neon::MatrixInverse4x3(&worldDeterminant, world._m);
            UniformBuffer& buffer = *m_SlotConstants[caster.m_Slot];
            buffer.m_Current ^= 1;
            VolumeConstants* constants = static_cast<VolumeConstants*>(buffer.m_Buffers[buffer.m_Current].Map());
            nn::util::MatrixStore(&constants->m_World, world);
            nn::util::MatrixStore(&constants->m_Inverse, worldInverse);
            buffer.unmap();
        }

        // The channel's darkness is the sun shadow's unless it has its own; the percentage the
        // sun shadow turns into occlusion is the receiver's scaled by the channel's.
        if (!channel.m_UsesDarkness) {
            channel.m_Darkness = receiver->m_SunShadowDarkness;
        }
        m_SunShadowToOcclusion =
            static_cast<s32>(channel.m_SunShadowToOcclusion * static_cast<f32>(receiver->m_SunShadowToOcclusion));

        // The start of the darkness fade is kept under its end and above zero. The shader blends
        // the shadow's darkness (1 - darkness / 100 of the light is kept) and its blur between the
        // two rates of each fade; the rates are world distances from the blocker to the receiver.
        // The receive draw's constants: the view-projection and its inverse, the darkness (the
        // light kept) with its fade, the blur fade with the occlusion fraction, the light direction
        // and the channel's mapping values.
        nn::util::MatrixRowMajor4x4fType viewProjMatrix;
        viewProjMatrix._m = viewProj;
        nn::util::MatrixRowMajor4x4fType inverseMatrix;
        inverseMatrix._m = inverse;
        {
            UniformBuffer& buffer = m_ReceiveConstants[caster.m_Index];
            buffer.m_Current ^= 1;
            ReceiveConstants* constants = static_cast<ReceiveConstants*>(buffer.m_Buffers[buffer.m_Current].Map());
            nn::util::MatrixStore(&constants->m_ViewProj, viewProjMatrix);
            nn::util::MatrixStore(&constants->m_InverseViewProj, inverseMatrix);
            channel.m_DarknessMinRate =
                std::fmax(std::fmin(channel.m_DarknessMaxRate - 0.001f, channel.m_DarknessMinRate), 0.0f);
            constants->m_LightKept = 1.0f - static_cast<f32>(channel.m_Darkness) * 0.01f;
            constants->m_DarknessMinRate = channel.m_DarknessMinRate;
            constants->m_DarknessMaxRate = channel.m_DarknessMaxRate;
            constants->m_DarknessFade = channel.m_EnableDarknessFade ? 1.0f : 0.0f;
            constants->m_BlurMinRate = channel.m_BlurMinRate;
            constants->m_BlurMaxRate = channel.m_BlurMaxRate;
            constants->m_BlurFade = channel.m_EnableBlurFade ? 1.0f : 0.0f;
            constants->m_ToOcclusion =
                std::fmin(std::fmax(static_cast<f32>(m_SunShadowToOcclusion) * 0.01f, 0.0f), 1.0f);
            constants->m_LightDir[0] = lightDir._v[0];
            constants->m_LightDir[1] = lightDir._v[1];
            constants->m_LightDir[2] = lightDir._v[2];
            constants->m_LightDir[3] = 0.0f;
            constants->m_Mapping[0] = channel.m_ShaderValue0;
            constants->m_Mapping[1] = channel.m_ShadowMappingNear;
            constants->m_Mapping[2] = channel.m_ShaderValue8;
            constants->m_Mapping[3] = channel.m_DarknessMappingMin;
            buffer.unmap();
        }
        // The casters' draw into the map: the view-projection, the channel's first three mapping
        // values, the light direction and the shadow camera's eye.
        {
            UniformBuffer& buffer = m_CasterConstants[caster.m_Index];
            buffer.m_Current ^= 1;
            CasterConstants* constants = static_cast<CasterConstants*>(buffer.m_Buffers[buffer.m_Current].Map());
            nn::util::MatrixStore(&constants->m_ViewProj, viewProjMatrix);
            constants->m_Mapping[0] = channel.m_ShaderValue0;
            constants->m_Mapping[1] = channel.m_ShadowMappingNear;
            constants->m_Mapping[2] = channel.m_ShaderValue8;
            constants->m_Mapping[3] = 0.0f;
            constants->m_LightDir[0] = lightDir._v[0];
            constants->m_LightDir[1] = lightDir._v[1];
            constants->m_LightDir[2] = lightDir._v[2];
            constants->m_LightDir[3] = 0.0f;
            constants->m_Center = center;
            buffer.unmap();
        }

        // The map size: a field caster by its volume's area, the others the 256 map when a skinned
        // shape casts, else by the two NPC switches.
        s32 sizeIndex;
        if (caster.m_Kind == 2) {
            f32 area = component->m_ShadowWidth * component->m_ShadowHeight;
            if (area > LARGE_VOLUME_AREA) {
                sizeIndex = LARGE_TEXTURE_INDEX;
            } else if (area < SMALL_VOLUME_AREA) {
                sizeIndex = 0;
            } else {
                sizeIndex = caster.m_HasSkinnedShape ? LARGE_TEXTURE_INDEX : MIDDLE_TEXTURE_INDEX;
            }
        } else if (caster.m_HasSkinnedShape) {
            sizeIndex = MIDDLE_TEXTURE_INDEX;
        } else {
            sizeIndex = (caster.m_IsMainKind || m_UsesHighQualityForNpc) ? static_cast<s32>(m_UsesSmallTexture)
                                                                         : SMALL_TEXTURE_INDEX;
        }
        // The blur is scaled by the map's size over 128 and by sqrt(12 / (width * height)) of the
        // volume, so that it spans the same distance in the world whatever the size.
        f32 blurScale = static_cast<f32>(TEXTURE_SIZES[sizeIndex]) * (1.0f / 128.0f) *
                        std::sqrt(12.0f / (component->m_ShadowWidth * component->m_ShadowHeight));
        UniformBuffer& scaleBuffer = m_BlurScaleConstants[caster.m_Slot];
        *scaleBuffer.map<f32>() = blurScale;
        scaleBuffer.unmap();
    }
}

bool PeraObjShadow::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

void PeraObjShadow::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
}

bool PeraObjShadow::drawMain(CommandBuffer& buffer, int taskIndex) {
    _drawCore(buffer, taskIndex, false);
    return true;
}

// 0x71009e6f10
__attribute__((noinline)) void PeraObjShadow::_drawCore(CommandBuffer& buffer, s32 taskIndex, bool afterReflection) {
    struct SizeGroup {
        util::TextureSet m_TexA;                 // 0x000
        util::TextureSet m_TexB;                 // 0x098
        FrameBuffer* m_Frame;                    // 0x130
        std::unique_ptr<GaussianFilter> m_Blur;  // 0x138
    };
    static_assert(sizeof(SizeGroup) == 0x140, "SizeGroup size");

    s32 activeCount = afterReflection ? m_Flag75CasterCount : m_CasterCount;
    if (activeCount > 0) {
        ShadowReceiver* receiver = m_Manager->m_Renderer->find<ShadowReceiver>("ShadowReceiver");
        if (receiver->m_UsesDisableSunShadowMask) {
            s32 picked = m_CasterScene->m_ElementManager->pickup(
                [afterReflection](const element::Element* elem) { return afterReflection; }, 0);
            if (picked > 0) {
                std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
                nn::gfx::DepthStencilView* depth =
                    FrameBuffer::SelectDepthTarget(frame->m_Depth.get(), frame->m_SharedDepth);
                if (depth != nullptr) {
                    nvnCommandBufferSetRenderTargets(buffer.currentNvn(), 0, nullptr, nullptr,
                                                     depth->ToData()->pNvnTexture,
                                                     depth->ToData()->pNvnTextureView);
                }
                m_Manager->setScreenViewport(buffer);
                nn::gfx::GpuAddress camAddr;
                static_cast<Camera*>(m_Camera)->m_Uniform.getGpuAddress(&camAddr);
                buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, camAddr, 0x1f0);
                buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, camAddr, 0x1f0);
                buffer.current().SetDepthStencilState(
                    reinterpret_cast<const nn::gfx::DepthStencilState*>(reinterpret_cast<const u8*>(this) + 0xe24));
                buffer.current().SetBlendState(
                    reinterpret_cast<const nn::gfx::BlendState*>(reinterpret_cast<const u8*>(this) + 0xd80));
                m_Manager->m_Renderer->clearDrawCache();
                m_CasterScene->m_ElementManager->drawPicked(buffer, 5, 1);
            }
        }
        nn::gfx::GpuAddress camAddr;
        static_cast<Camera*>(m_Camera)->m_Uniform.getGpuAddress(&camAddr);
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, camAddr, 0x1f0);
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, camAddr, 0x1f0);
        buffer.current().SetRasterizerState(
            reinterpret_cast<const nn::gfx::RasterizerState*>(reinterpret_cast<const u8*>(this) + 0xeb0));
        std::shared_ptr<FrameBuffer> gBuf = m_Manager->m_GBuffer;
        nn::gfx::DescriptorSlot gBufDepth = gBuf->m_Colors[1]->getSlot();
        buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, gBufDepth, m_ShadowSampler.m_Slot);
    }

    std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
    DepthBuffer* frameDepth = frame->m_Depth.get();
    if (frame->m_SharedDepth != nullptr) {
        frameDepth = frame->m_SharedDepth;
    }

    s32 drawnCount = 0;
    // The receive draw's depth-stencil states (the last caster's differs), and the stencil marking
    // state of the volume cube (the four are built through ctor lambdas, not decoded).
    const nn::gfx::DepthStencilState* receiveDs =
        reinterpret_cast<const nn::gfx::DepthStencilState*>(reinterpret_cast<const u8*>(this) +
                                                            (afterReflection ? 0x1c : 0) + 0xe40);
    const nn::gfx::DepthStencilState* lastReceiveDs =
        reinterpret_cast<const nn::gfx::DepthStencilState*>(reinterpret_cast<const u8*>(this) +
                                                            (afterReflection ? 0x1c : 0) + 0xe78);
    const nn::gfx::DepthStencilState* volumeMaskDs =
        reinterpret_cast<const nn::gfx::DepthStencilState*>(reinterpret_cast<const u8*>(this) +
                                                            (afterReflection ? 0x1c : 0) + 0xdec);

    SizeGroup* sizeGroups = reinterpret_cast<SizeGroup*>(reinterpret_cast<u8*>(this) + 0x880);

    for (std::map<std::string, Caster>::iterator it = m_Casters.begin(); it != m_Casters.end(); ++it) {
        const std::string& casterName = it->first;
        Caster& caster = it->second;
        if (afterReflection && !caster.m_Flag228) {
            continue;
        }

        s32 sizeIdx;
        if (caster.m_Kind == 2) {
            PeraShadowComponent* comp = FindComponent<PeraShadowComponent>(caster.m_Model);
            f32 area = comp->m_ShadowWidth * comp->m_ShadowHeight;
            sizeIdx = area > LARGE_VOLUME_AREA ? LARGE_TEXTURE_INDEX : 0;
            if (area <= LARGE_VOLUME_AREA && area >= SMALL_VOLUME_AREA) {
                sizeIdx = caster.m_HasSkinnedShape ? LARGE_TEXTURE_INDEX : MIDDLE_TEXTURE_INDEX;
            }
        } else {
            sizeIdx = static_cast<s32>(m_UsesSmallTexture);
            if (!caster.m_IsMainKind && !m_UsesHighQualityForNpc) {
                sizeIdx = SMALL_TEXTURE_INDEX;
            }
            if (caster.m_HasSkinnedShape) {
                sizeIdx = MIDDLE_TEXTURE_INDEX;
            }
        }
        if (!caster.m_Enable) {
            continue;
        }

        s32 casterIdx = caster.m_Index;
        m_Manager->m_Renderer->clearDrawCache();

        element::List picked;
        std::function<bool(const element::Element*)> filter = [&casterName](const element::Element* elem) {
            return std::string(elem->m_Name) == casterName;
        };
        for (s32 i = 0; i < m_ElementManager->m_ElementCount; i++) {
            const element::Element* elem = &m_ElementManager->m_Elements[i];
            if (filter(elem)) {
                picked.add(elem);
            }
        }
        s32 pickedCount = static_cast<s32>(picked.m_Elements.size());

        if (pickedCount > 0) {
            SizeGroup& group = sizeGroups[sizeIdx];
            // 1. The stencil mask: the caster's volume cube (VOLUME_MESH_TO_CLIP, slot 7) drawn
            // with the mask program, no colour target and the scene's depth-stencil, marking the
            // screen pixels the full-screen receive draw below may write.
            m_Manager->setScreenViewport(buffer);
            buffer.current().SetDepthStencilState(volumeMaskDs);

            std::shared_ptr<FrameBuffer> gBuf = m_Manager->m_GBuffer;
            DepthBuffer* depthBuf = gBuf->m_Depth.get();
            if (gBuf->m_SharedDepth != nullptr) {
                depthBuf = gBuf->m_SharedDepth;
            }
            nn::gfx::DescriptorSlot depthSlot = depthBuf->getSlot();
            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, depthSlot, m_ShadowSampler.m_Slot);

            std::shared_ptr<Shader>& drawShader =
                *reinterpret_cast<std::shared_ptr<Shader>*>(reinterpret_cast<u8*>(this) + 0x88f8);
            drawShader->load(buffer.current());

            buffer.current().SetVertexState(&m_Mesh->m_VertexState);
            nn::gfx::GpuAddress meshVtxAddr;
            m_Mesh->m_Buffers[0].GetGpuAddress(&meshVtxAddr);
            buffer.current().SetVertexBuffer(0, meshVtxAddr, 0x10, 0);

            UniformBuffer* slotConst = m_SlotConstants[caster.m_Slot];
            nn::gfx::GpuAddress slotAddr;
            slotConst->getGpuAddress(&slotAddr);
            buffer.current().SetConstantBuffer(7, nn::gfx::ShaderStage_Vertex, slotAddr, slotConst->m_Size);
            buffer.current().SetConstantBuffer(7, nn::gfx::ShaderStage_Pixel, slotAddr, slotConst->m_Size);

            nn::gfx::GpuAddress meshIdxAddr;
            m_Mesh->m_Buffers[1].GetGpuAddress(&meshIdxAddr);
            buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32,
                                         meshIdxAddr, 36, 0);

            // 2. The caster's shadow map: cleared to 1 (lit), then the caster's elements drawn into
            // it with the light camera's constants at slot 11.
            FrameBuffer* targetFrame = group.m_Frame;
            buffer.current().ClearColor(const_cast<nn::gfx::ColorTargetView*>(targetFrame->m_ColorTargets[0]), 1.0f,
                                        1.0f, 1.0f, 1.0f, nullptr);
            nn::gfx::DepthStencilView* targetDepth =
                FrameBuffer::SelectDepthTarget(targetFrame->m_Depth.get(), targetFrame->m_SharedDepth);
            if (targetDepth != nullptr) {
                buffer.current().ClearDepthStencil(targetDepth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil,
                                                   nullptr);
            }

            if (pickedCount > 0) {
                nn::gfx::GpuAddress drawAddr;
                m_CasterConstants[casterIdx].getGpuAddress(&drawAddr);
                buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Vertex, drawAddr, 0x6c);
                buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, drawAddr, 0x6c);

                nn::gfx::ViewportScissorState& vpState =
                    m_Manager->m_ViewportStates[m_Manager->getDrawThreadIndex()].m_State;
                nn::gfx::ViewportScissorState::Data* vpData = vpState.ToData();
                f32 w = static_cast<f32>(targetFrame->m_Width);
                f32 h = static_cast<f32>(targetFrame->m_Height);
                vpData->viewport[0] = 0.0f;
                vpData->viewport[1] = 0.0f;
                vpData->viewport[2] = w;
                vpData->viewport[3] = h;
                vpData->depthRange[0] = 0.0;
                vpData->depthRange[1] = 1.0;
                vpData->scissor[0] = 0;
                vpData->scissor[1] = 0;
                vpData->scissor[2] = static_cast<s32>(w);
                vpData->scissor[3] = static_cast<s32>(h);
                buffer.current().SetViewportScissorState(&vpState);

                buffer.current().SetRenderTargets(
                    targetFrame->m_ColorCount, targetFrame->m_ColorTargets,
                    FrameBuffer::SelectDepthTarget(targetFrame->m_Depth.get(), targetFrame->m_SharedDepth));
                picked.draw(buffer, taskIndex < 0 ? 0 : taskIndex, 0, 0x25);
            }

            // 3. The blur of the map (copy, two Gaussian phases, copy back).
            if (*reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(this) + 0x8a10)) {
                bool useBlurTarget = *reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(this) + 0x8a14);
                const util::Sampler& blurSampler =
                    useBlurTarget ? *reinterpret_cast<const util::Sampler*>(reinterpret_cast<const u8*>(this) + 0xf90)
                                  : *reinterpret_cast<const util::Sampler*>(reinterpret_cast<const u8*>(this) + 0x1010);

                util::DrawFullScreen(
                    buffer, group.m_Frame->m_Colors[0].get(), group.m_TexA.m_Texture.get(), blurSampler,
                    [this](CommandBuffer& buf, nn::gfx::ColorTargetView* view) {
                        buf.current().ClearColor(view, 1.0f, 1.0f, 1.0f, 1.0f, nullptr);
                        std::shared_ptr<Shader>& owShader =
                            *reinterpret_cast<std::shared_ptr<Shader>*>(reinterpret_cast<u8*>(this) + 0x88e8);
                        owShader->load(buf.current());
                        buf.current().SetDepthStencilState(
                            reinterpret_cast<const nn::gfx::DepthStencilState*>(reinterpret_cast<const u8*>(this) +
                                                                                0xdd0));
                    });

                nn::gfx::GpuAddress blurScaleAddr;
                m_BlurScaleConstants[casterIdx].getGpuAddress(&blurScaleAddr);
                buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, blurScaleAddr,
                                                   m_BlurScaleConstants[casterIdx].m_Size);

                util::DrawFullScreen(
                    buffer, group.m_TexA.m_Texture.get(), group.m_TexB.m_Texture.get(), blurSampler,
                    [this, sizeIdx](CommandBuffer& buf, nn::gfx::ColorTargetView*) {
                        GaussianFilter* filter =
                            reinterpret_cast<SizeGroup*>(reinterpret_cast<u8*>(this) + 0x880)[sizeIdx].m_Blur.get();
                        ShaderSelector::OptionValue opt = {"phase", 5, 0};
                        const std::shared_ptr<Shader>& sh = filter->m_Selector.select(&opt, 1);
                        sh->load(buf.current());
                        nn::gfx::GpuAddress addr;
                        filter->m_LateParamBuffer.getGpuAddress(&addr);
                        buf.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, addr,
                                                        filter->m_LateParamBuffer.m_Size);
                        buf.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, addr,
                                                        filter->m_LateParamBuffer.m_Size);
                    });

                util::DrawFullScreen(
                    buffer, group.m_TexB.m_Texture.get(), group.m_TexA.m_Texture.get(), blurSampler,
                    [this, sizeIdx](CommandBuffer& buf, nn::gfx::ColorTargetView*) {
                        GaussianFilter* filter =
                            reinterpret_cast<SizeGroup*>(reinterpret_cast<u8*>(this) + 0x880)[sizeIdx].m_Blur.get();
                        ShaderSelector::OptionValue opt = {"phase", 5, 1};
                        const std::shared_ptr<Shader>& sh = filter->m_Selector.select(&opt, 1);
                        sh->load(buf.current());
                        nn::gfx::GpuAddress addr;
                        filter->m_LateParamBuffer.getGpuAddress(&addr);
                        buf.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, addr,
                                                        filter->m_LateParamBuffer.m_Size);
                        buf.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, addr,
                                                        filter->m_LateParamBuffer.m_Size);
                    });

                util::DrawFullScreen(
                    buffer, group.m_TexA.m_Texture.get(), group.m_Frame->m_Colors[0].get(), blurSampler,
                    [this](CommandBuffer& buf, nn::gfx::ColorTargetView* view) {
                        buf.current().ClearColor(view, 1.0f, 1.0f, 1.0f, 1.0f, nullptr);
                        std::shared_ptr<Shader>& owShader =
                            *reinterpret_cast<std::shared_ptr<Shader>*>(reinterpret_cast<u8*>(this) + 0x88e8);
                        owShader->load(buf.current());
                    });
            }

            // 4. The receive draw: a full-screen triangle (3 vertices from the vertex id) through
            // the stencil mask, darkening the scene where the map holds a blocker.
            s32 channelIdx = caster.m_Channel;
            u32 fadeFlag =
                m_Channels[channelIdx].m_EnableDarknessFade ? static_cast<u32>(caster.m_UsesDarknessFade) : 0;

            nvnCommandBufferBarrier(buffer.currentNvn(),
                                    NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);

            std::shared_ptr<FrameBuffer> gBuf2 = m_Manager->m_GBuffer;
            DepthBuffer* depthBuf2 = gBuf2->m_Depth.get();
            if (gBuf2->m_SharedDepth != nullptr) {
                depthBuf2 = gBuf2->m_SharedDepth;
            }
            nn::gfx::DescriptorSlot depthSlot2 = depthBuf2->getSlot();
            nn::gfx::DescriptorSlot shadowMapSlot = group.m_Frame->m_Colors[0]->getSlot();

            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, depthSlot2, m_ShadowSampler.m_Slot);
            const util::Sampler& mapSampler =
                *reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(this) + 0x8a13)
                    ? *reinterpret_cast<const util::Sampler*>(reinterpret_cast<const u8*>(this) + 0x1010)
                    : *reinterpret_cast<const util::Sampler*>(reinterpret_cast<const u8*>(this) + 0xf90);
            buffer.current().SetTextureAndSampler(3, nn::gfx::ShaderStage_Pixel, shadowMapSlot, mapSampler.m_Slot);

            drawnCount++;
            buffer.current().SetDepthStencilState(drawnCount == activeCount ? lastReceiveDs : receiveDs);
            buffer.current().SetRasterizerState(
                reinterpret_cast<const nn::gfx::RasterizerState*>(reinterpret_cast<const u8*>(this) + 0xeb0));

            nn::gfx::GpuAddress recvAddr;
            m_ReceiveConstants[casterIdx].getGpuAddress(&recvAddr);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, recvAddr,
                                               m_ReceiveConstants[casterIdx].m_Size);

            u32 varFlag = (m_BlurSamplingCount > 1 && m_Channels[channelIdx].m_IgnoreMinimumVariance) ? 2 : 0;
            std::shared_ptr<Shader>& resolveShader =
                *reinterpret_cast<std::shared_ptr<Shader>*>(reinterpret_cast<u8*>(this) + 0x88a8 +
                                                            (varFlag | fadeFlag) * 0x10);
            resolveShader->load(buffer.current());

            nn::gfx::DepthStencilView* outDepth =
                *reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(this) + 0x8a11)
                    ? frameDepth->m_Targets.get()
                    : nullptr;
            const nn::gfx::ColorTargetView* outColor = static_cast<ColorBuffer*>(m_ShadowTexture)->m_Targets.get();
            buffer.current().SetBlendState(
                reinterpret_cast<const nn::gfx::BlendState*>(reinterpret_cast<const u8*>(this) + 0xda8));
            buffer.current().SetRenderTargets(1, &outColor, outDepth);
            m_Manager->setScreenViewport(buffer);
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        }
    }
}

// 0x71009e806c
void PeraObjShadow::prepareDraw() {
    m_ElementManager->m_ElementCount = 0;
    std::vector<ModelObj*> models;
    models.reserve(1);
    m_Manager->m_Renderer->m_Views[11] = m_Camera->m_RenderView;
    for (std::map<std::string, Caster>::iterator it = m_Casters.begin(); it != m_Casters.end(); ++it) {
        Caster& caster = it->second;
        if (!caster.m_Enable) {
            continue;
        }
        m_Manager->m_Renderer->m_Views[21] = caster.m_View;
        models.push_back(caster.m_Model);
        util::Collect(models, m_ElementManager, static_cast<CollectType>(0x15), false);
        models.clear();
    }
}

// 0x71009e82a4
// Stays U: main computes the command buffer's address after the texture slot is read (4 bytes
// shorter); the same two calls in DecalRendererOnShadow::drawShadow do not match either.
void PeraObjShadow::drawPost(CommandBuffer& buffer) {
    buffer.current().SetTextureAndSampler(11, nn::gfx::ShaderStage_Pixel, m_ShadowTexture->getSlot(),
                                          m_ShadowSampler.m_Slot);
    buffer.current().SetTextureAndSampler(11, nn::gfx::ShaderStage_Compute, m_ShadowTexture->getSlot(),
                                          m_ShadowSampler.m_Slot);
}

// 0x71009e8374
// Stays U (2508 against 2528 bytes): main keeps the two "disableScaleOffsetVolumeForNPC" calls
// apart (false when reading, true when the flag is set) where the compiler here joins them into
// one, and exchanges x27 and x28 in the channel loop.
void PeraObjShadow::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("pera_shadow");
    bool visible = !isHiddenByParams();
    archive.exchange("visible", &visible, visible);
    if (archive.m_IsReading) {
        setHiddenByParams(!visible);
    }
    archive.exchange("maxChannelCount", &m_MaxChannelCount, m_MaxChannelCount);
    for (s32 i = 0; i < m_MaxChannelCount; i++) {
        Channel& channel = m_Channels[i];
        std::string suffix = i == 0 ? "" : std::to_string(i + 1);
        archive.exchange(("thresholdAngleDeg" + suffix).c_str(), &channel.m_ThresholdAngleDeg,
                         channel.m_ThresholdAngleDeg);
        archive.exchange(("useOffsetLightDir" + suffix).c_str(), &channel.m_UseOffsetLightDir,
                         channel.m_UseOffsetLightDir);
        archive.exchange(("enableDarknessFade" + suffix).c_str(), &channel.m_EnableDarknessFade,
                         channel.m_EnableDarknessFade);
        archive.exchange(("darknessMinRate" + suffix).c_str(), &channel.m_DarknessMinRate, channel.m_DarknessMinRate);
        archive.exchange(("darknessMaxRate" + suffix).c_str(), &channel.m_DarknessMaxRate, channel.m_DarknessMaxRate);
        archive.exchange(("enableBlurFade" + suffix).c_str(), &channel.m_EnableBlurFade, channel.m_EnableBlurFade);
        archive.exchange(("blurMinRate" + suffix).c_str(), &channel.m_BlurMinRate, channel.m_BlurMinRate);
        archive.exchange(("blurMaxRate" + suffix).c_str(), &channel.m_BlurMaxRate, channel.m_BlurMaxRate);
        archive.exchange(("usePeraShadowDarkness" + suffix).c_str(), &channel.m_UsesDarkness, channel.m_UsesDarkness);
        if (archive.m_IsReading || channel.m_UsesDarkness) {
            archive.exchange(("peraShadowDarkness" + suffix).c_str(), &channel.m_Darkness, channel.m_Darkness);
        }
        archive.exchange(("usePeraShadowLightDir" + suffix).c_str(), &channel.m_UsesDir, channel.m_UsesDir);
        archive.exchange(("altitude" + suffix).c_str(), &channel.m_Altitude, channel.m_Altitude);
        archive.exchange(("azimuth" + suffix).c_str(), &channel.m_Azimuth, channel.m_Azimuth);
        archive.exchange(("darknessMappingMin" + suffix).c_str(), &channel.m_DarknessMappingMin,
                         channel.m_DarknessMappingMin);
        archive.exchange(("shadowMappingNear" + suffix).c_str(), &channel.m_ShadowMappingNear,
                         channel.m_ShadowMappingNear);
        archive.exchange(("enableCutY" + suffix).c_str(), &channel.m_EnableCutY, channel.m_EnableCutY);
        archive.exchange(("thresholdCutY" + suffix).c_str(), &channel.m_ThresholdCutY, channel.m_ThresholdCutY);
        archive.exchange(("ignoreMinimumVariance" + suffix).c_str(), &channel.m_IgnoreMinimumVariance,
                         channel.m_IgnoreMinimumVariance);
    }
    if (archive.m_IsReading) {
        archive.exchange("disableScaleOffsetVolumeForNPC", &m_DisableScaleOffsetVolumeForNpc, false);
    } else if (m_DisableScaleOffsetVolumeForNpc) {
        archive.exchange("disableScaleOffsetVolumeForNPC", &m_DisableScaleOffsetVolumeForNpc,
                         m_DisableScaleOffsetVolumeForNpc);
    }
    archive.exchange("limitBreakMode", &m_LimitBreakMode, m_LimitBreakMode);
    archive.exchange("useHighLevelShadowTexForNPC", &m_UsesHighQualityForNpc, m_UsesHighQualityForNpc);
    archive.exchange("blurSamplingCount", &m_BlurSamplingCount, m_BlurSamplingCount);
    archive.exchange("blurIntensity", &m_BlurIntensity, m_BlurIntensity);
    archive.exchange("blurBias", &m_BlurBias, m_BlurBias);
    archive.popPrefix();
}

// 0x71009e8d54
bool PeraObjShadow::onEvent(s32 event, const void* arg) {
    if (event == 1) {
        m_Casters.clear();
        m_Channels[0].m_SunShadowToOcclusion = 1.0f;
        m_Channels[1].m_SunShadowToOcclusion = 1.0f;
    }
    return event == 1;
}

}  // namespace gfx
