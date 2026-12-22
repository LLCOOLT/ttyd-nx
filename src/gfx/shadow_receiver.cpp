// gfx::ShadowReceiver.

#include "gfx/shadow_receiver.h"
#include "fake.h"

#include <algorithm>
#include <cstring>

#include "gfx/camera.h"
#include "gfx/depth_shadow_obj.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/ssao_obj.h"
#include "gfx/texture.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

// Element::FILTER_FLAG_NO_SUN_SHADOW in the whole flag word (the sun shadow masks' filters test
// the word, which the back end narrows to a byte load and a shift).
static const u32 ELEMENT_FLAG_NO_SUN_SHADOW = static_cast<u32>(element::Element::FILTER_FLAG_NO_SUN_SHADOW) << 8;

static_assert(offsetof(ShadowReceiver, m_Shaders) == 0x640, "");
static_assert(offsetof(ShadowReceiver, m_Constants) == 0x8658, "");
static_assert(offsetof(ShadowReceiver, m_AllRef80States) == 0x87f8, "");
static_assert(offsetof(ShadowReceiver, m_MaskBlend) == 0x8a48, "");
static_assert(sizeof(ShadowReceiver::Constants) == 0x3c, "");

// 0x7100961068
ShadowReceiver::ShadowReceiver(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    m_HasLocalLights = false;
    m_UsesPointLight[0] = false;
    m_UsesPointLight[1] = false;
    m_UsesSpotLight[0] = false;
    m_UsesDisableSunShadowMask = true;
    m_UsesSpotLight[1] = false;
    m_IsAfterReflection = false;
    m_SunShadowDarkness = 0;
    m_PointLightShadowDarkness = 0;
    m_OmniShadowBias = 0.25f;
    m_SunShadowToOcclusion = 0;
    m_ReversesPeraCharaNormalOffset = false;
    m_ReceivesSunDynamicOnBase = true;
    m_ScalesNormalOffset = false;
    m_NormalOffsetScale[0] = 0.2f;
    m_NormalOffsetScale[1] = 0.2f;
    m_NormalOffsetBias = 0.2f;
    for (s32 i = 0; i < SHADER_COUNT; i++) {
        m_Shaders[i] = std::make_shared<Shader>("receive_shadow", "receive_shadows");
        // One option per bit of the variation index (written out: with the options in a loop the
        // last bit keeps its `& 1`, main's range analysis drops it).
        m_Shaders[i]->addOption("calc_sun_static", i & 1);
        m_Shaders[i]->addOption("calc_sun_dynamic", (i >> 1) & 1);
        m_Shaders[i]->addOption("calc_pointLight0", (i >> 2) & 1);
        m_Shaders[i]->addOption("calc_pointLight1", (i >> 3) & 1);
        m_Shaders[i]->addOption("calc_spotLight0", (i >> 4) & 1);
        m_Shaders[i]->addOption("calc_spotLight1", (i >> 5) & 1);
        m_Shaders[i]->addOption("omni_use_vsm", (i >> 6) & 1);
        m_Shaders[i]->addOption("use_normal_offset", (i >> 7) & 1);
        m_Shaders[i]->addOption("reverse_pera_chara_normal_offset", (i >> 8) & 1);
        m_Shaders[i]->addOption("change_normal_offset", (i >> 9) & 1);
        m_Shaders[i]->addOption("disable_ssao", (i >> 10) & 1);
        m_Shaders[i]->selectProgram();
    }
    m_PassShader = std::make_shared<Shader>("filter", "pass");
    m_PassShader->selectProgram();
    m_ColorTarget = m_Manager->findColorBuffer("full_r8g8b8a8");
    m_Constants.initialize(m_Manager->m_BufferMemory, sizeof(Constants));
    m_Constants.clear<Constants>();
    m_Finalizer += &m_Constants;
    // Spare lambda for main's $_0 (numbers m_LinearSampler..m_MaskWriteState as $_1..$_14).
    []() {}();
    // 0x7100963ebc
    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); },
        &m_Finalizer);
    // 0x7100963f90
    m_PointSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint); },
        &m_Finalizer);

    // Each pair twice: for the base pass, and with stencil bit 3 in the masks for the second.
    for (s32 i = 0; i < 2; i++) {
        u8 bit = i == 0 ? 0 : 8;
        u8 all = 0xa1;
        u8 one = 1;
        // 0x710096408c
        util::InitializeDepthStencilState(&m_AllRef80States[i], [all, bit, one](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(all | bit);
            info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditFrontStencilStateInfo().SetStencilRef(bit | 0x80);
            info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditBackStencilStateInfo().SetStencilRef(bit | 0x80);
            info.SetStencilWriteMask(one);
            info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
        }, &m_Finalizer);
        // 0x71009641e4
        util::InitializeDepthStencilState(&m_AllRef20States[i], [all, bit, one](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(all | bit);
            info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditFrontStencilStateInfo().SetStencilRef(bit | 0x20);
            info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditBackStencilStateInfo().SetStencilRef(bit | 0x20);
            info.SetStencilWriteMask(one);
            info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
        }, &m_Finalizer);
        // 0x710096433c
        util::InitializeDepthStencilState(&m_AllRef00States[i], [all, bit, one](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(all | bit);
            info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditFrontStencilStateInfo().SetStencilRef(bit);
            info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditBackStencilStateInfo().SetStencilRef(bit);
            info.SetStencilWriteMask(one);
            info.EditFrontStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
        }, &m_Finalizer);
        // 0x7100964480
        util::InitializeDepthStencilState(&m_SecondBitStates[i], [bit](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(bit != 0);
            info.SetStencilReadMask(bit);
            info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditFrontStencilStateInfo().SetStencilRef(bit);
        }, &m_Finalizer);
        u8 lit = 0x41;
        // 0x71009645a0
        util::InitializeDepthStencilState(&m_LitStates[i], [lit, bit](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(lit | bit);
            info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditFrontStencilStateInfo().SetStencilRef(bit | 0x40);
        }, &m_Finalizer);
        u8 base = 0x01;
        // 0x71009646c8
        util::InitializeDepthStencilState(&m_BaseStates[i], [base, bit, one](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(base | bit);
            info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditFrontStencilStateInfo().SetStencilRef(bit);
            info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditBackStencilStateInfo().SetStencilRef(bit);
            info.SetStencilWriteMask(one);
            info.EditFrontStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
        }, &m_Finalizer);
        u8 high = 0x81;
        // 0x7100964818
        util::InitializeDepthStencilState(&m_HighRef80States[i], [high, bit, one](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(high | bit);
            info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditFrontStencilStateInfo().SetStencilRef(bit | 0x80);
            info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditBackStencilStateInfo().SetStencilRef(bit | 0x80);
            info.SetStencilWriteMask(one);
            info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
        }, &m_Finalizer);
        // 0x7100964970
        util::InitializeDepthStencilState(&m_HighRef00States[i], [high, bit, one](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(high | bit);
            info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditFrontStencilStateInfo().SetStencilRef(bit);
            info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditBackStencilStateInfo().SetStencilRef(bit);
            info.SetStencilWriteMask(one);
            info.EditFrontStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
        }, &m_Finalizer);
        u8 mid = 0x21;
        // 0x7100964ac0
        util::InitializeDepthStencilState(&m_MidRef00States[i], [mid, bit, one](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(mid | bit);
            info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditFrontStencilStateInfo().SetStencilRef(bit);
            info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditBackStencilStateInfo().SetStencilRef(bit);
            info.SetStencilWriteMask(one);
            info.EditFrontStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
        }, &m_Finalizer);
        // 0x7100964c10
        util::InitializeDepthStencilState(&m_MidRef20States[i], [mid, bit, one](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(mid | bit);
            info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditFrontStencilStateInfo().SetStencilRef(bit | 0x20);
            info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.EditBackStencilStateInfo().SetStencilRef(bit | 0x20);
            info.SetStencilWriteMask(one);
            info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditFrontStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            info.EditBackStencilStateInfo().SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
        }, &m_Finalizer);
    }
    // 0x7100964d3c
    util::InitializeDepthStencilState(&m_MaskTestState, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(8);
        info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
        info.EditFrontStencilStateInfo().SetStencilRef(8);
    }, &m_Finalizer);
    // 0x7100964e24
    util::InitializeDepthStencilState(&m_MaskWriteState, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(1);
        info.SetStencilWriteMask(1);
        nn::gfx::StencilStateInfo* faces[] = {&info.EditFrontStencilStateInfo(), &info.EditBackStencilStateInfo()};
        for (nn::gfx::StencilStateInfo* face : faces) {
            face->SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            face->SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            face->SetStencilRef(1);
        }
    }, &m_Finalizer);
    util::InitializeBlendState(&m_MaskBlend, 5, 1, 0xf, false, &m_Finalizer);
    m_HasLocalLights = true;
    m_SunShadowDarkness = 40;
    m_PointLightShadowDarkness = 100;
    m_SunShadowToOcclusion = 0;
}

