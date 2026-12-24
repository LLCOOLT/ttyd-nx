// gfx::DeferredCoating: the coatings drawn after the deferred lighting. Keep the functions in this order: the
// names of the file's lambdas are numbered by it.

#include "gfx/deferred_coating.h"

#include <cstring>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/env_obj.h"
#include "gfx/extra_materials.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/shape.h"
#include "gfx/util/state.h"
#include "sys/time/manager.h"

namespace gfx {

static_assert(offsetof(DeferredCoating, m_Constants) == 0x5a8, "");
static_assert(offsetof(DeferredCoating, m_Opaque) == 0x6d0, "");
static_assert(offsetof(DeferredCoating, m_DepthEqual) == 0x770, "");
static_assert(offsetof(DeferredCoating, m_Time) == 0x7a8, "");
static_assert(offsetof(DeferredCoating, m_EnvTexture) == 0x858, "");

/** Puts the parameters (except the time) back to their defaults. */
void DeferredCoating::_resetParams() {
    m_RainbowScale = 0.3f;
    m_SpecularPower = 0.04f;
    m_Intensity = 1.0f;
    m_Range[0] = 0.0f;
    m_Range[1] = 1.0f;
    m_Offset = nn::util::Vector3f::ConstantZero;
    // FAKE: read as a vector of four, so that all of it is copied at once.
    const nn::util::Vector4fType& one =
        reinterpret_cast<const nn::util::Vector4fType&>(nn::util::Vector3f::ConstantOne);
    m_Min._v = vmulq_f32(one._v, vdupq_n_f32(-10.0f));
    m_Max._v = vmulq_f32(one._v, vdupq_n_f32(10.0f));
    m_Scale = one;
    m_EnvTexture.clear();
}

/** Looks the lookup texture up until it is found, advances the time and writes the constants. */
void DeferredCoating::calc() {
    if (!m_RainbowLut.IsValid()) {
        m_RainbowLut = m_Manager->m_TextureLibrary->findTexture(0, "Cmn_Lut_Rainbow2");
    }
    f32 time = m_Time + sys::time::g_TimeManager->m_Timers[1].m_Rate * 0.0166667f;
    if (time >= 60.0f) {
        time -= 60.0f;
    }
    m_Time = time;
    Constants* constants = m_Constants.map<Constants>();
    if (constants == nullptr) {
        return;
    }
    constants->m_Time = m_Time;
    constants->m_RainbowScale = m_RainbowScale;
    constants->m_UsesRainbow = m_UsesRainbow ? 1.0f : 0.0f;
    constants->m_UsesSpecular = m_UsesSpecular ? 1.0f : 0.0f;
    constants->m_SpecularPower = m_SpecularPower;
    constants->m_Intensity = m_Intensity;
    const f32* color = reinterpret_cast<const f32*>(&m_Color);
    f32 r = color[0], g = color[1], b = color[2];
    f32 saturation = static_cast<f32>(m_Saturation) * 0.01f;
    constants->m_Color[0] = r;
    constants->m_Color[1] = g;
    constants->m_Color[2] = b;
    constants->m_Saturation = saturation;
    f32 usesFresnel = m_UsesFresnel ? 1.0f : 0.0f;
    f32 fresnelBias = m_FresnelBias;
    f32 fresnel0 = m_Fresnel[0], fresnel1 = m_Fresnel[1];
    constants->m_UsesFresnel = usesFresnel;
    constants->m_Fresnel[0] = fresnel0;
    constants->m_Fresnel[1] = fresnel1;
    constants->m_FresnelBias = fresnelBias;
    m_Constants.unmap();
}

/**
 * Draws the coatings after the deferred lighting: the rainbow coatings first, nearest first, then the
 * aurora coatings, and the foremost coating last.
 */
void DeferredCoating::draw(CommandBuffer& buffer) {
    // The rainbow coatings of the opaque and translucent collects.
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) {
            return (e->m_CollectType & (element::COLLECT_DEFAULT | element::COLLECT_AFTER_REFLECTION)) != 0 &&
                   static_cast<u32>(e->m_RenderCategory - 0x11) < 2;
        },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
    if (count > 0 && m_RainbowLut.IsValid()) {
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
            frame->setRenderTarget(buffer, 0);
        }
        m_Manager->setScreenViewport(buffer);
        {
            nn::gfx::GpuAddress address;
            m_Camera->m_Uniform.getGpuAddress(&address);
            nn::gfx::CommandBuffer& cmd = buffer.current();
            cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
            cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
        }
        buffer.current().SetBlendState(&m_Opaque);
        buffer.current().SetDepthStencilState(&m_DepthEqual);
        {
            s32 current = buffer.m_Current;
            nn::gfx::GpuAddress constants = m_Constants.gpuAddress();
            buffer.m_Buffers[current].SetConstantBuffer(0xc, nn::gfx::ShaderStage_Pixel, constants, m_Constants.m_Size);
        }
        {
            SceneDrawEvent event = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {}, 0, &buffer};
            m_Manager->m_Renderer->sendEvent(Renderer::EVENT_BIND_TILE_LIGHTS, &event);
        }
        ExtraMaterials* materials = m_Manager->m_Renderer->m_ExtraMaterials.get();
        {
            nn::gfx::GpuAddress address;
            materials->m_Buffer.getGpuAddress(&address);
            s32 current = buffer.m_Current;
            size_t size = materials->getSize();
            buffer.m_Buffers[current].SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, address, size);
        }

        EnvObj* env = m_Manager->m_Renderer->find<EnvObj>("Environment");
        // FAKE: the branch weight only decides the order of the code.
        if (__builtin_expect_with_probability(m_EnvTexture.empty() || env == nullptr, 1, 0.6)) {
            buffer.current().SetTextureAndSampler(7, nn::gfx::ShaderStage_Pixel, m_RainbowLut, m_Sampler.m_Slot);
            m_Manager->m_Renderer->clearDrawCache();
            m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_COATING);
        } else {
            const char* name = m_EnvTexture.c_str();
            if (name != nullptr && name[0] != '\0') {
                nn::gfx::DescriptorSlot slot = env->m_Manager->m_TextureLibrary->findTexture(1, name);
                if (slot.IsValid()) {
                    buffer.current().SetTextureAndSampler(0x1c, nn::gfx::ShaderStage_Pixel, slot, env->m_Sampler.m_Slot);
                    buffer.current().SetTextureAndSampler(0x1c, nn::gfx::ShaderStage_Compute, slot, env->m_Sampler.m_Slot);
                }
            }
            buffer.current().SetTextureAndSampler(7, nn::gfx::ShaderStage_Pixel, m_RainbowLut, m_Sampler.m_Slot);
            m_Manager->m_Renderer->clearDrawCache();
            m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_COATING);
            env->setTextures(buffer);
        }
    }

    // The aurora coatings.
    count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return (e->m_CollectType & element::COLLECT_DEFAULT) != 0 &&
                                               e->m_RenderCategory == RENDER_CATEGORY_AURORA_COATING; },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
    if (count > 0) {
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
            frame->setRenderTarget(buffer, 0);
        }
        m_Manager->setScreenViewport(buffer);
        {
            nn::gfx::GpuAddress address;
            m_Camera->m_Uniform.getGpuAddress(&address);
            nn::gfx::CommandBuffer& cmd = buffer.current();
            cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
            cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
        }
        buffer.current().SetBlendState(&m_Opaque);
        buffer.current().SetDepthStencilState(&m_DepthEqual);
        {
            s32 current = buffer.m_Current;
            nn::gfx::GpuAddress constants = m_Constants.gpuAddress();
            buffer.m_Buffers[current].SetConstantBuffer(0xc, nn::gfx::ShaderStage_Pixel, constants, m_Constants.m_Size);
        }
        {
            SceneDrawEvent event = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {}, 0, &buffer};
            m_Manager->m_Renderer->sendEvent(Renderer::EVENT_BIND_TILE_LIGHTS, &event);
        }
        ExtraMaterials* materials = m_Manager->m_Renderer->m_ExtraMaterials.get();
        {
            nn::gfx::GpuAddress address;
            materials->m_Buffer.getGpuAddress(&address);
            s32 current = buffer.m_Current;
            size_t size = materials->getSize();
            buffer.m_Buffers[current].SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, address, size);
        }
        m_Manager->m_Renderer->clearDrawCache();
        m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_AUTO);
    }

    // The third pass: clears m_Depth, draws into it with m_DepthLessEqual.
    foremostCoating(buffer);
}

