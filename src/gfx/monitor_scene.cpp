// gfx::MonitorScene: a scene drawn into the texture of a monitor. Keep the functions in this order: the names
// of the file's lambdas are numbered by it.

#include "gfx/monitor_scene.h"

#include <atomic>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/extra_materials.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/model_obj.h"
#include "gfx/task.h"
#include "gfx/texture.h"
#include "gfx/update_obj.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(MonitorScene, m_Target) == 0x6e8, "");
static_assert(offsetof(MonitorScene, m_SourceScene) == 0x780, "");
static_assert(offsetof(MonitorScene, m_Enable) == 0x788, "");

namespace {

/** Gives `camera`'s view to `manager` (as gfx::SceneObj::_update does). */
void SetElementView(element::Manager* manager, const Camera* camera, bool usesMatrices) {
    if (usesMatrices) {
        manager->m_ViewMode = element::Manager::VIEW_MODE_MATRIX;
        if (camera != nullptr) {
            nn::util::MatrixRowMajor4x4fType viewProj;
            viewProj._m = nn::util::neon::MatrixMultiply4x3(camera->m_ViewMtx._m, camera->m_ProjMtx._m);
            nn::util::MatrixStore(&manager->m_ViewProjMtx, viewProj);
        }
    } else {
        auto* view = camera->m_View;
        manager->m_ViewMode = element::Manager::VIEW_MODE_EYE;
        manager->m_Eye = view->m_Eye;
    }
}

/** Whether the scene draws its depth before its colours, as SceneObj::drawsDepthFirst says. */
// FAKE: a copy of that function with its tests in another order.
bool DrawsDepthFirst(const MonitorScene* scene) {
    bool docked = scene->m_Manager->m_IsDocked;
    u64 flags = scene->m_Renderer->m_OptimizationFlags;
    if (docked) {
        if ((flags & Renderer::OPTIMIZATION_DEPTH_FIRST_DOCKED) == 0) {
            return false;
        }
    } else if ((flags & Renderer::OPTIMIZATION_DEPTH_FIRST_HANDHELD) == 0) {
        return false;
    }
    return scene->m_SubElementManager != nullptr && !scene->m_UsesSharedTarget && scene->m_ModelScene == nullptr;
}

/** Runs `function` for every update object on the worker pool, and waits for the end. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) inline void RunUpdate(const std::vector<UpdateObj*>&, const WorkerFunction& function) {
    std::atomic<int> counter(0);
    std::atomic<int>* shared = &counter;
    WorkerPool* pool = g_WorkerPool;
    size_t count = pool->m_Workers.size();
    if (count != 0) {
        for (size_t i = 0; i < count; i++) {
            Worker* worker = pool->m_Workers[i].get();
            worker->m_Idle.wait();
            worker->m_Function = &function;
            worker->m_Counter = &counter;
            worker->m_Idle.clear();
            worker->m_Start.signal();
        }
    } else {
        // FAKE: FAKE_VALUE has no effect; it keeps the order of the code.
        FAKE_VALUE(shared);
    }
    function(shared);
    g_WorkerPool->waitIdle();
}

/** Runs `function` on every worker thread and this one, to update the models, and waits for them all. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) inline void RunUpdate(const std::vector<ModelObj*>&, const WorkerFunction& function) {
    WorkerPool::run(function);
}

/** Runs `function` on every worker thread and this one with the caller's `counter`, and waits for them all. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) inline void RunWithCounter(const WorkerFunction& function, std::atomic<int>& counter) {
    std::atomic_init(&counter, 0);
    g_WorkerPool->start(&function, &counter);
    function(&counter);
    g_WorkerPool->waitIdle();
}

}  // namespace
/** Draws the scene's elements into m_Target. */
void MonitorScene::draw(CommandBuffer& buffer) {
    if (!m_Enable) {
        return;
    }
    if (m_ModelScene == nullptr) {
        setRendererView();
        util::Collect(m_Models, m_ElementManager.get(), static_cast<CollectType>(m_Pass), true);
    }
    if ((m_CollectMask & (element::COLLECT_LAYER | element::COLLECT_AFTER_PP)) != 0) {
        {
            SceneDrawEvent event = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {}, 0, &buffer};
            m_Renderer->sendEvent(Renderer::EVENT_BIND_TILE_LIGHTS, &event);
        }
        ExtraMaterials* materials = m_Manager->m_Renderer->m_ExtraMaterials.get();
        nn::gfx::GpuAddress address;
        materials->m_Buffer.getGpuAddress(&address);
        s32 current = buffer.m_Current;
        size_t size = materials->getSize();
        buffer.m_Buffers[current].SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, address, size);
    }
    {
        nn::gfx::GpuAddress address;
        m_Camera->m_Uniform.getGpuAddress(&address);
        nn::gfx::CommandBuffer& current = buffer.current();
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    }
    {
        const nn::gfx::ColorTargetView* target = m_Target.m_Texture->m_Targets.get();
        buffer.current().ClearColor(m_Target.m_Texture->m_Targets.get(), 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
        buffer.current().SetRenderTargets(1, &target, nullptr);
    }
    f32 width = static_cast<f32>(m_Target.m_Width);
    f32 height = static_cast<f32>(m_Target.m_Height);
    m_Manager->setViewport(buffer, width, height);

    element::Manager* elements = m_ElementManager.get();
    if (m_Pass == COLLECT_TYPE_UNSORTED) {
        elements->pickup([this](const element::Element* e) { return (e->m_CollectType & m_CollectMask) != 0; },
                         element::Manager::PICKUP_SORTED);
    } else {
        elements->pickup(
            [this](const element::Element* e) {
                return (e->m_CollectType & m_CollectMask) != 0 &&
                       static_cast<u32>(e->m_RenderCategory) <= RENDER_CATEGORY_DRAWN_WITH_SCENE_LAST &&
                       ((RENDER_CATEGORIES_DRAWN_WITH_SCENE >> e->m_RenderCategory) & 1) != 0;
            },
            // Sorted by blend rank, the opaque front to back and the blended back to front.
            [](const element::Element* a, const element::Element* b) {
                u32 rankA = a->getBlendRank();
                u32 rankB = b->getBlendRank();
                if (rankA < rankB) {
                    return true;
                }
                if (rankA > rankB) {
                    return false;
                }
                if (rankA == 0) {
                    return a->m_Depth < b->m_Depth;
                }
                return a->m_Depth > b->m_Depth;
            });
    }

    if (DrawsDepthFirst(this)) {
        if (std::shared_ptr<FrameBuffer> frameBuffer = m_FrameBuffer.lock()) {
            DepthBuffer* shared = frameBuffer->m_SharedDepth;
            DepthBuffer* own = frameBuffer->m_Depth.get();
            nn::gfx::DepthStencilView* depth = FrameBuffer::SelectDepthTarget(own, shared);
            if (depth != nullptr) {
                nvnCommandBufferSetRenderTargets(buffer.currentNvn(), 0, nullptr, nullptr, depth->ToData()->pNvnTexture,
                                                 depth->ToData()->pNvnTextureView);
            }
        }
        m_DrawStep = SUB_RENDER_PASS_DEPTH;
        m_Renderer->clearDrawCache();
        m_SubElementManager->setDrawStep(m_DrawStep);
        {
            element::Manager* sub = m_SubElementManager.get();
            sub->m_List = reinterpret_cast<const element::List*>(&elements->m_Picked);
        }
        m_SubElementManager->drawPickedParallel(buffer, 0, MODEL_SHADER_AUTO);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        m_DrawStep = SUB_RENDER_PASS_COLOR;
        if (std::shared_ptr<FrameBuffer> frameBuffer = m_FrameBuffer.lock()) {
            SetRenderTargets(buffer, frameBuffer.get(),
                             FrameBuffer::SelectDepthTarget(frameBuffer->m_Depth.get(), frameBuffer->m_SharedDepth));
        }
    }
    m_Renderer->clearDrawCache();
    if (m_ModelScene == nullptr && (m_Manager->m_UpdateFlags & UPDATE_PARALLEL_ELEMENTS) != 0) {
        elements->setDrawStep(m_DrawStep);
        elements->drawPickedParallel(buffer, 0, MODEL_SHADER_AUTO);
        if (m_DrawStep == SUB_RENDER_PASS_COLOR) {
            m_DrawStep = SUB_RENDER_PASS_ALL;
            elements->setDrawStep(SUB_RENDER_PASS_ALL);
        }
    } else {
        elements->drawPicked(buffer, 0, MODEL_SHADER_AUTO);
    }
}

