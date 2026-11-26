// wld::GfxObj, the world's graphics (see include/wld/gfx_obj.h).

#include "wld/gfx_obj.h"

#include <algorithm>
#include <string>
#include <vector>

#include "eft/manager.h"
#include "gfx/camera.h"
#include "gfx/combine_albedo_scene.h"
#include "gfx/decal_renderer.h"
#include "gfx/depth_shadow_obj.h"
#include "gfx/effect_draw_obj.h"
#include "gfx/element.h"
#include "gfx/gi_volumes.h"
#include "gfx/grass_draw_obj.h"
#include "gfx/pera_obj_shadow.h"
#include "gfx/planar_shadow_receiver.h"
#include "gfx/shadow_receiver.h"
#include "gfx/ssao_obj.h"
#include "gfx/tile_based_obj.h"
#include "gfx/script_targets.h"
#include "gfx/manager.h"
#include "gfx/memory_pool_set.h"
#include "gfx/post/dof.h"
#include "gfx/scene_obj.h"
#include "gfx/texture.h"
#include "gfx/transfer_obj.h"

namespace wld {

// The names of the render objects initialize created, in order (0x71025250c8).
static std::vector<std::string> s_RenderObjNames;

GfxObj::~GfxObj() {}

void GfxObj::createMemoryPoolSet(Category category) {
    std::unique_ptr<gfx::MemoryPoolSet, std::function<void(gfx::MemoryPoolSet*)>>& set =
        m_MemoryPoolSets[category];
    if (set) {
        set.reset();
    }
    std::string name = "undefined";
    switch (category) {
    case CATEGORY_FLD:
        name = "fld";
        break;
    case CATEGORY_BTL:
        name = "btl";
        break;
    }
    gfx::Manager* manager = gfx::g_Manager;
    set.reset(new gfx::MemoryPoolSet(manager));
    set.get_deleter() = [](gfx::MemoryPoolSet* pools) { gfx::g_Manager->delayDelete(pools); };
    gfx::MemoryPoolSet* pools = set.get();
    pools->m_Name = name.c_str();
    pools->addPool(0x2000000);
    pools->m_Mode = 2;
    // Hand the set to the category's scenes.
    gfx::MemoryPoolSet* current = m_MemoryPoolSets[category].get();
    switch (category) {
    case CATEGORY_BTL:
        m_Scenes[1].m_SceneObj->m_MemoryPoolSet = current;
        m_Scenes[1].m_SceneObj2d->m_MemoryPoolSet = current;
        m_Scenes[1].m_Scene2dEarly->m_MemoryPoolSet = current;
        break;
    case CATEGORY_FLD:
        m_Scenes[0].m_SceneObj->m_MemoryPoolSet = current;
        m_Scenes[0].m_Scene2dAfter->m_MemoryPoolSet = current;
        m_Scenes[0].m_SceneObj2d->m_MemoryPoolSet = current;
        m_Scenes[0].m_Scene2dEarly->m_MemoryPoolSet = current;
        m_CombineAlbedoScene->m_MemoryPoolSet = current;
        break;
    }
}

// Incomplete: only the colour buffers and the parts that create the std::function members are
// written; the cameras, the scenes and most render objects are not.
void GfxObj::initialize() {
    std::string empty = "";
    m_RenderParamsIds[0] = empty;
    m_RenderParamsIds[1] = empty;
    gfx::Manager* manager = gfx::g_Manager;
    s_RenderObjNames.clear();

    manager->createColorBuffer(
        "full_r10g10b10a2", 1600, 900, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm,
        [](gfx::ColorBuffer* buffer, s32 width, s32 height) { buffer->resize(width, height); },
        [](gfx::TextureInitArg& arg) { arg.m_MultisampleCount = 4; }, nullptr);
    manager->createColorBuffer(
        "capture_r10g10b10a2", 1600, 900, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm,
        [](gfx::ColorBuffer* buffer, s32 width, s32 height) { buffer->resize(width, height); }, nullptr,
        [this](gfx::ColorBuffer* buffer, s32 width, s32 height, gfx::CommandBuffer& cmd, s32 mode) {
            return copyCapture(buffer, width, height, cmd, mode);
        });
    manager->createColorBuffer(
        "capture_r10g10b10a2-1", 1600, 900, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm,
        [](gfx::ColorBuffer* buffer, s32 width, s32 height) { buffer->resize(width, height); }, nullptr,
        [this](gfx::ColorBuffer* buffer, s32 width, s32 height, gfx::CommandBuffer& cmd, s32 mode) {
            return copyCapture(buffer, width, height, cmd, mode);
        });
    manager->createColorBuffer(
        "pre_hud", 1920, 1080, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm,
        [](gfx::ColorBuffer* buffer, s32, s32) {
            bool docked = gfx::g_Manager->m_IsDocked;
            buffer->resize(docked ? 1920 : 1280, docked ? 1080 : 720);
        },
        nullptr, nullptr);

    gfx::Renderer* renderer = manager->m_Renderer;

    s_RenderObjNames.emplace_back("EventDOF_ForwardDefault");
    gfx::TransferObj* eventDofForward = new gfx::TransferObj(*manager);
    renderer->add(eventDofForward, "EventDOF_ForwardDefault", 0x87);
    gfx::post::EventDof* eventDof = m_EventDof;
    eventDofForward->setDraw([eventDof](gfx::CommandBuffer& cmd) {
        if (eventDof->m_IgnoresTranslucent) {
            eventDof->Dof::draw(cmd);
        }
    });

    s_RenderObjNames.emplace_back("ApplyProbeShadow");
    gfx::TransferObj* applyProbeShadow = new gfx::TransferObj(*manager);
    renderer->add(applyProbeShadow, "ApplyProbeShadow", 0);
    gfx::GIVolumes* giVolumes = m_GIVolumes;
    applyProbeShadow->setDraw([giVolumes](gfx::CommandBuffer& cmd) { giVolumes->applyProbeShadow(cmd); });

    // Incomplete: the box of the map's collision is not mapped.
    m_DynamicObjShadow->m_GetCastBox = [](nn::util::Vector3f& min, nn::util::Vector3f& max) { return false; };

    m_PlayerSilhouette->m_PreDraw = [this](gfx::CommandBuffer& cmd) {
        if (m_EftDeferred->isHidden()) {
            return;
        }
        m_EftDeferred->m_DrawsFromHook = true;
        eft::g_Manager->setCamera(m_EftDeferred->m_Camera->m_ViewMtx, m_EftDeferred->m_Camera->m_ProjMtx,
                                  m_EftDeferred->m_Camera->m_View, m_EftDeferred->m_Camera->m_Projection->m_Near,
                                  m_EftDeferred->m_Camera->m_Projection->m_Far);
        eft::Manager* manager = eft::g_Manager;
        if (manager->m_HasStreamOut) {
            manager->m_System->DispatchStreamOutEmitters(&cmd.current(), nullptr, 0xffffffff);
            manager->m_HasStreamOut = false;
        }
        eft::g_Manager->draw(&cmd.current(), 0x40, false, m_EftDeferred);
        m_EftDeferred->m_DrawsFromHook = false;
    };
    m_PlayerSilhouette->m_GetScreenPos = [this](s32& x, s32& y) {
        math::Vec3 screen;
        math::Vec3 world = gfx::g_Manager->m_Renderer->m_PlayerPosition + math::Vec3(0.0f, 2.0f, 0.0f);
        math::Vec3 pos(1920.0f, 1080.0f, 1.0f);
        if (getCamera3d()->calcScreenPos(&screen, world)) {
            pos = math::Vec3(960.0f * vgetq_lane_f32(screen._v, 0) + 960.0f,
                             540.0f - 540.0f * vgetq_lane_f32(screen._v, 1), 0.0f);
        }
        x = vgetq_lane_f32(pos._v, 0) / 1920.0f * gfx::g_Manager->m_Width;
        y = (vgetq_lane_f32(pos._v, 1) / -1080.0f + 1.0) * gfx::g_Manager->m_Height;
        s32 width = gfx::g_Manager->m_Width;
        x = std::max(x, 0) < width ? std::max(x, 0) : width - 1;
        s32 height = gfx::g_Manager->m_Height;
        y = std::max(y, 0) < height ? std::max(y, 0) : height - 1;
    };

    s_RenderObjNames.emplace_back("DeferredDecalForReceiver");
    gfx::TransferObj* decalForReceiver = new gfx::TransferObj(*manager);
    renderer->add(decalForReceiver, "DeferredDecalForReceiver", 0x20);
    decalForReceiver->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_DEFAULT, true, false, nullptr);
    });

    s_RenderObjNames.emplace_back("DeferredDecalAfterGrass");
    gfx::TransferObj* decalAfterGrass = new gfx::TransferObj(*manager);
    renderer->add(decalAfterGrass, "DeferredDecalAfterGrass", 0x22);
    decalAfterGrass->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        if (!deferredDecal->isHidden()) {
            deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_AFTER_GRASS, false, false, nullptr);
        }
    });

    s_RenderObjNames.emplace_back("AR_ApplyProbeShadow");
    gfx::TransferObj* arApplyProbeShadow = new gfx::TransferObj(*manager);
    renderer->add(arApplyProbeShadow, "AR_ApplyProbeShadow", 0x5f);
    arApplyProbeShadow->setDraw([giVolumes = m_GIVolumes](gfx::CommandBuffer& cmd) { giVolumes->applyProbeShadow(cmd); });

    s_RenderObjNames.emplace_back("AR_DeferredDecal");
    gfx::TransferObj* arDeferredDecal = new gfx::TransferObj(*manager);
    renderer->add(arDeferredDecal, "AR_DeferredDecal", 0x5f);
    arDeferredDecal->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_DEFAULT, false, true, nullptr);
    });

    s_RenderObjNames.emplace_back("AR_OverWriteColor");
    gfx::TransferObj* arOverWriteColor = new gfx::TransferObj(*manager);
    renderer->add(arOverWriteColor, "AR_OverWriteColor", 0x5f);
    arOverWriteColor->setDraw([overWriteColor = m_OverWriteColor](gfx::CommandBuffer& cmd) {
        if (overWriteColor->m_Manager->m_Renderer->m_HasAfterReflection) {
            overWriteColor->_drawCore(cmd, true);
        }
    });

    s_RenderObjNames.emplace_back("AR_SSAO");
    gfx::TransferObj* arSsao = new gfx::TransferObj(*manager);
    renderer->add(arSsao, "AR_SSAO", 0x5f);
    arSsao->setDraw([ssao = m_Ssao](gfx::CommandBuffer& cmd) {
        if (ssao->m_Manager->m_Renderer->m_HasAfterReflection) {
            ssao->drawEx(cmd, true);
        }
    });

    s_RenderObjNames.emplace_back("AR_ShadowReceiver");
    gfx::TransferObj* arShadowReceiver = new gfx::TransferObj(*manager);
    renderer->add(arShadowReceiver, "AR_ShadowReceiver", 0x5f);
    arShadowReceiver->setDraw([shadowReceiver = m_ShadowReceiver](gfx::CommandBuffer& cmd) {
        if (shadowReceiver->m_Manager->m_Renderer->m_HasAfterReflection) {
            shadowReceiver->drawEx(cmd, -1, true);
        }
    });

    s_RenderObjNames.emplace_back("AR_ShadowDecal");
    gfx::TransferObj* arShadowDecal = new gfx::TransferObj(*manager);
    renderer->add(arShadowDecal, "AR_ShadowDecal", 0x5f);
    arShadowDecal->setDraw([shadowDecal = m_ShadowDecal](gfx::CommandBuffer& cmd) {
        if (shadowDecal->m_Manager->m_Renderer->m_HasAfterReflection) {
            shadowDecal->drawShadow(cmd, true);
        }
    });

    s_RenderObjNames.emplace_back("AR_PeraObjShadow");
    gfx::TransferObj* arPeraObjShadow = new gfx::TransferObj(*manager);
    renderer->add(arPeraObjShadow, "AR_PeraObjShadow", 0x5f);
    gfx::PeraObjShadow* peraObjShadow = m_PeraObjShadow;
    arPeraObjShadow->setDraw([peraObjShadow](gfx::CommandBuffer& cmd) {
        gfx::PeraObjShadow* shadow = peraObjShadow;
        if (shadow->m_Manager->m_Renderer->m_HasAfterReflection) {
            shadow->_drawCore(cmd, -1, true);
            shadow->drawPost(cmd);
        }
    });
    arPeraObjShadow->setDrawMain([peraObjShadow](gfx::CommandBuffer& cmd, int taskIndex) {
        if (peraObjShadow->m_Manager->m_Renderer->m_HasAfterReflection) {
            peraObjShadow->_drawCore(cmd, taskIndex, true);
        }
        return true;
    });
    arPeraObjShadow->setDrawPost([peraObjShadow](gfx::CommandBuffer& cmd) { peraObjShadow->drawPost(cmd); });

    s_RenderObjNames.emplace_back("AR_DeferredShading");
    gfx::TransferObj* arDeferredShading = new gfx::TransferObj(*manager);
    renderer->add(arDeferredShading, "AR_DeferredShading", 0x5f);
    arDeferredShading->setDraw([deferredShading = m_DeferredShading](gfx::CommandBuffer& cmd) {
        if (deferredShading->m_Manager->m_Renderer->m_HasAfterReflection) {
            deferredShading->drawEx(cmd, true);
        }
    });

    s_RenderObjNames.emplace_back("AR_PostLightingDecal");
    gfx::TransferObj* arPostLightingDecal = new gfx::TransferObj(*manager);
    renderer->add(arPostLightingDecal, "AR_PostLightingDecal", 0x5f);
    arPostLightingDecal->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_POST_LIGHTING, false, true, nullptr);
    });

    s_RenderObjNames.emplace_back("PostReflectionDecal");
    gfx::TransferObj* postReflectionDecal = new gfx::TransferObj(*manager);
    renderer->add(postReflectionDecal, "PostReflectionDecal", 0x5f);
    postReflectionDecal->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_POST_REFLECTION, false, false, nullptr);
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_POST_REFLECTION, true, false, nullptr);
    });

    s_RenderObjNames.emplace_back("KururinDecal");
    gfx::TransferObj* kururinDecal = new gfx::TransferObj(*manager);
    renderer->add(kururinDecal, "KururinDecal", 0x5f);
    kururinDecal->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        if (!deferredDecal->isHidden()) {
            deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_KURURIN, false, false, nullptr);
        }
    });

    s_RenderObjNames.emplace_back("ForwardDecal");
    gfx::TransferObj* forwardDecal = new gfx::TransferObj(*manager);
    renderer->add(forwardDecal, "ForwardDecal", 0x88);
    forwardDecal->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_FORWARD, false, false, nullptr);
    });

    s_RenderObjNames.emplace_back("PostLightingDecal");
    gfx::TransferObj* postLightingDecal = new gfx::TransferObj(*manager);
    renderer->add(postLightingDecal, "PostLightingDecal", 0x51);
    postLightingDecal->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_POST_LIGHTING, false, false, nullptr);
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_POST_LIGHTING, true, false, nullptr);
    });

    gfx::EventFilter* eventFilter = m_EventFilter;

    s_RenderObjNames.emplace_back("EventFilterForOpaque");
    gfx::TransferObj* filterForOpaque = new gfx::TransferObj(*manager);
    renderer->add(filterForOpaque, "EventFilterForOpaque", 0x80);
    filterForOpaque->setDraw([eventFilter](gfx::CommandBuffer& cmd) {
        switch (eventFilter->m_PassMode) {
        case 0:
        case 2:
        case 3:
            break;
        default:
            eventFilter->m_DrawStage = 1;
            eventFilter->drawCore(cmd);
            break;
        }
    });

    s_RenderObjNames.emplace_back("EventFilterAfterPP");
    gfx::TransferObj* filterAfterPP = new gfx::TransferObj(*manager);
    renderer->add(filterAfterPP, "EventFilterAfterPP", 0xd1);
    filterAfterPP->setDraw([eventFilter](gfx::CommandBuffer& cmd) {
        if (eventFilter->m_PassMode == 2) {
            eventFilter->m_DrawStage = 0;
            eventFilter->drawCore(cmd);
        }
    });

    s_RenderObjNames.emplace_back("EventFilterForEftForwardDefault");
    gfx::TransferObj* filterForEft = new gfx::TransferObj(*manager);
    renderer->add(filterForEft, "EventFilterForEftForwardDefault", 0x8f);
    filterForEft->setDraw([eventFilter](gfx::CommandBuffer& cmd) {
        if (eventFilter->m_PassMode == 3) {
            eventFilter->m_DrawStage = 0;
            eventFilter->drawCore(cmd);
        }
    });

    m_DynamicObjShadow->m_ExtraCasters[1] = [this](gfx::CommandBuffer& cmd) {
        if (m_Grass->isHidden()) {
            return false;
        }
        return m_Grass->drawShadowCaster(cmd, false);
    };
    m_DynamicObjShadow->m_ExtraCasters[4] = [this](gfx::CommandBuffer& cmd) {
        if (m_Grass->isHidden()) {
            return false;
        }
        return m_Grass->drawShadowCaster(cmd, true);
    };

    // Incomplete: the deferred coating's draw hooks are not mapped.
    m_FldAfterPP->m_DrawHook = [deferredCoating = m_DeferredCoating](gfx::CommandBuffer& cmd) {};
    m_BtlAfterPP->m_DrawHook = [deferredCoating = m_DeferredCoating](gfx::CommandBuffer& cmd) {};

    m_Scenes[0].m_SceneObj2d->m_ElementManager->m_DrawHook =
        [this](gfx::CommandBuffer& cmd, const gfx::element::Element* element, gfx::SubRenderPass pass) {
            if (pass != gfx::SUB_RENDER_PASS_DEPTH && element->m_ShaderType == 0x31 && element->m_SortOrder == 0) {
                m_PlanarShadowReceiver2d->drawEx(cmd);
            }
        };
}