/**
 * Draws the shapes with the foremost coating (chr::SetForemostDrawCoating) into the frame, nearest first,
 * with a depth buffer of their own. Guess: this keeps only the coating nearest to the camera.
 */
void DeferredCoating::foremostCoating(CommandBuffer& buffer) {
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) {
            const Shape* owner = e->m_Owner.get<Shape>();
            bool noOwner = owner == nullptr;
            bool drawn;
            if (!noOwner) {
                drawn = (e->m_CollectType & (element::COLLECT_DEFAULT | element::COLLECT_AFTER_REFLECTION)) != 0 &&
                        (owner->m_SpecialMask & Shape::SPECIAL_MASK_FOREMOST_COATING) != 0;
            }
            return !noOwner && drawn;
        },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
    if (count > 0) {
        const nn::gfx::ColorTargetView* target =
            std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->m_Colors[0]->m_Targets.get();
        nn::gfx::DepthStencilView* depth = m_Depth->m_Targets.get();
        buffer.current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
        buffer.current().SetRenderTargets(1, &target, depth);
        m_Manager->setScreenViewport(buffer);
        {
            nn::gfx::GpuAddress address;
            m_Camera->m_Uniform.getGpuAddress(&address);
            nn::gfx::CommandBuffer& cmd = buffer.current();
            cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
            cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
        }
        buffer.current().SetBlendState(&m_Opaque);
        buffer.current().SetDepthStencilState(&m_DepthLessEqual);
        {
            s32 current = buffer.m_Current;
            nn::gfx::GpuAddress constants = m_Constants.gpuAddress();
            buffer.m_Buffers[current].SetConstantBuffer(0xc, nn::gfx::ShaderStage_Pixel, constants, m_Constants.m_Size);
        }
        m_Manager->m_Renderer->clearDrawCache();
        m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_MODEL_FADE_GI);
    }
}