// 0x71009620c8 (the deleting destructor is 0x710096239c)
ShadowReceiver::~ShadowReceiver() {
    m_Finalizer.finalize();
}

// 0x71009623e0
// The camera's view is read before the frame's flags are reset (main loads m_Camera in the first block,
// so the load did not sink to the loop). Each group's light count is taken once (a count-down loop) and
// the slot is read at each test. The point test comes before the spot one and slot 0 before slot 1:
// main's tests run 2 then 1 and 1 then 0, the order switch lowering gives when the first body follows.
// The constants are stored as vectors (q stores built from halves), and a failed map skips only them:
// the renderer's copies are written either way, so the two 1.0 constants are not shared across calls.
void ShadowReceiver::calc() {
    s32 width = g_Manager->m_Width;
    s32 height = g_Manager->m_Height;
    if (width != m_Width || height != m_Height) {
        m_Width = width;
        m_Height = height;
    }
    const nn::g3d::ViewVolume& view = m_Camera->m_RenderView;
    m_Constants.m_Current ^= 1;
    m_IsAfterReflection = false;
    m_UsesPointLight[0] = false;
    m_UsesPointLight[1] = false;
    m_UsesSpotLight[0] = false;
    m_UsesSpotLight[1] = false;

    // The visible point light of each slot (the last one found).
    nn::util::Vector3fType pointLight0 = {};
    nn::util::Vector3fType pointLight1 = {};
    for (const std::shared_ptr<LightGroup>& groupPtr : m_Manager->m_Renderer->m_LightGroups) {
        LightGroup* group = groupPtr.get();
        if (!group->m_IsEnabled) {
            continue;
        }
        size_t count = group->m_Lights.size();
        for (size_t i = 0; i < count; i++) {
            const std::shared_ptr<LightInfo>& light = group->m_Lights[i];
            if (!light->m_Visible || !(light->m_Intensity > 0.0f) || !(light->m_AnimIntensity > 0.0f) ||
                !(light->m_IntensitySubMul > 0.0f)) {
                continue;
            }
            // FIXME: m_BoneIndex is read as the light's shadow slot (0 or 1).
            if (light->m_Type == LightInfo::TYPE_POINT) {
                nn::g3d::Sphere sphere;
                sphere.center = light->m_Position;
                if (!light->m_RadiusScale) {
                    sphere.radius = light->m_OuterRadius;
                } else {
                    f32 limit = light->m_Type != LightInfo::TYPE_SPOT ? 200.0f : 1000.0f;
                    f32 radius = light->m_OuterRadius * light->m_RadiusScaleFactor;
                    if (radius <= 0.02f) {
                        radius = 0.02f;
                    }
                    sphere.radius = radius > limit ? limit : radius;
                }
                if (light->m_BoneIndex == 0) {
                    if (view.TestIntersection(sphere)) {
                        m_UsesPointLight[0] = true;
                        pointLight0 = light->m_Position;
                    }
                } else if (light->m_BoneIndex == 1) {
                    if (view.TestIntersection(sphere)) {
                        m_UsesPointLight[1] = true;
                        pointLight1 = light->m_Position;
                    }
                }
            } else if (light->m_Type == LightInfo::TYPE_SPOT) {
                if (light->m_BoneIndex == 0) {
                    m_UsesSpotLight[0] = true;
                } else if (light->m_BoneIndex == 1) {
                    m_UsesSpotLight[1] = true;
                }
            }
        }
    }

    Constants* constants = static_cast<Constants*>(m_Constants.m_Buffers[m_Constants.m_Current].m_Buffer.Map());
    // A failed map skips only the constants; the renderer's copies are still written.
    if (constants != nullptr) {
        nn::util::Vector4fType position;
        nn::util::VectorSet(&position, nn::util::VectorGetX(pointLight0), nn::util::VectorGetY(pointLight0),
                            nn::util::VectorGetZ(pointLight0), 1.0f);
        nn::util::VectorStore(&constants->m_PointLights[0], position);
        nn::util::VectorSet(&position, nn::util::VectorGetX(pointLight1), nn::util::VectorGetY(pointLight1),
                            nn::util::VectorGetZ(pointLight1), 1.0f);
        nn::util::VectorStore(&constants->m_PointLights[1], position);
        nn::util::Vector4fType darkness;
        nn::util::VectorSet(&darkness, std::min(std::max(1.0f - m_SunShadowDarkness * 0.01f, 0.0f), 1.0f),
                            std::min(std::max(1.0f - m_PointLightShadowDarkness * 0.01f, 0.0f), 1.0f),
                            m_NormalOffsetBias, std::min(std::max(m_SunShadowToOcclusion * 0.01f, 0.0f), 1.0f));
        nn::util::VectorStore(&constants->m_Darkness, darkness);
        // Main finds the SSAO object through g_Manager (m_Manager elsewhere) and divides before storing.
        if (SsaoObj* ssao = g_Manager->m_Renderer->find<SsaoObj>("SSAO")) {
            f32 x = 0.5f / ssao->m_Occlusion.m_Width;
            f32 y = 0.5f / ssao->m_Occlusion.m_Height;
            constants->m_OcclusionTexel.x = x;
            constants->m_OcclusionTexel.y = y;
        }
        constants->m_OmniShadowBias = m_OmniShadowBias;
        m_Constants.unmap();
    }

    Renderer* renderer = m_Manager->m_Renderer;
    renderer->m_NormalOffsetScale[0] = m_NormalOffsetScale[0];
    renderer->m_NormalOffsetScale[1] = m_NormalOffsetScale[1];
    renderer->m_SunShadowStrength = std::min(std::max(m_SunShadowDarkness * -0.01f + 1.0f, 0.0f), 1.0f);
}