bool GfxObj::copyCapture(gfx::ColorBuffer* buffer, s32 width, s32 height, gfx::CommandBuffer& cmd, s32 mode) {
    gfx::ColorBuffer* full = gfx::g_Manager->findColorBuffer("full_r10g10b10a2");
    if (full == nullptr) {
        return false;
    }
    switch (mode) {
    case 0: {
        nn::gfx::Texture* dst = full->m_Texture.get();
        nn::gfx::Texture* src = buffer->m_Texture.get();
        nn::gfx::TextureCopyRegion srcRegion;
        srcRegion.SetDefault();
        srcRegion.SetWidth(buffer->m_Info->GetWidth());
        srcRegion.SetHeight(buffer->m_Info->GetHeight());
        nn::gfx::TextureCopyRegion dstRegion;
        dstRegion.SetDefault();
        dstRegion.SetWidth(full->m_Info->GetWidth());
        dstRegion.SetHeight(full->m_Info->GetHeight());
        cmd.current().BlitImage(dst, dstRegion, src, srcRegion, 0);
        return true;
    }
    case 1:
        buffer->resize(width, height);
        return true;
    case 2: {
        nn::gfx::Texture* dst = buffer->m_Texture.get();
        nn::gfx::Texture* src = full->m_Texture.get();
        nn::gfx::TextureCopyRegion srcRegion;
        srcRegion.SetDefault();
        srcRegion.SetWidth(full->m_Info->GetWidth());
        srcRegion.SetHeight(full->m_Info->GetHeight());
        nn::gfx::TextureCopyRegion dstRegion;
        dstRegion.SetDefault();
        dstRegion.SetWidth(buffer->m_Info->GetWidth());
        dstRegion.SetHeight(buffer->m_Info->GetHeight());
        cmd.current().BlitImage(dst, dstRegion, src, srcRegion, 0);
        return false;
    }
    }
    return false;
}

