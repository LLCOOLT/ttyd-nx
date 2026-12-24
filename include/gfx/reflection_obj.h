#pragma once

// gfx::ReflectionObj: the reflections of floors and walls, traced on the screen or drawn from a
// mirrored camera ("reflection" shaders "ssr_main", "ssr_raytrace", "ssr_blend", ...), and the reflection
// coating of shapes. SSR stands for screen-space reflection, IBL for image based lighting. Function names
// with a leading underscore are the game's.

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

/** The reflections of a scene ("ssr"): one object, drawn between the deferred lighting and the forward pass. */
class ReflectionObj : public ScreenSpaceObj, private UtilMixin {
public:
    static const s32 STENCIL_STATE_COUNT = 20;

    explicit ReflectionObj(Manager& manager);
    ~ReflectionObj() override;

    void draw(CommandBuffer& buffer) override;
    void exchangeParams(ParamArchive& archive) override;
    bool destroy() override;
    void calc() override;
    bool onEvent(s32 event, const void* arg) override;

    /** Draws the filter shader over the screen into the stencil. */
    void _drawStencilFilter(CommandBuffer& buffer);

    /** Gives the debug parameters their default values. */
    void resetParams();

    /**
     * Draws the reflection coating of the shapes that have it into `color` and `color2`; false when there is
     * nothing to draw.
     */
    bool _drawReflectionCoating(CommandBuffer& buffer, ColorBuffer* color, ColorBuffer* color2);
    /**
     * Draws the "ReflectionFaceTarget" shapes into the images the model reflections show (the face target and
     * the real target). Returns whether anything was drawn.
     */
    bool _drawRealReflection(CommandBuffer& buffer);
    /** Draws the depth of the plane-reflection shapes, seen from the camera mirrored in y. */
    void _drawPlaneReflectionDepth(CommandBuffer& buffer);
    /** Picks the elements of the "SsrFace" shapes, nearest first; returns how many there are. */
    s32 _pickupForForward() const;
    /** Whether a "ReflectionFace" shape is drawn in the forward pass this frame. */
    bool _isExistForwardReflectionFace() const;

    /** Whether the face target of the model reflections is drawn. */
    bool isFaceTargetEnabled() const { return m_IsModelReflectionEnabled && m_IsFaceTargetEnabled; }
    /** Whether the real target of the model reflections is drawn. */
    bool isRealTargetEnabled() const { return m_IsModelReflectionEnabled && m_IsRealTargetEnabled; }