// 0x71009627dc
void ShadowReceiver::draw(CommandBuffer& buffer) {
    drawEx(buffer, -1, false);
}

// 0x71009627e8
bool ShadowReceiver::drawMain(CommandBuffer& buffer, int taskIndex) {
    drawEx(buffer, taskIndex, false);
    return true;
}

// 0x7100962804
void ShadowReceiver::drawPost(CommandBuffer& buffer) {}

// 0x7100962808
void ShadowReceiver::prepareDraw() {}

// Inlined into drawEx.
bool ShadowReceiver::_writeDisableSunShadowMask(CommandBuffer& buffer, int taskIndex, bool afterReflection) const {
    // FIXME: element::Manager::pickup(List*, Filter) without its sort; main sorts nothing here.
    const element::Manager* manager = m_Scene->m_ElementManager.get();
    element::List list;
    s32 count;
    {
        // 0x7100964f48
        element::Filter filter = [afterReflection](const element::Element* e) {
            if (afterReflection) {
                if (e->m_CollectType != 0x100) {
                    return false;
                }
            } else if (e->m_CollectType != 1) {
                return false;
            }
            return (e->m_Flags & ELEMENT_FLAG_NO_SUN_SHADOW) != 0;
        };
        list.m_Manager = manager;
        list.m_DrawStep = manager->m_DrawStep;
        list.m_IsDrawn = false;
        for (s32 i = 0; i < manager->m_ElementCount; i++) {
            const element::Element* element = &manager->m_Elements[i];
            if (filter(element)) {
                list.add(element);
            }
        }
        count = list.m_Elements.size();
    }
    // FAKE: the annotation keeps this comparison before the branch, apart from the branch's own.
    bool drawn = __builtin_annotation(count > 0, "fake");
    if (count <= 0) {
        return drawn;
    }
    {
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
            frame->setDepthTarget(buffer);
        }
        m_Manager->setScreenViewport(buffer);
        nn::gfx::GpuAddress address;
        m_Camera->m_Uniform.getGpuAddress(&address);
        {
            auto& command = buffer.current();
            command.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
            command.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
        }
        buffer.current().SetDepthStencilState(&m_MaskWriteState);
        buffer.current().SetBlendState(&m_Blend);
        m_Manager->m_Renderer->clearDrawCache();
        list.draw(buffer, taskIndex, 5, 1);
    }
    return drawn;
}

