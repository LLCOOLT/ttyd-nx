// gfx::filters::Silhouette, and gfx::Shader which main places in the same unit.
//
// Lambda numbers: draw's element filters are $_0 and $_1, the constructor's state lambdas $_2-$_5,
// so draw comes before the constructor here.

#include <cmath>
#include <cstring>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/extra_materials.h"
#include "gfx/filters/silhouette_resolver.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "gfx/shader.h"
#include "gfx/util/state.h"
#include "nn/g3d/g3d_ResShader.h"
#include "nn/util/util_StringUtil.h"

namespace gfx {

// 0x7100367774
Shader::Shader(const char* archive, const char* name) {
    m_IsFresh = true;
    m_IgnoresMaterialOptions = false;
    nn::util::Strlcpy(m_ArchiveName, archive, sizeof(m_ArchiveName));
    nn::util::Strlcpy(m_ModelName, name, sizeof(m_ModelName));
    m_ShadingModel = nullptr;
    m_Program = nullptr;
    nn::g3d::ResShaderArchive* resArchive = g_Manager->m_ShaderArchives->find(m_ArchiveName);
    if (resArchive == nullptr) {
        return;
    }
    m_ShadingModel = static_cast<const nn::g3d::ResShaderArchive*>(resArchive)->FindShadingModel(m_ModelName);
    if (m_ShadingModel == nullptr) {
        return;
    }
    std::memset(m_Key, 0, m_ShadingModel->GetStaticKeyLength() * sizeof(s32));
    m_Options.reserve(16);
}

// 0x7100367d3c
Shader* Shader::addOption(const char* name, s32 value) {
    m_Options.emplace_back(name, value);
    return this;
}

// Writes the default choice of every static option, then the choices addOption recorded.
static void WriteKey(const Shader& shader, s32* key) {
    const nn::g3d::ResShadingModel* model = shader.m_ShadingModel;
    for (s32 i = 0; i < model->GetStaticOptionCount(); i++) {
        const nn::g3d::ResShaderOption* option = model->GetStaticOption(i);
        option->WriteStaticKey(key, option->GetDefaultIndex());
    }
    for (const Shader::Option& entry : shader.m_Options) {
        if (const nn::g3d::ResShaderOption* option = model->FindStaticOption(entry.first.c_str())) {
            option->WriteStaticKey(key, entry.second);
        }
    }
}

// 0x7100367fc8
bool Shader::selectProgram() {
    WriteKey(*this, m_Key);
    s32 index = m_ShadingModel->FindProgramIndex(m_Key);
    s32 picked = index;
    if (index < 0) {
        // The lookups are repeated without effect (an inlined debug report).
        for (const Option& entry : m_Options) {
            m_ShadingModel->FindStaticOption(entry.first.c_str());
        }
        s32 fallback = m_ShadingModel->GetDefaultProgramIndex();
        picked = fallback < 0 ? 0 : fallback;
    }
    m_Program = const_cast<nn::g3d::ResShadingModel*>(m_ShadingModel)->GetShaderProgram(picked);
    m_Program->Update(&g_Manager->m_Device);
    return index >= 0;
}

// 0x7100368210
bool Shader::hasProgram() const {
    s32 key[KEY_LENGTH_MAX];
    std::memset(key, 0, m_ShadingModel->GetStaticKeyLength() * sizeof(s32));
    WriteKey(*this, key);
    return m_ShadingModel->FindProgramIndex(key) >= 0;
}

namespace filters {

// 0x71003692dc
void Silhouette::draw(CommandBuffer& buffer) {
    if (m_Manager->m_Renderer->m_DisablePlayerSil) {
        return;
    }
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    if (DepthBuffer* depth = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthBuffer()) {
        buffer.current().ClearDepthStencil(depth->m_Targets.get(), 0.0f, 0, nn::gfx::DepthStencilClearMode_Stencil,
                                           nullptr);
    }
    m_Manager->setScreenViewport(buffer);

    if (m_HiddenMaskFlag != 0) {
        // 0x710036a5d4
        s32 picked = m_Scene->m_ElementManager->pickup(
            [this](const element::Element* e) { return m_HiddenMaskFlag == e->m_ShaderType; }, 0);
        if (picked == 0) {
            return;
        }
        nn::gfx::GpuAddress camAddr;
        m_Camera->m_Uniform.getGpuAddress(&camAddr);
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, camAddr, sizeof(Camera::Uniform));
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, camAddr, sizeof(Camera::Uniform));
        buffer.current().SetBlendState(&m_Blend2);
        buffer.current().SetDepthStencilState(&m_MaskWrite);
        m_Manager->m_Renderer->m_Views[m_CollectType] = m_Camera->m_RenderView;
        std::memset(&m_Manager->m_Renderer->m_DrawCaches[m_Manager->getDrawThreadIndex()], 0,
                    sizeof(Renderer::DrawCache));
        m_Scene->m_ElementManager->drawPicked(buffer, 5, 0x25);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    }

