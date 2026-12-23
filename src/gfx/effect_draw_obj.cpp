// gfx::EffectDrawObj, gfx::EffectDrawObjFakeShadow: how the effects are drawn. The functions stand in the
// order in which the game's lambda types are numbered.
// FAKE: the filters and sorts of the two draws are made through element::MakeFilter and MakeCompare, which
// number their lambdas first.
// FAKE: outside the constructor each state is handed to the finalizer after it is built (`m_Finalizer +=
// InitializeDepthStencilState(...)`); passing &m_Finalizer would compute its address first.

#include "gfx/effect_draw_obj.h"

#include "eft/manager.h"
#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/vfx/vfx_Emitter.h"

/** NVN entry points the blend callbacks call (gfx_Nvn.h does not declare them). */
extern void (*pfnc_nvnCommandBufferBindBlendState)(NVNcommandBuffer* commandBuffer,
                                                   const NVNblendState* state);
extern void (*pfnc_nvnCommandBufferBindColorState)(NVNcommandBuffer* commandBuffer,
                                                   const NVNcolorState* state);
/** Calls the NVN function through its pointer. */
inline void nvnCommandBufferBindBlendState(NVNcommandBuffer* commandBuffer, const NVNblendState* state) {
    pfnc_nvnCommandBufferBindBlendState(commandBuffer, state);
}
/** Binds a colour state (the graphics library's function pointer). */
inline void nvnCommandBufferBindColorState(NVNcommandBuffer* commandBuffer, const NVNcolorState* state) {
    pfnc_nvnCommandBufferBindColorState(commandBuffer, state);
}

