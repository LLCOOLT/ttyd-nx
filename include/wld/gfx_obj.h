#pragma once

// wld::GfxObj (RTTI name, 0x550 bytes): the world's graphics, which creates the render objects of
// the field and battle scenes and keeps the ones the scripts drive (GfxObj::initialize,
// 0x710035960c, names the cameras and scenes "camera3d", "camera3dOrtho", "fldScene3d",
// "btlCamera3d", ...). Only the members the cam and gfx natives use are mapped; their names are
// invented (NAME_PROVENANCE.md).

#include <functional>
#include <memory>
#include <string>

#include "gfx/event_distortion_filter.h"
#include "gfx/event_filters.h"
#include "gfx/exponential_fog.h"
#include "gfx/light_base.h"
#include "gfx/post/bloom.h"
#include "gfx/post/dof.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "types.h"

namespace gfx {
class Camera;
class ColorBuffer;
class CommandBuffer;
class DecalRenderer;
class DecalRendererOnShadow;
class DeferredCoating;
class DepthShadowObj;
class EffectDrawObj;
class GIVolumes;
class GrassDrawObj;
class MemoryPoolSet;
class OverWriteColor;
class PeraObjShadow;
class PlanarShadowReceiver;
class SceneObjAfterPP;
class ShadowReceiver;
class SsaoObj;
class TileBasedObj;
class CombineAlbedoScene;
}  // namespace gfx

namespace wld {

class GfxObj {
public:
    // What the world keeps for each of its two scenes, the field's (0) and a battle's (1).
    struct Scene {
        gfx::Camera* m_Camera3d;    // 0x00
        gfx::SceneObj* m_SceneObj;  // 0x08: the scene object the models are drawn by ("fldScene3d")
        u8 pad_10[0x40 - 0x10];
        gfx::Camera* m_Camera2dEarly;      // 0x40
        gfx::SceneObj* m_Scene2dEarly;     // 0x48: "fldScene2dEarly"
        u8 pad_50[0x60 - 0x50];
        // The orthographic camera and the 2D scene ("fldScene2d", "btlScene2d") the HUD draws in.
        gfx::Camera* m_Camera2d;           // 0x60: "camera2d"
        gfx::SceneObj* m_SceneObj2d;       // 0x68
        u8 pad_70[0x80 - 0x70];
        gfx::Camera* m_Camera2dAfter;      // 0x80: "camera2dAfter"
        gfx::SceneObj* m_Scene2dAfter;     // 0x88: "fldScene2dAfter"
        u8 pad_90[0xa0 - 0x90];
    };

    // Which scene a memory pool set serves.
    enum Category : s32 {
        CATEGORY_FLD = 0,
        CATEGORY_BTL = 1,
    };

    virtual ~GfxObj();  // 0x7100359358

    // Creates the cameras, scenes and render objects of the world and the shared colour buffers
    // (0x710035960c).
    void initialize();
    // Undoes what a game set up in the graphics (0x71003626a4; not decompiled yet).
    void finalize();
    // Replaces the memory pool set of `category` with a new one and hands it to the category's
    // scenes (0x7100363cb0).
    void createMemoryPoolSet(Category category);
    // What the capture buffers' copy function does (initialize's colour buffers): mode 0 copies
    // `buffer` into "full_r10g10b10a2" (true), 2 the other way (false), 1 resizes `buffer` (true)
    // (0x7100363f38).
    static bool copyCapture(gfx::ColorBuffer* buffer, s32 width, s32 height, gfx::CommandBuffer& cmd,
                            s32 mode);

    // The scene the lights are added to (0 or 1; which one is current is m_SceneIndex).
    static const s32 SCENE_COUNT = 2;

    // Run `func` on the event filter if the world has one; the gfx natives change the filters this
    // way. Defined in src/wld/gfx_obj.cpp: link-time optimisation inlines them into the natives
    // after those were optimised, which leaves the std::function's destroy call in place.
    void applyEventFog(const std::function<void(gfx::EventFog&)>& func);
    void applyEventDof(const std::function<void(gfx::post::EventDof&)>& func);
    void applyBloom(const std::function<void(gfx::post::Bloom&)>& func);
    void applyDistortionFilter(const std::function<void(gfx::EventDistortionFilter&)>& func);
    void applyRadialBlurFilter(const std::function<void(gfx::EventRadialBlurFilter&)>& func);
    void applyMonitorFilter(const std::function<void(gfx::EventMonitorFilter&)>& func);
    void applyGlowFilter(const std::function<void(gfx::GlowFilter&)>& func);

    // The light group of the current scene.
    gfx::LightGroup* getLightGroup() const { return m_LightGroups[m_SceneIndex].get(); }

    // Loads the render parameters `id` ahead of their use (0x7100363368).
    void preLoadRenderParams(const char* id);
    // Switches to the render parameters `id` (0x7100363504).
    void changeRenderParams(const char* id, bool inheritProbe);
    // Starts using the render parameters `id` until EndOtherRenderParams (0x7100363638).
    void beginOtherRenderParams(const char* id, bool inheritProbe);
    // Loads the render settings `id` into scene `scene` (gmap::LoadSettings; 0x7100363754).
    u32 loadSettings(s32 scene, const char* id, const void* data, bool keep);

