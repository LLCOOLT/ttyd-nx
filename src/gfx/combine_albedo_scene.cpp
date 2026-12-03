// gfx::CombineAlbedoScene.
//
// Lambda numbers: _drawCore's element filter is $_0 and the constructor's lambdas $_1-$_5
// so the constructor comes
// last here.

#include "gfx/combine_albedo_scene.h"

#include <algorithm>

#include "gfx/element.h"
#include "gfx/extra_materials.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/model_obj.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(CombineAlbedoScene, m_Scene) == 0x700, "");
static_assert(offsetof(CombineAlbedoScene, m_DepthTestWrite) == 0x738, "");
static_assert(offsetof(CombineAlbedoScene, m_AlphaMaxBlend) == 0x790, "");
static_assert(offsetof(CombineAlbedoScene, m_Sampler) == 0x7e0, "");
static_assert(offsetof(CombineAlbedoScene, m_ClearDepthShader) == 0x860, "");
static_assert(offsetof(CombineAlbedoScene, m_TargetCount) == 0x900, "");
static_assert(offsetof(CombineAlbedoScene, m_DrawsToSharedFrameBuffer) == 0x904, "");
static_assert(offsetof(CombineAlbedoScene, m_SkipsMipmaps) == 0x905, "");
static_assert(offsetof(CombineAlbedoCore, m_IsSuppressed) == 0x166, "");
static_assert(offsetof(CombineAlbedoTarget, m_Targets) == 0xc8, "");

namespace {

// A functor, not a lambda: the constructor's lambdas keep the numbers main gives them.
struct FarthestFirst {
    bool operator()(const element::Element* a, const element::Element* b) const { return a->m_Depth > b->m_Depth; }
};

}  // namespace