namespace gfx {

static_assert(offsetof(EffectDrawObj, m_DrawState) == 0x5e0, "");
static_assert(offsetof(EffectDrawObj, m_Scene) == 0x660, "");
static_assert(offsetof(EffectDrawObj, m_MaskWriteState) == 0x66c, "");
static_assert(offsetof(EffectDrawObj, m_StencilEqualState) == 0x6c0, "");
static_assert(offsetof(EffectDrawObj, m_ReplacementDepth) == 0x5c8, "");
static_assert(offsetof(EffectDrawObj, m_DepthCapture) == 0x5d8, "");
static_assert(offsetof(EffectDrawObj, m_SortsEmitters) == 0x6e0, "");
static_assert(offsetof(EffectDrawObj, m_IsMeshMaskEmpty) == 0x6e2, "");
static_assert(offsetof(EffectDrawObjFakeShadow, m_StencilWriteState) == 0x5c0, "");
static_assert(offsetof(EffectDrawObjFakeShadow, m_BlendState) == 0x630, "");

/**
 * The NVN side of a blend state (the SDK's data behind nn::gfx::BlendState, as TCommandBuffer::SetBlendState
 * reads it): the target states, the colour state and the channel mask. The effect callbacks bind them by
 * hand, for the one target the state is built with and without the blend constant.
 */
struct BlendStateData {
    NVNblendState* pTargetStates;           // 0x0
    NVNcolorState colorState;               // 0x8
    NVNchannelMaskState channelMaskState;   // 0xc
};

/** Sets up the blending the effects are drawn with: two colour targets, both blended. */
static inline void InitEffectBlend(nn::gfx::BlendState* blendState, Finalizer& finalizer) {
    util::InitializeBlendState(blendState, 1, 1, nn::gfx::ChannelMask_All, false, &finalizer);
    BlendStateData* data = reinterpret_cast<BlendStateData*>(blendState);
    nvnColorStateSetBlendEnable(&data->colorState, 0, true);
    nvnColorStateSetBlendEnable(&data->colorState, 1, true);
    nvnBlendStateSetBlendTarget(data->pTargetStates, 1);
    nvnChannelMaskStateSetChannelMask(&data->channelMaskState, 1, 1, 1, 1, 1);
}

EffectDrawObj::EffectDrawObj(Manager& manager, u32 drawFlags)
    : RenderObj(manager), m_Camera(nullptr), m_ReplacementDepth(nullptr), m_ColorCapture(nullptr),
      m_DepthCapture(nullptr), m_Scene(nullptr), m_MeshMaskFlag(static_cast<SpecialMaskFlag>(0)),
      m_DrawFlags(drawFlags) {
    m_SkipsHidden = false;
    m_DrawsFromHook = false;
    m_IsMeshMaskEmpty = false;
    m_SortsEmitters = (drawFlags & 0x11909) != 0;
    // Each draw path gets its states.
    if ((drawFlags & 0x40) != 0) {
        _createDepthStencilStates();
    }
    if ((m_DrawFlags & 0x80) != 0) {
        _createDepthStencilStates();
    }
    if ((m_DrawFlags & 0x8) != 0) {
        InitEffectBlend(&m_BlendState, m_Finalizer);
    }
    if ((m_DrawFlags & 0x10000) != 0) {
        _createDepthStencilStates();
        InitEffectBlend(&m_BlendState, m_Finalizer);
    }
    if ((m_DrawFlags & 0x100) != 0) {
        InitEffectBlend(&m_BlendState, m_Finalizer);
    }
    if ((m_DrawFlags & 0x800) != 0) {
        _createDepthStencilStates();
        InitEffectBlend(&m_BlendState, m_Finalizer);
    }
    if ((m_DrawFlags & 0x1000) != 0) {
        InitEffectBlend(&m_BlendState, m_Finalizer);
    }
    if ((m_DrawFlags & 0x8000) != 0) {
        _createDepthStencilStates();
    }
}

EffectDrawObj::~EffectDrawObj() {
    m_Finalizer.finalize();
}

/** Hands the object to the manager's delayed deletion. */
bool EffectDrawObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

/** Has nothing to update. */
void EffectDrawObj::calc() {}

/**
 * While the effects are not shown, still runs the particle simulation on the GPU so that they go on when
 * shown again.
 */
void EffectDrawObj::drawHidden(CommandBuffer& buffer) {
    eft::Manager* manager = eft::g_Manager;
    if (manager->m_HasStreamOut) {
        manager->m_System->DispatchStreamOutEmitters(&buffer.current(), nullptr, 0xffffffff);
        manager->m_HasStreamOut = false;
    }
}

/** Binds the camera's constants again, which the effect system replaced. */
static inline void RebindCamera(Camera* camera, CommandBuffer& buffer) {
    nn::gfx::GpuAddress address;
    camera->m_Uniform.getGpuAddress(&address);
    nn::gfx::CommandBuffer& current = buffer.current();
    current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
    current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
}

/** The effect group the manager draws: its last category. */
static inline s32 CurrentGroupId(const eft::Manager* manager) {
    return manager->m_Categories.empty() ? 0 : static_cast<s32>(manager->m_Categories.size()) - 1;
}

/**
 * Whether an emitter of the current group (written to `groupId`) has a custom action shader / a custom shader
 * in the draw paths `flags`.
 */
static inline bool HasCustomActionEmitter(const eft::Manager* manager, s32& groupId, nn::vfx::DrawPathFlag flags) {
    groupId = CurrentGroupId(manager);
    return manager->m_System->IsHasCustomActionEmitter(groupId, flags);
}
/**
 * Whether the group being drawn has an emitter with a shader of the game's own. `groupId` receives the group.
 */
static inline bool HasCustomShaderEmitter(const eft::Manager* manager, s32& groupId, nn::vfx::DrawPathFlag flags) {
    groupId = CurrentGroupId(manager);
    return manager->m_System->IsHasCustomShaderEmitter(groupId, flags);
}

/** Draws into the depth buffer alone, without a colour target. */
static inline void SetDepthOnly(FrameBuffer* fb, CommandBuffer& buffer) {
    DepthBuffer* sharedDepth = fb->m_SharedDepth;
    nn::gfx::DepthStencilView* depth = FrameBuffer::SelectDepthTarget(fb->m_Depth.get(), sharedDepth);
    if (depth != nullptr) {
        nvnCommandBufferSetRenderTargets(buffer.currentNvn(), 0, nullptr, nullptr, depth->ToData()->pNvnTexture,
                                         depth->ToData()->pNvnTextureView);
    }
}

/**
 * Draws the effects of this object's draw paths into its frame buffer, after the scene.
 *  1. Does nothing while the manager is hidden or none of the object's draw paths has an emitter.
 *  2. Hands the effects the camera, binds the frame buffer (with the replacement depth target when
 *     the object has one, restored at the end) and sets its viewport.
 *  3. When an emitter of these paths has a custom action shader, copies the depth target into a
 *     texture and hands the effects its descriptor slot (eft::Manager::m_DrawUserParam1); when one
 *     has a custom shader, the same with the colour target (m_DrawUserParam0). Both are -1
 *     otherwise. That is how particles sample the scene (soft depth fade, refraction).
 *  4. For the object that draws the drawable paths 0x8, 0x100, 0x800 and 0x1000, asks the renderer
 *     (event 12) to prepare, then runs any pending stream-out emitters once.
 *  5. Without a mesh mask the effects are drawn as they are. With one, the elements of the mask's
 *     shader type are drawn first with the stencil written to 1 where they pass the depth test, the
 *     effects are then drawn only where the stencil is 1 (m_MaskedDrawState), and the stencil is
 *     cleared by drawing the mask elements again (m_MaskClearState). Effects are not drawn at
 *     all there when no element has that shader type.
 */
void EffectDrawObj::draw(CommandBuffer& buffer) {
    s32 groupId = CurrentGroupId(eft::g_Manager);
    if (eft::g_Manager->m_IsHidden) {
        return;
    }
    s32 flags = m_DrawFlags;
    if (!eft::g_Manager->m_System->IsHasRenderingEmitter(groupId, flags)) {
        return;
    }
    eft::g_Manager->setCamera(m_Camera->m_ViewMtx, m_Camera->m_ProjMtx, m_Camera->m_View,
                              m_Camera->m_Projection->m_Near, m_Camera->m_Projection->m_Far);

    DepthBuffer* prevDepth = nullptr;
    if (std::shared_ptr<FrameBuffer> fb = m_FrameBuffer.lock()) {
        DepthBuffer* sharedDepth = fb->m_SharedDepth;
        if (m_ReplacementDepth != nullptr) {
            prevDepth = sharedDepth;
            fb->m_SharedDepth = static_cast<DepthBuffer*>(m_ReplacementDepth);
        }
        SceneObj::SetRenderTargets(buffer, fb.get(),
                                 FrameBuffer::SelectDepthTarget(fb->m_Depth.get(), fb->m_SharedDepth));
        fb->setViewport(buffer);
    }

    if (m_DepthCapture != nullptr && HasCustomActionEmitter(eft::g_Manager, groupId, flags)) {
        nn::gfx::TextureSubresource dstSubresource;
        dstSubresource.SetDefault();
        dstSubresource.SetMipLevel(0);
        dstSubresource.SetArrayIndex(0);
        nn::gfx::TextureCopyRegion region;
        region.SetDefault();
        region.SetWidth(static_cast<DepthBuffer*>(m_DepthCapture)->m_Info->GetWidth());
        region.SetHeight(static_cast<DepthBuffer*>(m_DepthCapture)->m_Info->GetHeight());
        region.EditSubresource().SetDefault();
        region.SetMipLevel(0);
        region.SetArrayIndex(0);
        DepthBuffer* source = static_cast<DepthBuffer*>(m_ReplacementDepth);
        if (std::shared_ptr<FrameBuffer> fb = m_FrameBuffer.lock()) {
            if (source == nullptr) {
                source = fb->getDepthBuffer();
            }
        }
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        s32 current = buffer.m_Current;
        nn::gfx::Texture* dst = static_cast<DepthBuffer*>(m_DepthCapture)->m_Texture.get();
        buffer.m_Buffers[current].CopyImage(dst, dstSubresource, 0, 0, 0, source->m_Texture.get(), region);
        eft::Manager* manager = eft::g_Manager;
        manager->m_DrawUserParam1 =
            static_cast<s64>(static_cast<DepthBuffer*>(m_DepthCapture)->getSlot().ToData()->value);
    } else {
        eft::g_Manager->m_DrawUserParam1 = -1;
    }

    if (m_ColorCapture != nullptr && HasCustomShaderEmitter(eft::g_Manager, groupId, flags)) {
        nn::gfx::TextureSubresource dstSubresource;
        dstSubresource.SetDefault();
        dstSubresource.SetMipLevel(0);
        dstSubresource.SetArrayIndex(0);
        nn::gfx::TextureCopyRegion region;
        region.SetDefault();
        region.SetWidth(static_cast<ColorBuffer*>(m_ColorCapture)->m_Info->GetWidth());
        region.SetHeight(static_cast<ColorBuffer*>(m_ColorCapture)->m_Info->GetHeight());
        region.EditSubresource().SetDefault();
        region.SetMipLevel(0);
        region.SetArrayIndex(0);
        ColorBuffer* source = nullptr;
        if (std::shared_ptr<FrameBuffer> fb = m_FrameBuffer.lock()) {
            source = fb->m_Colors[0].get();
        }
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        s32 current = buffer.m_Current;
        nn::gfx::Texture* dst = static_cast<ColorBuffer*>(m_ColorCapture)->m_Texture.get();
        buffer.m_Buffers[current].CopyImage(dst, dstSubresource, 0, 0, 0, source->m_Texture.get(), region);
        eft::Manager* manager = eft::g_Manager;
        manager->m_DrawUserParam0 =
            static_cast<s64>(static_cast<ColorBuffer*>(m_ColorCapture)->getSlot().ToData()->value);
    } else {
        eft::g_Manager->m_DrawUserParam0 = -1;
    }

    if ((m_DrawFlags & 0x1908) != 0) {
        SceneDrawEvent event = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {}, 0, &buffer};
        m_Manager->m_Renderer->sendEvent(12, &event);
    }
    EffectDrawObj::drawHidden(buffer);

