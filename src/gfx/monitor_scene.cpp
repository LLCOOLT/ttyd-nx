// gfx::MonitorScene.
//
// Lambda numbers: update's generic update lambda is $_0, draw's filters and sort $_1-$_3,
// update's world lambda $_4 and _setupResource's sampler setup $_5.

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

// Hands `camera`'s view to `manager` (as gfx::SceneObj::_update does; ThinLTO copies).
void SetElementView(element::Manager* manager, const Camera* camera, bool usesMatrices) {
    if (usesMatrices) {
        manager->m_ViewMode = 0;
        if (camera != nullptr) {
            nn::util::MatrixRowMajor4x4fType viewProj;
            viewProj._m = nn::util::neon::MatrixMultiply4x3(camera->m_ViewMtx._m, camera->m_ProjMtx._m);
            nn::util::MatrixStore(&manager->m_ViewProjMtx, viewProj);
        }
    } else {
        auto* view = camera->m_View;
        manager->m_ViewMode = 1;
        manager->m_Eye = view->m_Eye;
    }
}

// drawsDepthFirst() with the docked flag read before the renderer's flags (main loads the
// manager's byte first).
bool DrawsDepthFirst(const MonitorScene* scene) {
    bool docked = scene->m_Manager->m_IsDocked;
    u64 flags = scene->m_Renderer->m_DepthPrepassFlags;
    if (docked) {
        if ((flags & 1) == 0) {
            return false;
        }
    } else if ((flags & 2) == 0) {
        return false;
    }
    return scene->m_SubElementManager != nullptr && !scene->m_UsesSharedTarget && scene->m_ModelScene == nullptr;
}

// WorkerPool::run for the update objects, with WorkerPool::start written out.
// FAKE: always_inline, so that it is inlined at every use, as in main.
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
        // FAKE: keeps the empty-pool path a block of its own after the loop, so the jump-threaded
        // call block lands after the loop and falls into the call (as in wld::base).
        FAKE_VALUE(shared);
    }
    function(shared);
    g_WorkerPool->waitIdle();
}

// WorkerPool::run for the models.
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void RunUpdate(const std::vector<ModelObj*>&, const WorkerFunction& function) {
    WorkerPool::run(function);
}

// WorkerPool::run with the caller's counter.
__attribute__((always_inline)) inline void RunWithCounter(const WorkerFunction& function, std::atomic<int>& counter) {
    std::atomic_init(&counter, 0);
    g_WorkerPool->start(&function, &counter);
    function(&counter);
    g_WorkerPool->waitIdle();
}

}  // namespace
// 0x710095f9b8
void MonitorScene::draw(CommandBuffer& buffer) {
    if (!m_Enable) {
        return;
    }
    if (m_ModelScene == nullptr) {
        setRendererView();
        util::Collect(m_Models, m_ElementManager.get(), static_cast<CollectType>(m_Pass), true);
    }
    if ((m_CollectMask & 6) != 0) {
        {
            SceneDrawEvent event = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {}, 0, &buffer};
            m_Renderer->sendEvent(12, &event);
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
    if (m_Pass == 10) {
        // 0x71009605e0
        elements->pickup([this](const element::Element* e) { return (e->m_CollectType & m_CollectMask) != 0; }, 1);
    } else {
        elements->pickup(
            // The shader types 0, 2, 4, 0xf, 0x11-0x15, 0x1b, 0x20, 0x24, 0x25, 0x29 and 0x2a.
            // 0x71009606e0
            [this](const element::Element* e) {
                return (e->m_CollectType & m_CollectMask) != 0 && static_cast<u32>(e->m_ShaderType) <= 0x2a &&
                       ((0x631083e8015ull >> e->m_ShaderType) & 1) != 0;
            },
            // 0x71009607ec (by blend rank, the opaque front to back and the blended back to front)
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
            // Main never tests m_DepthBuffer here (no load of it) and loads the shared depth first.
            DepthBuffer* shared = frameBuffer->m_SharedDepth;
            DepthBuffer* own = frameBuffer->m_Depth.get();
            nn::gfx::DepthStencilView* depth = FrameBuffer::SelectDepthTarget(own, shared);
            if (depth != nullptr) {
                nvnCommandBufferSetRenderTargets(buffer.currentNvn(), 0, nullptr, nullptr, depth->ToData()->pNvnTexture,
                                                 depth->ToData()->pNvnTextureView);
            }
        }
        m_DrawStep = 1;
        m_Renderer->clearDrawCache();
        m_SubElementManager->setDrawStep(m_DrawStep);
        // FIXME: the picked list is handed over as a list.
        // Main reloads the sub manager for each use; the pointer loaded before the list's address
        // here sets main's register choice.
        {
            element::Manager* sub = m_SubElementManager.get();
            sub->m_List = reinterpret_cast<const element::List*>(&elements->m_Picked);
        }
        m_SubElementManager->drawPickedParallel(buffer, 0, 0x25);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        m_DrawStep = 2;
        if (std::shared_ptr<FrameBuffer> frameBuffer = m_FrameBuffer.lock()) {
            SetRenderTargets(buffer, frameBuffer.get(),
                             FrameBuffer::SelectDepthTarget(frameBuffer->m_Depth.get(), frameBuffer->m_SharedDepth));
        }
    }
    m_Renderer->clearDrawCache();
    if (m_ModelScene == nullptr && (m_Manager->m_UpdateFlags & 0x10) != 0) {
        elements->setDrawStep(m_DrawStep);
        elements->drawPickedParallel(buffer, 0, 0x25);
        if (m_DrawStep == 2) {
            m_DrawStep = 0;
            elements->setDrawStep(0);
        }
    } else {
        elements->drawPicked(buffer, 0, 0x25);
    }
}


void MonitorScene::update() {
    if (!m_Enable) {
        return;
    }
    bool usesMatrices;
    element::Manager* sub;
    // FAKE: this scope ends between the two managers' views, a block the optimiser copies into both
    // of the view's branches. With two ends the world run's counter keeps a stack slot of its own.
    {
        std::atomic<int> worldCounter;
        // 0x7100960194 (the update objects' copy of the worker lambda)
        // 0x71009602fc (the models' copy)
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
        if ((m_Manager->m_UpdateFlags & 8) == 0) {
            for (ModelObj* model : m_Models) {
                model->calcWorld();
            }
        } else {
            // 0x7100960474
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
            }, worldCounter);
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
        if ((model->m_HideFlags & 7) != 0) {
            continue;
        }
        ReplaceAlbedoComponent* component = FindComponent<ReplaceAlbedoComponent>(model);
        if (component != nullptr && component->m_State == 0) {
            nn::g3d::TextureRef texture = {m_Target.m_Texture->m_Views.get(), m_Target.m_TextureSlot};
            component->setTexture(texture);
        }
    }
}

// Creates the 1280x720 texture the scene is drawn into, on the first call only.
// 0x7100960998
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

// 0x7100960018 (the deleting destructor is 0x7100960064)
MonitorScene::~MonitorScene() {}

// 0x710095f338
bool MonitorScene::destroy() {
    if (m_Enable) {
        m_Target.finalize();
    }
    SceneObj::destroy();
    return false;
}

// Updates the scene and the models that show it.
// 0x710095f38c
void MonitorScene::calc() {
    update();
}

// Has nothing to prepare.
// 0x710095f9b4
void MonitorScene::prepareDraw() {}


// 0x7100960000
f32 MonitorScene::getWidth() const {
    return 1280.0f;
}

// The height of the picture.
// 0x710096000c
f32 MonitorScene::getHeight() const {
    return 720.0f;
}

}  // namespace gfx