/**
 * Updates the scene's objects and models on the worker pool, gives the element managers the camera's view and
 * binds m_Target to m_SourceScene's models.
 */
void MonitorScene::update() {
    if (!m_Enable) {
        return;
    }
    bool usesMatrices;
    element::Manager* sub;
    // FAKE: this scope ends between the two managers' views, which gives its counter a place on the stack of
    // its own.
    {
        std::atomic<int> worldCounter;
        // Updates the objects of a list, on the worker pool when `inParallel`.
        auto update = [](auto& objs, bool inParallel) {
            RunUpdate(objs, [&objs](std::atomic<int>* counter) {
                s32 next = (*counter)++;
                s32 index = 0;
                for (auto* obj : objs) {
                    if (index == next) {
                        obj->calc();
                        next = (*counter)++;
                    }
                    index++;
                }
            });
        };
        update(m_UpdateObjs, true);
        update(m_Models, true);
        if ((m_Manager->m_UpdateFlags & UPDATE_PARALLEL_CALC_WORLD) == 0) {
            for (ModelObj* model : m_Models) {
                model->calcWorld();
            }
        } else {
            RunWithCounter([this](std::atomic<int>* counter) {
                s32 next = (*counter)++;
                s32 index = 0;
                for (auto it = m_Models.begin(), end = m_Models.end(); it != end; ++it) {
                    if (index == next) {
                        (*it)->calcWorld();
                        next = (*counter)++;
                    }
                    index++;
                }
            },
                           worldCounter);
        }
        usesMatrices = m_UsesSharedTarget;
        SetElementView(m_ElementManager.get(), m_Camera, usesMatrices);
        sub = m_SubElementManager.get();
    }
    if (sub != nullptr) {
        SetElementView(sub, m_Camera, usesMatrices);
    }

    // The source scene's visible models show the texture in place of their albedo.
    SceneObj* source = m_SourceScene;
    source->waitUpdateTask();
    for (ModelObj* model : source->m_Models) {
        if ((model->m_HideFlags & RenderObj::HIDE_MASK) != 0) {
            continue;
        }
        ReplaceAlbedoComponent* component = FindComponent<ReplaceAlbedoComponent>(model);
        if (component != nullptr && component->m_State == 0) {
            nn::g3d::TextureRef texture = {m_Target.m_Texture->m_Views.get(), m_Target.m_TextureSlot};
            component->setTexture(texture);
        }
    }
}

/** Creates the 1280x720 texture the scene is drawn into, on the first call only. */
void MonitorScene::_setupResource() {
    if (m_Enable) {
        return;
    }
    m_Enable = true;
    m_Target.initialize(1280, 720, nn::gfx::ImageFormat_R11_G11_B10_Float, nullptr,
                        [](nn::gfx::SamplerInfo& info) {
                            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
                            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
                        });
}

MonitorScene::~MonitorScene() {}

/** Finalizes the texture, then the scene; false. */
bool MonitorScene::destroy() {
    if (m_Enable) {
        m_Target.finalize();
    }
    SceneObj::destroy();
    return false;
}

/** Updates the scene and the models that show it. */
void MonitorScene::calc() {
    update();
}

/** Has nothing to prepare. */
void MonitorScene::prepareDraw() {}

/** The width of the picture. */
f32 MonitorScene::getWidth() const {
    return 1280.0f;
}

/** The height of the picture. */
f32 MonitorScene::getHeight() const {
    return 720.0f;
}

}  // namespace gfx