    if (m_MeshMaskFlag == 0) {
        m_IsMeshMaskEmpty = false;
        eft::g_Manager->draw(&buffer.current(), flags, m_SortsEmitters, this);
    } else {
        s32 count = m_Scene->m_ElementManager->pickup(
            element::MakeFilter([this](const element::Element* e) { return m_MeshMaskFlag == e->m_ShaderType; }),
            element::MakeCompare(
                [](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; }));
        bool isEmpty = count < 1;
        if (!isEmpty) {
            // The mask: its elements write 1 into the stencil.
            if (std::shared_ptr<FrameBuffer> fb = m_FrameBuffer.lock()) {
                SetDepthOnly(fb.get(), buffer);
            }
            RebindCamera(m_Camera, buffer);
            m_Manager->m_Renderer->clearDrawCache();
            buffer.current().SetDepthStencilState(&m_MaskWriteState);
            m_Scene->m_ElementManager->drawPicked(buffer, 4, 0x25);
            nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
            if (std::shared_ptr<FrameBuffer> fb = m_FrameBuffer.lock()) {
                SceneObj::SetRenderTargets(buffer, fb.get(),
                                 FrameBuffer::SelectDepthTarget(fb->m_Depth.get(), fb->m_SharedDepth));
            }
        }
        // The effects, only where the stencil is 1 (getDrawDepthStencilState gives m_MaskedDrawState).
        m_IsMeshMaskEmpty = isEmpty;
        eft::g_Manager->draw(&buffer.current(), flags, m_SortsEmitters, this);
        if (!isEmpty) {
            // Clearing the stencil.
            nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
            if (std::shared_ptr<FrameBuffer> fb = m_FrameBuffer.lock()) {
                SetDepthOnly(fb.get(), buffer);
            }
            RebindCamera(m_Camera, buffer);
            m_Manager->m_Renderer->clearDrawCache();
            buffer.current().SetDepthStencilState(&m_MaskClearState);
            m_Scene->m_ElementManager->drawPicked(buffer, 4, 0x25);
        }
    }

