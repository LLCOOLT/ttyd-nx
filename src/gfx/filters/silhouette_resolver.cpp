// gfx::filters::SilhouetteResolver. main has it at the start of the status bar's address range
// (ui/hud_4) but in a unit of its own: its sampler lambda is $_0, as is ui::hud::Initialize's.

#include <cmath>
#include <memory>

#include "gfx/filters/silhouette_resolver.h"
#include "fake.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/shader.h"
#include "gfx/texture.h"

namespace gfx {
namespace filters {

// 0x71009679fc
SilhouetteResolver::SilhouetteResolver(Manager& manager)
    : ScreenSpaceObj(manager, InitArg(1)),
      m_Target(nullptr),
      m_IsTargetCleared(false),
      m_Color(),
      m_Alpha(0.0f) {
    m_Target = m_Manager->findColorBuffer("full_r8g8b8a8");
    m_Shader = std::make_shared<Shader>("filter", "silhouette_resolver");
    m_Shader->selectProgram();
    // The lambda's call operator:
    // 0x71009683bc
    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
    });
    // FAKE: __builtin_annotation (docs/FAKES.md): computes &m_Color[2] as a single GEP from
    // `this` before m_Color[0..1] without folding into 0x754 + 8 or losing BasicAA noalias
    // with BufferInfo, so `add x8, x19, #0x75c` gets x8 and precedes `mov x0, sp`.
    s32* p2 = reinterpret_cast<s32*>(
        reinterpret_cast<char*>(this) +
        __builtin_annotation(offsetof(SilhouetteResolver, m_Color[2]), "fake"));
    m_Color[0] = 45;
    m_Color[1] = 30;
    *reinterpret_cast<f32*>(p2 + 1) = 0.75f;
    *p2 = 20;
    m_Constants.initialize(m_Manager->m_BufferMemory, sizeof(Constants));
    m_Constants.clear<Constants>();
}

// 0x7100967d1c
SilhouetteResolver::~SilhouetteResolver() {
    m_Sampler.finalize();
    m_Constants.finalize();
}

namespace {

// The linear-light value of the sRGB channel `value` (0-255).
inline f32 SrgbToLinear(s32 value) {
    f32 c = value / 255.0f;
    if (c <= 0.04045f) {
        return c / 12.92f;
    }
    return powf((c + 0.055f) / 1.055f, 2.4f);
}

}  // namespace

// 0x7100967e2c
void SilhouetteResolver::calc() {
    ScreenSpaceObj::calc();
    Constants* constants = m_Constants.map<Constants>();
    if (constants == nullptr) {
        return;
    }
    constants->m_Color[0] = SrgbToLinear(m_Color[0]);
    constants->m_Color[1] = SrgbToLinear(m_Color[1]);
    constants->m_Color[2] = SrgbToLinear(m_Color[2]);
    constants->m_Alpha = m_Alpha;
    m_Constants.unmap();
}

// 0x7100968030
void SilhouetteResolver::draw(CommandBuffer& buffer) {
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    if (!m_IsTargetCleared) {
        const nn::gfx::ColorTargetView* target = m_Target->m_Targets.get();
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
        buffer.current().SetRenderTargets(1, &target, nullptr);
        f32 zero = 0.0f;
        nvnCommandBufferClearColor(buffer.currentNvn(), 0, &zero, 1);
        const nn::gfx::ColorTargetView* nullTarget = nullptr;
        buffer.current().SetRenderTargets(1, &nullTarget, nullptr);
        m_IsTargetCleared = true;
    }
    std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->setRenderTargets(buffer);
    m_Manager->setScreenViewport(buffer);
    nn::g3d::ResShaderProgram* program = m_Shader->m_Program;
    program->Load(&buffer.current());
    {
        s32 current = buffer.m_Current;
        const nn::gfx::GpuAddress& address = m_Constants.gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, m_Constants.m_Size);
    }
    nn::gfx::DescriptorSlot slot = m_Target->getSlot();
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, slot, m_Sampler.m_Slot);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    m_IsTargetCleared = false;
}

// 0x7100968300
bool SilhouetteResolver::onEvent(s32 event, const void* arg) {
    if (event == EVENT_HIDE) {
        m_HideFlags |= 1;
    }
    return event == EVENT_HIDE;
}

}  // namespace filters
}  // namespace gfx
