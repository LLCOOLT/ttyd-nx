#pragma once

// gfx::ReflectionObj (RTTI: gfx::ScreenSpaceObj, private gfx::UtilMixin at 0x618): the screen-space
// and planar reflections ("reflection" shaders "ssr_main", "ssr_raytrace", "ssr_blend", ...) and
// the reflection coating of shapes. Function names come from main's lambda names; the member
// names are invented (NAME_PROVENANCE.md). Only the members that decompiled code uses are mapped.

#include <array>
#include <memory>
#include <vector>

#include "gfx/screen_space_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class Camera;
class ColorBuffer;
class DepthBuffer;
class FrameBuffer;
class Shader;
class SceneObj;

class ReflectionObj : public ScreenSpaceObj, private UtilMixin {
public:
    static const s32 STENCIL_STATE_COUNT = 20;

    explicit ReflectionObj(Manager& manager);  // 0x71009bc2cc
    ~ReflectionObj() override;                 // 0x71009bf274

    void draw(CommandBuffer& buffer) override;  // 0x71009c2c74
    void exchangeParams(ParamArchive& archive) override;  // 0x71009c7014

    // Gives the debug parameters their default values (0x71009bf000).
    void resetParams();

    // Draws the reflection coating of the shapes that have it into `color` (0x71009c5e3c); false
    // when there is nothing to draw.
    bool _drawReflectionCoating(CommandBuffer& buffer, ColorBuffer* color, ColorBuffer* depth);
    // The reflections of the shapes that reflect for real (0x71009c63dc).
    bool _drawRealReflection(CommandBuffer& buffer);
    // The depth of the shapes drawn into the plane reflection (inlined into draw).
    void _drawPlaneReflectionDepth(CommandBuffer& buffer);
    // Picks the shapes reflected in the forward pass, sorted by depth (inlined into draw).
    s32 _pickupForForward() const;
    // True when a forward-drawn face reflects (inlined into draw).
    bool _isExistForwardReflectionFace() const;

    // The face target and the real target of the model reflections are drawn.
    bool isFaceTargetEnabled() const { return m_IsModelReflectionEnabled && m_IsFaceTargetEnabled; }
    bool isRealTargetEnabled() const { return m_IsModelReflectionEnabled && m_IsRealTargetEnabled; }