    if (std::shared_ptr<FrameBuffer> fb = m_FrameBuffer.lock()) {
        if (m_ReplacementDepth != nullptr) {
            fb->m_SharedDepth = prevDepth;
        }
    }
}

/** Builds the mask states for the elements of shader type `flag`. */
void EffectDrawObj::setupMeshMask(SpecialMaskFlag flag) {
    m_MeshMaskFlag = flag;
    m_Finalizer += util::InitializeDepthStencilState(
        &m_MaskWriteState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(1);
        });
    m_Finalizer += util::InitializeDepthStencilState(
        &m_MaskedDrawState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetStencilRef(1);
        });
    m_Finalizer += util::InitializeDepthStencilState(
        &m_MaskClearState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        });
}

/** Builds the depth-stencil states the effects are drawn with. */
void EffectDrawObj::_createDepthStencilStates() {
    m_Finalizer += util::InitializeDepthStencilState(
        &m_DrawState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        });
    m_Finalizer += util::InitializeDepthStencilState(
        &m_DepthFailState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
            front.SetStencilRef(3);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            back.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
            back.SetStencilRef(3);
        });
    m_Finalizer += util::InitializeDepthStencilState(
        &m_StencilMarkState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetStencilWriteMask(6);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(6);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        });
    m_Finalizer += util::InitializeDepthStencilState(
        &m_StencilEqualState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_GreaterEqual);
            info.SetDepthTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetStencilRef(0x80);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetStencilRef(0x80);
        });
}