namespace {

void DrawScreenTriangle(CommandBuffer& buffer) {
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

// The shader options of a pass over the depth shadows: 2 for the cascades' map (`usesMap`), 1 on the pass behind a
// reflection with a normal offset applied above `appliedType`.
inline s32 SunOptions(const Renderer* renderer, bool usesMap, bool afterReflection, s32 appliedType) {
    s32 index = 0;
    if (renderer->m_EnablesDepthShadow) {
        index = usesMap ? 2 : 0;
        if (afterReflection) {
            index |= renderer->m_AppliedType > appliedType;
        }
    }
    return index;
}

// `index` with the options of the local lights' shadows.
inline s32 LocalLightOptions(const ShadowReceiver& receiver, s32 index, bool localShadows, s32 omniMode) {
    if (receiver.m_HasLocalLights && localShadows) {
        if (receiver.m_UsesPointLight[0]) {
            index |= 4;
        }
        if (receiver.m_UsesPointLight[1]) {
            index |= 8;
        }
        if (receiver.m_UsesSpotLight[0]) {
            index |= 0x10;
        }
        if (receiver.m_UsesSpotLight[1]) {
            index |= 0x20;
        }
        if (omniMode == 2) {
            index |= 0x40;
        }
    }
    return index;
}

// The address of a uniform buffer's current copy, by value.
inline nn::gfx::GpuAddress GetGpuAddress(const UniformBuffer& uniform) {
    nn::gfx::GpuAddress address;
    uniform.getGpuAddress(&address);
    return address;
}

// Loads the shader of a pass with the options `index`, the normal offset's and, without occlusion, 0x400.
inline void LoadPass(const ShadowReceiver& receiver, CommandBuffer& buffer, s32 index, bool skipsSsao) {
    if (receiver.m_Manager->m_Renderer->m_UsesNormalOffset) {
        index |= 0x80;
    }
    if (receiver.m_ReversesPeraCharaNormalOffset) {
        index |= 0x100;
    }
    if (receiver.m_ScalesNormalOffset) {
        index |= 0x200;
    }
    if (skipsSsao) {
        index |= 0x400;
    }
    nn::g3d::ResShaderProgram* program = receiver.m_Shaders[index]->m_Program;
    program->Load(&buffer.current());
}

}  // namespace

// 0x710096280c
void ShadowReceiver::drawEx(CommandBuffer& buffer, s32 taskIndex, bool afterReflection) {
    Renderer* renderer = m_Manager->m_Renderer;
    bool localShadows = false;
    if (m_HasLocalLights && renderer->m_DynamicShadowEnable) {
        bool spot0 = m_UsesSpotLight[0];
        bool spot1 = m_UsesSpotLight[1];
        bool point1 = m_UsesPointLight[1];
        bool point0 = m_UsesPointLight[0];
        localShadows = spot0 | spot1 | point1 | point0;
    }
    s32 omniMode = renderer->m_StartupMode;
    bool hasDepthShadow = renderer->m_HasDepthShadow;
    bool receivesSunDynamic = m_ReceivesSunDynamicOnBase;
    bool sunDynamic = false;
    if (hasDepthShadow) {
        sunDynamic = receivesSunDynamic;
    }
    bool hasNonBase = renderer->m_HasDepthShadowNonBase;
    bool sunAny = (hasDepthShadow && receivesSunDynamic) || hasNonBase;
    bool hasSsao = renderer->m_HasSsao;
    bool sunShadows = sunAny || localShadows;
    bool ssaoCharaOnly = renderer->m_HasSsaoCharaOnly;
    bool noBaseSsao = !hasSsao || ssaoCharaOnly;
    bool drawsAny = sunShadows || hasSsao;
    bool onlySsao = hasSsao && !sunShadows;
    if (!afterReflection) {
        s32 current = buffer.m_Current;
        auto* cleared = m_ColorTarget->m_Targets.get();
        buffer.m_Buffers[current].ClearColor(cleared, 1.0f, 1.0f, 1.0f, 1.0f, nullptr);
    }
    bool maskDrawn = false;
    if (sunAny && m_UsesDisableSunShadowMask) {
        maskDrawn = _writeDisableSunShadowMask(buffer, taskIndex, afterReflection);
    }
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    const nn::gfx::ColorTargetView* target = m_ColorTarget->m_Targets.get();
    const nn::gfx::DepthStencilView* depthTarget;
    {
        std::shared_ptr<FrameBuffer> gbuffer = m_Manager->m_GBuffer;
        depthTarget = gbuffer->getDepthBuffer()->m_Targets.get();
    }
    buffer.current().SetRenderTargets(1, &target, depthTarget);
    m_Manager->setScreenViewport(buffer);
    if (afterReflection && (maskDrawn || !drawsAny)) {
        // Clears the shadow of the elements behind the reflection.
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().SetBlendState(&m_MaskBlend);
        buffer.current().SetDepthStencilState(&m_MaskTestState);
        LoadPass(*this, buffer, 0, true);
        DrawScreenTriangle(buffer);
    }
    {
        nn::gfx::GpuAddress address;
        m_Camera->m_Uniform.getGpuAddress(&address);
        auto& command = buffer.current();
        command.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
        command.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    }
    nn::gfx::DescriptorSlot depth = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthSlot();
    nn::gfx::DescriptorSlot normal = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorSlot(1);
    {
        s32 current = buffer.m_Current;
        const nn::gfx::DescriptorSlot& sampler = m_LinearSampler.m_Slot;
        buffer.m_Buffers[current].SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, depth, sampler);
    }
    buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, normal, m_LinearSampler.m_Slot);
    if (m_ReversesPeraCharaNormalOffset || m_ScalesNormalOffset) {
        nn::gfx::DescriptorSlot params = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorSlot(2);
        s32 current = buffer.m_Current;
        const nn::gfx::DescriptorSlot& sampler = m_PointSampler.m_Slot;
        buffer.m_Buffers[current].SetTextureAndSampler(2, nn::gfx::ShaderStage_Pixel, params, sampler);
    }
    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address = GetGpuAddress(m_Constants);
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, m_Constants.m_Size);
    }
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetRasterizerState(&m_Rasterizer);

    if (drawsAny) {
        if (onlySsao) {
            // Only the ambient occlusion.
            nn::g3d::ResShaderProgram* program = m_Shaders[0]->m_Program;
            program->Load(&buffer.current());
            if (ssaoCharaOnly && !afterReflection) {
                buffer.current().SetDepthStencilState(&m_LitStates[0]);
            } else {
                s32 current = buffer.m_Current;
                u64 pass = afterReflection;
                buffer.m_Buffers[current].SetDepthStencilState(&m_SecondBitStates[pass]);
            }
        } else {
            DepthShadowObj* dynamic = renderer->find<DepthShadowObj>("DynamicObjShadow");
            bool bindsDynamic = false;
            bool drawsCombined = false;
            if (dynamic != nullptr) {
                if (dynamic->isFullyDrawn() && !m_IsAfterReflection) {
                    drawsCombined = true;
                } else {
                    bindsDynamic = true;
                }
            }
            if (drawsCombined) {
                // The dynamic objects' shadow is in the cascades: one pass for the base.
                loadShader(buffer, renderer->m_EnablesDepthShadow, sunDynamic, false, -1, hasSsao);
                if (localShadows) {
                    buffer.current().SetDepthStencilState(&m_MidRef20States[afterReflection]);
                    DrawScreenTriangle(buffer);
                    loadShader(buffer, renderer->m_EnablesDepthShadow, sunDynamic, true, omniMode, hasSsao);
                    buffer.current().SetDepthStencilState(&m_MidRef00States[afterReflection]);
                } else {
                    buffer.current().SetDepthStencilState(&m_BaseStates[afterReflection]);
                }
            } else {
                if (localShadows || m_IsAfterReflection) {
                    // The base pass, with the local lights.
                    s32 index = SunOptions(renderer, sunDynamic, m_IsAfterReflection, 1);
                    index = LocalLightOptions(*this, index, localShadows, omniMode);
                    LoadPass(*this, buffer, index, noBaseSsao);
                    buffer.current().SetDepthStencilState(&m_AllRef80States[afterReflection]);
                    DrawScreenTriangle(buffer);
                    if (bindsDynamic) {
                        dynamic->m_Cascades[0]->bindMap(buffer, !dynamic->m_Cascades[0]->m_IsDone);
                        dynamic->m_Cascades[1]->bindMap(buffer, !dynamic->m_Cascades[1]->m_IsDone);
                    }
                    // FAKE: one more read makes afterReflection's range heavier, main's choice of registers from the entry on.
                    FAKE_USE_VOLATILE(afterReflection);
                    // The second pass, without the local lights.
                    LoadPass(*this, buffer, SunOptions(renderer, hasNonBase, m_IsAfterReflection, 0), !hasSsao);
                    buffer.current().SetDepthStencilState(&m_AllRef20States[afterReflection]);
                    DrawScreenTriangle(buffer);
                    // The second pass with the local lights.
                    index = SunOptions(renderer, hasNonBase, m_IsAfterReflection, 0);
                    index = LocalLightOptions(*this, index, localShadows, omniMode);
                    LoadPass(*this, buffer, index, !hasSsao);
                    buffer.current().SetDepthStencilState(&m_AllRef00States[afterReflection]);
                } else {
                    // The base pass and the second, the sun only.
                    LoadPass(*this, buffer, renderer->m_EnablesDepthShadow && sunDynamic ? 2 : 0, noBaseSsao);
                    buffer.current().SetDepthStencilState(&m_HighRef80States[afterReflection]);
                    DrawScreenTriangle(buffer);
                    if (bindsDynamic) {
                        dynamic->m_Cascades[0]->bindMap(buffer, !dynamic->m_Cascades[0]->m_IsDone);
                        dynamic->m_Cascades[1]->bindMap(buffer, !dynamic->m_Cascades[1]->m_IsDone);
                    }
                    LoadPass(*this, buffer, renderer->m_EnablesDepthShadow && hasNonBase ? 2 : 0, !hasSsao);
                    buffer.current().SetDepthStencilState(&m_HighRef00States[afterReflection]);
                }
            }
        }
        DrawScreenTriangle(buffer);
    }
    {
        s32 current = buffer.m_Current;
        nn::gfx::DescriptorSlot color = m_ColorTarget->getSlot();
        buffer.m_Buffers[current].SetTextureAndSampler(0xb, nn::gfx::ShaderStage_Pixel, color, m_LinearSampler.m_Slot);
    }
    {
        s32 current = buffer.m_Current;
        nn::gfx::DescriptorSlot color = m_ColorTarget->getSlot();
        buffer.m_Buffers[current].SetTextureAndSampler(0xb, nn::gfx::ShaderStage_Compute, color, m_LinearSampler.m_Slot);
    }
}