    SceneObj* m_Scene;  // 0x630: the scene whose elements are reflected
    u8 pad_638[0x640 - 0x638];
    std::array<std::shared_ptr<Shader>, 8> m_PhaseShaders;  // 0x640: "reflection" with "phase" 0 to 7
    // The variations of the "reflection" shaders, by their options ("with_force", ...;
    // "single_depth", ...; "apply_sun_shading", ...).
    std::vector<std::shared_ptr<Shader>> m_ForceShaders;    // 0x6c0
    std::vector<std::shared_ptr<Shader>> m_DepthShaders;    // 0x6d8
    std::vector<std::shared_ptr<Shader>> m_ShadingShaders;  // 0x6f0
    u8 pad_708[0x710 - 0x708];
    std::shared_ptr<Shader> m_FilterShaders[2];  // 0x710: "filter"
    // The compute shaders ("exclude_alpha0" 1 and 0) that fill the mips of the real reflections.
    std::shared_ptr<Shader> m_RealMipShader;       // 0x730
    std::shared_ptr<Shader> m_RealPlaneMipShader;  // 0x740
    u8 pad_750[0x768 - 0x750];
    util::TextureSet m_Textures[4];  // 0x768
    std::unique_ptr<FrameBuffer> m_RealFrame;  // 0x9c8: "ReflectionRealTarget"
    Camera* m_RealCamera;            // 0x9d0
    Camera* m_RealPlaneCamera;       // 0x9d8
    u8 pad_9e0[0x9e8 - 0x9e0];
    ColorBuffer* m_RealPlaneColor;   // 0x9e8
    DepthBuffer* m_RealPlaneDepth;   // 0x9f0
    std::unique_ptr<FrameBuffer> m_RealPlaneFrame;  // 0x9f8: holds m_RealPlaneColor and m_RealPlaneDepth
    nn::gfx::BlendState m_Blends[4];  // 0xa00
    // The depth-stencil states of the passes (0xaa0); the constructor's lambdas $_13-$_32 and
    // $_36 describe them.
    nn::gfx::DepthStencilState m_StencilStates[STENCIL_STATE_COUNT];
    nn::gfx::BlendState m_MaskBlend;                 // 0xcd0
    nn::gfx::DepthStencilState m_MaskStencil;        // 0xcf8: writes stencil 1 (mask 7)
    u8 pad_d14[0xd18 - 0xd14];
    nn::gfx::BlendState m_DepthBlend;                // 0xd18
    nn::gfx::DepthStencilState m_DepthStates[3];     // 0xd40: depth tests (less or equal)
    u8 pad_d94[0xd98 - 0xd94];
    nn::gfx::BlendState m_EqualBlend;                // 0xd98
    nn::gfx::DepthStencilState m_EqualDepth;         // 0xdc0: depth test equal, no writes
    u8 pad_ddc[0xdf8 - 0xddc];
    UniformBuffer m_UniformBuffers[3];  // 0xdf8
    util::Sampler m_PointSampler;       // 0xfd8
    util::Sampler m_LinearSampler;      // 0x1058: linear with linear mips
    util::Sampler m_BilinearSampler;    // 0x10d8: linear without mip blending
    // The members from here on are the debug parameters; their names follow the parameter names
    // ("ssr/new/bufferDiv", ...) that exchangeParams gives them.
    s32 m_BufferDiv;                // 0x1158
    s32 m_BufferDivY;               // 0x115c
    u8 pad_1160[0x1178 - 0x1160];
    bool m_SkipsSunSpecular;        // 0x1178
    bool m_SkipsSunSpecularSsr;     // 0x1179
    bool m_UsesPrevOtherReflection; // 0x117a
    bool m_IsOnlyIbl;               // 0x117b
    bool m_SkipsArPixel;            // 0x117c: draw also picks the elements collected as 0x100
    bool m_UsesFillEdge;            // 0x117d
    u8 pad_117e[0x118c - 0x117e];
    f32 m_ColorRange;               // 0x118c
    f32 m_RayMaxLength;             // 0x1190
    f32 m_RayStepLength;            // 0x1194
    f32 m_RayMaxLength2;            // 0x1198
    f32 m_RayStepLength2;           // 0x119c
    f32 m_MaxThickness;             // 0x11a0: "maxTickness"
    f32 m_MaxThicknessLong;         // 0x11a4
    f32 m_RayThicknessShort;        // 0x11a8
    f32 m_RayThicknessLong;         // 0x11ac
    f32 m_RayMaxLengthShort;        // 0x11b0
    f32 m_RayMaxLengthLong;         // 0x11b4
    f32 m_RayMaxLengthSide;         // 0x11b8
    f32 m_ColorIntensityBegin;      // 0x11bc
    f32 m_ColorIntensityEnd;        // 0x11c0
    f32 m_ColorIntensityDistance;   // 0x11c4
    f32 m_ColorIntensityLinearRatio;     // 0x11c8
    bool m_IsCharaColorIntensityEnabled; // 0x11cc
    bool m_IsCharaColorIntensityOnlyAr;  // 0x11cd
    u8 pad_11ce[0x11d0 - 0x11ce];
    f32 m_CharaColorIntensityBegin;      // 0x11d0
    f32 m_CharaColorIntensityEnd;        // 0x11d4
    f32 m_CharaColorIntensityDistance;   // 0x11d8
    f32 m_DirectColorRatio;         // 0x11dc
    f32 m_SideFaceBrightness;       // 0x11e0
    f32 m_DisableUpperRange;        // 0x11e4
    s32 m_HideShortStep;            // 0x11e8
    bool m_IsBlockingSlipThrough;   // 0x11ec
    u8 pad_11ed[0x11f0 - 0x11ed];
    f32 m_StrideNearLength;         // 0x11f0
    f32 m_StrideShort;              // 0x11f4
    f32 m_StrideLong;               // 0x11f8
    f32 m_StartStep;                // 0x11fc
    s32 m_StepLoopLimit;            // 0x1200
    f32 m_LengthFadeShort;          // 0x1204
    f32 m_LengthFadeLong;           // 0x1208
    f32 m_ScreenFadeRange;          // 0x120c
    f32 m_ClearColorAlpha;          // 0x1210
    u8 pad_1214;
    bool m_CorrectsScreenEnd;       // 0x1215
    u8 pad_1216[0x1218 - 0x1216];
    f32 m_BaseBlurMin;              // 0x1218
    f32 m_BaseBlurMax;              // 0x121c
    f32 m_IncBlurPer1cm;            // 0x1220
    f32 m_BlurSizeMax;              // 0x1224
    s32 m_BlurSampleCountMax;       // 0x1228
    u8 pad_122c;
    bool m_IsBlurEx;                // 0x122d
    bool m_UsesChara;               // 0x122e: "ar/chara_use"
    u8 pad_122f;
    f32 m_CharaLength;              // 0x1230
    f32 m_CharaLengthHeightScale;   // 0x1234
    // "model_ref": the reflections of models.
    f32 m_ModelRayMaxLength;        // 0x1238
    f32 m_ModelLengthFade;          // 0x123c
    f32 m_ModelBaseAlpha;           // 0x1240
    f32 m_ModelShadowIntensity;     // 0x1244
    f32 m_ModelColorIntensityBegin;     // 0x1248
    f32 m_ModelColorIntensityEnd;       // 0x124c
    f32 m_ModelColorIntensityDistance;  // 0x1250
    f32 m_ModelCharaColorIntensity;     // 0x1254
    bool m_ModelUsesCharaFront;     // 0x1258
    u8 pad_1259[0x125c - 0x1259];
    f32 m_ModelMipOffset;           // 0x125c
    f32 m_ModelMipScale;            // 0x1260
    f32 m_ModelCharaMipOffset;      // 0x1264
    f32 m_ModelCharaMipScale;       // 0x1268
    bool m_ModelUsesCharaMip;       // 0x126c
    u8 pad_126d[0x1270 - 0x126d];
    nn::util::Vector3fType m_ModelAmbient;  // 0x1270
    // The face target: the shapes drawn into m_RealFrame, seen from m_RealCamera.
    nn::util::Vector3fType m_FaceTargetEye;         // 0x1280
    nn::util::Vector3fType m_FaceTargetAt;          // 0x1290
    nn::util::Vector3fType m_FaceTargetRenderSize;  // 0x12a0: drawn only when every part is positive
    // The real target: the plane drawn into m_RealPlaneColor, seen from m_RealPlaneCamera.
    nn::util::Vector3fType m_RealTargetNormal;      // 0x12b0
    nn::util::Vector3fType m_RealTargetPoint;       // 0x12c0
    bool m_RealTargetUsesMipmap;    // 0x12d0
    bool m_RealTargetUsesShading;   // 0x12d1: draw flags 0x20 in place of 0x25
    u8 pad_12d2[0x12d4 - 0x12d2];
    s32 m_RealTargetResolutionLevel;  // 0x12d4
    s32 m_RealPlaneWidth;      // 0x12d8: the part of the plane buffers drawn into
    s32 m_RealPlaneHeight;     // 0x12dc
    u8 pad_12e0[0x12e8 - 0x12e0];
    bool m_IsPlaneDepthEnabled;     // 0x12e8
    u8 pad_12e9[0x12ec - 0x12e9];
    f32 m_PlaneDepthYBase;          // 0x12ec
    f32 m_PlaneDepthYRange;         // 0x12f0
    u8 pad_12f4[0x1300 - 0x12f4];
    f32 m_RayZThreshold;            // 0x1300
    u8 pad_1304[0x1308 - 0x1304];
    f32 m_NormalYThreshold;         // 0x1308
    bool m_IsNormalYAbs;            // 0x130c
    bool m_MasksByDetail;           // 0x130d
    bool m_IsSsrEnabled;       // 0x130e: with m_IsForwardEnabled, draw also picks special mask bit 0
    u8 pad_130f;
    bool m_IsDeferredEnabled;  // 0x1310: "isActiveDefferd"; draw does nothing without it
    bool m_IsForwardEnabled;   // 0x1311
    bool m_IsModelReflectionEnabled;  // 0x1312
    bool m_IsFaceTargetEnabled;       // 0x1313
    bool m_IsRealTargetEnabled;       // 0x1314
    u8 pad_1315[0x1318 - 0x1315];
    f32 m_RmapIntensity;                     // 0x1318
    nn::util::Vector3fType m_RmapIntensityV;  // 0x1320
    bool m_RmapUsesDetailTex;                // 0x1330
    u8 pad_1331[0x1334 - 0x1331];
    f32 m_RmapBakeShadowIntensity;           // 0x1334
    f32 m_RmapDynamicShadowIntensity;        // 0x1338
};

}  // namespace gfx
