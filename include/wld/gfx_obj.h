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
class MemoryPoolSet;
}  // namespace gfx

namespace wld {

class GfxObj {
public:
    // What the world keeps for each of its two scenes, the field's (0) and a battle's (1).
    struct Scene {
        gfx::Camera* m_Camera3d;    // 0x00
        gfx::SceneObj* m_SceneObj;  // 0x08: the scene object the models are drawn by
        u8 pad_10[0x60 - 0x10];
        // The orthographic camera and the 2D scene ("fldScene2d", "btlScene2d") the HUD draws in.
        gfx::Camera* m_Camera2d;      // 0x60
        gfx::SceneObj* m_SceneObj2d;  // 0x68
        u8 pad_70[0xa0 - 0x70];
    };

    virtual ~GfxObj();  // 0x7100359358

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

    // Ends the event filter (0x7100362bd0).
    void endFilter();

    // The scene object of the scene in use.
    gfx::SceneObj* getSceneObj() const { return m_SceneIndex ? m_Scenes[1].m_SceneObj : m_Scenes[0].m_SceneObj; }

    // The 3D camera of the scene in use (the cam natives select it rather than index).
    gfx::Camera* getCamera3d() const { return m_SceneIndex ? m_Scenes[1].m_Camera3d : m_Scenes[0].m_Camera3d; }

    u8 pad_8[0x18 - 0x8];
    Scene m_Scenes[SCENE_COUNT];                         // 0x018
    u8 pad_158[0x240 - 0x158];
    gfx::StencilShadowObj* m_StencilShadow;              // 0x240
    u8 pad_248[0x288 - 0x248];
    gfx::EventFog* m_EventFog;                           // 0x288
    u8 pad_290[0x2b8 - 0x290];
    gfx::EventFilter* m_EventFilter;                     // 0x2b8
    u8 pad_2c0[0x2e8 - 0x2c0];
    gfx::RenderObj* m_FilterHiddenObj;                   // 0x2e8: hidden while a filter is on
    gfx::post::EventDof* m_EventDof;                     // 0x2f0
    gfx::filters::Silhouette* m_PlayerSilhouette;        // 0x2f8
    gfx::filters::Silhouette* m_EventSilhouette;         // 0x300
    gfx::filters::Silhouette* m_EventSilhouette2;        // 0x308
    gfx::RenderObj* m_SilhouetteResolver;                // 0x310
    u8 pad_318[0x3e8 - 0x318];
    gfx::EventDistortionFilter* m_DistortionFilter;      // 0x3e8
    gfx::EventRadialBlurFilter* m_RadialBlurFilter;      // 0x3f0
    u8 pad_3f8[0x400 - 0x3f8];
    gfx::EventMonitorFilter* m_MonitorFilter;            // 0x400
    u8 pad_408[0x440 - 0x408];
    gfx::post::Bloom* m_Bloom;                           // 0x440
    u8 pad_448[0x450 - 0x448];
    gfx::GlowFilter* m_GlowFilter;                       // 0x450
    u8 pad_458[0x460 - 0x458];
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