DeferredCoating::DeferredCoating(Manager& manager) : RenderObj(manager) {
    util::InitializeBlendState(&m_Opaque, util::BLEND_MODE_OPAQUE, 1, 0xf, false);
    util::InitializeBlendState(&m_Add, util::BLEND_MODE_ADD, 1, 0xf, false);
    util::InitializeBlendState(&m_Multiply, util::BLEND_MODE_MULTIPLY, 1, 0xf, false);
    util::InitializeBlendState(&m_AddTwoTargets, util::BLEND_MODE_ADD, 2, 0xf, true,
                               [](nn::gfx::BlendTargetStateInfo& info, int index) {
                                   if (index == 1) {
                                       info.SetDefault();
                                       info.SetChannelMask(nn::gfx::ChannelMask_Red);
                                   }
                               });
    util::InitializeDepthStencilState(&m_DepthEqual, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
    });
    util::InitializeDepthStencilState(&m_DepthLessEqual, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
    });
    m_Depth = m_Manager->findDepthBuffer("full_d24s8");
    m_Constants.initialize(m_Manager->m_BufferMemory, sizeof(Constants));
    m_Constants.zero();
    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
    });
    _resetParams();
}

DeferredCoating::~DeferredCoating() {
    m_Sampler.finalize();
    m_Constants.finalize();
    util::FinalizeBlendState(&m_Opaque);
    util::FinalizeBlendState(&m_Add);
    util::FinalizeBlendState(&m_Multiply);
    util::FinalizeBlendState(&m_AddTwoTargets);
    Manager* manager = g_Manager;
    m_DepthEqual.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_DepthLessEqual.Finalize(&manager->m_Device);
}

/** Takes no events. */
bool DeferredCoating::onEvent(s32 event, const void* arg) {
    return false;
}

/** Puts the parameters back to their defaults when the archive is read. */
void DeferredCoating::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        _resetParams();
    }
}

/** Nothing to wait for: the caller may delete the object at once. */
bool DeferredCoating::destroy() {
    return true;
}

}  // namespace gfx
