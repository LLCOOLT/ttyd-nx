// gfx::PeraObjShadow.

#include "gfx/pera_obj_shadow.h"

#include <cfloat>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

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

namespace gfx {

// 0x71009e1e9c
// Giant (7316 bytes): only the outline is written.
PeraObjShadow::PeraObjShadow(Manager& manager) : RenderObj(manager) {
    // TODO: main builds, in order: the eight draw tasks (std::array<Task, 8>), the samplers,
    // blend, depth-stencil and rasterizer states; the "PeraObjShadow" command buffer
    // (Manager::addCommandBuffer) and element manager; m_Mesh (two vertex buffers and a
    // VertexLayout); the blur passes (FrameBuffer::initialize, util::TextureSet::initialize
    // into the finalizer) and their GaussianFilters; two blend states, eight depth-stencil
    // states, two rasterizer states and the shadow sampler (Manager::registerSampler); the
    // shaders; and the channel defaults. The std::function rows of this constructor are its
    // state setup lambdas ($_0 ... $_16).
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

// The mesh the shadow volume is drawn with is a cube from -0.5 to 0.5; this places it on the
// light's view volume: twice as wide and high, and its depth (-0.5 to 0.5) onto 100 to 0 (names
// and meaning invented from the constants).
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
        caster.m_Flag229 = component->m_Flag76;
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

        // The shadow camera, looking along the light with Y up: calcShadowMtxs* fill the view and
        // the orthographic projection.
        nn::util::MatrixRowMajor4x3fType view;
        nn::util::MatrixRowMajor4x4fType proj;
        nn::util::MatrixRowMajor4x4fType lightView;
        component->m_ClipsToRay = channel.m_EnableCutY;
        if (component->kind() == 1) {
            // The NPC kind fits its volume as a circle unless the parameters turn that off.
            component->m_FitsCircle = !m_DisableScaleOffsetVolumeForNpc;
        }
        bool hasShapes = true;
        if (caster.m_IsMassInstanced) {
            caster.m_HasShapes = component->calcShadowMtxsFromBounds(m_NearOffset, m_FarDepth, &view, &proj,
                                                                     caster.m_Bounds.min, caster.m_Bounds.max,
                                                                     lightView, lightDir);
        } else {
            caster.m_HasShapes = component->calcShadowMtxs(m_NearOffset, m_FarDepth, channel.m_ThresholdCutY,
                                                           &hasShapes, &view, &proj, lightView, lightDir);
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
        // two rates of each fade; they are fractions of the shadow volume.
        // The draw's constants: the view-projection and its inverse, the darkness (the light
        // kept) with its fade, the blur fade with the occlusion fraction, the light direction and
        // the channel's mapping values.
        nn::util::MatrixRowMajor4x4fType viewProjMatrix;
        viewProjMatrix._m = viewProj;
        nn::util::MatrixRowMajor4x4fType inverseMatrix;
        inverseMatrix._m = inverse;
        {
            UniformBuffer& buffer = m_DrawConstants[caster.m_Index];
            buffer.m_Current ^= 1;
            DrawConstants* constants = static_cast<DrawConstants*>(buffer.m_Buffers[buffer.m_Current].Map());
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
        // The receivers': the view-projection, the channel's first three mapping values, the
        // light direction and the volume's centre.
        {
            UniformBuffer& buffer = m_ReceiveConstants[caster.m_Index];
            buffer.m_Current ^= 1;
            ReceiveConstants* constants = static_cast<ReceiveConstants*>(buffer.m_Buffers[buffer.m_Current].Map());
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

        // The map size: a field caster by its volume's area, the others by the two NPC switches.
        s32 sizeIndex;
        if (caster.m_Kind == 2) {
            f32 area = component->m_ShadowWidth * component->m_ShadowHeight;
            if (area > LARGE_VOLUME_AREA) {
                sizeIndex = LARGE_TEXTURE_INDEX;
            } else if (area < SMALL_VOLUME_AREA) {
                sizeIndex = 0;
            } else {
                sizeIndex = caster.m_HasShapes ? LARGE_TEXTURE_INDEX : MIDDLE_TEXTURE_INDEX;
            }
        } else if (!caster.m_HasShapes) {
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
// Not finished (4444 bytes): the outline of the draw.
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void PeraObjShadow::_drawCore(CommandBuffer& buffer, s32 taskIndex, bool afterReflection) {
    // FAKE: keep the call (docs/FAKES.md): an empty draft has no effect and reads no argument, so
    // the optimiser would drop the calls main makes to it, or their arguments.
    asm volatile("" ::: "memory");
    // TODO: main picks the casters' elements from the element manager ($_1 filters them,
    // with exceptions for the "stg3_tou_118_30" and "stg3_tou_118_31" models), finds the
    // "ShadowReceiver" object, sets the screen viewport, binds the constants and draws the
    // picked elements (element::Manager::drawPicked) into each caster's shadow map, adds the
    // "PeraObjShadow" list's elements (element::List::add / draw), then blurs and resolves the
    // maps with util::DrawFullScreen ($_8 ... $_11), the OverWriteColor pass last.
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
