// gfx::PeraObjShadow.

#include "gfx/pera_obj_shadow.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/gaussian_filter.h"
#include "gfx/light_base.h"
#include "gfx/make_function.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/shader.h"
#include "gfx/shadow_receiver.h"
#include "gfx/util/model.h"
#include "gfx/util/state.h"
#include "gfx/util/texture.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

// Element::FILTER_FLAG_NO_SUN_SHADOW in the whole flag word (the sun shadow masks' filters test
// the word, which the back end narrows to a byte load and a shift).
static const u32 ELEMENT_FLAG_NO_SUN_SHADOW = static_cast<u32>(element::Element::FILTER_FLAG_NO_SUN_SHADOW) << 8;

// 0x71009e1e9c
PeraObjShadow::PeraObjShadow(Manager& manager)
    : RenderObj(manager),
      m_CasterScene(nullptr),
      m_Camera(nullptr),
      m_BlurSamplingCount(8),
      m_BlurIntensity(10.0f),
      m_BlurBias(20.0f),
      m_MaxCasterCount(0),
      m_ShadowTexture(nullptr),
      m_MaxChannelCount(CHANNEL_COUNT),
      m_SunShadowToOcclusion(0),
      m_LimitBreakMode(true),
      m_UsesHighQualityForNpc(false),
      m_UsesSmallTexture(false),
      m_DisableScaleOffsetVolumeForNpc(false) {
    {
        CommandBuffer::InitArg cbArg;
        cbArg.m_Type = nn::gfx::CommandBufferType_Nested;
        cbArg.m_CommandSize = 0x40000;
        cbArg.m_ControlSize = 0x2000;
        cbArg.m_Name = m_Name;
        Manager* gfxManager = m_Manager;
        CommandBuffer* cb = new CommandBuffer(gfxManager, cbArg);
        gfxManager->addCommandBuffer(cb);
        m_CommandBuffer = cb;
    }

    element::Manager::InitArg elemArg;
    elemArg.m_Flag = false;
    elemArg.m_FrontFace = 0;
    elemArg.m_DisablesDepthClip = true;
    elemArg.m_Capacity = 0x400;
    elemArg.m_Name = "PeraObjShadow";
    m_ElementManager.reset(new element::Manager(elemArg));

    {
        static const nn::util::Float4 CUBE_VERTICES[8] = {
            {-0.5f, 0.5f, -0.5f, 1.0f},  {-0.5f, 0.5f, 0.5f, 1.0f},
            {0.5f, 0.5f, -0.5f, 1.0f},   {0.5f, 0.5f, 0.5f, 1.0f},
            {-0.5f, -0.5f, -0.5f, 1.0f}, {-0.5f, -0.5f, 0.5f, 1.0f},
            {0.5f, -0.5f, -0.5f, 1.0f},  {0.5f, -0.5f, 0.5f, 1.0f},
        };
        static const u32 CUBE_INDICES[36] = {
            0, 1, 2, 2, 1, 3, 1, 5, 3, 3, 5, 7, 3, 7, 2, 2, 7, 6,
            0, 4, 1, 1, 4, 5, 2, 6, 4, 2, 4, 0, 5, 4, 6, 5, 6, 7,
        };

        Mesh* mesh = new Mesh(&manager.m_Device);
        GpuMemory* memory = manager.m_BufferMemory;
        mesh->m_VertexCount.m_Value = 8;
        mesh->m_VertexBufferSize = sizeof(CUBE_VERTICES);
        mesh->m_IndexCount.m_Value = 36;
        mesh->m_IndexBufferSize = sizeof(CUBE_INDICES);

        {
            nn::gfx::BufferInfo info = {};
            info.SetDefault();
            info.SetSize(mesh->m_VertexBufferSize);
            info.SetGpuAccessFlags(nn::gfx::GpuAccess_VertexBuffer);
            size_t blockSize = info.GetSize();
            size_t alignment = nn::gfx::Buffer::GetBufferAlignment(&manager.m_Device, info);
            ptrdiff_t offset = memory->allocate(alignment, blockSize);
            mesh->m_VertexBuffer.Initialize(&manager.m_Device, info, &memory->m_Pool, offset, info.GetSize());
        }
        void* vtxDst = mesh->m_VertexBuffer.Map();
        std::memcpy(vtxDst, CUBE_VERTICES, mesh->m_VertexCount.m_Value * sizeof(nn::util::Float4));
        mesh->m_VertexBuffer.Unmap();

        {
            nn::gfx::BufferInfo info = {};
            info.SetDefault();
            info.SetSize(mesh->m_IndexBufferSize);
            info.SetGpuAccessFlags(nn::gfx::GpuAccess_IndexBuffer);
            size_t blockSize = info.GetSize();
            size_t alignment = nn::gfx::Buffer::GetBufferAlignment(&manager.m_Device, info);
            ptrdiff_t offset = memory->allocate(alignment, blockSize);
            mesh->m_IndexBuffer.Initialize(&manager.m_Device, info, &memory->m_Pool, offset, info.GetSize());
        }
        void* idxDst = mesh->m_IndexBuffer.Map();
        std::memcpy(idxDst, CUBE_INDICES, mesh->m_IndexBufferSize);
        mesh->m_IndexBuffer.Unmap();

        mesh->m_Layout.addAttribute(0, nn::gfx::AttributeFormat_32_32_32_32_Float);
        mesh->m_Layout.initialize(sizeof(nn::util::Float4));
        m_Mesh = std::unique_ptr<Mesh>(mesh);
    }

    for (s32 i = 0; i < TEXTURE_SIZE_COUNT; i++) {
        SizeLevel& level = m_Levels[i];
        s32 size = TEXTURE_SIZES[i];
        FrameBuffer::Info fbInfo;
        fbInfo.m_HasColor = true;
        fbInfo.m_HasDepth = true;
        fbInfo.m_ColorCount = 1;
        fbInfo.m_ViewKind = 1;
        fbInfo.m_Width = size;
        fbInfo.m_Height = size;
        std::memset(fbInfo.m_ColorFormats, 0, sizeof(fbInfo.m_ColorFormats));
        fbInfo.m_ColorFormats[0] = static_cast<nn::gfx::ImageFormat>(0x1505);
        std::memset(fbInfo.m_MipCounts, 0, sizeof(fbInfo.m_MipCounts));
        fbInfo.m_MipCounts[0] = 1;
        fbInfo.m_DepthFormat = static_cast<nn::gfx::ImageFormat>(0x1407);

        level.m_BlurBuffer = std::make_unique<FrameBuffer>(m_Manager);
        level.m_BlurBuffer->initialize(fbInfo, nullptr);
        std::fill(level.m_BlurBuffer->m_ClearColor, level.m_BlurBuffer->m_ClearColor + 4, 1.0f);

        s32 halfSize = static_cast<s32>(size * 0.5f);
        level.m_Maps[0].initialize(halfSize, halfSize, static_cast<nn::gfx::ImageFormat>(0x1505), nullptr, nullptr);
        level.m_Maps[1].initialize(halfSize, halfSize, static_cast<nn::gfx::ImageFormat>(0x1505), nullptr, nullptr);
        m_Finalizer += level.m_BlurBuffer.get();
        level.m_Gaussian.reset(new GaussianFilter(manager));
    }

    util::InitializeBlendState(&m_Blend, 0, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
    util::InitializeBlendState(&m_MaskBlend, 10, 1, nn::gfx::ChannelMask_Red | nn::gfx::ChannelMask_Alpha, false,
                               &m_Finalizer);
    _initializeDepthStencilState();

    util::InitializeRasterizerState(&m_Rasterizer, nullptr, &m_Finalizer);
    // 0x71009e94ac
    util::InitializeRasterizerState(
        &m_ScissorRasterizer,
        [](nn::gfx::RasterizerStateInfo& info) {
            info.SetDefault();
            info.SetCullMode(nn::gfx::CullMode_Back);
            info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
            info.SetFillMode(nn::gfx::FillMode_Solid);
            info.SetDepthClipEnabled(true);
            info.SetScissorEnabled(true);
        },
        &m_Finalizer);

    // 0x71009e95b4, 0x71009e9684 and 0x71009e9764
    m_ShadowSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); },
        &m_Finalizer);
    m_BorderLinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetBorderColorType(nn::gfx::TextureBorderColorType_White);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
        },
        &m_Finalizer);
    m_BorderPointSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
            info.SetBorderColorType(nn::gfx::TextureBorderColorType_White);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
        },
        &m_Finalizer);

    // Each caster slot's constant buffers start zeroed and are handed to the finalizer.
    GpuMemory* memory = m_Manager->m_BufferMemory;
    for (s32 i = 0; i < MAX_CASTERS; i++) {
        m_SlotConstants[i] = std::make_unique<Volume>(*m_Manager);
        m_ReceiveConstants[i].initialize(memory, sizeof(ReceiveConstants));
        m_ReceiveConstants[i].zero();
        m_Finalizer += &m_ReceiveConstants[i];
        m_CasterConstants[i].initialize(memory, sizeof(CasterConstants));
        m_CasterConstants[i].zero();
        m_Finalizer += &m_CasterConstants[i];
        m_BlurScaleConstants[i].initialize(memory, sizeof(f32));
        m_BlurScaleConstants[i].zero();
        m_Finalizer += &m_BlurScaleConstants[i];
    }

    m_ShadowTexture = m_Manager->findColorBuffer("full_r8g8b8a8");

    m_Shaders[0] = std::make_shared<Shader>("receive_shadow", "receive_pera_shadow");
    m_Shaders[0]->addOption("use_darkness_fade", false);
    m_Shaders[0]->addOption("ignore_minimum_variance", false);
    m_Shaders[0]->selectProgram();

    m_Shaders[1] = std::make_shared<Shader>("receive_shadow", "receive_pera_shadow");
    m_Shaders[1]->addOption("use_darkness_fade", true);
    m_Shaders[1]->addOption("ignore_minimum_variance", false);
    m_Shaders[1]->selectProgram();

    m_Shaders[2] = std::make_shared<Shader>("receive_shadow", "receive_pera_shadow");
    m_Shaders[2]->addOption("use_darkness_fade", false);
    m_Shaders[2]->addOption("ignore_minimum_variance", true);
    m_Shaders[2]->selectProgram();

    m_Shaders[3] = std::make_shared<Shader>("receive_shadow", "receive_pera_shadow");
    m_Shaders[3]->addOption("use_darkness_fade", true);
    m_Shaders[3]->addOption("ignore_minimum_variance", true);
    m_Shaders[3]->selectProgram();
    m_Shaders[4] = std::make_shared<Shader>("filter", "copy");
    m_Shaders[4]->selectProgram();
    m_Shaders[5] = std::make_shared<Shader>("shadow", "pera_shadow_mask");
    m_Shaders[5]->selectProgram();

    // The channels start from Channel's defaults; the second one differs in these.
    m_Channels[1].m_EnableBlurFade = false;
    m_Channels[1].m_EnableDarknessFade = false;
    m_Channels[1].m_UseOffsetLightDir = false;
    m_Channels[1].m_DarknessMappingMin = 0.2f;
    m_Channels[1].m_IgnoreMinimumVariance = false;
}