    // 0x710036a6d4
    s32 picked = m_Scene->m_ElementManager->pickup(
        [this](const element::Element* e) { return m_MaskFlag == e->m_ShaderType; }, 0);
    if (picked == 0) {
        return;
    }

    m_Manager->m_Renderer->m_Views[m_CollectType] = m_Camera->m_RenderView;
    nn::gfx::GpuAddress camAddr;
    m_Camera->m_Uniform.getGpuAddress(&camAddr);
    buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, camAddr, sizeof(Camera::Uniform));
    buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, camAddr, sizeof(Camera::Uniform));
    buffer.current().SetBlendState(&m_Blend2);
    buffer.current().SetDepthStencilState(&m_MaskTest);
    std::memset(&m_Manager->m_Renderer->m_DrawCaches[m_Manager->getDrawThreadIndex()], 0, sizeof(Renderer::DrawCache));
    m_Scene->m_ElementManager->drawPicked(buffer, 5, 0x25);

    if (m_DrawsFill) {
        m_Manager->m_Renderer->m_SilhouetteDrawPass = 1;
        buffer.current().SetDepthStencilState(&m_StencilTest);
        std::memset(&m_Manager->m_Renderer->m_DrawCaches[m_Manager->getDrawThreadIndex()], 0,
                    sizeof(Renderer::DrawCache));
        m_Scene->m_ElementManager->drawPicked(buffer, 5, 0x25);
        m_Manager->m_Renderer->m_SilhouetteDrawPass = 0;
    }

    if (m_PreDraw) {
        m_PreDraw(buffer);
    }
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);

    if (m_LinkedObj == nullptr || m_LinkedObj->isHidden()) {
        std::shared_ptr<FrameBuffer> shared = m_Manager->m_SharedFrameBuffer;
        std::shared_ptr<FrameBuffer> fb = m_Manager->m_FrameBuffer;
        shared->m_SharedDepth = fb->getDepthBuffer();
        shared->setRenderTargets(buffer);
        m_Manager->setScreenViewport(buffer);
        bool ignoreMat = !m_IsInBattle && !m_MaskIds.empty();
        (ignoreMat ? m_IgnoreMaterialShader : m_Shader)->load(buffer.current());
        std::shared_ptr<FrameBuffer> gbuf = m_Manager->m_GBuffer;
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, gbuf->m_Colors[0]->getSlot(),
                                              m_SamplerSlot);
        if (ignoreMat) {
            nn::gfx::GpuAddress matAddr;
            ExtraMaterials* materials = m_Manager->m_Renderer->m_ExtraMaterials;
            materials->m_Buffer.getGpuAddress(&matAddr);
            buffer.current().SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, matAddr, materials->getSize());
        }
    } else {
        SilhouetteResolver* resolver = static_cast<SilhouetteResolver*>(m_LinkedObj);
        if (!resolver->m_IsTargetCleared) {
            const nn::gfx::ColorTargetView* target = resolver->m_Target->m_Targets.get();
            nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
            buffer.current().SetRenderTargets(1, &target, nullptr);
            f32 zero = 0.0f;
            nvnCommandBufferClearColor(buffer.currentNvn(), 0, &zero, 1);
            const nn::gfx::ColorTargetView* nullTarget = nullptr;
            buffer.current().SetRenderTargets(1, &nullTarget, nullptr);
            resolver->m_IsTargetCleared = true;
        }
        const nn::gfx::ColorTargetView* target = resolver->m_Target->m_Targets.get();
        nn::gfx::DepthStencilView* depth = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthTarget();
        buffer.current().SetRenderTargets(1, &target, depth);
        m_Manager->setScreenViewport(buffer);
        m_FillShader->load(buffer.current());
    }

    nn::gfx::GpuAddress uniformAddr;
    m_Uniform.getGpuAddress(&uniformAddr);
    buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, uniformAddr, m_Uniform.m_Size);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    if (m_LinkedObj != nullptr && !m_LinkedObj->isHidden()) {
        buffer.current().SetBlendState(&m_FillBlend);
    }
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->m_SharedDepth = nullptr;

    if (!m_IsInBattle && !m_MaskIds.empty() && m_StencilMask == 0) {
        nn::gfx::BufferTextureCopyRegion region;
        region.SetDefault();
        region.EditTextureCopyRegion().SetWidth(1);
        region.EditTextureCopyRegion().SetHeight(1);
        region.EditTextureCopyRegion().SetDepth(1);
        s32 x = 0;
        s32 y = 0;
        if (m_GetScreenPos) {
            m_GetScreenPos(x, y);
        }
        region.EditTextureCopyRegion().SetOffsetU(x);
        region.EditTextureCopyRegion().SetOffsetV(y);
        std::shared_ptr<FrameBuffer> gbuf = m_Manager->m_GBuffer;
        buffer.current().CopyImageToBuffer(&m_FillUniform.m_Buffers[m_FillUniform.m_Current].m_Buffer,
                                           gbuf->m_Colors[0]->m_Texture.get(), region);
    }
}

