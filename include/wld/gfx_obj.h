#pragma once

// wld::GfxObj (RTTI name, 0x550 bytes): the world's graphics, which creates the render objects of
// the field and battle scenes and keeps the ones the scripts drive (GfxObj::initialize,
// 0x710035960c, names the cameras and scenes "camera3d", "camera3dOrtho", "fldScene3d",
// "btlCamera3d", ...). Only the members the cam and gfx natives use are mapped; their names are
// invented (NAME_PROVENANCE.md).

#include <cstddef>
#include <cstring>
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
class AuroraFilmRenderer;
class Camera;
class CaptureFloor;
class CaptureImage;
class CaptureImageUI;
class ColorMetalEffectRenderer;
class DarknessFilter;
class DecalRendererOnOcclusion;
class EffectDistributor;
class EffectDrawObjFakeShadow;
class EnvObj;
class EventFeedbackBlurFilter;
class FinalObj;
class HouseDoorFilter;
class LdrCorrectionFilter;
class MaskedModelRenderer;
class MaskedOffscreenRenderer;
class MeshFogRenderer;
class ModelFadeRenderer;
class ModelTranslucentRenderer;
class OffScreenShadowObj;
class OmniShadow;
class ReflectionObj;
class SceneObjForwardDefault;
class TracingPaperObj;
class TwoPassTransparent;
class VirtualScene;
class ColorBuffer;
class CommandBuffer;
class DecalRenderer;
class DecalRendererOnShadow;
class DeferredCoating;
class CastBoxShadowObj;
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
        u8 pad_10[0x28 - 0x10];
        // The 2D layer drawn with the 3D camera over the scene's models ("fldPerspective2d",
        // "btlPerspective2d"): a SceneObj whose model scene is m_SceneObj.
        gfx::RenderObj* m_SubScene;        // 0x28
        u8 pad_30[0x40 - 0x30];
        gfx::Camera* m_Camera2dEarly;      // 0x40
        gfx::SceneObj* m_Scene2dEarly;     // 0x48: "fldScene2dEarly"
        u8 pad_50[0x60 - 0x50];
        // The orthographic camera and the 2D scene ("fldScene2d", "btlScene2d") the HUD draws in.
        gfx::Camera* m_Camera2d;           // 0x60: "camera2d"
        gfx::SceneObj* m_SceneObj2d;       // 0x68
        u8 pad_70[0x80 - 0x70];
        gfx::Camera* m_Camera2dAfter;      // 0x80: "camera2dAfter" ("btl3dAfter2d" in a battle)
        gfx::SceneObj* m_Scene2dAfter;     // 0x88: "fldScene2dAfter" ("btl3dAfter2d")
        // The offscreen scene's perspective and orthographic cameras ("cameraOffScreen",
        // "cameraOffScreenOrtho"); initialize sets only the battle scene's.
        gfx::Camera* m_OffscreenCamera;       // 0x90
        gfx::Camera* m_OffscreenOrthoCamera;  // 0x98
    };

    // Which scene a memory pool set serves.
    enum Category : s32 {
        CATEGORY_FLD = 0,
        CATEGORY_BTL = 1,
    };

    // Inlined in wld::Manager::initialize (0x550 bytes). Out of line here: an inline constructor
    // makes every constructing unit emit a copy of the vtable, which then loses dso_local and
    // the destructor reaches it through the GOT.
    GfxObj();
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
    // The renderer's stop-blur events (the gfx natives RequestStopBlurFilter, ReleaseStopBlurFilter) and
    // the static object shadows' update, out of line for the same reason.
    void requestStopBlur(s32 blurLevel, s32 frame, bool enableFade, f32 alphaTo);
    void releaseStopBlur();
    void updateStaticObjShadow();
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

    // Switches the graphics to the battle scene, keeping what the filters showed (0x7100362cdc).
    void beginBattle();
    // Switches back to the field scene and restores the filters (0x7100362de0).
    void endBattle();
    // Shows the render objects of the scene in use and hides the other's (0x7100361ccc).
    void _refreshScene();
    // Gives the dynamic object shadow the box its casters are gathered in for `category`: the
    // map's collision box in the field, a fixed box in a battle (inlined into _refreshScene;
    // main names its lambdas).
    void _refreshShadowVolume(Category category);
    // Names `category`'s scene after `label` and loads the character, item and effect
    // parameters `params` (`label` when null), trying `preferred` first (0x7100362f84).
    void setupMapGfx(Category category, const char* label, const char* params, const char* preferred);
    // Resets part `what` of `category`'s scene: 0 clears the lights, 1 hides the map
    // (0x7100363b8c).
    void resetScene(Category category, s32 what);

    // The scene object of the scene in use.
    gfx::SceneObj* getSceneObj() const { return m_SceneIndex ? m_Scenes[1].m_SceneObj : m_Scenes[0].m_SceneObj; }

    // The 3D camera of the scene in use (the cam natives select it rather than index).
    gfx::Camera* getCamera3d() const { return m_SceneIndex ? m_Scenes[1].m_Camera3d : m_Scenes[0].m_Camera3d; }

    gfx::Camera* m_Camera3d;       // 0x008: "camera3d", also m_Scenes[0].m_Camera3d
    gfx::Camera* m_Camera3dOrtho;  // 0x010
    Scene m_Scenes[SCENE_COUNT];                         // 0x018
    gfx::Camera* m_OffscreenSceneCamera;                 // 0x158: "cameraOffScreen" again
    gfx::SceneObj* m_OffscreenScene;                     // 0x160: a gfx::SceneObjOffscreen
    u8 pad_168[0x198 - 0x168];
    gfx::Camera* m_CombineAlbedoCamera;                  // 0x198: "camera2d"
    gfx::CombineAlbedoScene* m_CombineAlbedoScene;       // 0x1a0: "combineAlbedoScene"
    gfx::EnvObj* m_Environment;                          // 0x1a8: "Environment"
    // The effect draw objects, one per pass the effects are drawn in.
    gfx::EffectDrawObj* m_EftDeferred;                   // 0x1b0: "eftDeferred"
    gfx::EffectDrawObj* m_EftMaskDeferred;               // 0x1b8
    gfx::EffectDrawObj* m_EftForwardPreReflection;       // 0x1c0
    gfx::EffectDrawObj* m_EftForwardPreModel;            // 0x1c8
    gfx::EffectDrawObj* m_EftForwardDefault;             // 0x1d0
    gfx::EffectDrawObj* m_EftForwardDefault2nd;          // 0x1d8
    gfx::EffectDrawObj* m_EftMaskForward;                // 0x1e0
    gfx::EffectDrawObj* m_EftSilhouetteEffect;           // 0x1e8
    gfx::EffectDrawObj* m_EftAfterPP;                    // 0x1f0
    gfx::EffectDrawObj* m_Eft2dPreHud;                   // 0x1f8
    gfx::EffectDrawObj* m_Eft2dEarly;                    // 0x200
    gfx::EffectDrawObj* m_Eft2d;                         // 0x208
    gfx::EffectDrawObjFakeShadow* m_EftFakeShadow;       // 0x210
    // Never created in main (null); _refreshShadowVolume gives it the cast box.
    gfx::CastBoxShadowObj* m_CastBoxShadow;              // 0x218
    gfx::DepthShadowObj* m_DynamicObjShadow;             // 0x220
    u8 pad_228[0x230 - 0x228];
    gfx::OmniShadow* m_OmniShadow;                       // 0x230
    u8 pad_238[0x240 - 0x238];
    gfx::StencilShadowObj* m_StencilShadow;              // 0x240
    gfx::OffScreenShadowObj* m_DropShadow;               // 0x248: "dropShadowObj"
    gfx::PeraObjShadow* m_PeraObjShadow;                 // 0x250
    gfx::SsaoObj* m_Ssao;                                // 0x258
    gfx::ShadowReceiver* m_ShadowReceiver;               // 0x260
    gfx::GIVolumes* m_GIVolumes;                         // 0x268
    gfx::TileBasedObj* m_DeferredShading;                // 0x270
    gfx::DeferredCoating* m_DeferredCoating;             // 0x278
    gfx::ExponentialFog* m_ExponentialFog;               // 0x280
    gfx::EventFog* m_EventFog;                           // 0x288
    gfx::GrassDrawObj* m_Grass;                          // 0x290
    gfx::DecalRenderer* m_DeferredDecal;                 // 0x298
    gfx::DecalRendererOnShadow* m_ShadowDecal;           // 0x2a0
    gfx::DecalRendererOnOcclusion* m_OcclusionDecal;              // 0x2a8
    gfx::DecalRendererOnOcclusion* m_OcclusionDecalPostLighting;  // 0x2b0
    gfx::EventFilter* m_EventFilter;                     // 0x2b8
    gfx::OverWriteColor* m_OverWriteColor;               // 0x2c0
    gfx::CaptureImage* m_CaptureImage;                   // 0x2c8
    gfx::CaptureImageUI* m_CaptureImageUI;               // 0x2d0
    gfx::CaptureFloor* m_CaptureFloor;                   // 0x2d8
    gfx::HouseDoorFilter* m_HouseDoorFilter;             // 0x2e0
    // The depth of field ("DOF", a gfx::post::Dof), hidden while a filter is on.
    gfx::RenderObj* m_FilterHiddenObj;                   // 0x2e8
    gfx::post::EventDof* m_EventDof;                     // 0x2f0
    gfx::filters::Silhouette* m_PlayerSilhouette;        // 0x2f8
    gfx::filters::Silhouette* m_EventSilhouette;         // 0x300
    gfx::filters::Silhouette* m_EventSilhouette2;        // 0x308
    gfx::RenderObj* m_SilhouetteResolver;                // 0x310
    gfx::FinalObj* m_FinalObj;                           // 0x318: the renderer's "Final"
    gfx::ReflectionObj* m_ReflectionObj;                 // 0x320
    gfx::ModelFadeRenderer* m_ModelFadeRenderer;         // 0x328
    gfx::ModelTranslucentRenderer* m_ModelTranslucentRenderer;  // 0x330
    gfx::TwoPassTransparent* m_TwoPassTransparent;       // 0x338
    // FIXME: the monitor's scene ("monitorScene", a gfx::MonitorScene), hidden by resetScene;
    // the name is a first guess kept for its users.
    gfx::RenderObj* m_MapObj;                            // 0x340
    gfx::VirtualScene* m_VirtualScene;                   // 0x348
    // m_CombineAlbedoScene again, the one "CombineAlbedo_Shading" shades.
    gfx::CombineAlbedoScene* m_ShadedAlbedoScene;        // 0x350
    u8 pad_358[0x368 - 0x358];
    gfx::ColorMetalEffectRenderer* m_ColorMetalEffect;   // 0x368
    gfx::EffectDistributor* m_EffectDistributor;         // 0x370
    // The forward and after-post-processing scenes; each draws the field's or the battle's
    // models (its model scene) with that scene's 3D camera.
    gfx::SceneObj* m_AfterReflection;                    // 0x378
    gfx::SceneObj* m_FldForwardOpaque;                   // 0x380
    gfx::SceneObj* m_BtlForwardOpaque;                   // 0x388
    gfx::SceneObjForwardDefault* m_FldForwardDefault;    // 0x390
    gfx::SceneObjForwardDefault* m_BtlForwardDefault;    // 0x398
    gfx::SceneObjForwardDefault* m_SceneEarlyForward;    // 0x3a0
    gfx::SceneObjAfterPP* m_FldLdr;                      // 0x3a8
    gfx::SceneObjAfterPP* m_BtlLdr;                      // 0x3b0
    gfx::SceneObjAfterPP* m_FldAfterPP;                  // 0x3b8
    gfx::SceneObjAfterPP* m_BtlAfterPP;                  // 0x3c0
    gfx::SceneObjAfterPP* m_Fld2DAfterPP;                // 0x3c8: a gfx::SceneObjAfterPP2D
    gfx::SceneObjAfterPP* m_AfterPPLate;                 // 0x3d0
    gfx::LdrCorrectionFilter* m_LdrCorrectionFilter;     // 0x3d8
    u8 pad_3e0[0x3e8 - 0x3e0];
    gfx::EventDistortionFilter* m_DistortionFilter;      // 0x3e8
    gfx::EventRadialBlurFilter* m_RadialBlurFilter;      // 0x3f0
    gfx::EventFeedbackBlurFilter* m_FeedbackBlurFilter;  // 0x3f8
    gfx::EventMonitorFilter* m_MonitorFilter;            // 0x400
    u8 pad_408[0x418 - 0x408];
    gfx::TracingPaperObj* m_TracingPaper;                // 0x418
    gfx::AuroraFilmRenderer* m_AuroraFilm;               // 0x420
    gfx::MeshFogRenderer* m_MeshFog;                     // 0x428
    gfx::MaskedModelRenderer* m_MaskedModelRenderer;     // 0x430
    gfx::MaskedOffscreenRenderer* m_MaskedOffscreenRenderer;  // 0x438
    gfx::post::Bloom* m_Bloom;                           // 0x440
    gfx::DarknessFilter* m_DarknessFilter;               // 0x448
    gfx::GlowFilter* m_GlowFilter;                       // 0x450
    gfx::PlanarShadowReceiver* m_PlanarShadowReceiver2d;  // 0x458
    std::shared_ptr<gfx::LightGroup> m_LightGroups[SCENE_COUNT];  // 0x460
    bool m_SceneIndex;                                   // 0x480: 1 in a battle
    u8 pad_481[0x488 - 0x481];
    // The render parameters each scene uses (changeRenderParams).
    std::string m_RenderParamsIds[SCENE_COUNT];          // 0x488
    // Whether the event fog, event depth of field and distortion filter were shown when the
    // battle began (beginBattle).
    bool m_WasEventFogShown;                             // 0x4b8
    bool m_WasEventDofShown;                             // 0x4b9
    u8 pad_4ba[0x4bb - 0x4ba];
    bool m_WasDistortionShown;                           // 0x4bb
    u8 pad_4bc[0x4c5 - 0x4bc];
    // From the map entry's value at 0x74 (wld::fld::Manager::setupMap sets it when positive;
    // initialize clears it). Its reader is not traced (provisional name).
    bool m_MapOption;                                    // 0x4c5
    bool m_UsesDynamicPeraMask;                          // 0x4c6: FilterDynamicPeraMaskFlag
    bool m_PushedEftCategory;                            // 0x4c7: endFilter pops it
    u8 pad_4c8[0x4d0 - 0x4c8];
    // The GPU memory of each scene's render objects (createMemoryPoolSet, 0x7100363cb0).
    std::unique_ptr<gfx::MemoryPoolSet, std::function<void(gfx::MemoryPoolSet*)>>
        m_MemoryPoolSets[SCENE_COUNT];  // 0x4d0
};
static_assert(offsetof(GfxObj, m_OffscreenScene) == 0x160, "GfxObj layout");
static_assert(offsetof(GfxObj, m_Environment) == 0x1a8, "GfxObj layout");
static_assert(offsetof(GfxObj, m_EftFakeShadow) == 0x210, "GfxObj layout");
static_assert(offsetof(GfxObj, m_CastBoxShadow) == 0x218, "GfxObj layout");
static_assert(offsetof(GfxObj, m_DropShadow) == 0x248, "GfxObj layout");
static_assert(offsetof(GfxObj, m_HouseDoorFilter) == 0x2e0, "GfxObj layout");
static_assert(offsetof(GfxObj, m_TwoPassTransparent) == 0x338, "GfxObj layout");
static_assert(offsetof(GfxObj, m_BtlLdr) == 0x3b0, "GfxObj layout");
static_assert(offsetof(GfxObj, m_LdrCorrectionFilter) == 0x3d8, "GfxObj layout");
static_assert(offsetof(GfxObj, m_DarknessFilter) == 0x448, "GfxObj layout");
static_assert(offsetof(GfxObj, m_LightGroups) == 0x460, "GfxObj layout");
static_assert(offsetof(GfxObj, m_MapOption) == 0x4c5, "GfxObj layout");
static_assert(offsetof(GfxObj, m_MemoryPoolSets) == 0x4d0, "GfxObj layout");
static_assert(sizeof(GfxObj::Scene) == 0xa0, "GfxObj::Scene layout");
static_assert(offsetof(GfxObj::Scene, m_Camera2d) == 0x60, "GfxObj::Scene layout");
static_assert(offsetof(GfxObj::Scene, m_OffscreenOrthoCamera) == 0x98, "GfxObj::Scene layout");

}  // namespace wld