// The cores are drawn one after the other: for every model of the scene that has a drawn
// CombineAlbedoComponent, the elements the component owns are picked and drawn into a frame
// buffer the size of the core's texture (a spare one of the scene's three, or the manager's shared
// one), the result is blitted into the core's texture, and its mips are made.
// 0x7100a81990
bool CombineAlbedoScene::_drawCore(CommandBuffer& buffer, int taskIndex, bool first, bool second) const {
    SceneObj* scene = const_cast<CombineAlbedoScene*>(this);
    if (first) {
        scene = m_Scene;
        if (scene == nullptr) {
            return false;
        }
    }
    element::Manager* elements = scene->m_ElementManager.get();
    scene->waitUpdateTask();
    // Whether the shared frame buffer was drawn into, which the caller clears afterwards.
    bool drewShared = false;
    // The components whose mips are made together after the last core.
    std::vector<const CombineAlbedoComponent*> pending;
    s32 variant = std::max(taskIndex, 0);
    for (ModelObj* model : scene->m_Models) {
        if (model->isHidden()) {
            continue;
        }
        const CombineAlbedoComponent* component = FindComponent<CombineAlbedoComponent>(model);
        if (component == nullptr || component->m_Model->isHidden()) {
            continue;
        }
        CombineAlbedoCore* core = component->m_Core.get();
        if (!(core->m_IsDrawn || core->m_IsDrawnShading) || core->m_IsSuppressed) {
            continue;
        }
        bool unk1a = core->m_Unk1a;
        // The elements of this component.
        element::List list;
        s32 count = elements->pickup(&list, element::MakeFilter([component](const element::Element* e) {
                                         const CombineAlbedoComponent* owner =
                                             e->m_Owner.get<CombineAlbedoComponent>();
                                         return owner != nullptr && owner == component;
                                     }),
                                     // Farthest first.
                                     // TODO: main calls the sort of the inline two-argument pickup, which this
                                     // unit's copy changes the sizes of in other units (the gate).
                                     element::MakeCompare(FarthestFirst()));
        buffer.current().SetRasterizerState(&m_Rasterizer);
        bool mirror = core->m_Mirror;

        // The frame buffer of the core's size, if the scene has one.
        FrameBuffer* target = nullptr;
        if (!m_DrawsToSharedFrameBuffer) {
            for (s32 i = 0; i < 4; i++) {
                FrameBuffer* candidate = m_Targets[i].m_FrameBuffer.get();
                if (candidate != nullptr && candidate->m_Width == core->m_Width &&
                    candidate->m_Height == core->m_Height) {
                    target = candidate;
                    break;
                }
            }
        }
        bool usesShared = target == nullptr;
        if (!usesShared) {
            // Cleared to transparent black and a far depth; without elements the core's own texture
            // is the one cleared.
            nn::gfx::ColorTargetView* color =
                count > 0 ? target->m_Colors[0]->m_Targets.get() : core->m_Target->m_Targets.get();
            nn::gfx::DepthStencilView* depth = target->getDepthTarget();
            buffer.current().ClearColor(color, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
            buffer.current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
            const nn::gfx::ColorTargetView* colors[1] = {color};
            buffer.current().SetRenderTargets(color != nullptr ? 1 : 0, colors, depth);
        } else {
            std::shared_ptr<FrameBuffer> shared = m_Manager->m_SharedFrameBuffer;
            nn::gfx::DepthStencilView* depth =
                FrameBuffer::SelectDepthTarget(shared->m_Depth.get(), shared->m_SharedDepth);
            buffer.current().SetRenderTargets(1, shared->m_ColorTargets, depth);
            drewShared = true;
        }
        m_Manager->setViewport(buffer, static_cast<f32>(core->m_Width), static_cast<f32>(core->m_Height));
        component->bindConstants(buffer, static_cast<models::DefaultObj*>(model));
        if (usesShared) {
            // The shared depth is reset by a full-screen triangle that writes the far plane.
            buffer.current().SetDepthStencilState(&m_StencilClear);
            buffer.current().SetBlendState(&m_Blend);
            m_ClearDepthShader->load(buffer.current());
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        }
        buffer.current().SetBlendState(&m_AlphaMaxBlend);
        m_Renderer->clearDrawCache();
        if (count > 0) {
            buffer.current().SetDepthStencilState(&m_DepthTestWrite);
            list.draw(buffer, variant, 5, unk1a ? 0x1b : 0x1a);
            if (!usesShared) {
                // The frame buffer's colour is copied into the core's texture.
                nvnCommandBufferBarrier(buffer.currentNvn(),
                                        NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
                nn::gfx::Texture* source = target->m_Colors[0]->m_Texture.get();
                nn::gfx::TextureCopyRegion srcRegion;
                srcRegion.SetDefault();
                srcRegion.SetWidth(target->m_Colors[0]->m_Info->GetWidth());
                srcRegion.SetHeight(target->m_Colors[0]->m_Info->GetHeight());
                nn::gfx::TextureCopyRegion dstRegion;
                dstRegion.SetDefault();
                dstRegion.SetWidth(target->m_Colors[0]->m_Info->GetWidth());
                dstRegion.SetHeight(target->m_Colors[0]->m_Info->GetHeight());
                // The raw NVN copy flags: a linear filter, and the vertical flip for a mirror.
                buffer.current().BlitImage(core->m_Target->m_Texture, dstRegion, source, srcRegion, mirror ? 0xc : 8);
            }
        }
        const s32 barrier = NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT;
        if (!m_SkipsMipmaps && core->m_Target->m_MipCount > 1) {
            if (usesShared) {
                nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
                _makeMipmap(buffer, component);
                nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
                core->copyResult(buffer);
            } else {
                pending.push_back(component);
            }
        } else {
            nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
            core->copyResult(buffer);
        }
    }
    if (!m_SkipsMipmaps && !pending.empty()) {
        nvnCommandBufferBarrier(buffer.currentNvn(),
                                NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
        for (const CombineAlbedoComponent* component : pending) {
            _makeMipmap(buffer, component);
        }
    }
    return drewShared;
}

// Incomplete: the scene, shaders and frame buffers set up around the states are not decompiled yet
// (TODO: "filter"/"clear_depth" and "reflection"/"make_mipmap" shaders, the three targets: SlitTex
// 215x250, 256x256 and 128x128 frame buffers).
// 0x7100a80928
CombineAlbedoScene::CombineAlbedoScene(Manager& manager) : SceneObj(manager) {
    util::InitializeDepthStencilState(
        &m_DepthTestWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthGreater,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(7);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Greater);
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilRef(1);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilClear,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
            info.SetStencilTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_AlphaMaxBlend, 1, 1, 0xf, false,
                               [](nn::gfx::BlendTargetStateInfo& info, int index) {
                                   info.SetAlphaBlendFunction(nn::gfx::BlendFunction_Max);
                                   info.SetSourceAlphaBlendFactor(nn::gfx::BlendFactor_One);
                                   info.SetDestinationAlphaBlendFactor(nn::gfx::BlendFactor_Zero);
                               });
    m_Finalizer += &m_AlphaMaxBlend;
    util::InitializeBlendState(&m_Blend, 0, 1, 0xf, false);
    m_Finalizer += &m_Blend;
    m_Sampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
}

// The finalizer's own destructor finalizes the states.
// 0x7100a812ac
CombineAlbedoScene::~CombineAlbedoScene() {}

bool CombineAlbedoScene::destroy() {
    m_Finalizer.finalize();
    SceneObj::destroy();
    return false;
}

void CombineAlbedoScene::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
}

// Collects the scene's models with the manager's update flag 0x40 cleared for the time.
// Stays U: main loads the camera before the renderer and the pass (as in SceneObj::prepareDraw,
// also U); here the camera load is scheduled last.
// 0x7100a815bc
void CombineAlbedoScene::prepareDraw() {
    m_Manager->m_UpdateFlags &= ~0x40ull;
    setRendererView();
    CollectModels(m_Models, m_ElementManager.get(), m_Pass, true);
    m_Manager->m_UpdateFlags |= 0x40;
}

// The mip `index` image slot of `target`, or an invalid one.
static inline nn::gfx::DescriptorSlot GetMipSlot(const CombineAlbedoTarget* target, s32 index) {
    if (target->m_MipSlots.empty() || target->m_MipCount < index + 1) {
        return nn::gfx::DescriptorSlot();
    }
    return target->m_MipSlots[index];
}

// 0x7100a82734
void CombineAlbedoScene::_makeMipmap(CommandBuffer& buffer, const CombineAlbedoComponent* component) const {
    const CombineAlbedoTarget* target = component->m_Core->m_Target.get();
    if (target->m_MipCount <= 1) {
        return;
    }
    m_MipmapShader->load(buffer.current());
    nn::gfx::DescriptorSlot source = GetMipSlot(target, 0);
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Compute, source, m_Sampler.m_Slot);
    for (s32 i = 1; i < 4; i++) {
        nn::gfx::DescriptorSlot image = GetMipSlot(component->m_Core->m_Target.get(), i);
        buffer.current().SetImage(i - 1, nn::gfx::ShaderStage_Compute, image);
    }
    // TODO: the dispatch's group counts (TCommandBuffer 0x71001fe4b8).
    buffer.current().Dispatch(1, 1, 1);
}