// The buffers with the mesh's device, then the layout's vertex state and its memory.
// FAKE: always_inline: main inlines it into the out-of-line reset (0x71009e4240); ours keeps a call.
__attribute__((always_inline)) inline PeraObjShadow::Mesh::~Mesh() {
    nn::gfx::VertexState* state = &m_Layout.m_State;
    nn::gfx::Device* device = m_Device;
    m_IndexBuffer.Finalize(device);
    m_VertexBuffer.Finalize(device);
    nn::gfx::Device* stateDevice = &g_Manager->m_Device;
    void* memory = state->GetMemory();
    state->Finalize(stateDevice);
    if (memory != nullptr) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(memory);
    }
}

// The volumes' destructors finalize their buffers (Volume::~Volume, inlined here); the depth-stencil
// pairs are destroyed as two element arrays.
// 0x71009e3b30
PeraObjShadow::~PeraObjShadow() {
    m_Casters.clear();
    m_Levels[0].m_Maps[0].finalize();
    m_Levels[0].m_Maps[1].finalize();
    m_Levels[1].m_Maps[0].finalize();
    m_Levels[1].m_Maps[1].finalize();
    m_Levels[2].m_Maps[0].finalize();
    m_Levels[2].m_Maps[1].finalize();
    m_Levels[3].m_Maps[0].finalize();
    m_Levels[3].m_Maps[1].finalize();
    m_Finalizer.finalize();
    m_Mesh.reset();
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
            f32 weight = std::exp(static_cast<f32>(static_cast<f32>(i * i) * -0.5 / filter->m_Param3d4));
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
    m_ElementManager->m_ViewMode = 0;
    m_Casters.clear();
    m_CasterScene->waitUpdateTask();

    // The casters, in the order the scene lists their models.
    for (ModelObj* model : m_CasterScene->m_Models) {
        if (model->isHidden()) {
            continue;
        }
        if (static_cast<s32>(m_Casters.size()) >= m_MaxCasterCount) {
            break;
        }
        PeraShadowComponent* component = FindComponent<PeraShadowComponent>(model);
        if (component == nullptr || !component->m_CastShadow) {
            continue;
        }
        // A model of the mass-instanced kind (ExtObj, like the Moamoa crowd) gathers its bounds
        // through the caster's bounds instead of its shapes.
        bool isMassInstanced = std::string(model->m_Name).find("ExtObj") != std::string::npos;
        // The NPC kind (and any kind but 0 and 2) casts only in limit break mode.
        bool isMainKind = (component->kind() & ~2) == 0;
        if (!isMainKind && !m_LimitBreakMode) {
            continue;
        }

        s32 slot = static_cast<s32>(m_Casters.size());
        m_Casters[model->m_Name] = Caster();
        m_Casters[model->m_Name].m_Bounds = {{{FLT_MAX, FLT_MAX, FLT_MAX, 0.0f}},
                                            {{-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f}}};
        m_Casters[model->m_Name].m_State = 0xc;
        m_Casters[model->m_Name].m_Slot = slot;
        m_Casters[model->m_Name].m_Index = slot;
        m_Casters[model->m_Name].m_Enable = true;
        m_Casters[model->m_Name].m_IsMainKind = isMainKind;
        m_Casters[model->m_Name].m_Kind = component->kind();
        m_Casters[model->m_Name].m_Channel = component->m_Channel;
        m_Casters[model->m_Name].m_Flag228 = component->m_Flag75;
        m_Casters[model->m_Name].m_UsesDarknessFade = component->m_UsesDarknessFade;
        m_Casters[model->m_Name].m_IsMassInstanced = isMassInstanced;
        m_Casters[model->m_Name].m_Model = model;
        if (isMassInstanced) {
            // The model adds the boxes of its instances to the caster's bounds.
            model->calcView(&m_Casters[model->m_Name]);
        }
    }

    // The blur of each size of map, from the shared "pera_shadow" settings.
    SetBlur(m_Levels[0].m_Gaussian.get(), m_BlurSamplingCount, m_BlurIntensity, m_BlurBias, 128.0f);
    SetBlur(m_Levels[1].m_Gaussian.get(), m_BlurSamplingCount, m_BlurIntensity, m_BlurBias, 64.0f);
    SetBlur(m_Levels[2].m_Gaussian.get(), m_BlurSamplingCount, m_BlurIntensity, m_BlurBias, 256.0f);
    SetBlur(m_Levels[3].m_Gaussian.get(), m_BlurSamplingCount, m_BlurIntensity, m_BlurBias, 512.0f);

    Renderer* renderer = m_Manager->m_Renderer;

    // The light the channels follow unless they have their own direction: the event's shadow
    // light, else the baked sun, else the global sun when it replaces the baked one.
    const DirectionalLight& sceneLight = renderer->m_EventShadowLightEnable ? renderer->m_EventShadowLight.m_Handle
                                         : renderer->m_ManualSunEnable      ? renderer->m_GlobalLight.m_Handle
                                                                            : renderer->m_BakeSunLight.m_Handle;

    for (std::map<std::string, Caster>::iterator it = m_Casters.begin(); it != m_Casters.end(); ++it) {
        Caster& caster = it->second;

        // The direction the shadow is cast along: the channel's own azimuth and altitude, or the
        // scene's light, normalized.
        nn::util::Vector3fType lightDir = m_Channels[caster.m_Channel].m_UsesDir
                                              ? CalcLightDirection(m_Channels[caster.m_Channel].m_Azimuth,
                                                                   m_Channels[caster.m_Channel].m_Altitude)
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
        if (m_Channels[caster.m_Channel].m_UseOffsetLightDir) {
            // The light may turn only so far (m_ThresholdAngleDeg) from the camera's line of sight.
            PeraShadowComponent* component = FindComponent<PeraShadowComponent>(caster.m_Model);
            math::Vec3 eye[2];
            m_Camera->m_View->getEyeAndDir(&eye[0], &eye[1]);
            nn::util::Vector3fType reference = eye[1];
            lightDir = component->clampLightDirection(m_Channels[caster.m_Channel].m_ThresholdAngleDeg, lightDir,
                                                      reference);
        }

        // The shadow camera, looking along the light with Y up: calcShadowMtxs* fit it to the
        // caster's box in the light frame and fill the view and the orthographic projection.
        nn::util::MatrixRowMajor4x4fType lightRotation = MakeLightRotation(lightDir);
        nn::util::MatrixRowMajor4x3fType view = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
        nn::util::MatrixRowMajor4x4fType proj = nn::util::MatrixRowMajor4x4f::ConstantIdentity;
        PeraShadowComponent* component = FindComponent<PeraShadowComponent>(caster.m_Model);
        if (caster.m_IsMassInstanced) {
            caster.m_HasSkinnedShape = component->calcShadowMtxsFromBounds(
                m_NearOffset, m_FarDepth, &view, &proj, caster.m_Bounds.max, caster.m_Bounds.min, lightRotation,
                lightDir);
        } else {
            bool hasShapes = false;
            component->m_ClipsToRay = m_Channels[caster.m_Channel].m_EnableCutY;
            if (component->kind() == 1) {
                // The NPC kind fits its volume as a circle unless the parameters turn that off.
                component->m_FitsCircle = !m_DisableScaleOffsetVolumeForNpc;
            }
            caster.m_HasSkinnedShape = component->calcShadowMtxs(
                m_NearOffset, m_FarDepth, m_Channels[caster.m_Channel].m_ThresholdCutY, &hasShapes, &view, &proj,
                lightRotation, lightDir);
            if (!hasShapes) {
                caster.m_Enable = false;
                continue;
            }
        }
        nn::util::Float3 center = component->m_ShadowCenter;
        m_CasterCount++;
        if (caster.m_Flag228) {
            m_Flag75CasterCount++;
        }
        // The light's view-projection and its inverse.
        float32x4x4_t viewProj = nn::util::neon::MatrixMultiply4x3(view._m, proj._m);
        f32 determinant;
        float32x4x4_t inverse = nn::util::neon::MatrixInverse4x4(&determinant, viewProj);
        // The eight corners of the light's volume in the world, their box and the six sides: the
        // caster's view volume (what the camera tests the caster against).
        nn::util::Vector3fType corners[8];
        for (s32 i = 0; i < 8; i++) {
            float32x4_t p = vmlaq_n_f32(inverse.val[3], inverse.val[0], VOLUME_CORNERS[i][0]);
            p = vmlaq_n_f32(p, inverse.val[1], VOLUME_CORNERS[i][1]);
            p = vmlaq_n_f32(p, inverse.val[2], VOLUME_CORNERS[i][2]);
            f32 invW = 1.0f / vgetq_lane_f32(p, 3);
            corners[i]._v = nn::util::neon::VectorSet(vgetq_lane_f32(p, 0) * invW, vgetq_lane_f32(p, 1) * invW,
                                                        vgetq_lane_f32(p, 2) * invW, 0.0f);
        }
        nn::g3d::Aabb box;
        box.min._v = vdupq_n_f32(FLT_MAX);
        box.max._v = vdupq_n_f32(-FLT_MAX);
        box.min._v = vsetq_lane_f32(0.0f, box.min._v, 3);
        box.max._v = vsetq_lane_f32(0.0f, box.max._v, 3);
        for (s32 i = 0; i < 8; i++) {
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
            nn::util::MatrixRowMajor4x3f world;
            world._m = nn::util::neon::MatrixMultiply4x3(
                nn::util::neon::MatrixMultiply4x4(VOLUME_MESH_TO_CLIP, projectionInverse), viewInverse);
            nn::util::MatrixRowMajor4x3f worldInverse;
            worldInverse._m = nn::util::neon::MatrixInverse4x3(&worldDeterminant, world._m);
            m_SlotConstants[caster.m_Slot]->update(world, worldInverse);
        }

        ShadowReceiver* receiver = renderer->find<ShadowReceiver>("ShadowReceiver");

        // The channel's darkness is the sun shadow's unless it has its own; the percentage the
        // sun shadow turns into occlusion is the receiver's scaled by the channel's.
        if (!m_Channels[caster.m_Channel].m_UsesDarkness) {
            m_Channels[caster.m_Channel].m_Darkness = receiver->m_SunShadowDarkness;
        }
        m_SunShadowToOcclusion = static_cast<s32>(m_Channels[caster.m_Channel].m_SunShadowToOcclusion *
                                                  static_cast<f32>(receiver->m_SunShadowToOcclusion));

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
            ReceiveConstants* constants = static_cast<ReceiveConstants*>(buffer.m_Buffers[buffer.m_Current].m_Buffer.Map());
            nn::util::MatrixStore(&constants->m_ViewProj, viewProjMatrix);
            nn::util::MatrixStore(&constants->m_InverseViewProj, inverseMatrix);
            m_Channels[caster.m_Channel].m_DarknessMinRate =
                std::max(std::min(m_Channels[caster.m_Channel].m_DarknessMaxRate - 0.001f,
                                  m_Channels[caster.m_Channel].m_DarknessMinRate),
                         0.0f);
            f32 lightKept = 1.0f - static_cast<f32>(m_Channels[caster.m_Channel].m_Darkness) * 0.01f;
            f32 darknessMinRate = m_Channels[caster.m_Channel].m_DarknessMinRate;
            f32 darknessMaxRate = m_Channels[caster.m_Channel].m_DarknessMaxRate;
            f32 darknessFade = m_Channels[caster.m_Channel].m_EnableDarknessFade ? 1.0f : 0.0f;
            constants->m_LightKept = lightKept;
            constants->m_DarknessMinRate = darknessMinRate;
            constants->m_DarknessMaxRate = darknessMaxRate;
            constants->m_DarknessFade = darknessFade;
            f32 blurMinRate = m_Channels[caster.m_Channel].m_BlurMinRate;
            f32 blurMaxRate = m_Channels[caster.m_Channel].m_BlurMaxRate;
            f32 blurFade = m_Channels[caster.m_Channel].m_EnableBlurFade ? 1.0f : 0.0f;
            f32 toOcclusion =
                std::min(std::max(static_cast<f32>(m_SunShadowToOcclusion) * 0.01f, 0.0f), 1.0f);
            std::memcpy(constants->m_LightDir, &lightDir, sizeof(f32) * 3);
            constants->m_LightDir[3] = 0.0f;
            constants->m_BlurMinRate = blurMinRate;
            constants->m_BlurMaxRate = blurMaxRate;
            constants->m_BlurFade = blurFade;
            constants->m_ToOcclusion = toOcclusion;
            f32 map0 = m_Channels[caster.m_Channel].m_ShaderValue0;
            f32 map1 = m_Channels[caster.m_Channel].m_ShadowMappingNear;
            f32 map2 = m_Channels[caster.m_Channel].m_ShaderValue8;
            f32 map3 = m_Channels[caster.m_Channel].m_DarknessMappingMin;
            constants->m_Mapping[0] = map0;
            constants->m_Mapping[1] = map1;
            constants->m_Mapping[2] = map2;
            constants->m_Mapping[3] = map3;
            buffer.unmap();
        }
        // The casters' draw into the map: the view-projection, the channel's first three mapping
        // values, the light direction and the shadow camera's eye.
        {
            UniformBuffer& buffer = m_CasterConstants[caster.m_Index];
            buffer.m_Current ^= 1;
            CasterConstants* constants = static_cast<CasterConstants*>(buffer.m_Buffers[buffer.m_Current].m_Buffer.Map());
            nn::util::MatrixStore(&constants->m_ViewProj, viewProjMatrix);
            std::memcpy(constants->m_LightDir, &lightDir, sizeof(f32) * 3);
            constants->m_LightDir[3] = 0.0f;
            f32 map0 = m_Channels[caster.m_Channel].m_ShaderValue0;
            f32 map1 = m_Channels[caster.m_Channel].m_ShadowMappingNear;
            f32 map2 = m_Channels[caster.m_Channel].m_ShaderValue8;
            constants->m_Mapping[0] = map0;
            constants->m_Mapping[1] = map1;
            constants->m_Mapping[2] = map2;
            constants->m_Mapping[3] = 0.0f;
            constants->m_Center = center;
            buffer.unmap();
        }

        // The map size: a field caster by its volume's area, the others the 256 map when a skinned
        // shape casts, else by the two NPC switches.
        s32 sizeIndex;
        if (caster.m_Kind == 2) {
            PeraShadowComponent* comp = FindComponent<PeraShadowComponent>(caster.m_Model);
            f32 area = comp->m_ShadowWidth * comp->m_ShadowHeight;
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
        s32 texSize = TEXTURE_SIZES[sizeIndex];
        PeraShadowComponent* blurComp = FindComponent<PeraShadowComponent>(caster.m_Model);
        f32 blurScale = static_cast<f32>(texSize) * (1.0f / 128.0f) *
                        std::sqrt(12.25f / (blurComp->m_ShadowWidth * blurComp->m_ShadowHeight));
        UniformBuffer& scaleBuffer = m_BlurScaleConstants[caster.m_Index];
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

// Draws the elements with the no-sun-shadow flag into the depth buffer's stencil (inlined into
// _drawCore).
void PeraObjShadow::_createDisableSunShadowMask(CommandBuffer& buffer, bool afterReflection) {
    // 0x71009e97e4
    s32 picked = m_CasterScene->m_ElementManager->pickup(
        element::MakeFilter([afterReflection](const element::Element* elem) {
            if (afterReflection) {
                if (elem->m_CollectType != 0x100) {
                    return false;
                }
            } else if (elem->m_CollectType != 1) {
                return false;
            }
            return (elem->m_Flags & ELEMENT_FLAG_NO_SUN_SHADOW) != 0;
        }),
        0);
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
        buffer.current().SetDepthStencilState(&m_ReceiverDs);
        buffer.current().SetBlendState(&m_Blend);
        m_Manager->m_Renderer->clearDrawCache();
        m_CasterScene->m_ElementManager->drawPicked(buffer, 5, 1);
    }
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
            _createDisableSunShadowMask(buffer, afterReflection);
        }
        nn::gfx::GpuAddress camAddr;
        static_cast<Camera*>(m_Camera)->m_Uniform.getGpuAddress(&camAddr);
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, camAddr, 0x1f0);
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, camAddr, 0x1f0);
        buffer.current().SetRasterizerState(&m_Rasterizer);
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
    // state of the volume cube (built in _initializeDepthStencilState).
    const nn::gfx::DepthStencilState* receiveDs = &m_ReceiveDs[afterReflection ? 1 : 0];
    const nn::gfx::DepthStencilState* lastReceiveDs = &m_LastReceiveDs[afterReflection ? 1 : 0];
    const nn::gfx::DepthStencilState* volumeMaskDs = &m_VolumeMaskDs[afterReflection ? 1 : 0];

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
        std::function<bool(const element::Element*)> filter =
            element::MakeFilter([it](const element::Element* elem) {
                return std::string(elem->m_Name) == it->first;
            });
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

            buffer.current().SetVertexState(&m_Mesh->m_Layout.m_State);
            nn::gfx::GpuAddress meshVtxAddr;
            m_Mesh->m_VertexBuffer.GetGpuAddress(&meshVtxAddr);
            buffer.current().SetVertexBuffer(0, meshVtxAddr, 0x10, 0);

            UniformBuffer* slotConst = &m_SlotConstants[caster.m_Slot]->m_Buffer;
            nn::gfx::GpuAddress slotAddr;
            slotConst->getGpuAddress(&slotAddr);
            buffer.current().SetConstantBuffer(7, nn::gfx::ShaderStage_Vertex, slotAddr, slotConst->m_Size);
            buffer.current().SetConstantBuffer(7, nn::gfx::ShaderStage_Pixel, slotAddr, slotConst->m_Size);

            nn::gfx::GpuAddress meshIdxAddr;
            m_Mesh->m_IndexBuffer.GetGpuAddress(&meshIdxAddr);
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
                    useBlurTarget ? m_BorderLinearSampler : m_BorderPointSampler;
                // The value the map is cleared to around the blur (1, lit), captured by the clears.
                f32 lit = 1.0f;

                util::DrawFullScreen(
                    buffer, group.m_Frame->m_Colors[0].get(), group.m_TexA.m_Texture.get(), blurSampler,
                    [this, lit](CommandBuffer& buf, nn::gfx::ColorTargetView* view) {
                        buf.current().ClearColor(view, lit, lit, lit, lit, nullptr);
                        std::shared_ptr<Shader>& owShader =
                            *reinterpret_cast<std::shared_ptr<Shader>*>(reinterpret_cast<u8*>(this) + 0x88e8);
                        // Shader::load with the program read before the command buffer.
                        owShader->m_Program->Load(&buf.current());
                        buf.current().SetDepthStencilState(&m_ClearDs);
                    });

                nn::gfx::GpuAddress blurScaleAddr;
                m_BlurScaleConstants[casterIdx].getGpuAddress(&blurScaleAddr);
                buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, blurScaleAddr,
                                                   m_BlurScaleConstants[casterIdx].m_Size);

                util::DrawFullScreen(
                    buffer, group.m_TexA.m_Texture.get(), group.m_TexB.m_Texture.get(), blurSampler,
                    [this, sizeIdx, lit](CommandBuffer& buf, nn::gfx::ColorTargetView* view) {
                        f32 value = lit;
                        buf.current().ClearColor(view, value, value, value, value, nullptr);
                        (&m_Levels[0].m_Gaussian)[sizeIdx * (sizeof(SizeGroup) / sizeof(std::unique_ptr<GaussianFilter>))]
                            ->loadProgram(buf, 4, 0, false, false, false);
                        GaussianFilter* filter =
                            reinterpret_cast<SizeGroup*>(reinterpret_cast<u8*>(this) + 0x880)[sizeIdx].m_Blur.get();
                        {
                            s32 current = buf.m_Current;
                            const nn::gfx::GpuAddress& address = filter->m_ParamBuffer.gpuAddress();
                            buf.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address,
                                                                     filter->m_ParamBuffer.m_Size);
                        }
                        {
                            s32 current = buf.m_Current;
                            const nn::gfx::GpuAddress& address = filter->m_ParamBuffer.gpuAddress();
                            buf.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, address,
                                                                     filter->m_ParamBuffer.m_Size);
                        }
                    });

                util::DrawFullScreen(
                    buffer, group.m_TexB.m_Texture.get(), group.m_TexA.m_Texture.get(), blurSampler,
                    [this, sizeIdx](CommandBuffer& buf, nn::gfx::ColorTargetView*) {
                        auto& groupPtr =
                            (&m_Levels[0].m_Gaussian)[sizeIdx * (sizeof(SizeGroup) / sizeof(std::unique_ptr<GaussianFilter>))];
                        // Main picks the program before it loads the filter for the buffer.
                        groupPtr->loadProgram(buf, 4, 1, false, false, false);
                        GaussianFilter* filter =
                            reinterpret_cast<SizeGroup*>(reinterpret_cast<u8*>(this) + 0x880)[sizeIdx].m_Blur.get();
                        {
                            s32 current = buf.m_Current;
                            const nn::gfx::GpuAddress& address = filter->m_LateParamBuffer.gpuAddress();
                            buf.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address,
                                                                     filter->m_LateParamBuffer.m_Size);
                        }
                        {
                            s32 current = buf.m_Current;
                            const nn::gfx::GpuAddress& address = filter->m_LateParamBuffer.gpuAddress();
                            buf.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, address,
                                                                     filter->m_LateParamBuffer.m_Size);
                        }
                    });

                util::DrawFullScreen(
                    buffer, group.m_TexA.m_Texture.get(), group.m_Frame->m_Colors[0].get(), blurSampler,
                    [this, lit](CommandBuffer& buf, nn::gfx::ColorTargetView* view) {
                        // The captured value read before the command buffer's element address.
                        f32 value = lit;
                        buf.current().ClearColor(view, value, value, value, value, nullptr);
                        std::shared_ptr<Shader>& owShader =
                            *reinterpret_cast<std::shared_ptr<Shader>*>(reinterpret_cast<u8*>(this) + 0x88e8);
                        // Shader::load with the program read before the command buffer.
                        owShader->m_Program->Load(&buf.current());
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
                    ? m_BorderPointSampler
                    : m_BorderLinearSampler;
            buffer.current().SetTextureAndSampler(3, nn::gfx::ShaderStage_Pixel, shadowMapSlot, mapSampler.m_Slot);

            drawnCount++;
            buffer.current().SetDepthStencilState(drawnCount == activeCount ? lastReceiveDs : receiveDs);
            buffer.current().SetRasterizerState(&m_Rasterizer);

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
            buffer.current().SetBlendState(&m_MaskBlend);
            buffer.current().SetRenderTargets(1, &outColor, outDepth);
            m_Manager->setScreenViewport(buffer);
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        }
    }
}