/** Handles event 0 only. */
bool EffectDrawObj::onEvent(s32 event, const void* arg) {
    return event == 0;
}

/** Binds a blend state for the first colour target only. */
static inline void BindSingleTargetBlendState(nn::gfx::CommandBuffer* buffer, const nn::gfx::BlendState* state) {
    const BlendStateData* data = reinterpret_cast<const BlendStateData*>(state);
    nvnCommandBufferBindBlendState(buffer->GetNvnCommandBuffer(), data->pTargetStates);
    nvnCommandBufferBindChannelMaskState(buffer->GetNvnCommandBuffer(), &data->channelMaskState);
    nvnCommandBufferBindColorState(buffer->GetNvnCommandBuffer(), &data->colorState);
}

/**
 * The vfx render-state callbacks wld::GfxObj registers for the objects' draw paths, given the object as user
 * data: the depth-stencil state, both, and the blend state alone.
 */
void EffectDrawObj::SetDepthStencilStateCallback(nn::vfx::RenderStateSetArg& arg) {
    EffectDrawObj* obj = static_cast<EffectDrawObj*>(arg.pUserParam);
    arg.pCommandBuffer->SetDepthStencilState(obj->getDrawDepthStencilState());
}

/**
 * Called by the effect system before each emitter is drawn: sets the depth-stencil state of this object and,
 * for emitters that ask for it, its blending.
 */
void EffectDrawObj::SetRenderStateCallback(nn::vfx::RenderStateSetArg& arg) {
    EffectDrawObj* obj = static_cast<EffectDrawObj*>(arg.pUserParam);
    arg.pCommandBuffer->SetDepthStencilState(obj->getDrawDepthStencilState());
    if (arg.pEmitter->m_pEmitterResource->m_UsesDrawObjBlend) {
        BindSingleTargetBlendState(arg.pCommandBuffer, &obj->m_BlendState);
    }
}

/** The same for the blending alone. */
void EffectDrawObj::SetBlendStateCallback(nn::vfx::RenderStateSetArg& arg) {
    if (arg.pEmitter->m_pEmitterResource->m_UsesDrawObjBlend) {
        EffectDrawObj* obj = static_cast<EffectDrawObj*>(arg.pUserParam);
        BindSingleTargetBlendState(arg.pCommandBuffer, &obj->m_BlendState);
    }
}

namespace {

/**
 * The vfx draw-path callback of the fake shadows: the effects are drawn where the mask was written, with the
 * object's blend state.
 */
void SetFakeShadowRenderState(nn::vfx::RenderStateSetArg& arg) {
    EffectDrawObjFakeShadow* obj = static_cast<EffectDrawObjFakeShadow*>(arg.pUserParam);
    arg.pCommandBuffer->SetDepthStencilState(&obj->m_EffectsState);
    arg.pCommandBuffer->SetBlendState(&obj->m_BlendState);
}

}  // namespace

EffectDrawObjFakeShadow::EffectDrawObjFakeShadow(Manager& manager) : RenderObj(manager) {
    m_SkipsHidden = false;
    util::InitializeDepthStencilState(
        &m_StencilWriteState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_EffectsState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_EffectsDepthWriteState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilClearState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_BlendState, 0, 1, 4, false, &m_Finalizer);
    eft::g_Manager->m_System->SetDrawPathRenderStateSetCallback(nn::vfx::DrawPathCallbackId_7, 1 << 9,
                                                                 SetFakeShadowRenderState);
}