    SceneObj* m_Scene;  // 0x630: the scene whose elements are reflected
    Camera* m_Camera;   // 0x638: the scene's camera, which calc mirrors for the real target
    std::array<std::shared_ptr<Shader>, 8> m_PhaseShaders;  // 0x640: "reflection" with "phase" 0 to 7
    // The variations of "ssr_mask", "ssr_raytrace" and "ssr_blend", by their options ("with_force", ...;
    // "single_depth", ...; "apply_sun_shading", ...).
    std::vector<std::shared_ptr<Shader>> m_ForceShaders;    // 0x6c0
    std::vector<std::shared_ptr<Shader>> m_DepthShaders;    // 0x6d8
    std::vector<std::shared_ptr<Shader>> m_ShadingShaders;  // 0x6f0
    s32 reserved_708;       // 0x708: set to -1 by calc
    s32 m_FaceTargetIndex;  // 0x70c: negative while no face target is drawn
    std::shared_ptr<Shader> m_FilterShaders[2];  // 0x710: "filter"
    // The compute shaders ("exclude_alpha0" 1 and 0) that fill the mips of the real reflections.
    std::shared_ptr<Shader> m_RealMipShader;       // 0x730
    std::shared_ptr<Shader> m_RealPlaneMipShader;  // 0x740
    // Debug switches, which only the constructor writes: all off but m_SkipsStencilClear. The m_Skips* ones
    // leave a part of draw out:
    bool m_SkipsTrace;                 // 0x750: the ray trace
    bool reserved_751;
    bool m_SkipsResolve;               // 0x752: the resolve and the IBL drawn before it
    bool reserved_753;
    bool m_SkipsSsrResolve;            // 0x754: the resolve's traced-colour pass
    bool m_SkipsIblResolve;            // 0x755: the IBL passes
    bool reserved_756;
    bool m_SkipsStencilMarks;          // 0x757: the stencil marks and their copy at the traced size
    bool m_SkipsStencilClear;          // 0x758: the clear of the scene's stencil
    bool m_SkipsCoating;               // 0x759: the reflection coating
    bool m_SkipsReflectionMapTargets;  // 0x75a: calc ignores the reflection-map shapes' targets
    bool m_SkipsFaceMarks;             // 0x75b: the marks of the "SSR_Force" shapes
    bool m_SkipsSpecialMaskMarks;      // 0x75c: the marks of the shapes that never reflect
    bool m_SkipsBlur;                  // 0x75d: the blur (and the edge fill after it)
    bool m_SkipsSecondDepth;           // 0x75e: the second depth of the long rays
    bool m_BlendsAdditive;             // 0x75f: the IBL resolve with m_Blend1 instead of m_Blend0
    bool m_CoatingPlanesAsImages;      // 0x760: calc gives coating planes to the rays as images
    bool m_ForcesOnlyIbl;              // 0x761: draw only the IBL resolve, as with "onlyIBL"
    bool reserved_762[2];
    u8 pad_764[0x768 - 0x764];
    util::TextureSet m_Textures[4];  // 0x768
    // The face target (512 x 64, colour with 4 mips) and its camera ("ReflectionFaceTarget").
    std::unique_ptr<FrameBuffer> m_RealFrame;  // 0x9c8
    Camera* m_RealCamera;            // 0x9d0
    Camera* m_RealPlaneCamera;       // 0x9d8: the real target's camera ("ReflectionRealTarget")
    // The manager's "full_d24s8": the depth of the plane-reflection shapes, the second depth the
    // long rays march against, and the stencil the traced passes test.
    DepthBuffer* m_PlaneDepth;       // 0x9e0
    // The real target: the manager's "full_r10g10b10a2" and "full_d24s8" (the same buffer as
    // m_PlaneDepth).
    ColorBuffer* m_RealPlaneColor;   // 0x9e8
    DepthBuffer* m_RealPlaneDepth;   // 0x9f0
    // The plane depth (depth only; half the screen, at most 800 x 450), seen from
    // m_PlaneDepthCamera.
    std::unique_ptr<FrameBuffer> m_RealPlaneFrame;  // 0x9f8
    nn::gfx::BlendState m_Blend0;                    // 0xa00
    nn::gfx::BlendState m_Blend1;                    // 0xa28
    nn::gfx::BlendState m_Blend2;                    // 0xa50
    nn::gfx::BlendState m_Blend3;                    // 0xa78
    // The depth-stencil states of the passes; the comments of draw name them by these numbers. The bits of the
    // stencil: 1 the pixel reflects, 2 it does so whatever its normal is ("SSR_Force"), 4 it never does
    // ("SSR_Disable") or a forward face stands there.
    nn::gfx::DepthStencilState m_StencilState0;      // 0xaa0: copies the marks to the traced size
    nn::gfx::DepthStencilState m_StencilState1;      // 0xabc: the normals, off the marked shapes
    nn::gfx::DepthStencilState m_StencilState2;      // 0xad8: marks by the normal
    nn::gfx::DepthStencilState m_StencilState3;      // 0xaf4: not used
    nn::gfx::DepthStencilState m_StencilState4;      // 0xb10: marks the forced pixels only
    nn::gfx::DepthStencilState m_StencilState5;      // 0xb2c: marks the "SSR_Force" shapes
    nn::gfx::DepthStencilState m_StencilState6;      // 0xb48: marks the shapes that never reflect
    nn::gfx::DepthStencilState m_StencilState7;      // 0xb64: not used
    nn::gfx::DepthStencilState m_StencilState8;      // 0xb80: takes the force mark back
    nn::gfx::DepthStencilState m_StencilState9;      // 0xb9c: the rays of the forward faces
    nn::gfx::DepthStencilState m_StencilState10;     // 0xbb8: marks the forward faces
    nn::gfx::DepthStencilState m_StencilState11;     // 0xbd4: the blur
    nn::gfx::DepthStencilState m_StencilState12;     // 0xbf0: the rays
    nn::gfx::DepthStencilState m_StencilState13;     // 0xc0c: clears the marks
    nn::gfx::DepthStencilState m_StencilState14;     // 0xc28: the traced colour
    nn::gfx::DepthStencilState m_StencilState15;     // 0xc44: the image based lighting
    nn::gfx::DepthStencilState m_StencilState16;     // 0xc60: the edge fill
    nn::gfx::DepthStencilState m_StencilState17;     // 0xc7c: not used
    nn::gfx::DepthStencilState m_StencilState18;     // 0xc98: the model reflections
    nn::gfx::DepthStencilState m_StencilState19;     // 0xcb4: not used: no tests
    nn::gfx::BlendState m_MaskBlend;                 // 0xcd0
    nn::gfx::DepthStencilState m_MaskStencil;        // 0xcf8: writes stencil 1 (mask 7)
    u8 pad_d14[0xd18 - 0xd14];
    nn::gfx::BlendState m_DepthBlend;                // 0xd18
    nn::gfx::DepthStencilState m_DepthState0;        // 0xd40: depth tests (less or equal)
    nn::gfx::DepthStencilState m_DepthState1;        // 0xd5c
    nn::gfx::DepthStencilState m_DepthState2;        // 0xd78
    u8 pad_d94[0xd98 - 0xd94];
    nn::gfx::BlendState m_EqualBlend;                // 0xd98
    nn::gfx::DepthStencilState m_EqualDepth;         // 0xdc0: depth test equal, no writes
    // Counts calc takes from the scene for draw and the constants.
    s32 m_CoatingShapeCount;  // 0xddc: shapes with a "reflection_cube" or "reflection_plane" coating
    // The reflection-map shapes (ReflectionMapComponent) the rays use: images (the "SSR_Image" targets) and
    // the two kinds that stop a ray ("SSR_Stop" and "SSR_End"; unknown: in which order). They pick the
    // "use_rmap_image" and "use_rmap_stop" variants of "ssr_raytrace".
    s32 m_RmapImageCount;     // 0xde0
    s32 m_RmapStopCounts[2];  // 0xde4
    s32 m_ReflectionFaceShapeCount;  // 0xdec: the reflection-map shapes with the ReflectionFace target
    bool m_HasCubeBase;       // 0xdf0: a shown reflection-map shape is a Cube with the Base target
    u8 pad_df1[0xdf4 - 0xdf1];
    s32 m_FaceShapeCount;     // 0xdf4: shapes drawn into the face target
    UniformBuffer m_SceneUniforms;     // 0xdf8: the scene's ReflectionConstants
    UniformBuffer m_ModelUniforms;     // 0xe98: the model reflections' ReflectionConstants
    UniformBuffer m_CoatingUniforms;   // 0xf38: the CoatingConstants
    util::Sampler m_PointSampler;       // 0xfd8
    util::Sampler m_LinearSampler;      // 0x1058: linear with linear mips
    util::Sampler m_BilinearSampler;    // 0x10d8: linear without mip blending
    // The members from here on are the debug parameters; their names follow the parameter names
    // ("ssr/new/bufferDiv", ...) that exchangeParams gives them.
    s32 m_BufferDiv;                // 0x1158
    s32 m_BufferDivY;               // 0x115c
    // The size of the buffers the rays are traced in: the screen divided by m_BufferDiv and
    // m_BufferDivY (rounded up), set with the constants.
    f32 m_BufferScale[2];           // 0x1160: buffer size / screen size
    s32 m_BufferWidth;              // 0x1168
    s32 m_BufferHeight;             // 0x116c
    f32 m_BufferWidthF;             // 0x1170: draw's viewport for the traced passes
    f32 m_BufferHeightF;            // 0x1174
    bool m_SkipsSunSpecular;        // 0x1178
    bool m_SkipsSunSpecularSsr;     // 0x1179
    bool m_UsesPrevOtherReflection; // 0x117a
    bool m_IsOnlyIbl;               // 0x117b
    bool m_SkipsArPixel;            // 0x117c: draw also picks the elements collected as 0x100
    bool m_UsesFillEdge;            // 0x117d
    bool m_UsesStencilCheck;        // 0x117e: the "stencil_check" variant of "ssr_raytrace" (on)
    u8 pad_117f;
    s32 m_ShaderDebugValue;         // 0x1180: copied to the constants; no shader reads it
    bool reserved_1184;             // 0x1184
    // Draw leaves the second depth of the long rays out (the G-buffer depth serves both).
    bool m_SkipsLongRangeDepth;     // 0x1185
    u8 pad_1186[0x1188 - 0x1186];
    f32 reserved_1188;              // 0x1188: 1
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
    bool m_UsesSingleDepth;         // 0x1214: the "single_depth" variant of "ssr_raytrace"
    bool m_CorrectsScreenEnd;       // 0x1215
    u8 pad_1216[0x1218 - 0x1216];
    f32 m_BaseBlurMin;              // 0x1218
    f32 m_BaseBlurMax;              // 0x121c
    f32 m_IncBlurPer1cm;            // 0x1220
    f32 m_BlurSizeMax;              // 0x1224
    s32 m_BlurSampleCountMax;       // 0x1228
    bool m_SwapsBlurPasses;         // 0x122c: draw runs the second blur direction first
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
    bool m_RealTargetUsesShading;   // 0x12d1: drawn with MODEL_SHADER_REFLECTION
    u8 pad_12d2[0x12d4 - 0x12d2];
    s32 m_RealTargetResolutionLevel;  // 0x12d4
    s32 m_RealPlaneWidth;      // 0x12d8: the part of the plane buffers drawn into
    s32 m_RealPlaneHeight;     // 0x12dc
    f32 m_RealTargetConstants[2];   // 0x12e0: 1 and 0, given to the shaders with the real target
    bool m_IsPlaneDepthEnabled;     // 0x12e8
    u8 pad_12e9[0x12ec - 0x12e9];
    f32 m_PlaneDepthYBase;          // 0x12ec
    f32 m_PlaneDepthYRange;         // 0x12f0
    u8 pad_12f4[0x12f8 - 0x12f4];
    Camera* m_PlaneDepthCamera;     // 0x12f8: destroy takes it off the manager's cameras
    f32 m_RayZThreshold;            // 0x1300
    f32 m_RayZRange;                // 0x1304: 0.3; the fade above m_RayZThreshold, narrowed as it grows
    f32 m_NormalYThreshold;         // 0x1308
    bool m_IsNormalYAbs;            // 0x130c
    bool m_MasksByDetail;           // 0x130d
    bool m_IsSsrEnabled;       // 0x130e: with m_IsForwardEnabled, draw also marks the "SsrFace" shapes
    bool reserved_130f;        // 0x130f: true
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
static_assert(sizeof(ReflectionObj) == 0x1340, "ReflectionObj layout");
static_assert(offsetof(ReflectionObj, m_Scene) == 0x630, "ReflectionObj layout");
static_assert(offsetof(ReflectionObj, m_Blend0) == 0xa00, "ReflectionObj layout");
static_assert(offsetof(ReflectionObj, m_ModelUniforms) == 0xe98, "ReflectionObj layout");
static_assert(offsetof(ReflectionObj, m_IsCharaColorIntensityEnabled) == 0x11cc, "ReflectionObj layout");
static_assert(offsetof(ReflectionObj, m_ModelUsesCharaFront) == 0x1258, "ReflectionObj layout");
static_assert(offsetof(ReflectionObj, m_RmapDynamicShadowIntensity) == 0x1338, "ReflectionObj layout");

}  // namespace gfx