// 0x7100963984
// FAKE: noinline, main calls it out of line in drawEx.
__attribute__((noinline)) void ShadowReceiver::loadShader(CommandBuffer& buffer, bool sunStatic, bool sunDynamic,
                                                          bool localLights, s32 omniMode, bool usesSsao) {
    s32 index = sunStatic && sunDynamic ? 2 : 0;
    if (m_HasLocalLights && localLights) {
        if (m_UsesPointLight[0]) {
            index |= 4;
        }
        if (m_UsesPointLight[1]) {
            index |= 8;
        }
        if (m_UsesSpotLight[0]) {
            index |= 0x10;
        }
        if (m_UsesSpotLight[1]) {
            index |= 0x20;
        }
        if (omniMode == 2) {
            index |= 0x40;
        }
    }
    if (m_Manager->m_Renderer->m_UsesNormalOffset) {
        index |= 0x80;
    }
    if (m_ReversesPeraCharaNormalOffset) {
        index |= 0x100;
    }
    if (m_ScalesNormalOffset) {
        index |= 0x200;
    }
    if (!usesSsao) {
        index |= 0x400;
    }
    nn::g3d::ResShaderProgram* program = m_Shaders[index]->m_Program;
    program->Load(&buffer.current());
}

// 0x7100963a58
bool ShadowReceiver::onEvent(s32 event, const void* arg) {
    if (event == 10) {
        m_IsAfterReflection = true;
    }
    return event == 10;
}