EffectDrawObjFakeShadow::~EffectDrawObjFakeShadow() {
    m_Finalizer.finalize();
}

/** Hands the object to the manager's delayed deletion. */
bool EffectDrawObjFakeShadow::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

/** Has nothing to update. */
void EffectDrawObjFakeShadow::calc() {}

/** The same as EffectDrawObj::drawHidden. */
void EffectDrawObjFakeShadow::drawHidden(CommandBuffer& buffer) {
    eft::Manager* manager = eft::g_Manager;
    if (manager->m_HasStreamOut) {
        manager->m_System->DispatchStreamOutEmitters(&buffer.current(), nullptr, 0xffffffff);
        manager->m_HasStreamOut = false;
    }
}

/**
 * Draws the fake shadows: effects of draw path 9 (1 << 9) that are seen only on the surfaces of
 * shader type 0x10 (the meshes that receive them). Does nothing when no such element is picked.
 *  1. The effects get the camera and any pending stream-out emitters run.
 *  2. The picked elements are drawn with the stencil written to 1 where they pass the depth test
 *     (m_StencilWriteState; no colour is the point, the shader of the type writes none).
 *  3. The effects are drawn with the object's blend state (m_BlendState: mode 0) and the stencil
 *     test equal to 1 (m_EffectsState, set by the draw-path callback), with the
 *     renderer's own frame buffer bound.
 *  4. The stencil is cleared by drawing the picked elements again with m_StencilClearState.
 */
void EffectDrawObjFakeShadow::draw(CommandBuffer& buffer) {
    eft::g_Manager->setCamera(m_Camera->m_ViewMtx, m_Camera->m_ProjMtx, m_Camera->m_View,
                              m_Camera->m_Projection->m_Near, m_Camera->m_Projection->m_Far);
    eft::Manager* manager = eft::g_Manager;
    if (manager->m_HasStreamOut) {
        manager->m_System->DispatchStreamOutEmitters(&buffer.current(), nullptr, 0xffffffff);
        manager->m_HasStreamOut = false;
    }
    s32 count = m_Scene->m_ElementManager->pickup(
        element::MakeFilter([](const element::Element* e) { return e->m_ShaderType == 0x10; }),
        element::MakeCompare(
            [](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; }));
    if (count >= 1) {
        std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setDepthTarget(buffer);
        {
            nn::gfx::GpuAddress viewAddress;
            m_Camera->m_Uniform.getGpuAddress(&viewAddress);
            nn::gfx::CommandBuffer& cmd = buffer.current();
            cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, viewAddress, 0x1f0);
            cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, viewAddress, 0x1f0);
        }
        m_Manager->m_Renderer->clearDrawCache();
        buffer.current().SetDepthStencilState(&m_StencilWriteState);
        m_Scene->m_ElementManager->drawPicked(buffer, 4, 0x25);
        nvnCommandBufferBarrier(buffer.currentNvn(), 1);
    }
    std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setRenderTarget(buffer, 2);
    eft::g_Manager->draw(&buffer.current(), 1 << 9, true, this);
    if (count >= 1) {
        nvnCommandBufferBarrier(buffer.currentNvn(), 1);
        std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setDepthTarget(buffer);
        {
            nn::gfx::GpuAddress viewAddress;
            m_Camera->m_Uniform.getGpuAddress(&viewAddress);
            nn::gfx::CommandBuffer& cmd = buffer.current();
            cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, viewAddress, 0x1f0);
            cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, viewAddress, 0x1f0);
        }
        m_Manager->m_Renderer->clearDrawCache();
        buffer.current().SetDepthStencilState(&m_StencilClearState);
        m_Scene->m_ElementManager->drawPicked(buffer, 4, 0x25);
    }
}

/** Draws the effects of draw path 1 into `buffer` (wld::GfxObj keeps it as a draw function). */
bool DrawEffectsOfPath1(CommandBuffer& buffer) {
    return eft::g_Manager->draw(&buffer.current(), 1 << 1, false, nullptr);
}

}  // namespace gfx