namespace {

// Tells the renderer a scene is drawn (event 12) and binds the extra material buffer to the pixel
// stage's storage slot 3, as SceneObj::drawMain does.
void BeginSceneDraw(Renderer* renderer, Manager* manager, CommandBuffer& buffer) {
    {
        SceneDrawEvent event;
        event.m_Buffer = &buffer;
        renderer->sendEvent(12, &event);
    }
    ExtraMaterials* materials = manager->m_Renderer->m_ExtraMaterials;
    nn::gfx::GpuAddress address;
    materials->m_Buffer.getGpuAddress(&address);
    size_t size = materials->getSize();
    buffer.current().SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, address, size);
}

// Clears the colour targets and the depth of the manager's shared frame buffer, which the albedo
// pass drew over.
// FAKE: always_inline: main has the clear inline in both passes.
__attribute__((always_inline)) inline void ClearSharedFrameBuffer(Manager* manager, CommandBuffer& buffer) {
    {
        std::shared_ptr<FrameBuffer> frameBuffer = manager->m_SharedFrameBuffer;
        frameBuffer->clearColors(buffer);
    }
    {
        std::shared_ptr<FrameBuffer> frameBuffer = manager->m_SharedFrameBuffer;
        nn::gfx::DepthStencilView* depth = FrameBuffer::SelectDepthTarget(frameBuffer->m_Depth.get(),
                                                                         frameBuffer->m_SharedDepth);
        if (depth != nullptr) {
            buffer.current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
        }
    }
}

}  // namespace

// The albedo pass: every model that combines albedo is drawn into its own target (_drawCore),
// then the shared frame buffer the scene drew over is cleared again.
// 0x7100a81630
bool CombineAlbedoScene::drawMain(CommandBuffer& buffer, int taskIndex) {
    BeginSceneDraw(m_Renderer, m_Manager, buffer);
    if (_drawCore(buffer, taskIndex, false, false)) {
        ClearSharedFrameBuffer(m_Manager, buffer);
    }
    return true;
}

// The shading pass of the models that combine albedo, for ShadingCombineAlbedoScene: the same
// as drawMain with the shading variant of the core pass.
// 0x7100a823d8
void CombineAlbedoScene::drawShading(CommandBuffer& buffer, int taskIndex) {
    BeginSceneDraw(m_Renderer, m_Manager, buffer);
    if (_drawCore(buffer, std::max(taskIndex, 0), true, false)) {
        ClearSharedFrameBuffer(m_Manager, buffer);
    }
}

}  // namespace gfx