// 0x71009e8dec (the identity fill; its lambda is $_2)
Volume::Volume(Manager& manager) {
    // Made before the buffer is initialized, as in main (its slot is written first).
    std::function<void(Data*)> setup = MakeFunction<void(Data*)>([](Data* data) {
        nn::util::MatrixStore(&data->m_World, nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        nn::util::MatrixStore(&data->m_Inverse, nn::util::MatrixRowMajor4x3f::ConstantIdentity);
    });
    m_Buffer.initialize(manager.m_BufferMemory, sizeof(Data));
    m_Buffer.fill<Data>(setup);
}

// 0x71009e8f30 (the lambda is $_3)
void Volume::update(const nn::util::MatrixRowMajor4x3f& world, const nn::util::MatrixRowMajor4x3f& inverse) {
    std::function<void(Data*)> setup = MakeFunction<void(Data*)>([world, inverse](Data* data) {
        nn::util::MatrixStore(&data->m_World, world);
        nn::util::MatrixStore(&data->m_Inverse, inverse);
    });
    setup(m_Buffer.map<Data>());
    m_Buffer.unmap();
}

// FAKE: the depth-stencil states reached by byte offset: with their members' names GVN shares the addresses the
// member constructors formed (kept in the frame over the whole constructor); main forms each again at its call.
static inline nn::gfx::DepthStencilState* GetState(PeraObjShadow* object, size_t offset, s32 index) {
    return reinterpret_cast<nn::gfx::DepthStencilState*>(reinterpret_cast<uintptr_t>(object) +
                                                           (offset + index * sizeof(nn::gfx::DepthStencilState)));
}

// FAKE: the same for the finalizer, with `index` (0 or 1, so the masked term is 0) in the address: main forms it after
// the first state is built, a plain address is moved out of the loop over the pairs.
static inline Finalizer* GetFinalizer(PeraObjShadow* object, size_t offset, s32 index) {
    return reinterpret_cast<Finalizer*>(reinterpret_cast<uintptr_t>(object) + (offset + (index & 2)));
}

// The states are built by the constructor in main (inlined there).
// Eight depth-stencil states over the stencil buffer's bits. Six come in pairs, for the passes
// before and after the reflection (the second of each pair also takes the bit 8): m_VolumeMaskDs
// marks the shadow volume's cube, m_ReceiveDs and m_LastReceiveDs are the two receive draws;
// m_ReceiverDs and m_ClearDs are the unpaired ones.
void PeraObjShadow::_initializeDepthStencilState() {
    static const u8 AFTER_REFLECTION_BIT[2] = {0, 8};
    for (s32 i = 0; i < 2; i++) {
        u8 receiverBit = 2;
        u8 shadowBit = 1;
        u8 maskBit = 0x40;
        u8 reflectionBit = AFTER_REFLECTION_BIT[i];
        // 0x71009ea424 (the volume's cube: written where it is in front of the depth)
        *GetFinalizer(this, offsetof(PeraObjShadow, m_Finalizer), i) += util::InitializeDepthStencilState(
            GetState(this, offsetof(PeraObjShadow, m_VolumeMaskDs), i),
            [receiverBit, shadowBit, maskBit, reflectionBit](nn::gfx::DepthStencilStateInfo& info) {
                u8 stencilRef = shadowBit | reflectionBit;
                info.SetDepthTestEnabled(true);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetStencilReadMask(receiverBit | maskBit | reflectionBit);
                info.SetStencilWriteMask(shadowBit);
                nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
                front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
                front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                front.SetStencilRef(stencilRef);
                nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
                back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
                back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                back.SetStencilRef(stencilRef);
            });
        // 0x71009ea564
        *GetFinalizer(this, offsetof(PeraObjShadow, m_Finalizer), i) += util::InitializeDepthStencilState(
            GetState(this, offsetof(PeraObjShadow, m_ReceiveDs), i),
            [shadowBit, reflectionBit](nn::gfx::DepthStencilStateInfo& info) {
                info.SetDepthTestEnabled(false);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetStencilReadMask(shadowBit);
                info.SetStencilWriteMask(shadowBit);
                nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
                front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
                front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
                front.SetStencilRef(shadowBit | reflectionBit);
                nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
                back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                back.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
                back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
                back.SetStencilRef(shadowBit | reflectionBit);
            });
        // 0x71009ea6b0
        *GetFinalizer(this, offsetof(PeraObjShadow, m_Finalizer), i) += util::InitializeDepthStencilState(
            GetState(this, offsetof(PeraObjShadow, m_LastReceiveDs), i),
            [shadowBit, receiverBit, reflectionBit](nn::gfx::DepthStencilStateInfo& info) {
                info.SetDepthTestEnabled(false);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetStencilReadMask(shadowBit);
                info.SetStencilWriteMask(shadowBit | receiverBit);
                nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
                front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
                front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
                front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
                front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                front.SetStencilRef(shadowBit | reflectionBit);
                nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
                back.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
                back.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
                back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
                back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                back.SetStencilRef(shadowBit | reflectionBit);
            });
    }
    // 0x71009ea7ec
    u8 receiverBit = 2;
    *GetFinalizer(this, offsetof(PeraObjShadow, m_Finalizer), 0) += util::InitializeDepthStencilState(
        GetState(this, offsetof(PeraObjShadow, m_ReceiverDs), 0),
        [receiverBit](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilReadMask(receiverBit);
            info.SetStencilWriteMask(receiverBit);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(receiverBit);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            back.SetStencilRef(receiverBit);
        });
    // 0x71009ea8fc
    *GetFinalizer(this, offsetof(PeraObjShadow, m_Finalizer), 0) += util::InitializeDepthStencilState(
        GetState(this, offsetof(PeraObjShadow, m_ClearDs), 0),
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(false);
        });
}