    // Ends the event filter (0x7100362bd0).
    void endFilter();

    // The scene object of the scene in use.
    gfx::SceneObj* getSceneObj() const { return m_SceneIndex ? m_Scenes[1].m_SceneObj : m_Scenes[0].m_SceneObj; }

    // The 3D camera of the scene in use (the cam natives select it rather than index).
    gfx::Camera* getCamera3d() const { return m_SceneIndex ? m_Scenes[1].m_Camera3d : m_Scenes[0].m_Camera3d; }

    u8 pad_8[0x18 - 0x8];
    Scene m_Scenes[SCENE_COUNT];                         // 0x018
    u8 pad_158[0x1a0 - 0x158];
    gfx::CombineAlbedoScene* m_CombineAlbedoScene;       // 0x1a0: "combineAlbedoScene"
    u8 pad_1a8[0x1b0 - 0x1a8];
    gfx::EffectDrawObj* m_EftDeferred;                   // 0x1b0: "eftDeferred"
    u8 pad_1b8[0x220 - 0x1b8];
    gfx::DepthShadowObj* m_DynamicObjShadow;             // 0x220
    u8 pad_228[0x240 - 0x228];
    gfx::StencilShadowObj* m_StencilShadow;              // 0x240
    u8 pad_248[0x250 - 0x248];
    gfx::PeraObjShadow* m_PeraObjShadow;                 // 0x250
    gfx::SsaoObj* m_Ssao;                                // 0x258
    gfx::ShadowReceiver* m_ShadowReceiver;               // 0x260
    gfx::GIVolumes* m_GIVolumes;                         // 0x268
    gfx::TileBasedObj* m_DeferredShading;                // 0x270
    gfx::DeferredCoating* m_DeferredCoating;             // 0x278
    u8 pad_280[0x288 - 0x280];
    gfx::EventFog* m_EventFog;                           // 0x288
    gfx::GrassDrawObj* m_Grass;                          // 0x290
    gfx::DecalRenderer* m_DeferredDecal;                 // 0x298
    gfx::DecalRendererOnShadow* m_ShadowDecal;           // 0x2a0
    u8 pad_2a8[0x2b8 - 0x2a8];
    gfx::EventFilter* m_EventFilter;                     // 0x2b8
    gfx::OverWriteColor* m_OverWriteColor;               // 0x2c0
    u8 pad_2c8[0x2e8 - 0x2c8];
    gfx::RenderObj* m_FilterHiddenObj;                   // 0x2e8: hidden while a filter is on
    gfx::post::EventDof* m_EventDof;                     // 0x2f0
    gfx::filters::Silhouette* m_PlayerSilhouette;        // 0x2f8
    gfx::filters::Silhouette* m_EventSilhouette;         // 0x300
    gfx::filters::Silhouette* m_EventSilhouette2;        // 0x308
    gfx::RenderObj* m_SilhouetteResolver;                // 0x310
    u8 pad_318[0x3b8 - 0x318];
    gfx::SceneObjAfterPP* m_FldAfterPP;                  // 0x3b8
    gfx::SceneObjAfterPP* m_BtlAfterPP;                  // 0x3c0
    u8 pad_3c8[0x3e8 - 0x3c8];
    gfx::EventDistortionFilter* m_DistortionFilter;      // 0x3e8
    gfx::EventRadialBlurFilter* m_RadialBlurFilter;      // 0x3f0
    u8 pad_3f8[0x400 - 0x3f8];
    gfx::EventMonitorFilter* m_MonitorFilter;            // 0x400
    u8 pad_408[0x440 - 0x408];
    gfx::post::Bloom* m_Bloom;                           // 0x440
    u8 pad_448[0x450 - 0x448];
    gfx::GlowFilter* m_GlowFilter;                       // 0x450
    gfx::PlanarShadowReceiver* m_PlanarShadowReceiver2d;  // 0x458
    std::shared_ptr<gfx::LightGroup> m_LightGroups[SCENE_COUNT];  // 0x460
    u8 m_SceneIndex;                                     // 0x480: 1 in a battle
    u8 pad_481[0x488 - 0x481];
    // The render parameters each scene uses (changeRenderParams).
    std::string m_RenderParamsIds[SCENE_COUNT];          // 0x488
    u8 pad_4b8[0x4c6 - 0x4b8];
    bool m_UsesDynamicPeraMask;                          // 0x4c6: FilterDynamicPeraMaskFlag
    u8 pad_4c7[0x4d0 - 0x4c7];
    // The GPU memory of each scene's render objects (createMemoryPoolSet, 0x7100363cb0).
    std::unique_ptr<gfx::MemoryPoolSet, std::function<void(gfx::MemoryPoolSet*)>>
        m_MemoryPoolSets[SCENE_COUNT];  // 0x4d0
};

}  // namespace wld
