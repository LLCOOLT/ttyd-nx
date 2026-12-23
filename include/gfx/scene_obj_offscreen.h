#pragma once

// gfx::SceneObjOffscreen (RTTI: `gfx::SceneObjOffscreen : gfx::SceneObj, private gfx::UtilMixin`):
// a scene drawn off screen. Only the parameters are decompiled so far; their names come from the
// property set ("offscreen_scene"), the rest of the members are not mapped yet.

#include <stddef.h>
#include <map>
#include <memory>
#include <string>

#include "gfx/scene_obj.h"
#include "gfx/util_mixin.h"
#include "nn/util/util_Vector.h"

namespace gfx {

// The parameters an off-screen scene and its drop shadow are drawn with: the "drop_shadow" and
// "offscreen_scene" properties of a capture file, or the two objects' own (0xb0 bytes; the
// member names follow the property names, NAME_PROVENANCE.md).
struct CaptureParams {
    f32 m_Azimuth;                      // 0x00
    f32 m_Altitude;                     // 0x04
    s32 m_ResolutionLevel;              // 0x08
    bool m_EnablesShadow;               // 0x0c
    bool m_EnablesFrameBufferShadow;    // 0x0d
    bool m_UsesSceneShadowOffset;       // 0x0e
    f32 m_DropShadowDarkness;           // 0x10
    f32 m_MaxShadowDarknessCorrection;  // 0x14
    f32 m_DropShadowAmount;             // 0x18
    nn::util::Vector3fType m_ShadowColor;  // 0x20
    bool m_UsesHalfBlur = true;         // 0x30
    bool m_UsesRangeCheck = true;       // 0x31
    f32 m_BlurSamplingCount;            // 0x34
    f32 m_BlurIntensity;                // 0x38
    f32 m_BlurBias;                     // 0x3c
    bool m_UsesDistanceBlurFade;        // 0x40
    f32 m_BlurFadeStartDistance;        // 0x44
    f32 m_BlurFadeEndDistance;          // 0x48
    f32 m_MaxBlurIntensity;             // 0x4c
    f32 m_MaxBlurBias;                  // 0x50
    f32 m_Near;                         // 0x54
    f32 m_Far;                          // 0x58
    f32 m_DistanceOffset;               // 0x5c
    f32 m_DistanceFade;                 // 0x60: 1 when "useDistanceFade" is set, else 0
    f32 m_FadeStartDistance;            // 0x64
    f32 m_FadeEndDistance;              // 0x68
    f32 m_LightingBlendRate;            // 0x6c
    bool m_EnablesCustomParam;          // 0x70
    f32 m_CustomParamNear;              // 0x74
    f32 m_CustomParamFar;               // 0x78
    nn::util::Vector3fType m_EdgeColor;      // 0x80
    nn::util::Vector3fType m_DirLightColor;  // 0x90
    bool m_UsesDetailParam;             // 0xa0
    f32 m_Reflectance;                  // 0xa4
    f32 m_Glossiness;                   // 0xa8: "glosiness"
    f32 m_Opacity;                      // 0xac
};

// One model's capture parameters (0xc0 bytes; the map node holds it at +0x40).
struct CaptureEntry {
    CaptureParams m_Params;  // 0x00
    // How the entry applies: the model's "system/isDefaultParams" (1 by default, 0 when the file
    // turns it off); 3 stands for no entry (provisional name).
    s32 m_Mode;  // 0xb0
};
static_assert(sizeof(CaptureParams) == 0xb0, "CaptureParams");
static_assert(sizeof(CaptureEntry) == 0xc0, "CaptureEntry");

// The capture parameters of the models, by model resource name: the scene's own file (slot 0)
// and the "common" one (slot 1).
class CaptureParamTable {
public:
    // `dir` is the directory of the first file (SceneObjOffscreen's constructor).
    explicit CaptureParamTable(const std::string& dir) : m_Names{dir} {}

    // Reads the capture file `name` from the directory `dir` into slot `slot`; models the file
    // does not list keep `defaults` (0x71003344a8).
    void load(s32 slot, const std::string& name, const std::string& dir, const CaptureParams& defaults);

    static const s32 SLOT_COUNT = 2;
    std::map<std::string, CaptureEntry> m_Entries[SLOT_COUNT];  // 0x00
    CaptureParams m_Defaults;                                   // 0x30
    std::string m_Names[SLOT_COUNT];                            // 0xe0: the files loaded
};
static_assert(sizeof(CaptureParamTable) == 0x110, "CaptureParamTable layout");
static_assert(offsetof(CaptureParamTable, m_Names) == 0xe0, "CaptureParamTable layout");

class SceneObjOffscreen : public SceneObj, private UtilMixin {
public:
    // The "offscreen_scene" parameters.
    struct Params {
        // FAKE: a user-provided constructor makes Params non-POD, so its assignment copies only
        // the data size; the original's probably had default member initialisers.
        Params() {}

        nn::util::Vector3fType m_EdgeColor;      // 0x00
        nn::util::Vector3fType m_DirLightColor;  // 0x10
        f32 m_Reflectance = 0.04f;               // 0x20
        f32 m_Glossiness = 0.5f;                 // 0x24: "glosiness"
        bool m_UsesDetailParam = true;           // 0x28
        bool m_EnablesCustomParam = false;       // 0x29
        f32 m_CustomParamNear = 0.01f;           // 0x2c
        f32 m_CustomParamFar = 2000.0f;          // 0x30
        f32 m_Opacity = 1.0f;                    // 0x34: "opacity" (capture files only)
    };