// 0x71009e806c
void PeraObjShadow::prepareDraw() {
    m_ElementManager->m_ElementCount = 0;
    std::vector<ModelObj*> models;
    models.reserve(1);
    Renderer* renderer = m_Manager->m_Renderer;
    renderer->m_Views[11] = m_Camera->m_RenderView;
    for (std::map<std::string, Caster>::iterator it = m_Casters.begin(); it != m_Casters.end(); ++it) {
        Caster& caster = it->second;
        if (!caster.m_Enable) {
            continue;
        }
        m_Manager->m_Renderer->m_Views[21] = caster.m_View;
        models.clear();
        models.emplace_back(caster.m_Model);
        util::Collect(models, m_ElementManager.get(), static_cast<CollectType>(0x15), false);
    }
}

// 0x71009e82a4
// Stays U: main computes the command buffer's address after the texture slot is read (4 bytes
// shorter); the same two calls in DecalRendererOnShadow::drawShadow do not match either.
void PeraObjShadow::drawPost(CommandBuffer& buffer) {
    {
        s32 current = buffer.m_Current;
        auto slot = m_ShadowTexture->getSlot();
        const auto& sampler = m_ShadowSampler.m_Slot;
        buffer.m_Buffers[current].SetTextureAndSampler(11, nn::gfx::ShaderStage_Pixel, slot, sampler);
    }
    {
        s32 current = buffer.m_Current;
        auto slot = m_ShadowTexture->getSlot();
        buffer.m_Buffers[current].SetTextureAndSampler(11, nn::gfx::ShaderStage_Compute, slot, m_ShadowSampler.m_Slot);
    }
}

