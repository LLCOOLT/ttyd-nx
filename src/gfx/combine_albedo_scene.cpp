// gfx::CombineAlbedoScene: draws the combined albedo (all colour layers in one picture) of the models that
// ask for one.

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
static_assert(offsetof(CombineAlbedoCore, m_Camera) == 0x148, "");

/**
 * The cores are drawn one after the other: for every model of the scene that has a drawn
 * CombineAlbedoComponent, the elements the component owns are picked and drawn into a frame buffer the size
 * of the core's texture (a spare one of the scene's three, or the manager's shared one), the result is copied
 * into the core's texture, and its mips are made.
 */
bool CombineAlbedoScene::_drawCore(CommandBuffer& buffer, int taskIndex, bool first, bool) const {
    SceneObj* scene;
    if (first) {
        scene = m_Scene;
        if (scene == nullptr) {
            return false;
        }
    } else {
        scene = const_cast<CombineAlbedoScene*>(this);
    }
    element::Manager* elements = scene->m_ElementManager.get();
    scene->waitUpdateTask();
    // Whether the shared frame buffer was drawn into, which the caller clears afterwards.
    bool drewShared = false;
    // The components whose mips are made together after the last core.
    std::vector<const CombineAlbedoComponent*> pending;
    s32 variant = std::max(taskIndex, 0);
    for (ModelObj* const& model : scene->m_Models) {
        if (model->isHidden()) {
            continue;
        }
        const CombineAlbedoComponent* component = FindComponent<CombineAlbedoComponent>(model);
        if (component == nullptr || component->m_Model->isHidden()) {
            continue;
        }
        if (!component->m_Core->isDrawn() || component->m_Core->isSuppressed()) {
            continue;
        }
        bool forAfterReflection = component->m_Core->m_ForAfterReflection;
        // The elements of this component.
        element::List list;
        s32 count = elements->pickup(&list, element::MakeFilter([component](const element::Element* e) {
                                         const CombineAlbedoComponent* owner =
                                             e->m_Owner.get<CombineAlbedoComponent>();
                                         return owner != nullptr && owner == component;
                                     }));
        buffer.current().SetRasterizerState(&m_Rasterizer);
        bool mirror = component->m_Core->m_Mirror;

        // The frame buffer of the core's size, if the scene has one.
        FrameBuffer* target = nullptr;
        if (!m_DrawsToSharedFrameBuffer) {
            s32 width = component->m_Core->m_Width;
            s32 height = component->m_Core->m_Height;
            for (s32 i = 0; i < 4; i++) {
                FrameBuffer* candidate = m_Targets[i].m_FrameBuffer.get();
                if (candidate != nullptr && candidate->m_Width == width && candidate->m_Height == height) {
                    target = candidate;
                    break;
                }
            }
        }
        bool usesShared = target == nullptr;
        if (!usesShared) {
            // Cleared to transparent black and a far depth; without elements the core's own texture
            // is the one cleared.
            bool hasElements = count > 0;
            nn::gfx::ColorTargetView* color =
                !hasElements ? component->m_Core->m_Target.m_Texture->m_Targets.get()
                             : target->m_Colors[0]->m_Targets.get();
            nn::gfx::DepthStencilView* depth = target->getDepthBuffer()->m_Targets.get();
            buffer.current().ClearColor(color, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
            buffer.current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
            const nn::gfx::ColorTargetView* colors[1] = {color};
            s32 colorCount = color != nullptr ? 1 : 0;
            buffer.current().SetRenderTargets(colorCount, colors, depth);
        } else {
            std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->setRenderTarget(buffer, 0);
            drewShared = true;
        }
        m_Manager->setViewport(buffer, static_cast<f32>(component->m_Core->m_Width),
                               static_cast<f32>(component->m_Core->m_Height));
        component->bindConstants(buffer, static_cast<models::DefaultObj*>(model));
        if (usesShared) {
            // The shared depth is reset by a full-screen triangle that writes the far plane.
            buffer.current().SetDepthStencilState(&m_StencilClear);
            buffer.current().SetBlendState(&m_Blend);
            m_ClearDepthShader->m_Program->Load(&buffer.current());
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        }
        buffer.current().SetBlendState(&m_AlphaMaxBlend);
        m_Manager->m_Renderer->clearDrawCache();
        if (count > 0) {
            u64 shaderType = forAfterReflection ? MODEL_SHADER_COMBINE_SHADING : MODEL_SHADER_COMBINE;
            buffer.current().SetDepthStencilState(&m_DepthTestWrite);
            list.draw(buffer, variant, element::KEEP_BLEND_AND_DEPTH, shaderType);
            if (!usesShared) {
                // The frame buffer's colour is copied into the core's texture.
                nvnCommandBufferBarrier(buffer.currentNvn(),
                                        NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
                // The raw copy flags: linearly filtered, and upside down (4) for a mirror.
                const nn::gfx::Texture* source = target->m_Colors[0]->m_Texture.get();
                const nn::gfx::Texture* result = component->m_Core->m_Target.m_Texture->m_Texture.get();
                s32 width = target->m_Colors[0]->m_Info->GetWidth();
                s32 height = target->m_Colors[0]->m_Info->GetHeight();
                NVNcopyRegion srcRegion{0, 0, 0, width, height, 1};
                NVNcopyRegion dstRegion{0, 0, 0, width, height, 1};
                NVNtextureView srcView;
                nvnTextureViewSetDefaults(&srcView);
                nvnTextureViewSetLevels(&srcView, 0, 1);
                NVNtextureView dstView;
                nvnTextureViewSetDefaults(&dstView);
                nvnTextureViewSetLevels(&dstView, 0, 1);
                s32 flags = mirror ? 0xc : NVN_COPY_FLAGS_ENGINE_2D_BIT;
                nvnCommandBufferCopyTextureToTexture(buffer.current().GetNvnCommandBuffer(),
                                                     source->ToData()->pNvnTexture, &srcView, &srcRegion,
                                                     result->ToData()->pNvnTexture, &dstView, &dstRegion, flags);
            }
        }
        const s32 barrier = NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT;
        if (!m_SkipsMipmaps && component->m_Core->m_Target.m_Texture->m_ViewCount > 1) {
            if (usesShared) {
                nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
                _makeMipmap(buffer, component);
            } else {
                pending.push_back(component);
            }
        }
        if (usesShared) {
            nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
            component->m_Core->copyResult(buffer);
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

CombineAlbedoScene::CombineAlbedoScene(Manager& manager) : SceneObj(manager) {
    {
        nn::gfx::RasterizerStateInfo info = {};
        info.SetDefault();
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetDepthClipEnabled(false);
        info.SetScissorEnabled(true);
        m_Rasterizer.Initialize(&g_Manager->m_Device, info);
        m_Finalizer += &m_Rasterizer;
    }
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
    util::InitializeBlendState(&m_AlphaMaxBlend, util::BLEND_MODE_ALPHA, 1, 0xf, false, &m_Finalizer,
                               [](nn::gfx::BlendTargetStateInfo& info, int index) {
                                   info.SetAlphaBlendFunction(nn::gfx::BlendFunction_Max);
                                   info.SetSourceAlphaBlendFactor(nn::gfx::BlendFactor_One);
                                   info.SetDestinationAlphaBlendFactor(nn::gfx::BlendFactor_Zero);
                               });
    util::InitializeBlendState(&m_Blend, util::BLEND_MODE_OPAQUE, 1, 0xf, false, &m_Finalizer);
    m_Sampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    m_ClearDepthShader = std::make_shared<Shader>("filter", "clear_depth");
    m_ClearDepthShader->selectProgram();
    m_MipmapShader = std::make_shared<Shader>("reflection", "make_mipmap");
    m_MipmapShader->addOption("exclude_alpha0", 1);
    m_MipmapShader->selectProgram();

    // Adds a colour+depth frame buffer named `name` to the targets.
    auto addTarget = [this](std::string_view name, s32 width, s32 height) {
        Target& target = m_Targets[m_TargetCount];
        target.m_Name = name;
        // Only the arrays are cleared.
        FrameBuffer::Info info;
        info.m_Width = width;
        info.m_Height = height;
        std::memset(info.m_ColorFormats, 0, sizeof(info.m_ColorFormats));
        info.m_DepthFormat = nn::gfx::ImageFormat_D24_Unorm_S8_Uint;
        info.m_HasColor = true;
        info.m_HasDepth = true;
        std::memset(info.m_MipCounts, 0, sizeof(info.m_MipCounts));
        info.m_MipCounts[0] = 1;
        info.m_ColorFormats[0] = nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm;
        info.m_ColorCount = 1;
        info.m_ArrayLength = 1;
        target.m_FrameBuffer = std::make_unique<FrameBuffer>(m_Manager);
        target.m_FrameBuffer->initialize(info, nullptr);
        m_Finalizer += target.m_FrameBuffer.get();
        m_TargetCount++;
    };
    addTarget("SlitTex", 215, 250);
    addTarget("256x256", 256, 256);
    addTarget("128x128", 128, 128);
}

CombineAlbedoScene::~CombineAlbedoScene() {}

/** Finalizes the states, then SceneObj::destroy; never deleted at once. */
bool CombineAlbedoScene::destroy() {
    m_Finalizer.finalize();
    SceneObj::destroy();
    return false;
}

/** Draws the scene outside the worker tasks. */
void CombineAlbedoScene::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
}

/** Collects the draw elements of the scene's models, also of those outside the view. */
void CombineAlbedoScene::prepareDraw() {
    m_Manager->m_UpdateFlags &= ~UPDATE_CULLS_MODELS;
    setRendererView();
    CollectModels(m_Models, m_ElementManager.get(), m_Pass, true);
    m_Manager->m_UpdateFlags |= UPDATE_CULLS_MODELS;
}

/** Makes the mips of the component's combined albedo with m_MipmapShader. */
void CombineAlbedoScene::_makeMipmap(CommandBuffer& buffer, const CombineAlbedoComponent* component) const {
    if (component->m_Core->m_Target.m_Texture->m_ViewCount <= 1) {
        return;
    }
    m_MipmapShader->m_Program->Load(&buffer.current());
    nn::gfx::DescriptorSlot source = component->m_Core->m_Target.m_Texture->getImageSlot(0);
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Compute, source, m_Sampler.m_Slot);
    for (s32 i = 1; i < 4; i++) {
        nn::gfx::DescriptorSlot image = component->m_Core->m_Target.m_Texture->getImageSlot(i);
        buffer.current().SetImage(i - 1, nn::gfx::ShaderStage_Compute, image);
    }
    s32 w = component->m_Core->m_Target.m_Width / 2;
    s32 h = component->m_Core->m_Target.m_Height / 2;
    s32 groupsX = (w + 7) / 8;
    s32 groupsY = (h + 7) / 8;
    buffer.current().Dispatch(groupsX, groupsY, 1);
}

namespace {

/**
 * Tells the renderer a scene is drawn (EVENT_BIND_TILE_LIGHTS) and binds the extra material buffer to the
 * pixel stage's storage slot 3, as SceneObj::drawMain does.
 */
// FAKE: always_inline, so that it is inlined at every use.
static __attribute__((always_inline)) inline void BeginSceneDraw(CombineAlbedoScene* scene, CommandBuffer& buffer) {
    {
        SceneDrawEvent event;
        event.m_Buffer = &buffer;
        scene->m_Renderer->sendEvent(Renderer::EVENT_BIND_TILE_LIGHTS, &event);
    }
    ExtraMaterials* materials = scene->m_Manager->m_Renderer->m_ExtraMaterials.get();
    nn::gfx::GpuAddress address;
    materials->m_Buffer.getGpuAddress(&address);
    s32 current = buffer.m_Current;
    size_t size = materials->getSize();
    buffer.m_Buffers[current].SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, address, size);
}

// Clears the colour targets and the depth of the manager's shared frame buffer, which the albedo
// pass drew over.
#define CLEAR_SHARED_FRAMEBUFFER(managerExpr, buffer)                                      \
    do {                                                                                   \
        {                                                                                  \
            std::shared_ptr<FrameBuffer> frameBuffer = (managerExpr)->m_SharedFrameBuffer; \
            frameBuffer->clearColors(buffer);                                              \
        }                                                                                  \
        {                                                                                  \
            std::shared_ptr<FrameBuffer> frameBuffer = (managerExpr)->m_SharedFrameBuffer; \
            frameBuffer->clearDepthStencil(buffer);                                        \
        }                                                                                  \
    } while (0)

}  // namespace

/**
 * The albedo pass: every model that combines albedo is drawn into its own target (_drawCore), then the shared
 * frame buffer the scene drew over is cleared again.
 */
bool CombineAlbedoScene::drawMain(CommandBuffer& buffer, int taskIndex) {
    BeginSceneDraw(this, buffer);
    if (_drawCore(buffer, taskIndex, false, false)) {
        CLEAR_SHARED_FRAMEBUFFER(m_Manager, buffer);
    }
    return true;
}

/**
 * The shading pass of the models that combine albedo, for ShadingCombineAlbedoScene: the same as drawMain
 * with the shading variant of the core pass.
 */
void CombineAlbedoScene::drawShading(CommandBuffer& buffer, int taskIndex) {
    s32 clamped = std::max(taskIndex, 0);
    BeginSceneDraw(this, buffer);
    if (_drawCore(buffer, clamped, true, false)) {
        CLEAR_SHARED_FRAMEBUFFER(m_Manager, buffer);
    }
}

/** The component called `name` of the first visible model that has one, or null. */
const CombineAlbedoComponent* CombineAlbedoScene::findComponent(std::string_view name) const {
    for (ModelObj* model : m_Models) {
        if (model->isHidden()) {
            continue;
        }
        const CombineAlbedoComponent* component = FindComponent<CombineAlbedoComponent>(model);
        if (component != nullptr && std::string_view(component->m_Name) == name) {
            return component;
        }
    }
    return nullptr;
}

}  // namespace gfx