namespace {

// The arguments as main builds them for a stencil-tested filter: cleared as a whole, then set.
ScreenSpaceObj::InitArg MakeStencilInitArg(s32 mode, bool test, u8 ref, u8 readMask, u8 writeMask, bool clears) {
    ScreenSpaceObj::InitArg arg = {};
    arg.m_BlendMode = mode;
    arg.m_Stencil.m_StencilTest = test;
    arg.m_Stencil.m_StencilRef = ref;
    arg.m_Stencil.m_StencilReadMask = readMask;
    arg.m_Stencil.m_StencilWriteMask = writeMask;
    arg.m_Stencil.m_StencilFunction = nn::gfx::ComparisonFunction_Equal;
    arg.m_Stencil.m_ClearsStencil = clears;
    return arg;
}

}  // namespace

// 0x7100368318
Silhouette::Silhouette(Manager& manager, CollectType collectType, SpecialMaskFlag maskFlag,
                       SpecialMaskFlag hiddenMaskFlag, s32 stencilMask, bool drawsFill)
    : ScreenSpaceObj(manager, MakeStencilInitArg(1, true, 0x03, 0x07, 0x07, true)) {
    m_MaskFlag = maskFlag;
    m_FadeAlpha = 1.0f;
    m_FadeTime = 1.0f;
    m_DrawsFill = drawsFill;
    m_FadeElapsed = 1.0f;
    m_FadeRate = 1.0f;
    m_FadeState = 0;
    m_CollectType = collectType;
    m_HiddenMaskFlag = hiddenMaskFlag;
    m_StencilMask = stencilMask;
    m_FixMode = 0;
    m_SamplerSlot = nn::gfx::DescriptorSlot();
    m_LinkedObj = nullptr;
    m_IsInBattle = false;
    m_SavedIsVisible = false;
    m_SavedFixMode = 0;
    m_SavedThresholdBegin = 0.0f;
    m_SavedThresholdEnd = 0.01f;

    m_Shader = std::make_shared<Shader>("filter", "silhouette");
    m_Shader->addOption("ignore_by_material_id", 0);
    m_Shader->selectProgram();
    m_IgnoreMaterialShader = std::make_shared<Shader>("filter", "silhouette");
    m_IgnoreMaterialShader->addOption("ignore_by_material_id", 1);
    m_IgnoreMaterialShader->selectProgram();
    m_FillShader = std::make_shared<Shader>("filter", "fill_color");
    m_FillShader->selectProgram();

    m_Uniform.initialize(m_Manager->m_BufferMemory, 0x10);
    m_Uniform.zero();
    m_Color[0] = 45;
    m_Color[1] = 30;
    m_Color[2] = 20;
    m_Alpha = 0.75f;
    m_ThresholdBegin = 0.0f;
    m_ThresholdEnd = 0.01f;
    m_FadeRate = 0.2f;
    m_Uniform.m_Current ^= 1;

    util::InitializeBlendState(&m_Blend2, 0, 1, 0xf, false);
    {
        // TODO: m_FillBlend is built from a BlendTargetStateInfo (alpha blending, the colour
        // channels) into m_FillBlendTargetMemory.
    }
    // 0x710036a16c
    // Marks the visible fragments with 1.
    util::InitializeDepthStencilState(&m_MaskWrite, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(1);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthTestEnabled(true);
        info.SetStencilReadMask(1);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        front.SetStencilRef(1);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        back.SetStencilRef(1);
    });
    // 0x710036a2a4
    // Marks with 3 the fragments that fail the depth test (the hidden parts).
    util::InitializeDepthStencilState(&m_MaskTest, [this](nn::gfx::DepthStencilStateInfo& info) {
        const SpecialMaskFlag& hiddenMaskFlag = m_HiddenMaskFlag;
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        u8 mask = hiddenMaskFlag == 0 ? 3 : 2;
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.SetStencilReadMask(mask);
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
        back.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
        front.SetStencilRef(3);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        back.SetStencilRef(3);
        info.SetStencilWriteMask(mask);
    });
    // 0x710036a3d4
    // The fragments behind a surface; with a stencil mask, only behind surfaces without its bits.
    util::InitializeDepthStencilState(&m_StencilTest, [stencilMask](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(false);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        info.SetDepthTestEnabled(true);
        if (stencilMask != 0) {
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(stencilMask);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(0);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetStencilRef(0);
            back.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
        }
    });

    m_FillUniform.initialize(m_Manager->m_BufferMemory, 4);
    m_FillUniform.zero();
    m_FillUniform.m_Current ^= 1;
    {
        // 0x710036a4e8
        // Built but not used by the sampler below.
        std::function<void(nn::gfx::SamplerInfo&)> samplerSetup = [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
        };
        nn::gfx::SamplerInfo info = {};
        info.SetDefault();
        m_Sampler.Initialize(&g_Manager->m_Device, info);
        m_SamplerSlot = g_Manager->registerSampler(&m_Sampler);
    }
}