// 0x71009e8374
// Stays U (2528 bytes): x27 and x28 exchanged in the channel loop.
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
        // Two copies of the call (merged again before the link): the reading test keeps the body ahead of
        // the join, the order main's registers come from.
        if (!archive.m_IsReading) {
            if (channel.m_UsesDarkness) {
                archive.exchange(("peraShadowDarkness" + suffix).c_str(), &channel.m_Darkness, channel.m_Darkness);
            }
        } else {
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
        // FAKE: keeps the reading arm's call apart from the writing arm's (main does not join them).
        FAKE_BARRIER();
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

namespace gfx {
namespace {

// FAKE: main keeps these resets out of line for the constructor and destructor (0x71009e1e9c,
// 0x71009e3b30), which are not matched yet; libc++ marks reset exclude_from_explicit_instantiation,
// so a used member pointer emits them instead. Drop once the constructor and destructor call them.
__attribute__((used)) void (std::unique_ptr<PeraObjShadow::Mesh>::*const s_KeepMeshReset)(
    PeraObjShadow::Mesh*) noexcept = &std::unique_ptr<PeraObjShadow::Mesh>::reset;  // 0x71009e4240
__attribute__((used)) void (std::unique_ptr<FrameBuffer>::*const s_KeepFrameBufferReset)(
    FrameBuffer*) noexcept = &std::unique_ptr<FrameBuffer>::reset;  // 0x71009e9134

}  // namespace
}  // namespace gfx
