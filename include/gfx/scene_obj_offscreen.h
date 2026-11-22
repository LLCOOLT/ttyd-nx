#pragma once

// gfx::SceneObjOffscreen (RTTI: `gfx::SceneObjOffscreen : gfx::SceneObj, private gfx::UtilMixin`):
// a scene drawn off screen. Only the parameters are decompiled so far; their names come from the
// property set ("offscreen_scene"), the rest of the members are not mapped yet.

#include "gfx/scene_obj.h"
#include "gfx/util_mixin.h"
#include "nn/util/util_Vector.h"

namespace gfx {

class SceneObjOffscreen : public SceneObj, private UtilMixin {
public:
    // The "offscreen_scene" parameters.
    struct Params {
        // FAKE: a user-provided constructor makes Params non-POD, so its assignment copies only
        // the data size; the original's probably had default member initialisers.
        Params() {}

        nn::util::Vector3fType m_EdgeColor;      // 0x00
        nn::util::Vector3fType m_DirLightColor;  // 0x10
        f32 m_Reflectance;                       // 0x20
        f32 m_Glossiness;                        // 0x24: "glosiness"
        bool m_UsesDetailParam;                  // 0x28
        bool m_EnablesCustomParam;               // 0x29
        f32 m_CustomParamNear;                   // 0x2c
        f32 m_CustomParamFar;                    // 0x30
        u8 pad_34[0x38 - 0x34];
    };

    explicit SceneObjOffscreen(Manager& manager);  // 0x71003355f4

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

    u8 pad_700[0x8a0 - 0x700];
    Params m_Params;         // 0x8a0
    Params m_AppliedParams;  // 0x8e0: the parameters the scene draws with
    // Set by the Offscreen_* and CaptureScene_AfterOffscreen natives.
    bool m_UsesCameraParam;           // 0x920
    f32 m_CameraNear;                 // 0x924
    f32 m_CameraFar;                  // 0x928
    u8 pad_92c[0x934 - 0x92c];
    bool m_CapturesAfterDraw;         // 0x934
    bool m_BlendsCaptureImage;        // 0x935
    f32 m_CaptureImageAlpha;          // 0x938
    u8 pad_93c[0x940 - 0x93c];
    // The stencil states _setup builds (provisional names).
    nn::gfx::DepthStencilState m_MaskWrite;  // 0x940
    nn::gfx::DepthStencilState m_MaskClear;  // 0x95c
    nn::gfx::DepthStencilState m_MaskMark;   // 0x978
    u8 pad_994[0x9a8 - 0x994];
    bool m_IsTutorialEvent;           // 0x9a8
    bool m_OverwritesParams;          // 0x9a9
};

}  // namespace gfx