// 0x7100368be8
Silhouette::~Silhouette() {
    m_Sampler.Finalize(&m_Manager->m_Device);
    m_FillUniform.finalize();
    util::FinalizeBlendState(&m_Blend2);
    m_FillBlend.Finalize(&g_Manager->m_Device);
    m_MaskWrite.Finalize(&g_Manager->m_Device);
    m_MaskTest.Finalize(&g_Manager->m_Device);
    m_StencilTest.Finalize(&g_Manager->m_Device);
    m_Uniform.finalize();
}

// Converts an 8-bit sRGB channel to linear.
static f32 SrgbToLinear(s32 value) {
    f32 c = value / 255.0f;
    if (c <= 0.04045f) {
        return c / 12.92f;
    }
    return std::pow((c + 0.055f) / 1.055f, 2.4f);
}

// 0x7100368efc
void Silhouette::calc() {
    if (m_Manager->m_Renderer->m_IsCalcPaused) {
        return;
    }
    ScreenSpaceObj::calc();
    m_Uniform.m_Current ^= 1;
    if (static_cast<u32>(m_FixMode - 1) < 3) {
        m_FixMode = m_FixMode - 1;
    } else if (m_FixMode == 0) {
        if (!m_DrawsFill) {
            m_FadeElapsed = 1.0f;
        } else {
            if (m_FadeState < 1) {
                m_FadeAlpha = m_Manager->m_Renderer->m_SilhouetteVisibility;
                if (m_ThresholdBegin < 0.01f && m_IsInBattle && !m_MaskIds.empty() && m_StencilMask == 0) {
                    u8* data = m_FillUniform.map<u8>();
                    if (data != nullptr) {
                        for (s32 id : m_MaskIds) {
                            if (id == data[3]) {
                                m_FadeAlpha = 1.0f;
                                break;
                            }
                        }
                        m_FillUniform.m_Buffers[m_FillUniform.m_Current].m_Buffer.Unmap();
                    }
                }
            } else {
                m_FadeAlpha = 1.0f;
            }
            f32 current = m_FadeElapsed;
            f32 t = (m_FadeAlpha - m_ThresholdBegin) / (m_ThresholdEnd - m_ThresholdBegin);
            if (t <= 0.0f) {
                t = 0.0f;
            }
            if (t > 1.0f) {
                t = 1.0f;
            }
            m_FadeTime = 1.0f - t;
            f32 keep = std::pow(0.98f, m_FadeRate * 30.0f);
            m_FadeElapsed = current + (1.0f - keep) * ((1.0f - t) - current);
        }
        if (m_FadeState > 0) {
            m_FadeState--;
        }
    }
    f32* color = static_cast<f32*>(m_Uniform.m_Buffers[m_Uniform.m_Current].m_Buffer.Map());
    if (color == nullptr) {
        return;
    }
    if (m_LinkedObj == nullptr || m_LinkedObj->isHidden()) {
        color[0] = SrgbToLinear(m_Color[0]);
        color[1] = SrgbToLinear(m_Color[1]);
        color[2] = SrgbToLinear(m_Color[2]);
        color[3] = m_Alpha * m_FadeElapsed;
    } else {
        color[0] = m_FadeElapsed;
        color[1] = m_FadeElapsed;
        color[2] = m_FadeElapsed;
        color[3] = m_FadeElapsed;
    }
    m_Uniform.unmap();
}

// 0x7100369f68
void Silhouette::addMaskId(s32 id) {
    m_MaskIds.push_back(id);
}

// 0x710036a090
bool Silhouette::onEvent(s32 event, const void* arg) {
    if (event == 1) {
        m_FixMode = 0;
        setHiddenByScript(!m_IsVisible);
        setThreshold(0.0f);
    }
    return event == 1;
}

}  // namespace filters

}  // namespace gfx