// 0x7100963a78
void ShadowReceiver::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_ReversesPeraCharaNormalOffset = false;
        m_ReceivesSunDynamicOnBase = true;
        m_SunShadowDarkness = 40;
        m_PointLightShadowDarkness = 100;
        m_OmniShadowBias = 0.25f;
        m_SunShadowToOcclusion = 0;
    }
    archive.pushPrefix("receiveShadow");
    archive.exchange("reversePeraCharaNormalOffset", &m_ReversesPeraCharaNormalOffset,
                     m_ReversesPeraCharaNormalOffset);
    archive.exchange("receiveSunDynamicOnBase", &m_ReceivesSunDynamicOnBase, m_ReceivesSunDynamicOnBase);
    archive.exchange("sunShadowDarkness", &m_SunShadowDarkness, m_SunShadowDarkness);
    archive.exchange("pointLightShadowDarkness", &m_PointLightShadowDarkness, m_PointLightShadowDarkness);
    archive.exchange("omniShadowBias", &m_OmniShadowBias, m_OmniShadowBias);
    archive.exchange("sunShadowToOcclusion", &m_SunShadowToOcclusion, m_SunShadowToOcclusion);
    if (archive.m_IsReading) {
        bool normalOffset = true;
        archive.exchange("normalOffset", &normalOffset, true);
        m_Manager->m_Renderer->setUsesNormalOffset(normalOffset);
        s32 appliedType = 0;
        archive.exchange("appliedType", &appliedType, 0);
        m_Manager->m_Renderer->setAppliedType(appliedType);
        s32 silhouetteType = 0;
        archive.exchange("silhouetteType", &silhouetteType, 0);
        m_Manager->m_Renderer->setSilhouetteType(silhouetteType);
        nn::util::Vector4fType scale = {nn::util::neon::VectorSet(0.0f, 0.2f, 0.2f, 0.0f)};
        archive.exchange("normalOffsetScaleParams", &scale, {{0.0f, 0.2f, 0.2f, 0.0f}});
        m_ScalesNormalOffset = scale._v[0] == 1.0f;
        m_NormalOffsetScale[0] = scale._v[1];
        m_NormalOffsetScale[1] = scale._v[2];
        m_NormalOffsetBias = scale._v[3] + 0.2f;
    } else {
        bool normalOffset = m_Manager->m_Renderer->m_UsesNormalOffset;
        archive.exchange("normalOffset", &normalOffset, normalOffset);
        s32 appliedType = m_Manager->m_Renderer->m_AppliedType;
        archive.exchange("appliedType", &appliedType, appliedType);
        s32 silhouetteType = m_Manager->m_Renderer->m_SilhouetteType;
        archive.exchange("silhouetteType", &silhouetteType, silhouetteType);
        nn::util::Vector4fType scale = {nn::util::neon::VectorSet(m_ScalesNormalOffset ? 1.0f : 0.0f, m_NormalOffsetScale[0],
                                         m_NormalOffsetScale[1], m_NormalOffsetBias - 0.2f)};
        archive.exchange("normalOffsetScaleParams", &scale, scale);
    }
    archive.exchange("useDisableSunShadowMask", &m_UsesDisableSunShadowMask, m_UsesDisableSunShadowMask);
    archive.popPrefix();
}

}  // namespace gfx