    explicit SceneObjOffscreen(Manager& manager);  // 0x71003355f4
    ~SceneObjOffscreen() override;                 // 0x7100335acc
    // Takes the parameters of the drop shadow object and of the models' capture files, then
    // places the camera (0x7100335c94).
    void calc() override;
    void draw(CommandBuffer& buffer) override;     // 0x71003369f0
    void prepareDraw() override;                   // 0x7100336b8c

    // The "offscreen_scene" parameters, then applies them (0x7100337664).
    void exchangeParams(ParamArchive& archive) override;
    s32 _pickupCore(const element::Manager* manager) override;  // 0x7100337400

    // Builds the stencil states (inlined into the constructor, 0x71003355f4).
    void _setup();
    // Draws the alpha of the post-draw elements (shader 13) over the scene (0x7100336da0).
    void overWriteAlpha(CommandBuffer& buffer);
    // Draws the stencil mask of the elements of shader 0x25 (0x7100337174; the flags are not
    // traced).
    void writeStencilMask(CommandBuffer& buffer, bool first, bool second);
    // Copies the capture parameters of the first model listed in the capture files into `out`
    // (0x7100336574).
    bool findModelCaptureParams(CaptureParams* out);
    // Loads the capture files `name` and "common" (0x71003374bc).
    void loadCaptureParams(const std::string& name);
    // Binds the two captures of "CaptureImage" to texture slots 8 and 7 (0x7100336c50).
    void drawCaptureImage(CommandBuffer& buffer);

    // wld::GfxObj::setupMapGfx sets the perspective camera (0) and the orthographic one (1).
    static const s32 CAMERA_COUNT = 2;
    s32 m_CameraIndex;               // 0x700: the camera of m_Cameras the scene draws with
    Camera* m_Cameras[CAMERA_COUNT];  // 0x708
    u8 pad_718[0x720 - 0x718];
    // FIXME: a vector the constructor zeroes; no reader is decompiled.
    math::Vec3 pad_720;
    std::unique_ptr<CaptureParamTable> m_CaptureParamTable;  // 0x730
    u8 pad_738[0x740 - 0x738];
    // The parameters in effect: from m_Params, and from m_AppliedParams, each with the drop shadow
    // object's (provisional names).
    CaptureParams m_CaptureParams;         // 0x740
    CaptureParams m_AppliedCaptureParams;  // 0x7f0
    Params m_Params;         // 0x8a0
    Params m_AppliedParams;  // 0x8e0: the parameters the scene draws with
    // Set by the Offscreen_* and CaptureScene_AfterOffscreen natives.
    bool m_UsesCameraParam = false;   // 0x920
    f32 m_CameraNear = 0.01f;         // 0x924
    f32 m_CameraFar = 2000.0f;        // 0x928
    // findModelCaptureParams finds nothing while it is set (provisional name).
    bool m_IgnoresModelParams = false;  // 0x92c
    u8 pad_92d[0x930 - 0x92d];
    f32 m_ClipScaleZ = 1.0f;          // 0x930: given to the models' OffscreenComponents (provisional name)
    bool m_CapturesAfterDraw = false;   // 0x934
    bool m_BlendsCaptureImage = false;  // 0x935
    f32 m_CaptureImageAlpha = 0.0f;   // 0x938
    // calc found an OffscreenComponent on one of the models (provisional name).
    bool m_HasOffscreenModel = false;   // 0x93c
    // calc found capture parameters for one of the models (provisional name).
    bool m_HasModelParams = false;      // 0x93d
    u8 pad_93e[0x940 - 0x93e];
    // The stencil states _setup builds (provisional names).
    nn::gfx::DepthStencilState m_MaskWrite;  // 0x940
    nn::gfx::DepthStencilState m_MaskClear;  // 0x95c
    nn::gfx::DepthStencilState m_MaskMark;   // 0x978
    u8 pad_994[0x998 - 0x994];
    // The scenes whose stencil masks writeStencilMask writes (provisional name).
    SceneObj* m_MaskScenes[2] = {};   // 0x998
    bool m_IsTutorialEvent = false;   // 0x9a8
    bool m_OverwritesParams = false;  // 0x9a9
};
static_assert(sizeof(SceneObjOffscreen) == 0x9b0, "SceneObjOffscreen layout");
static_assert(offsetof(SceneObjOffscreen, m_CameraIndex) == 0x700, "SceneObjOffscreen layout");
static_assert(offsetof(SceneObjOffscreen, m_UsesCameraParam) == 0x920, "SceneObjOffscreen layout");
static_assert(offsetof(SceneObjOffscreen, m_MaskClear) == 0x95c, "SceneObjOffscreen layout");
static_assert(offsetof(SceneObjOffscreen, m_OverwritesParams) == 0x9a9, "SceneObjOffscreen layout");
static_assert(sizeof(SceneObjOffscreen::Params) == 0x40, "SceneObjOffscreen::Params layout");
static_assert(offsetof(SceneObjOffscreen::Params, m_Opacity) == 0x34, "SceneObjOffscreen::Params layout");

}  // namespace gfx