void GfxObj::changeRenderParams(const char* id, bool inheritProbe) {
    gfx::g_Manager->m_Renderer->loadRenderParams(id, true, inheritProbe);
    m_RenderParamsIds[m_SceneIndex] = id;
}

void GfxObj::beginOtherRenderParams(const char* id, bool inheritProbe) {
    gfx::g_Manager->m_Renderer->clearOtherRenderParams();
    gfx::g_Manager->m_Renderer->loadRenderParams(id, true, inheritProbe);
}

// Runs `func` on `obj` if there is one.
template <class T>
static void Apply(T* obj, const std::function<void(T&)>& func) {
    if (obj != nullptr) {
        func(*obj);
    }
}

void GfxObj::applyEventFog(const std::function<void(gfx::EventFog&)>& func) {
    Apply(m_EventFog, func);
}

void GfxObj::applyEventDof(const std::function<void(gfx::post::EventDof&)>& func) {
    Apply(m_EventDof, func);
}

void GfxObj::applyBloom(const std::function<void(gfx::post::Bloom&)>& func) {
    Apply(m_Bloom, func);
}

void GfxObj::applyDistortionFilter(const std::function<void(gfx::EventDistortionFilter&)>& func) {
    Apply(m_DistortionFilter, func);
}

void GfxObj::applyRadialBlurFilter(const std::function<void(gfx::EventRadialBlurFilter&)>& func) {
    Apply(m_RadialBlurFilter, func);
}

void GfxObj::applyMonitorFilter(const std::function<void(gfx::EventMonitorFilter&)>& func) {
    Apply(m_MonitorFilter, func);
}

void GfxObj::applyGlowFilter(const std::function<void(gfx::GlowFilter&)>& func) {
    Apply(m_GlowFilter, func);
}

}  // namespace wld
