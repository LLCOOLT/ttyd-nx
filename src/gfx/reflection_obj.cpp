// gfx::ReflectionObj draws the reflections of floors and walls after the deferred lighting: rays are traced
// through the scene's depth on the screen, and shapes with an image of their own (characters, reflection
// maps) are tested by the same rays. draw lists the passes; calc gathers the shapes and writes the shaders'
// constants. The compiler numbers the names of the lambdas in this file, so the functions keep their order.

#include "gfx/reflection_obj.h"
#include "fake.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/model_reflection_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/param_archive.h"
#include "gfx/pre_hud.h"
#include "gfx/scene_obj.h"
#include "gfx/shader.h"
#include "gfx/shape.h"
#include "gfx/texture.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/model.h"
#include "gfx/util/shader_param.h"
#include "gfx/util/state.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"

namespace gfx {

// Manager::setViewport.
// FAKE: a wrapper in another file (manager.cpp), so that it is only inlined at the link.
void SetManagerViewport(Manager* manager, CommandBuffer& buffer, f32 width, f32 height);

static_assert(offsetof(ReflectionObj, m_Scene) == 0x630, "");
static_assert(offsetof(ReflectionObj, m_Blend0) == 0xa00, "");
static_assert(offsetof(ReflectionObj, m_StencilState0) == 0xaa0, "");
static_assert(offsetof(ReflectionObj, m_DepthState0) == 0xd40, "");
static_assert(offsetof(ReflectionObj, m_EqualDepth) == 0xdc0, "");
static_assert(offsetof(ReflectionObj, m_SceneUniforms) == 0xdf8, "");
static_assert(offsetof(ReflectionObj, m_PointSampler) == 0xfd8, "");
static_assert(offsetof(ReflectionObj, m_IsForwardEnabled) == 0x1311, "");
static_assert(offsetof(ReflectionObj, m_SkipsTrace) == 0x750, "");
static_assert(offsetof(ReflectionObj, m_SkipsStencilClear) == 0x758, "");
static_assert(offsetof(ReflectionObj, m_SkipsSecondDepth) == 0x75e, "");
static_assert(offsetof(ReflectionObj, m_RealPlaneFrame) == 0x9f8, "");
static_assert(offsetof(ReflectionObj, m_BilinearSampler) == 0x10d8, "");
static_assert(offsetof(ReflectionObj, reserved_1188) == 0x1188, "");
static_assert(offsetof(ReflectionObj, reserved_130f) == 0x130f, "");
static_assert(offsetof(Camera, m_IsCalcedByOwner) == 0x36c, "");

namespace {

/** Waits until what was drawn can be read as a texture. */
const int BARRIER_DRAWN_TEXTURES = NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT;

/**
 * Whether elements of this render category take part in the reflections: those the scenes draw themselves.
 */
bool IsReflectedCategory(s32 category) {
    switch (category) {
    case RENDER_CATEGORY_DEFAULT:
    case RENDER_CATEGORY_IGNORE_PAPER_WATER_FILTER:
    case RENDER_CATEGORY_PERA_PARTICLE_NEAR_EQUAL:
    case RENDER_CATEGORY_MONITOR:
    case RENDER_CATEGORY_ANISO_COATING:
    case RENDER_CATEGORY_SPARKLY_COATING:
    case RENDER_CATEGORY_HIGHLIGHT_COATING:
    case RENDER_CATEGORY_UNUSED_20:
    case RENDER_CATEGORY_UNUSED_21:
    case RENDER_CATEGORY_UNUSED_27:
    case RENDER_CATEGORY_INSIDE_SHADOW:
    case RENDER_CATEGORY_UNUSED_36:
    case RENDER_CATEGORY_AFTER_UI:
    case RENDER_CATEGORY_AURORA_COATING:
    case RENDER_CATEGORY_UNUSED_42:
        return true;
    default:
        return false;
    }
}

/**
 * Whether elements of this render category are drawn into the plane reflection: those of IsReflectedCategory
 * and RENDER_CATEGORY_MASKED_OFFSCREEN.
 */
bool IsPlaneReflectedCategory(s32 category) {
    switch (category) {
    case RENDER_CATEGORY_DEFAULT:
    case RENDER_CATEGORY_IGNORE_PAPER_WATER_FILTER:
    case RENDER_CATEGORY_PERA_PARTICLE_NEAR_EQUAL:
    case RENDER_CATEGORY_MONITOR:
    case RENDER_CATEGORY_ANISO_COATING:
    case RENDER_CATEGORY_SPARKLY_COATING:
    case RENDER_CATEGORY_HIGHLIGHT_COATING:
    case RENDER_CATEGORY_UNUSED_20:
    case RENDER_CATEGORY_UNUSED_21:
    case RENDER_CATEGORY_UNUSED_27:
    case RENDER_CATEGORY_INSIDE_SHADOW:
    case RENDER_CATEGORY_UNUSED_36:
    case RENDER_CATEGORY_AFTER_UI:
    case RENDER_CATEGORY_AURORA_COATING:
    case RENDER_CATEGORY_UNUSED_42:
    case RENDER_CATEGORY_MASKED_OFFSCREEN:
        return true;
    default:
        return false;
    }
}

/** Renderer::clearDrawCache: forgets which states the thread that draws has set. */
// FAKE: a copy of the member that is always inlined; a call of the member would stay a call here.
inline __attribute__((always_inline)) void ClearDrawCache(Renderer* renderer) {
    renderer->m_DrawCaches[renderer->m_Manager->getDrawThreadIndex()] = {};
}

/** Gives the vertex and pixel shaders the view constants of `camera`. */
inline void SetCameraConstants(CommandBuffer& buffer, const Camera* camera) {
    nn::gfx::GpuAddress address;
    camera->m_Uniform.getGpuAddress(&address);
    nn::gfx::CommandBuffer& commands = buffer.current();
    commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
    commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
}

/** Up to two colour targets a pass draws into at once, with the command buffer it records in. */
struct ColorTargetPair {
    ColorTargetPair(CommandBuffer& buffer, const nn::gfx::ColorTargetView* target)
        : m_Buffer(&buffer), m_Targets{target, nullptr}, m_Count(1) {}
    // Not set up yet: see begin().
    ColorTargetPair() {}
    // No targets yet.
    explicit ColorTargetPair(CommandBuffer& buffer) : m_Buffer(&buffer), m_Targets{}, m_Count(0) {}

    /** Sets the list up for `buffer`, without targets. */
    void begin(CommandBuffer& buffer) {
        m_Buffer = &buffer;
        m_Count = 0;
    }

    /** Adds `target` after the others. */
    void add(const nn::gfx::ColorTargetView* target) {
        m_Targets[m_Count] = target;
        m_Count++;
    }

    /** Makes the targets and `depth` the render targets. */
    void set(CommandBuffer& buffer, const nn::gfx::DepthStencilView* depth) const {
        buffer.current().SetRenderTargets(m_Count, m_Targets, depth);
    }

    CommandBuffer* m_Buffer;                         // 0x00
    const nn::gfx::ColorTargetView* m_Targets[2];    // 0x08
    s32 m_Count;                                     // 0x18
};

/** Gives the compute shader `texture` to read with `sampler` as texture `slot`. */
inline void SetComputeTexture(CommandBuffer& buffer, s32 slot, const nn::gfx::DescriptorSlot& texture,
                              const util::Sampler& sampler) {
    s32 current = buffer.m_Current;
    const nn::gfx::DescriptorSlot& samplerSlot = sampler.m_Slot;
    buffer.m_Buffers[current].SetTextureAndSampler(slot, nn::gfx::ShaderStage_Compute, texture, samplerSlot);
}

/** Gives the compute shader `image` to write as image `slot`. */
inline void SetComputeImage(CommandBuffer& buffer, s32 slot, const nn::gfx::DescriptorSlot& image) {
    buffer.current().SetImage(slot, nn::gfx::ShaderStage_Compute, image);
}

/** Makes `target`, if there is one, and `depth` the render targets. */
inline void SetColorTarget(CommandBuffer& buffer, const nn::gfx::ColorTargetView* target,
                           const nn::gfx::DepthStencilView* depth) {
    s32 count = target != nullptr ? 1 : 0;
    buffer.current().SetRenderTargets(count, &target, depth);
}

/** The descriptor slot of the texture's first array view, invalid when it has none. */
inline nn::gfx::DescriptorSlot GetArrayViewSlot(const Texture* texture) {
    if (texture->m_ArrayViewSlots.empty() || texture->m_ViewCount < 1) {
        return nn::gfx::DescriptorSlot();
    }
    return texture->m_ArrayViewSlots[0];
}

/** Makes `shader` the one `buffer` draws with. */
inline void LoadShader(CommandBuffer& buffer, const std::shared_ptr<Shader>& shader) {
    shader->m_Program->Load(&buffer.current());
}

/** Runs the compute shader over `halfWidth` x `halfHeight`, in groups of 8 x 8. */
inline void DispatchHalf(CommandBuffer& buffer, s32 halfWidth, s32 halfHeight) {
    nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
    s32 groupsX = (halfWidth + 7) / 8;
    s32 groupsY = (halfHeight + 7) / 8;
    buffer.current().Dispatch(groupsX, groupsY, 1);
}

/**
 * What calc gives the rays of one constant buffer: shapes a ray is tested against ("volumes", as the inverse
 * of the matrix that places the shape) and, for some of them, an image the ray takes its colour from. An
 * image belongs to the volume of the same index.
 */
struct ReflectionShapeList {
    /** A shape's place: its inverse matrix (rows: the three axes, then the translation). */
    struct Volume {
        nn::util::Float4 m_Rows[4];
    };
    /** The image of the volume with the same index. */
    struct Image {
        nn::gfx::DescriptorSlot m_Texture;  // 0x00
        // x: the side that shows it (front 1, back -1, both 0; a character's 0 or 1), y: 1 to add the
        // image, z: the intensity less 1, w: the opacity.
        nn::util::Float4 m_Params = {};     // 0x08
        f32 m_Size = 0.0f;                  // 0x18: a character's (1); its rays use the chara length
        f32 m_Height = 0.0f;                // 0x1c: scaled by "ar/chara_lengthHeightScale"
        f32 m_Weight = 0.0f;                // 0x20: 1 for RANGE_SHORT, -1 for RANGE_NO_FADE
        u8 pad_24[0x30 - 0x24];
        nn::util::Vector4fType m_Bounds;    // 0x30: (1, 1, 0, 0); mirrored (-1, 1, 1, 0)
    };

    s32 m_ImageCapacity;   // 0x0000
    s32 m_VolumeCapacity;  // 0x0004
    u8 pad_8[0x10 - 0x8];
    Volume m_Volumes[32];  // 0x0010
    Image m_Images[32];    // 0x0810
    s32 m_VolumeCount = 0;  // 0x1010
    s32 m_ImageCount = 0;   // 0x1014
    s32 m_ShapeCount = 0;   // 0x1018: every shape added (calc's counts for draw)
    u8 pad_101c[0x1020 - 0x101c];

    ReflectionShapeList(s32 images, s32 volumes) : m_ImageCapacity(images), m_VolumeCapacity(volumes) {}
    bool isFull() const { return m_VolumeCount >= m_VolumeCapacity || m_ImageCount >= m_ImageCapacity; }

    /** The number of shapes added since the last call. */
    s32 takeShapeCount() {
        s32 count = m_ShapeCount;
        m_ShapeCount = 0;
        return count;
    }
};
static_assert(offsetof(ReflectionShapeList, m_Images) == 0x810, "");
static_assert(offsetof(ReflectionShapeList, m_VolumeCount) == 0x1010, "");
static_assert(sizeof(ReflectionShapeList::Image) == 0x40, "");
static_assert(sizeof(ReflectionShapeList) == 0x1020, "");
static_assert(offsetof(AfterReflectionSetting::Link::Target, m_ImageMatrix) == 0x50, "");
static_assert(offsetof(AfterReflectionSetting::Link::Target, m_ImageSlot) == 0x130, "");
static_assert(offsetof(ModelReflectionRect, m_ImageSlot) == 0x130, "");

/**
 * The constants of the "reflection" shaders (constant buffer 11 of every stage, 0x950 bytes). Names follow
 * the parameters that are copied into them.
 */
struct ReflectionConstants {
    static const s32 IMAGE_COUNT = 16;
    static const s32 VOLUME_COUNT = 20;

    u64 m_GBufferTextures[4];  // 0x000: the G-buffer's colours 0-2 (the first filtered) and depth
    u64 m_RealPlaneColor;      // 0x020: the real target (model reflections only)
    u64 m_RealPlaneDepth;      // 0x028
    u64 m_PlaneDepth;          // 0x030: the plane reflection's depth
    u8 pad_038[0x40 - 0x38];
    u64 m_ImageTextures[IMAGE_COUNT];                // 0x040
    nn::util::Float4 m_ImageBounds[IMAGE_COUNT];  // 0x0c0
    nn::util::Float4 m_ImagePositions[VOLUME_COUNT];  // 0x1c0: the first IMAGE_COUNT used
    // x: the image's size, y: the length of the rays that may hit it, z: its weight.
    nn::util::Float4 m_ImageRays[VOLUME_COUNT];      // 0x300
    nn::util::FloatColumnMajor4x3 m_VolumeMtx[VOLUME_COUNT];  // 0x440: m_Volumes transposed
    f32 m_RayMaxLengthShort;            // 0x800
    f32 m_RayStepLength;                // 0x804
    f32 m_RayMaxLengthLong;             // 0x808
    f32 m_RayStepLength2;               // 0x80c
    f32 m_RayMaxLengthSide;             // 0x810
    f32 m_ColorIntensityBegin;          // 0x814
    f32 m_ColorIntensityEnd;            // 0x818
    f32 m_ColorIntensityDistance;       // 0x81c
    f32 m_ColorIntensityLinearRatio;    // 0x820
    f32 m_CharaColorIntensityBegin;     // 0x824
    f32 m_CharaColorIntensityEnd;       // 0x828
    f32 m_CharaColorIntensityDistance;  // 0x82c
    f32 m_IsForward;                    // 0x830
    f32 m_BlurSampleCountMax;           // 0x834
    f32 m_DirectColorRatio;             // 0x838: -1 when off
    f32 m_ScreenFadeRange;              // 0x83c
    f32 m_RayThicknessShort;            // 0x840
    f32 m_RayThicknessLong;             // 0x844
    f32 m_PlaneDepthYBase;              // 0x848
    f32 m_PlaneDepthYRange;             // 0x84c
    f32 m_LengthFadeShort;              // 0x850
    f32 m_LengthFadeLong;               // 0x854
    f32 m_CorrectsScreenEnd;            // 0x858
    f32 m_SideFaceBrightness;           // 0x85c
    f32 m_HideShortStep;                // 0x860: 100 when the parameter is 0
    f32 m_DisableUpperRange;            // 0x864
    f32 m_BaseAlpha;                    // 0x868
    f32 m_ShadowIntensity;              // 0x86c
    f32 m_MipOffset;                    // 0x870
    f32 m_MipScale;                     // 0x874
    f32 m_CharaMipOffset;               // 0x878
    f32 m_CharaMipScale;                // 0x87c
    f32 m_StrideShort;                  // 0x880
    f32 m_StrideLong;                   // 0x884
    f32 m_StrideNearLength;             // 0x888
    f32 m_StartStep;                    // 0x88c
    f32 m_StepLoopLimit;                // 0x890
    f32 m_Zero[3];                      // 0x894
    s32 m_BufferDiv;                    // 0x8a0
    s32 m_BufferDivY;                   // 0x8a4
    s32 m_DebugValue;                   // 0x8a8
    u8 pad_8ac[0x8b0 - 0x8ac];
    f32 m_RayZThreshold;                // 0x8b0
    f32 m_RayZRangeInv;                 // 0x8b4
    f32 m_NormalYThreshold;             // 0x8b8
    f32 m_IsNormalYAbs;                 // 0x8bc
    f32 m_ScreenSize[2];                // 0x8c0
    f32 m_ScreenSizeInv[2];             // 0x8c8
    f32 m_BufferSize[2];                // 0x8d0
    f32 m_BufferSizeInv[2];             // 0x8d8
    f32 m_BufferScale[2];               // 0x8e0
    f32 m_ColorRangeInv;                // 0x8e8: the traced colours are stored divided by the range
    f32 m_ColorRange;                   // 0x8ec
    f32 m_BaseBlurMin;                  // 0x8f0
    f32 m_BaseBlurMax;                  // 0x8f4
    f32 m_IncBlurPer1cm;                // 0x8f8
    f32 m_BlurSizeMax;                  // 0x8fc
    s32 m_ShapeCounts[3];               // 0x900: the reflection-map counts, or the face shapes
    f32 m_RmapBakeShadowIntensity;      // 0x90c
    nn::util::Float3 m_RmapIntensity;   // 0x910: "rmap_intensity" times "rmap_intensity_v"
    f32 m_RmapDynamicShadowIntensity;   // 0x91c
    f32 m_RealTargetConstants[2];       // 0x920
    f32 m_RealTargetMipCount;           // 0x928: 3 with "realTarget_useMipmap"
    f32 m_RmapUsesDetailTex;            // 0x92c
    f32 m_ModelAmbient[3];              // 0x930
    f32 m_Zero2;                        // 0x93c
    u8 pad_940[0x950 - 0x940];
};
static_assert(offsetof(ReflectionConstants, m_ImageRays) == 0x300, "");
static_assert(offsetof(ReflectionConstants, m_RayMaxLengthShort) == 0x800, "");
static_assert(offsetof(ReflectionConstants, m_ScreenSize) == 0x8c0, "");
static_assert(offsetof(ReflectionConstants, m_ModelAmbient) == 0x930, "");
static_assert(sizeof(ReflectionConstants) == 0x950, "");
static_assert(offsetof(ReflectionShapeList, m_Images) == 0x810, "");
static_assert(offsetof(ReflectionShapeList, m_VolumeCount) == 0x1010, "");

/** The bindless handle of `texture` (its first view) read with `sampler`. */
inline u64 TextureHandle(nn::gfx::Device* device, const Texture* texture, const nn::gfx::DescriptorSlot& sampler) {
    return nvnDeviceGetTextureHandle(device->ToNvnDevice(), texture->getSlot().GetIndex(), sampler.GetIndex());
}

/**
 * The constants of the coating pass (constant buffer 11 of the coating shaders, m_CoatingUniforms): the
 * coating shapes' images and volumes, as calc writes them.
 */
struct CoatingConstants {
    static const s32 SHAPE_COUNT = 32;

    u64 m_Textures[SHAPE_COUNT];                    // 0x000
    nn::util::FloatColumnMajor4x3 m_VolumeMtx[SHAPE_COUNT];  // 0x100: the volumes transposed
    nn::util::Float3 m_RmapIntensity;               // 0x700: "rmap_intensity" times "rmap_intensity_v"
    f32 m_RmapUsesDetailTex;                        // 0x70c
    s32 m_ShapeCount;                               // 0x710
};
static_assert(offsetof(CoatingConstants, m_RmapIntensity) == 0x700, "");

/** The inverse of the 4x3 matrix `m`, zero when it has none. */
// FAKE: nn::util::neon::MatrixInverse4x3 written out with its steps in another order.
static inline float32x4x4_t MatrixInverse4x3Local(float32x4x4_t m) {
    float32x4_t r1_yzxw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t r0_r1 = vmulq_f32(m.val[0], r1_yzxw);
    float32x4_t r2_zxyw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t p0 = vmulq_f32(r0_r1, r2_zxyw);
    float32x4_t r1_zxyw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t r2_yzxw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    // FAKE: __builtin_annotation has no effect; it keeps the order of the multiplications.
    uint64x2_t r0Bits = vreinterpretq_u64_f32(m.val[0]);
    uint64x2_t r0Ranked = {__builtin_annotation(vgetq_lane_u64(r0Bits, 0), "fake"),
                           __builtin_annotation(vgetq_lane_u64(r0Bits, 1), "fake")};
    float32x4_t r0 = vreinterpretq_f32_u64(r0Ranked);
    uint64x2_t r2Bits = vreinterpretq_u64_f32(r2_yzxw);
    // FAKE: __builtin_annotation has no effect; it keeps the order of the multiplications.
    uint64x2_t r2Ranked = {__builtin_annotation(vgetq_lane_u64(r2Bits, 0), "fake"),
                           __builtin_annotation(vgetq_lane_u64(r2Bits, 1), "fake")};
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), vreinterpretq_f32_u64(r2Ranked));
    float32x4_t detTerm = vsubq_f32(p0, p1);
    float32x2_t detPair = vpadd_f32(vget_low_f32(detTerm), vget_high_f32(detTerm));
    float32x2_t det2 = vadd_f32(detPair, vdup_lane_f32(detPair, 1));
    float32x4_t det4 = vdupq_lane_f32(det2, 0);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t rcpStep2 = vrecpsq_f32(rcp, det4);
    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    rcp = vmulq_f32(rcp, rcpStep2);

    float32x4x4_t t;
    nn::util::neon::MatrixTranspose4x3(&t, r0, m.val[1], m.val[2]);
    float32x4_t t1_yzxw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t2_zxyw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0_mul = vmulq_f32(t1_yzxw, t2_zxyw);
    float32x4_t t2_yzxw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t1_zxyw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0 = vfmsq_f32(c0_mul, t2_yzxw, t1_zxyw);
    float32x4_t row0 = vmulq_f32(rcp, c0);

    float32x4_t t0_zxyw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c1_mul = vmulq_f32(t2_yzxw, t0_zxyw);
    float32x4_t t0_yzxw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t c1 = vfmsq_f32(c1_mul, t0_yzxw, t2_zxyw);
    float32x4_t row1 = vmulq_f32(rcp, c1);

    float32x4_t c2 = vfmsq_f32(vmulq_f32(t1_zxyw, t0_yzxw), t1_yzxw, t0_zxyw);
    float32x4_t row2 = vmulq_f32(rcp, c2);
    float32x4_t tr = m.val[3];
    float32x4_t row3 = vmulq_laneq_f32(vnegq_f32(row0), tr, 0);
    row3 = vfmsq_laneq_f32(row3, row1, tr, 1);
    row3 = vfmsq_laneq_f32(row3, row2, tr, 2);

    float32x4x4_t inverse;
    inverse.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero));
    inverse.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero));
    inverse.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero));
    inverse.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
    return inverse;
}

/** Inverts `volume` in place, a 4x3 matrix (zero when it has no inverse). */
inline void InvertVolume(ReflectionShapeList::Volume& volume) {
    f32* rows = &volume.m_Rows[0].x;
    float32x4x4_t m;
    m.val[0] = vld1q_f32(rows);
    m.val[1] = vld1q_f32(rows + 4);
    m.val[2] = vld1q_f32(rows + 8);
    m.val[3] = vld1q_f32(rows + 12);
    float32x4x4_t inverse = MatrixInverse4x3Local(m);
    vst1q_f32(rows, inverse.val[0]);
    vst1q_f32(rows + 4, inverse.val[1]);
    vst1q_f32(rows + 8, inverse.val[2]);
    vst1q_f32(rows + 12, inverse.val[3]);
}

/** Stores `volume` transposed into `out` (a ColumnMajor4x3) using nn::util::MatrixStore. */
inline void StoreVolumeMtx(nn::util::FloatColumnMajor4x3* out, const ReflectionShapeList::Volume& volume) {
    const f32* rows = &volume.m_Rows[0].x;
    nn::util::MatrixRowMajor4x3fType m;
    m._m.val[0] = vld1q_f32(rows);
    m._m.val[1] = vld1q_f32(rows + 4);
    m._m.val[2] = vld1q_f32(rows + 8);
    m._m.val[3] = vld1q_f32(rows + 12);
    nn::util::MatrixStore(out, m);
}

/** Copies the world matrix of a bone into `volume`. */
inline void SetVolume(ReflectionShapeList::Volume& volume, const nn::util::MatrixRowMajor4x3fType& matrix) {
    float32x4x4_t rows = matrix._m;
    vst1q_f32(&volume.m_Rows[0].x, rows.val[0]);
    vst1q_f32(&volume.m_Rows[1].x, rows.val[1]);
    vst1q_f32(&volume.m_Rows[2].x, rows.val[2]);
    vst1q_f32(&volume.m_Rows[3].x, rows.val[3]);
}

/** The bounds every image starts with. */
inline nn::util::Vector4fType DefaultImageBounds() {
    nn::util::Vector4fType bounds;
    bounds._v = nn::util::neon::VectorSet(1.0f, 1.0f, 0.0f, 0.0f);
    return bounds;
}

/** The value of the material's float parameter `name`, 1 when it has none. */
inline f32 GetMaterialParam(nn::g3d::MaterialObj* material, const char* name) {
    s32 index = material->FindShaderParamIndex(name);
    if (index < 0) {
        return 1.0f;
    }
    return util::GetSourceParam<f32>(material, index);
}

/** The g3d model of the component's model. */
inline nn::g3d::ModelObj* GetG3dModel(const ReflectionMapComponent* component) {
    return static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel());
}

/**
 * Adds a reflection-map shape with its own image: the material's texture at the shape's sampler, placed with
 * the shape's bone, with the material's emission and opacity (the image and coating targets, and the
 * reflection faces of the model reflections).
 */
void AddFaceShape(ReflectionShapeList* list, const ReflectionMapComponent* component,
                  const ReflectionMapComponent::Shape* shape) {
    if (list->m_VolumeCount >= list->m_VolumeCapacity) {
        return;
    }
    if (list->m_ImageCount >= list->m_ImageCapacity) {
        return;
    }
    s32 sampler = shape->m_SamplerIndex;
    nn::g3d::ModelObj* g3d = GetG3dModel(component);
    if (sampler < 0) {
        return;
    }
    s32 material = (&g3d->GetShape(0)[shape->m_ShapeIndex])->GetResource()->GetMaterialIndex();
    nn::gfx::DescriptorSlot slot = GetG3dModel(component)->GetMaterial(material)->GetTexture(sampler).descriptorSlot;
    ReflectionShapeList::Image& image = list->m_Images[list->m_VolumeCount];
    image.m_Texture = slot;
    s32 bone = GetG3dModel(component)->GetShape(shape->m_ShapeIndex)->GetResource()->GetBoneIndex();
    nn::util::MatrixRowMajor4x3fType worldMtx =
        GetG3dModel(component)->GetSkeleton()->GetWorldMtxArray()[bone];
    SetVolume(list->m_Volumes[list->m_VolumeCount], worldMtx);
    InvertVolume(list->m_Volumes[list->m_VolumeCount]);
    switch (shape->m_Face) {
    case ReflectionMapComponent::FACE_FRONT:
        image.m_Params.x = 1.0f;
        break;
    case ReflectionMapComponent::FACE_BACK:
        image.m_Params.x = -1.0f;
        break;
    case ReflectionMapComponent::FACE_BOTH:
        image.m_Params.x = 0.0f;
        break;
    }
    image.m_Params.y = (shape->m_Options & ReflectionMapComponent::OPTION_SSR_ADD_IMAGE) ? 1.0f : 0.0f;
    material = GetG3dModel(component)->GetShape(shape->m_ShapeIndex)->GetResource()->GetMaterialIndex();
    image.m_Params.w = GetMaterialParam(GetG3dModel(component)->GetMaterial(material), "opacity");
    material = GetG3dModel(component)->GetShape(shape->m_ShapeIndex)->GetResource()->GetMaterialIndex();
    image.m_Params.z = GetMaterialParam(GetG3dModel(component)->GetMaterial(material), "emission");
    image.m_Size = 0.0f;
    if (shape->m_Range == ReflectionMapComponent::RANGE_SHORT) {
        image.m_Weight = 1.0f;
    } else if (shape->m_Range == ReflectionMapComponent::RANGE_NO_FADE) {
        image.m_Weight = -1.0f;
    }
    s32 index = list->m_VolumeCount;
    list->m_Images[index].m_Bounds = DefaultImageBounds();
    list->m_VolumeCount = index + 1;
    list->m_ImageCount++;
    list->m_ShapeCount++;
}

/**
 * Adds a character drawn into the reflections from its own image (an after-reflection model): `intensity`
 * scales its colour and `alpha` is its opacity; `primary` marks the scene's list.
 */
void AddForwardShape(f32 intensity, f32 alpha, ReflectionShapeList* list, const AfterReflectionComponent* component,
                     bool primary) {
    const AfterReflectionSetting* setting = component->m_Setting.get();
    if (setting->m_Hidden || setting->m_DisableTexture || alpha <= 0.0f) {
        return;
    }
    const AfterReflectionSetting::Link* link = component->m_Link;
    if (link == nullptr || list->isFull()) {
        return;
    }
    nn::gfx::DescriptorSlot slot = link->m_Target->m_ImageSlot;
    if (!slot.IsValid()) {
        return;
    }
    ReflectionShapeList::Image& image = list->m_Images[list->m_VolumeCount];
    image.m_Texture = slot;
    const u8* srcBytes = reinterpret_cast<const u8*>(link->m_Target->m_ImageMatrix);
    u8* dstBytes = reinterpret_cast<u8*>(&list->m_Volumes[list->m_VolumeCount]);
    // FAKE: the matrix is copied in 8-byte pieces, in the order the original reads and writes them.
    u64 w3, w1, w2, w0, w7, w5, w4, w6;
    std::memcpy(&w3, srcBytes + 0x18, 8);
    std::memcpy(&w1, srcBytes + 0x08, 8);
    std::memcpy(dstBytes + 0x08, &w1, 8);
    std::memcpy(dstBytes + 0x18, &w3, 8);
    std::memcpy(&w0, srcBytes + 0x00, 8);
    std::memcpy(&w2, srcBytes + 0x10, 8);
    std::memcpy(dstBytes + 0x10, &w2, 8);
    std::memcpy(dstBytes + 0x00, &w0, 8);
    std::memcpy(&w5, srcBytes + 0x28, 8);
    std::memcpy(&w7, srcBytes + 0x38, 8);
    std::memcpy(dstBytes + 0x38, &w7, 8);
    std::memcpy(&w4, srcBytes + 0x20, 8);
    std::memcpy(&w6, srcBytes + 0x30, 8);
    std::memcpy(dstBytes + 0x20, &w4, 8);
    // FAKE: FAKE_VALUE has no effect; it keeps the last two stores here.
    FAKE_VALUE(dstBytes);
    std::memcpy(dstBytes + 0x28, &w5, 8);
    std::memcpy(dstBytes + 0x30, &w6, 8);
    InvertVolume(list->m_Volumes[list->m_VolumeCount]);
    image.m_Params.x = primary ? 0.0f : 1.0f;
    image.m_Params.w = alpha;
    image.m_Params.y = 0.0f;
    image.m_Params.z = intensity - 1.0f;
    setting = component->m_Setting.get();
    if (setting->m_HasHeight) {
        // The rays that may hit the character reach its height: the setting's, or the top of its
        // image.
        f32 height = setting->m_Height;
        if (height <= 0.0f) {
            const AfterReflectionSetting::Link::Target* target = setting->m_Link->m_Target;
            height = target->m_ImageBaseY + target->m_ImageHeight * 0.5f;
        }
        image.m_Height = height;
        image.m_Size = 1.0f;
        image.m_Weight = 1.0f;
    }
    s32 index = list->m_VolumeCount;
    list->m_Images[index].m_Bounds = DefaultImageBounds();
    if (link->m_Target->m_IsImageMirrored) {
        float32x4_t& bounds = image.m_Bounds._v;
        bounds = vsetq_lane_f32(-1.0f, bounds, 0);
        bounds = vsetq_lane_f32(1.0f, bounds, 2);
    }
    list->m_VolumeCount = index + 1;
    list->m_ImageCount++;
    list->m_ShapeCount++;
}

/** Inverts `volume` in place, a 4x3 matrix (zero when it has no inverse). */
// FAKE: a second copy of InvertVolume for AddPlaneShape, with its steps in yet another order.
inline void InvertVolumePlane(ReflectionShapeList::Volume& volume) {
    using namespace nn::util::neon;
    f32* rows = &volume.m_Rows[0].x;
    float32x4_t m0 = vld1q_f32(rows);
    float32x4_t m1 = vld1q_f32(rows + 4);
    float32x4_t m2 = vld1q_f32(rows + 8);
    float32x4_t tr = vld1q_f32(rows + 12);

    float32x4_t r1_yzxw = VectorSwizzle(m1, detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t r2_zxyw = VectorSwizzle(m2, detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t r1_zxyw = VectorSwizzle(m1, detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t r2_yzxw = VectorSwizzle(m2, detail::SwizzleYZ, detail::SwizzleXW);
    // FAKE: __builtin_annotation has no effect; it keeps the order of the multiplications.
    uint64x2_t m0u = vreinterpretq_u64_f32(m0);
    uint64x2_t m0u_ann = {
        __builtin_annotation(vgetq_lane_u64(m0u, 0), "fake"),
        __builtin_annotation(vgetq_lane_u64(m0u, 1), "fake")};
    float32x4_t r0 = vreinterpretq_f32_u64(m0u_ann);
    uint64x2_t r2u = vreinterpretq_u64_f32(r2_yzxw);
    uint64x2_t r2u_ann = {
        // FAKE: __builtin_annotation has no effect; it keeps the order of the multiplications.
        __builtin_annotation(vgetq_lane_u64(r2u, 0), "fake"),
        __builtin_annotation(vgetq_lane_u64(r2u, 1), "fake")};
    float32x4_t r2_yzxw_ann = vreinterpretq_f32_u64(r2u_ann);
    float32x4_t p0 = vmulq_f32(vmulq_f32(m0, r1_yzxw), r2_zxyw);
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), r2_yzxw_ann);
    float32x4_t detTerm = vsubq_f32(p0, p1);
    float32x2_t detPair = vpadd_f32(vget_low_f32(detTerm), vget_high_f32(detTerm));
    float32x2_t det2 = vadd_f32(detPair, vdup_lane_f32(detPair, 1));
    float32x4_t det4 = vdupq_lane_f32(det2, 0);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t rcpStep2 = vrecpsq_f32(rcp, det4);

    float32x4x4_t t;
    MatrixTranspose4x3(&t, m0, m1, m2);
    float32x4_t t1_yzxw = VectorSwizzle(t.val[1], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t t2_zxyw = VectorSwizzle(t.val[2], detail::SwizzleZX, detail::SwizzleYW);
    rcp = vmulq_f32(rcp, rcpStep2);
    float32x4_t t2_yzxw = VectorSwizzle(t.val[2], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t t1_zxyw = VectorSwizzle(t.val[1], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t t0_zxyw = VectorSwizzle(t.val[0], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t t0_yzxw = VectorSwizzle(t.val[0], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t c0 = vfmsq_f32(vmulq_f32(t1_yzxw, t2_zxyw), t2_yzxw, t1_zxyw);
    float32x4_t c1 = vfmsq_f32(vmulq_f32(t2_yzxw, t0_zxyw), t0_yzxw, t2_zxyw);
    float32x4_t c2 = vfmsq_f32(vmulq_f32(t1_zxyw, t0_yzxw), t1_yzxw, t0_zxyw);

    float32x4_t row0 = vmulq_f32(rcp, c0);
    float32x4_t row1 = vmulq_f32(rcp, c1);
    float32x4_t row2 = vmulq_f32(rcp, c2);
    float32x4_t row3 = vmulq_laneq_f32(vnegq_f32(row0), tr, 0);
    row3 = vfmsq_laneq_f32(row3, row1, tr, 1);
    row3 = vfmsq_laneq_f32(row3, row2, tr, 2);

    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    vst1q_f32(rows, vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero)));
    vst1q_f32(rows + 4, vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero)));
    vst1q_f32(rows + 8, vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero)));
    vst1q_f32(rows + 12, vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero)));
}

/**
 * Adds a reflection-map shape that stops the rays (the "SSR_Stop" and "SSR_End" targets): a volume placed with
 * the shape's bone, without an image.
 */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) void AddPlaneShape(ReflectionShapeList* list, const ReflectionMapComponent* component,
                                             const ReflectionMapComponent::Shape* shape) {
    if (list->m_VolumeCount >= list->m_VolumeCapacity) {
        return;
    }
    if (shape->m_Range == ReflectionMapComponent::RANGE_SHORT) {
        list->m_Images[list->m_VolumeCount].m_Weight = 1.0f;
    } else if (shape->m_Range == ReflectionMapComponent::RANGE_NO_FADE) {
        list->m_Images[list->m_VolumeCount].m_Weight = -1.0f;
    }
    s32 bone = GetG3dModel(component)->GetShape(shape->m_ShapeIndex)->GetResource()->GetBoneIndex();
    nn::util::MatrixRowMajor4x3fType worldMtx =
        GetG3dModel(component)->GetSkeleton()->GetWorldMtxArray()[bone];
    SetVolume(list->m_Volumes[list->m_VolumeCount], worldMtx);
    InvertVolumePlane(list->m_Volumes[list->m_VolumeCount]);
    list->m_VolumeCount++;
    list->m_ShapeCount++;
}

}  // namespace

/** Gives the debug parameters their default values. */
void ReflectionObj::resetParams() {
    m_RayZThreshold = 0.0f;
    m_IsSsrEnabled = true;
    m_IsDeferredEnabled = true;
    m_IsForwardEnabled = false;
    m_IsModelReflectionEnabled = false;
    m_IsFaceTargetEnabled = false;
    m_IsRealTargetEnabled = false;
    // FAKE: `this` goes through __builtin_annotation, which has no effect; it decides how the address is
    // formed.
    reinterpret_cast<ReflectionObj*>(__builtin_annotation(reinterpret_cast<uintptr_t>(this), "fake"))->m_CorrectsScreenEnd = true;
    m_IsNormalYAbs = false;
    m_MasksByDetail = false;
    m_NormalYThreshold = 0.9f;
    m_ColorRange = 1.0f;
    m_RayMaxLength = 2.0f;
    m_SkipsSunSpecular = false;
    m_SkipsSunSpecularSsr = false;
    m_UsesPrevOtherReflection = false;
    m_IsOnlyIbl = false;
    m_RayStepLength = 0.1f;
    m_ShaderDebugValue = 0;
    m_RayMaxLength2 = 30.0f;
    m_IsCharaColorIntensityEnabled = false;
    m_IsCharaColorIntensityOnlyAr = false;
    m_RayStepLength2 = 1.0f;
    m_MaxThickness = 0.2f;
    reserved_1184 = false;
    m_SkipsLongRangeDepth = false;
    m_MaxThicknessLong = 5.0f;
    m_RayThicknessShort = 0.2f;
    m_SwapsBlurPasses = false;
    m_IsBlurEx = false;
    m_RayThicknessLong = 5.0f;
    m_RayMaxLengthShort = 2.0f;
    m_SkipsArPixel = false;
    m_UsesFillEdge = true;
    m_RealTargetUsesMipmap = false;
    m_RealTargetUsesShading = false;
    m_RayMaxLengthLong = 30.0f;
    m_RayMaxLengthSide = 2.0f;
    m_ColorIntensityBegin = 1.0f;
    m_ColorIntensityEnd = 0.5f;
    m_ColorIntensityDistance = 10.0f;
    m_ColorIntensityLinearRatio = 0.0f;
    m_SideFaceBrightness = 0.3f;
    m_StrideNearLength = 2.0f;
    m_StrideShort = 8.0f;
    m_StrideLong = 12.0f;
    m_StartStep = 0.0f;
    m_CharaColorIntensityDistance = 10.0f;
    m_DirectColorRatio = 0.0f;
    m_CharaColorIntensityBegin = 1.0f;
    m_CharaColorIntensityEnd = 0.5f;
    // FAKE: cleared in halves, the high one first.
    f32* realTargetPoint = reinterpret_cast<f32*>(&m_RealTargetPoint);
    std::memset(&realTargetPoint[2], 0, 2 * sizeof(f32));
    m_IsBlockingSlipThrough = false;
    m_LengthFadeShort = 0.2f;
    m_LengthFadeLong = 1.0f;
    // FAKE: the limit is prepared here, well before it is stored; __builtin_annotation has no effect.
    s32 stepLoopLimit = __builtin_annotation(40, "fake");
    std::memset(&realTargetPoint[0], 0, 2 * sizeof(f32));
    m_ScreenFadeRange = 0.1f;
    m_ClearColorAlpha = 1.0f;
    m_DisableUpperRange = -1.0f;
    m_HideShortStep = 0;
    m_ModelUsesCharaFront = false;
    m_ModelMipOffset = 0.0f;
    m_ModelMipScale = 1.0f;
    m_ModelColorIntensityBegin = 0.5f;
    m_ModelColorIntensityEnd = 0.25f;
    m_ModelCharaMipOffset = 0.0f;
    m_ModelCharaMipScale = 1.0f;
    m_ModelUsesCharaMip = false;
    m_ModelAmbient._v = nn::util::neon::VectorSet(1.0f, 1.0f, 1.0f);
    m_StepLoopLimit = stepLoopLimit;
    m_BufferDiv = 3;
    m_BufferDivY = 0;
    m_BaseBlurMin = 0.0f;
    m_BaseBlurMax = 0.5f;
    m_IncBlurPer1cm = 0.05f;
    m_BlurSizeMax = 2.0f;
    m_FaceTargetEye._v = nn::util::neon::VectorSet(0.0f, 3.0f, -100.0f);
    m_BlurSampleCountMax = 32;
    m_UsesChara = false;
    m_CharaLength = 0.0f;
    m_CharaLengthHeightScale = 1.2f;
    m_ModelRayMaxLength = 8.0f;
    m_ModelLengthFade = 0.2f;
    m_ModelBaseAlpha = 1.0f;
    m_ModelShadowIntensity = 0.0f;
    m_ModelColorIntensityDistance = 10.0f;
    m_ModelCharaColorIntensity = 1.0f;
    m_FaceTargetAt._v = nn::util::neon::VectorSet(0.0f, 3.0f, 100.0f);
    m_FaceTargetRenderSize._v = nn::util::neon::VectorSet(50.0f, 6.0f, 100.0f);
    m_RealPlaneHeight = 0;
    m_RealTargetNormal._v = nn::util::neon::VectorSet(0.0f, 0.0f, 1.0f);
    m_RealTargetConstants[0] = 1.0f;
    m_RealTargetConstants[1] = 0.0f;
    m_RealTargetResolutionLevel = 1;
    m_RealPlaneWidth = 0;
    m_RmapIntensity = 1.0f;
    std::memcpy(&m_RmapIntensityV, &nn::util::Vector3f::ConstantOne, sizeof(m_RmapIntensityV));
    m_RmapUsesDetailTex = true;
    m_RmapBakeShadowIntensity = 0.0f;
    m_RmapDynamicShadowIntensity = 0.0f;
    m_IsPlaneDepthEnabled = false;
    m_PlaneDepthYBase = 0.0f;
    m_PlaneDepthYRange = 0.1f;
    // FAKE: a second use of the limit that does nothing.
    if (__builtin_annotation(0, "fake") == 0) {
        static_cast<void>(__builtin_annotation(stepLoopLimit, "fake"));
    }
}

/** Takes the reflection cameras off the manager before the object is deleted. */
bool ReflectionObj::destroy() {
    if (m_RealCamera != nullptr) {
        m_RealCamera->m_Manager->removeCamera(m_RealCamera);
    }
    if (m_RealPlaneCamera != nullptr) {
        m_RealPlaneCamera->m_Manager->removeCamera(m_RealPlaneCamera);
    }
    if (m_PlaneDepthCamera != nullptr) {
        m_PlaneDepthCamera->m_Manager->removeCamera(m_PlaneDepthCamera);
    }
    return ScreenSpaceObj::destroy();
}

/**
 * Resizes the traced buffers when the screen size changes (EVENT_RESIZE, `arg` the new width and height).
 * EVENT_RESET_SCRIPT_SETTINGS and EVENT_STARTUP change nothing but count as handled.
 */
bool ReflectionObj::onEvent(s32 event, const void* arg) {
    bool isTaken = true;
    switch (event) {
    case Renderer::EVENT_RESIZE: {
        const f32* size = static_cast<const f32*>(arg);
        s32 width = size[0];
        s32 height = size[1];
        m_Textures[0].resize(width, height);
        m_Textures[2].resize(width, height);
        m_Textures[1].resize(width, height);
        m_Textures[3].resize(width, (height + 31) / 64);
        s32 planeWidth = width / 2;
        if (planeWidth > 800) {
            planeWidth = 800;
        }
        s32 planeHeight = height / 2;
        if (planeHeight > 450) {
            planeHeight = 450;
        }
        m_RealPlaneFrame->resize(planeWidth, planeHeight);
        break;
    }
    case Renderer::EVENT_RESET_SCRIPT_SETTINGS:
    case Renderer::EVENT_STARTUP:
        break;
    default:
        isTaken = false;
        break;
    }
    return isTaken;
}

/**
 * Draws the filter shader over the screen into the stencil of the scene frame's depth, with the stencil state
 * 13 (draw runs it after each pass that marks the stencil).
 */
void ReflectionObj::_drawStencilFilter(CommandBuffer& buffer) {
    buffer.current().SetDepthStencilState(&m_StencilState13);
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        frame->setDepthTarget(buffer);
    }
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        frame->setViewport(buffer);
    }
    LoadShader(buffer, m_FilterShaders[0]);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
}

namespace {

/** True when the element's owner is a shape with one of the `mask` bits in its special mask. */
// FAKE: the two tests are combined at the end instead of with `&&`.
inline bool HasSpecialMask(const element::Element* e, u32 mask) {
    Shape* shape = e->m_Owner.get<Shape>();
    bool isOther = shape == nullptr;
    bool isSet;
    if (!isOther) {
        isSet = (shape->m_SpecialMask & mask) != 0;
    }
    return !isOther && isSet;
}

/** Draws the full-screen triangle of a screen pass. */
inline void DrawScreenTriangle(CommandBuffer& buffer) {
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

/** Gives the vertex, pixel and compute shaders the view constants of `camera`. */
inline void SetSceneConstants(CommandBuffer& buffer, const Camera* camera) {
    nn::gfx::GpuAddress address;
    camera->m_Uniform.getGpuAddress(&address);
    nn::gfx::CommandBuffer& commands = buffer.current();
    commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
    commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Compute, address, 0x1f0);
}

/** Gives the vertex, pixel and compute shaders the reflection constants in `uniform`. */
inline void SetReflectionConstants(CommandBuffer& buffer, const UniformBuffer& uniform) {
    s32 current = buffer.m_Current;
    nn::gfx::GpuAddress address;
    uniform.getGpuAddress(&address);
    nn::gfx::CommandBuffer& commands = buffer.m_Buffers[current];
    commands.SetConstantBuffer(11, nn::gfx::ShaderStage_Vertex, address, sizeof(ReflectionConstants));
    commands.SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, address, sizeof(ReflectionConstants));
    commands.SetConstantBuffer(11, nn::gfx::ShaderStage_Compute, address, sizeof(ReflectionConstants));
}

/** Gives the vertex and pixel shaders the `size` bytes of constants in `uniform`. */
inline void SetUniformConstants(CommandBuffer& buffer, const UniformBuffer& uniform, size_t size) {
    s32 current = buffer.m_Current;
    nn::gfx::GpuAddress address;
    uniform.getGpuAddress(&address);
    nn::gfx::CommandBuffer& commands = buffer.m_Buffers[current];
    commands.SetConstantBuffer(11, nn::gfx::ShaderStage_Vertex, address, size);
    commands.SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, address, size);
}

/** Gives the pixel shader `texture` to read with `sampler` as texture `slot`. */
inline void SetPixelTexture(CommandBuffer& buffer, s32 slot, const nn::gfx::DescriptorSlot& texture,
                            const nn::gfx::DescriptorSlot& samplerSlot) {
    s32 current = buffer.m_Current;
    buffer.m_Buffers[current].SetTextureAndSampler(slot, nn::gfx::ShaderStage_Pixel, texture, samplerSlot);
}
/** Gives the pixel shader the texture of the slot `texture`, read with `sampler`, as texture `slot`. */
inline void SetPixelTexture(CommandBuffer& buffer, s32 slot, const nn::gfx::DescriptorSlot& texture,
                            const util::Sampler& sampler) {
    s32 current = buffer.m_Current;
    const nn::gfx::DescriptorSlot& samplerSlot = sampler.m_Slot;
    buffer.m_Buffers[current].SetTextureAndSampler(slot, nn::gfx::ShaderStage_Pixel, texture, samplerSlot);
}

/** Gives the pixel shader the first view of `texture`, read with `sampler`, as texture `slot`. */
inline void SetPixelTexture(CommandBuffer& buffer, s32 slot, const Texture* texture, const util::Sampler& sampler) {
    s32 current = buffer.m_Current;
    nn::gfx::DescriptorSlot textureSlot = texture->getSlot();
    const nn::gfx::DescriptorSlot& samplerSlot = sampler.m_Slot;
    buffer.m_Buffers[current].SetTextureAndSampler(slot, nn::gfx::ShaderStage_Pixel, textureSlot, samplerSlot);
}

/** The view the forward draws are culled with. */
inline void SetForwardView(Manager* manager, const Camera* camera) {
    manager->m_Renderer->m_Views[COLLECT_TYPE_DEFAULT] = camera->m_RenderView;
}

/**
 * Registers the image views of `texture`, if it has none yet, so that a compute pass can write it (the copy
 * in src/gfx/manager.cpp).
 */
void EnableImageSlots(Texture* texture) {
    texture->m_HasImageSlots = true;
    if (texture->m_ImageSlots.empty() && texture->m_ViewCount != 0) {
        texture->m_ImageSlots.resize(texture->m_ViewCount);
        for (s32 i = 0; i < texture->m_ViewCount; i++) {
            texture->m_ImageSlots[i] = texture->m_Manager->registerImage(&texture->m_Views[i]);
        }
    }
}

/** What clearColors clears the first colour buffer of `frame` to. */
void SetClearColor(FrameBuffer* frame, f32 r, f32 g, f32 b, f32 a) {
    frame->m_ClearColor[0] = r;
    frame->m_ClearColor[1] = g;
    frame->m_ClearColor[2] = b;
    frame->m_ClearColor[3] = a;
}

/** The textures of the resolve pass. */
// FAKE: kept together in a struct so that they lie side by side on the stack.
struct ResolveTextures {
    const ReflectionObj* m_Obj;
    const util::TextureSet* m_Textures;
    nn::gfx::DescriptorSlot m_LightSlot;
    nn::gfx::DescriptorSlot m_LightSlot2;
    nn::gfx::DescriptorSlot m_FrameDepthSlot;
    nn::gfx::DescriptorSlot m_PlaneDepthSlot;

    /** Gives them to the pixel shader. */
    void bind(CommandBuffer& buffer) const {
        SetPixelTexture(buffer, 5, m_Textures[0].m_TextureSlot, m_Obj->m_BilinearSampler);
        const util::Sampler& pointSampler = m_Obj->m_PointSampler;
        SetPixelTexture(buffer, 6, m_LightSlot, pointSampler);
        SetPixelTexture(buffer, 7, m_LightSlot2, pointSampler);
        SetPixelTexture(buffer, 0, m_FrameDepthSlot, pointSampler);
        SetPixelTexture(buffer, 1, m_PlaneDepthSlot, pointSampler);
    }
};

/**
 * The depth the long rays are traced in: the plane depth, or the G-buffer's (`gbufferSlot`) when the plane
 * depth is not drawn.
 */
inline nn::gfx::DescriptorSlot LongRangeDepthSlot(const ReflectionObj* reflection, nn::gfx::DescriptorSlot gbufferSlot) {
    if (reflection->m_SkipsLongRangeDepth) {
        return gbufferSlot;
    }
    return reflection->m_PlaneDepth->getSlot();
}

}  // namespace

/**
 * Draws the reflections, after the deferred lighting: the stencil marks of the pixels that reflect, the
 * reflection coating, the second depth of the long rays, the ray trace at the reduced size (and of the
 * forward faces), the edge fill and the blur of the traced colour, the resolve over the lit colour with the
 * image based lighting (IBL), and the model reflections. The full-screen passes draw one triangle.
 */
void ReflectionObj::draw(CommandBuffer& buffer) {
    if (!m_IsDeferredEnabled) {
        return;
    }
    // Only the IBL resolve is drawn without SSR, or with "onlyIBL".
    bool onlyIbl = !m_IsSsrEnabled || m_ForcesOnlyIbl || m_IsOnlyIbl;
    // The lit colour of the scene and its second target, which the coating pass and the resolve
    // read.
    ColorBuffer* lightColor = m_Manager->findColorBuffer("full_r11g11b10");
    ColorBuffer* lightColor2 = m_Manager->findColorBuffer("full_r10g10b10a2");
    bool drawsCoating = m_CoatingShapeCount >= 1 && !m_SkipsCoating && lightColor != nullptr;

    // The traced colour and weight are cleared to "clearColorAlpha" (0 with the edge fill, which
    // tells the missing pixels by their alpha), the blur radius to 0.
    f32 clearAlpha = m_UsesFillEdge ? 0.0f : m_ClearColorAlpha;
    {
        s32 current = buffer.m_Current;
        nn::gfx::ColorTargetView* target = m_Textures[0].m_Texture->m_Targets.get();
        buffer.m_Buffers[current].ClearColor(target, 0.0f, 0.0f, 0.0f, clearAlpha, nullptr);
    }
    {
        s32 current = buffer.m_Current;
        nn::gfx::ColorTargetView* target = m_Textures[1].m_Texture->m_Targets.get();
        buffer.m_Buffers[current].ClearColor(target, 0.0f, 0.0f, 0.0f, clearAlpha, nullptr);
    }
    {
        s32 current = buffer.m_Current;
        nn::gfx::ColorTargetView* target = m_Textures[2].m_Texture->m_Targets.get();
        buffer.m_Buffers[current].ClearColor(target, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
    }
    buffer.current().SetBlendState(&m_Blend);
    {
        s32 current = buffer.m_Current;
        const nn::gfx::RasterizerState* rasterizer = &m_Rasterizer;
        buffer.m_Buffers[current].SetRasterizerState(rasterizer);
    }
    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);

    // The depth the long rays march against: the plane-reflection shapes' own (m_PlaneDepth), or
    // the G-buffer's.
    nn::gfx::DescriptorSlot gbufferDepthSlot =
        std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthBuffer()->getSlot();
    nn::gfx::DescriptorSlot longDepthSlot = LongRangeDepthSlot(this, gbufferDepthSlot);
    // The scene camera (constant buffer 2) and the reflection constants (11) for the vertex,
    // pixel and compute stages.
    SetSceneConstants(buffer, m_Camera);
    SetReflectionConstants(buffer, m_SceneUniforms);
    nn::gfx::DescriptorSlot frameSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getColorSlot(0);
    nn::gfx::DescriptorSlot lightSlot = lightColor->getSlot();
    nn::gfx::DescriptorSlot lightSlot2 = lightColor2->getSlot();

    // The "ssr_blend" variants ("type", "apply_sun_shading", "use_parallax_corrected", "is_ortho",
    // "exist_coating" in the constructor's order): type 0 is the resolve with the traced colour, 1
    // the IBL alone, 2 is unused here. The sun's specular is on when the sun is lit and
    // "skipSunSpecular" is off ("skipSunSpecular_ssr" drops it for type 0).
    Renderer* renderer = m_Manager->m_Renderer;
    const LightData* sun = (renderer->m_ManualSunEnable ? renderer->m_GlobalLight.m_Handle : renderer->m_BakeSunLight.m_Handle).m_Light;
    bool cube = m_HasCubeBase;
    bool ortho = !m_Camera->m_Projection->m_IsPerspective;
    float32x4_t bakeScale = renderer->m_SunColorScale._v;
    // FAKE: the ones are in a local, so that a value is chosen instead of a branch.
    float32x4_t one = vdupq_n_f32(1.0f);
    float32x4_t scale = renderer->m_ManualSunEnable ? one : bakeScale;
    float32x4_t color = vmulq_f32(sun->m_Color._v, scale);
    f32 sunPower = vgetq_lane_f32(color, 0) + vgetq_lane_f32(color, 1) + vgetq_lane_f32(color, 2);
    bool sunShading = !m_SkipsSunSpecular && sunPower != 0.0f;
    ShaderVariations::Combination resolveIndex;
    resolveIndex.add(0, 3);
    resolveIndex.add(m_SkipsSunSpecularSsr ? 0 : sunShading, 2);
    resolveIndex.add(cube, 2);
    resolveIndex.add(ortho, 2);
    resolveIndex.add(drawsCoating, 2);
    ShaderVariations::Combination iblIndex;
    iblIndex.add(1, 3);
    iblIndex.add(sunShading, 2);
    iblIndex.add(cube, 2);
    iblIndex.add(ortho, 2);
    iblIndex.add(drawsCoating, 2);
    ShaderVariations::Combination thirdIndex;
    thirdIndex.add(2, 3);
    thirdIndex.add(sunShading, 2);
    thirdIndex.add(cube, 2);
    thirdIndex.add(ortho, 2);
    thirdIndex.add(drawsCoating, 2);
    std::shared_ptr<Shader> resolveShader = m_ShadingShaders[resolveIndex.m_Index];
    std::shared_ptr<Shader> iblShader = m_ShadingShaders[iblIndex.m_Index];
    std::shared_ptr<Shader> thirdShader = m_ShadingShaders[thirdIndex.m_Index];

    if (onlyIbl) {
        // The coating pass, then the IBL resolve over the screen where the stencil allows it.
        if (drawsCoating && _drawReflectionCoating(buffer, lightColor, lightColor2)) {
            nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
        }
        {
            s32 current = buffer.m_Current;
            const nn::gfx::BlendState* blend = m_BlendsAdditive ? &m_Blend1 : &m_Blend0;
            buffer.m_Buffers[current].SetBlendState(blend);
        }
        m_Manager->setFrameBufferView(buffer);
        m_Manager->setScreenViewport(buffer);
        {
            s32 current = buffer.m_Current;
            const nn::gfx::DescriptorSlot& sampler = m_PointSampler.m_Slot;
            buffer.m_Buffers[current].SetTextureAndSampler(6, nn::gfx::ShaderStage_Pixel, lightSlot, sampler);
        }
        buffer.current().SetTextureAndSampler(7, nn::gfx::ShaderStage_Pixel, lightSlot2, m_PointSampler.m_Slot);
        buffer.current().SetDepthStencilState(&m_StencilState15);
        LoadShader(buffer, iblShader);
        DrawScreenTriangle(buffer);
        _drawStencilFilter(buffer);
        return;
    }

    // The depth-stencil of the scene's frame, and the scratch depth-stencil ("full_d24s8") that
    // holds the plane-reflection shapes' depth and, at the traced size, the stencil marks.
    DepthBuffer* planeDepth = m_PlaneDepth;
    DepthBuffer* frameDepth = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthBuffer();
    // The slots of their second views.
    nn::gfx::DescriptorSlot frameDepthSlot = GetArrayViewSlot(frameDepth);
    nn::gfx::DescriptorSlot planeDepthSlot = GetArrayViewSlot(planeDepth);
    nn::gfx::DepthStencilView* planeDepthTarget = planeDepth->m_Targets.get();
    nn::gfx::DepthStencilView* frameDepthTarget = frameDepth->m_Targets.get();
    {
        // A copy of the frame buffer pointer that nothing reads.
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
    }
    // The traced passes' viewport.
    f32 tracedWidth = m_BufferWidthF;
    f32 tracedHeight = m_BufferHeightF;

    // Clears the stencil of the scene's frame (stencil state 13).
    if (!m_SkipsStencilClear) {
        buffer.current().SetDepthStencilState(&m_StencilState13);
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
            frame->setDepthTarget(buffer);
        }
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
            frame->setViewport(buffer);
        }
        LoadShader(buffer, m_FilterShaders[0]);
        DrawScreenTriangle(buffer);
    }

    // The stencil marks, in the scene's depth-stencil: which pixels reflect and how.
    if (!m_SkipsStencilMarks) {
        ColorTargetPair(buffer).set(buffer, frameDepthTarget);
        m_Manager->setScreenViewport(buffer);
        if (!m_SkipsSpecialMaskMarks) {
            // The shapes marked "SSR_Disable" ("SsrFace" too with the forward SSR), those of
            // RENDER_CATEGORY_SSR_DISABLE_MASK and, with "ar pixel", the after-reflection elements, drawn
            // with stencil state 6; then the same in the "fade_scene" scene, with its camera.
            u32 mask = Shape::SPECIAL_MASK_SSR_DISABLE;
            if (m_IsSsrEnabled && m_IsForwardEnabled) {
                mask |= Shape::SPECIAL_MASK_SSR_FACE;
            }
            bool picksOverlay = m_SkipsArPixel;
            s32 count = m_Scene->m_ElementManager->pickup(
                [mask, picksOverlay](const element::Element* e) {
                    if (e->m_RenderCategory == RENDER_CATEGORY_SSR_DISABLE_MASK) {
                        return true;
                    }
                    if (picksOverlay && e->m_CollectType == element::COLLECT_AFTER_REFLECTION) {
                        return true;
                    }
                    // FAKE: the tests are combined at the end instead of with `&&`.
                    Shape* shape = e->m_Owner.get<Shape>();
                    bool isOther = shape == nullptr;
                    bool isSet;
                    if (!isOther) {
                        isSet = (shape->m_SpecialMask & mask) != 0;
                    }
                    return !isOther && isSet;
                },
                0);
            if (count > 0) {
                buffer.current().SetDepthStencilState(&m_StencilState6);
                m_Manager->m_Renderer->clearDrawCache();
                m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_SHADOW);
            }
            SceneObjOrthoClipZ* fadeScene =
                dynamic_cast<SceneObjOrthoClipZ*>(m_Manager->m_Renderer->findObj("fade_scene"));
            if (fadeScene != nullptr) {
                s32 fadeCount = fadeScene->m_ElementManager->pickup(
                    [mask, picksOverlay](const element::Element* e) {
                        if (e->m_RenderCategory == RENDER_CATEGORY_SSR_DISABLE_MASK) {
                            return true;
                        }
                        if (picksOverlay && e->m_CollectType == element::COLLECT_AFTER_REFLECTION) {
                            return true;
                        }
                        // FAKE: the tests are combined at the end instead of with `&&`.
                        Shape* shape = e->m_Owner.get<Shape>();
                        bool isOther = shape == nullptr;
                        bool isSet;
                        if (!isOther) {
                            isSet = (shape->m_SpecialMask & mask) != 0;
                        }
                        return !isOther && isSet;
                    },
                    0);
                if (fadeCount > 0) {
                    if (count < 1) {
                        buffer.current().SetDepthStencilState(&m_StencilState6);
                    }
                    fadeScene->m_Camera->setConstantBuffer(buffer, true, true, false, false);
                    m_Manager->m_Renderer->clearDrawCache();
                    fadeScene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_SHADOW);
                    m_Scene->m_Camera->setConstantBuffer(buffer, true, true, false, false);
                }
            }
        }
        // The shapes marked "SSR_Force", stencil state 5.
        bool withForce = false;
        if (!m_SkipsFaceMarks) {
            withForce = m_Scene->m_ElementManager->pickup(
                            [](const element::Element* e) {
                                if (!IsReflectedCategory(e->m_RenderCategory) || e->m_CollectType != element::COLLECT_DEFAULT) {
                                    return false;
                                }
                                return HasSpecialMask(e, Shape::SPECIAL_MASK_SSR_FORCE);
                            },
                            0) > 0;
            if (withForce) {
                buffer.current().SetDepthStencilState(&m_StencilState5);
                SetForwardView(m_Manager, m_Camera);
                m_Manager->m_Renderer->clearDrawCache();
                m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_SHADOW);
            }
        }
        // The "ssr_mask" variants among m_ForceShaders: "with_force", "only_force",
        // "mask_by_detail".
        bool onlyForce = withForce && m_NormalYThreshold >= 1.0f;
        u8 masksByDetail = m_MasksByDetail;
        if (onlyForce) {
            // Every pixel passes the threshold: only the forced shapes (stencil state 4).
            buffer.current().SetDepthStencilState(&m_StencilState4);
            ShaderVariations::Combination maskIndex;
            maskIndex.add(0, 2);
            maskIndex.add(1, 2);
            maskIndex.add(masksByDetail, 2);
            LoadShader(buffer, m_ForceShaders[maskIndex.m_Index]);
            DrawScreenTriangle(buffer);
        } else {
            if (withForce) {
                // Phase 2 writes the pixels past the normal threshold into m_Textures[2] where
                // the stencil allows (state 1); the mask then reads it "with_force".
                ColorTargetPair(buffer, m_Textures[2].m_Texture->m_Targets.get()).set(buffer, frameDepthTarget);
                buffer.current().SetDepthStencilState(&m_StencilState1);
                LoadShader(buffer, m_PhaseShaders[2]);
                DrawScreenTriangle(buffer);
                nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
                ColorTargetPair(buffer).set(buffer, frameDepthTarget);
            }
            // The normal-threshold mask (stencil state 2), alone without the face marks.
            {
                s32 current = buffer.m_Current;
                const nn::gfx::DepthStencilState* state = &m_StencilState2;
                buffer.m_Buffers[current].SetDepthStencilState(state);
            }
            ShaderVariations::Combination maskIndex;
            maskIndex.add(withForce, 2);
            maskIndex.add(0, 2);
            maskIndex.add(masksByDetail, 2);
            LoadShader(buffer, m_ForceShaders[maskIndex.m_Index]);
            if (withForce) {
                SetPixelTexture(buffer, 6, m_Textures[2].m_TextureSlot, m_PointSampler);
                DrawScreenTriangle(buffer);
                {
                    s32 current = buffer.m_Current;
                    nn::gfx::ColorTargetView* target = m_Textures[2].m_Texture->m_Targets.get();
                    buffer.m_Buffers[current].ClearColor(target, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
                }
            }
        }
        if (withForce) {
            buffer.current().SetDepthStencilState(&m_StencilState8);
            LoadShader(buffer, m_FilterShaders[0]);
        }
        DrawScreenTriangle(buffer);
    }

    // The model reflections' face target: the "ReflectionFaceTarget" shapes, gathered when it or the real
    // target is drawn.
    element::List faceList;
    if (m_FaceShapeCount >= 1 || isRealTargetEnabled() ||
        (isFaceTargetEnabled() && m_FaceTargetRenderSize._v[0] > 0.0f && m_FaceTargetRenderSize._v[1] > 0.0f &&
         m_FaceTargetRenderSize._v[2] > 0.0f)) {
        m_Scene->m_ElementManager->pickupUnsorted(&faceList, [](const element::Element* e) {
            if (e->m_CollectType != element::COLLECT_DEFAULT || !IsReflectedCategory(e->m_RenderCategory)) {
                return false;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && (shape->m_SpecialMask & Shape::SPECIAL_MASK_REFLECTION_FACE) != 0;
        });
    }
    // A forward-drawn face reflects the real target: the forward pass draws the model
    // reflections then, after the resolve.
    // FAKE: the real target's test before the count.
    bool isReal = isRealTargetEnabled();
    s32 faceCount = faceList.m_Elements.size();
    bool reflectsForward = false;
    if (isReal) {
        reflectsForward = _isExistForwardReflectionFace();
    }
    bool hasNoFaces = faceCount < 1;
    bool drawsRealReflection = false;
    if (!reflectsForward && !hasNoFaces && _drawRealReflection(buffer)) {
        // The model reflections changed the states and the constants: restore them.
        nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        SetSceneConstants(buffer, m_Camera);
        SetReflectionConstants(buffer, m_SceneUniforms);
        drawsRealReflection = true;
    }
    // A copy of the third variant that nothing reads.
    std::shared_ptr<Shader> thirdShaderCopy = thirdShader;
    if (!reflectsForward && !hasNoFaces && (m_FaceShapeCount >= 1 || drawsRealReflection)) {
        // The face shapes again into the scene's colour, with the model reflection constants
        // (m_FaceTargetIndex 0 while they draw; stencil state 18).
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
            frame->setColorTarget(buffer, 0, frameDepthTarget);
        }
        m_Manager->setScreenViewport(buffer);
        if (static_cast<s32>(faceList.m_Elements.size()) > 0) {
            // FAKE: the test negated, for the order of the two addresses.
            const nn::gfx::BlendState* blend = !m_BlendsAdditive ? &m_Blend0 : &m_Blend1;
            SetReflectionConstants(buffer, m_ModelUniforms);
            buffer.current().SetBlendState(blend);
            buffer.current().SetDepthStencilState(&m_StencilState18);
            m_Manager->m_Renderer->clearDrawCache();
            m_FaceTargetIndex = 0;
            faceList.draw(buffer, 0, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_REFLECTION_MESH);
            nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
            m_FaceTargetIndex = -1;
            SetReflectionConstants(buffer, m_SceneUniforms);
        }
    }

    // The reflection coating.
    if (drawsCoating) {
        _drawReflectionCoating(buffer, lightColor, lightColor2);
    }
    // The IBL over the screen first when the model reflections or the previous frame's
    // reflections ("usePrevOtherReflection") are blended in later (stencil state 15).
    bool drawsIblFirst = m_UsesPrevOtherReflection || (m_IsModelReflectionEnabled && !reflectsForward);
    if (!m_SkipsResolve && !m_SkipsIblResolve && drawsIblFirst) {
        nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
        buffer.current().SetBlendState(&m_Blend0);
        m_Manager->setFrameBufferView(buffer);
        m_Manager->setScreenViewport(buffer);
        SetPixelTexture(buffer, 6, lightSlot, m_PointSampler);
        SetPixelTexture(buffer, 7, lightSlot2, m_PointSampler);
        buffer.current().SetDepthStencilState(&m_StencilState15);
        LoadShader(buffer, iblShader);
        DrawScreenTriangle(buffer);
    }

    // The second depth: the plane-reflection shapes' depth, which the long rays march against
    // (not with "single_depth").
    buffer.current().SetBlendState(&m_Blend);
    if (!m_UsesSingleDepth) {
        nn::gfx::DepthStencilView* target = m_PlaneDepth->m_Targets.get();
        buffer.current().ClearDepthStencil(target, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
    }
    if (!m_UsesSingleDepth && !m_SkipsLongRangeDepth && !m_SkipsSecondDepth) {
        element::List depthList;
        if (m_Scene->m_ElementManager->pickupUnsorted(&depthList, [](const element::Element* e) {
                if (!IsPlaneReflectedCategory(e->m_RenderCategory) || e->m_CollectType != element::COLLECT_DEFAULT) {
                    return false;
                }
                Shape* shape = e->m_Owner.get<Shape>();
                return shape != nullptr && shape->m_PlaneReflectionCount > 0;
            }) > 0) {
            ColorTargetPair(buffer).set(buffer, m_PlaneDepth->m_Targets.get());
            m_Manager->setScreenViewport(buffer);
            m_Camera->setConstantBuffer(buffer, true, true, false, false);
            buffer.current().SetBlendState(&m_DepthBlend);
            buffer.current().SetDepthStencilState(&m_DepthState0);
            SetForwardView(m_Manager, m_Camera);
            m_Manager->m_Renderer->clearDrawCache();
            depthList.draw(buffer, 0, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_SHADOW);
        }
    }
    // The plane depth ("plane_depth/planeDepth_enable").
    bool usesPlaneDepth = m_IsPlaneDepthEnabled;
    if (usesPlaneDepth) {
        _drawPlaneReflectionDepth(buffer);
    }

    // Copies the stencil marks to the traced size (phase 3, stencil state 0), into the scratch
    // depth-stencil the traced passes test.
    if (!m_SkipsStencilMarks) {
        buffer.current().SetDepthStencilState(&m_StencilState0);
        ColorTargetPair(buffer).set(buffer, planeDepthTarget);
        SetManagerViewport(m_Manager, buffer, tracedWidth, tracedHeight);
        LoadShader(buffer, m_PhaseShaders[3]);
        SetPixelTexture(buffer, 6, frameDepthSlot, m_PointSampler);
        nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
        DrawScreenTriangle(buffer);
    }

    // The ray trace ("ssr_raytrace", stencil state 12) into the traced colour (m_Textures[0]) and
    // the blur radius ([2]). Its variant: "single_depth", "use_rmap_stop",
    // "use_rmap_image", "use_chara_param", "use_plane_depth", "stencil_check",
    // "blocking_slip_through".
    if (!m_SkipsTrace) {
        // FAKE: __builtin_annotation has no effect; the second count is read first and stands on the left of
        // the sum.
        s32 stopCount1 = m_RmapStopCounts[1];
        s32 stopCount0 = m_RmapStopCounts[0];
        s32 stopCount = __builtin_annotation(stopCount1, "fake") + stopCount0;
        // FAKE: the two flags are read into locals of these types here.
        s32 usesSingleDepth = m_UsesSingleDepth;
        u8 onlyAr = m_IsCharaColorIntensityOnlyAr;
        ShaderVariations::Combination traceIndex;
        traceIndex.add(usesSingleDepth, 2);
        traceIndex.add(stopCount > 0, 2);
        traceIndex.add(m_RmapImageCount > 0, 2);
        traceIndex.add(m_IsCharaColorIntensityEnabled && onlyAr == 0, 2);
        traceIndex.add(usesPlaneDepth, 2);
        traceIndex.add(m_UsesStencilCheck, 2);
        traceIndex.add(m_IsBlockingSlipThrough, 2);
        buffer.current().SetBlendState(&m_Blend);
        LoadShader(buffer, m_DepthShaders[traceIndex.m_Index]);
        {
            ColorTargetPair targets(buffer);
            targets.add(m_Textures[0].m_Texture->m_Targets.get());
            targets.add(m_Textures[2].m_Texture->m_Targets.get());
            targets.set(buffer, planeDepthTarget);
        }
        SetManagerViewport(m_Manager, buffer, tracedWidth, tracedHeight);
        buffer.current().SetDepthStencilState(&m_StencilState12);
        // 4 the lit colour, 5 m_Textures[3], 6 the scene depth, 7 the long rays' depth.
        SetPixelTexture(buffer, 4, frameSlot, m_PointSampler);
        SetPixelTexture(buffer, 5, m_Textures[3].m_Texture.get(), m_PointSampler);
        SetPixelTexture(buffer, 6, frameDepthSlot, m_PointSampler);
        SetPixelTexture(buffer, 7, longDepthSlot, m_PointSampler);
        nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
        DrawScreenTriangle(buffer);
        nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
    }

    // The forward faces: traced by their own shader ("ssr_raytrace_forward") into the traced targets (stencil
    // state 9), then drawn again into the scene's depth-stencil (stencil state 10).
    if (m_IsSsrEnabled && m_IsForwardEnabled && _pickupForForward() > 0) {
        {
            ColorTargetPair targets(buffer);
            targets.add(m_Textures[0].m_Texture->m_Targets.get());
            targets.add(m_Textures[2].m_Texture->m_Targets.get());
            targets.set(buffer, planeDepthTarget);
        }
        SetManagerViewport(m_Manager, buffer, tracedWidth, tracedHeight);
        buffer.current().SetDepthStencilState(&m_StencilState9);
        SetPixelTexture(buffer, 6, frameSlot, m_PointSampler);
        SetPixelTexture(buffer, 7, longDepthSlot, m_PointSampler);
        nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
        SetForwardView(m_Manager, m_Camera);
        m_Manager->m_Renderer->clearDrawCache();
        // FAKE: a local, so that the flag is read before the element manager.
        u64 shaderType = m_UsesSingleDepth ? MODEL_SHADER_SSR_FORWARD_SINGLE_DEPTH : MODEL_SHADER_SSR_FORWARD;
        m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, shaderType);
        ColorTargetPair(buffer).set(buffer, frameDepthTarget);
        m_Manager->setScreenViewport(buffer);
        buffer.current().SetDepthStencilState(&m_StencilState10);
        SetForwardView(m_Manager, m_Camera);
        m_Manager->m_Renderer->clearDrawCache();
        m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_SHADOW);
    }

    // The edge fill ("useFillEdge"): phase 4 spreads the traced pixels into the missing ones
    // (m_Textures[0] into [1]), phase 5 back (stencil state 16).
    if (m_UsesFillEdge) {
        LoadShader(buffer, m_PhaseShaders[4]);
        {
            ColorTargetPair targets(buffer);
            targets.add(m_Textures[1].m_Texture->m_Targets.get());
            targets.set(buffer, planeDepthTarget);
        }
        SetManagerViewport(m_Manager, buffer, tracedWidth, tracedHeight);
        SetPixelTexture(buffer, 0, m_Textures[0].m_TextureSlot, m_PointSampler);
        buffer.current().SetDepthStencilState(&m_StencilState16);
        DrawScreenTriangle(buffer);
        nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
        LoadShader(buffer, m_PhaseShaders[5]);
        {
            ColorTargetPair targets(buffer);
            targets.add(m_Textures[0].m_Texture->m_Targets.get());
            targets.set(buffer, planeDepthTarget);
        }
        SetManagerViewport(m_Manager, buffer, tracedWidth, tracedHeight);
        SetPixelTexture(buffer, 0, m_Textures[1].m_TextureSlot, m_PointSampler);
        DrawScreenTriangle(buffer);
        nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
    }

    // The blur by the radius in m_Textures[2] (stencil state 11): phase 0 from m_Textures[0] into
    // [1], phase 1 back ("blurEx" draws phase 7 in place of phase 1; m_SwapsBlurPasses runs
    // phase 1 first), then the edge fill again.
    if (!m_SkipsBlur) {
        buffer.current().SetDepthStencilState(&m_StencilState11);
        for (s32 i = 0; i < 2; i++) {
            size_t pass = static_cast<size_t>(m_SwapsBlurPasses) ^ i;
            LoadShader(buffer, m_PhaseShaders[m_IsBlurEx && pass == 1 ? 7 : pass]);
            ColorTargetPair targets(buffer);
            targets.add(m_Textures[i ^ 1].m_Texture->m_Targets.get());
            targets.set(buffer, planeDepthTarget);
            SetManagerViewport(m_Manager, buffer, tracedWidth, tracedHeight);
            SetPixelTexture(buffer, 5, m_Textures[i].m_TextureSlot, m_BilinearSampler);
            SetPixelTexture(buffer, 0, m_Textures[i].m_TextureSlot, m_PointSampler);
            SetPixelTexture(buffer, 6, m_Textures[2].m_TextureSlot, m_BilinearSampler);
            SetPixelTexture(buffer, 7, planeDepthSlot, m_PointSampler);
            DrawScreenTriangle(buffer);
            if (i == 0) {
                nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
            }
        }
    }
    if (m_UsesFillEdge && !m_SkipsBlur) {
        LoadShader(buffer, m_PhaseShaders[4]);
        {
            ColorTargetPair targets(buffer);
            targets.add(m_Textures[0].m_Texture->m_Targets.get());
            targets.set(buffer, planeDepthTarget);
        }
        SetManagerViewport(m_Manager, buffer, tracedWidth, tracedHeight);
        SetPixelTexture(buffer, 0, m_Textures[1].m_TextureSlot, m_PointSampler);
        buffer.current().SetDepthStencilState(&m_StencilState16);
        DrawScreenTriangle(buffer);
    }
    nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);

    // The resolve ("ssr_blend") into the scene's colour: the traced colour (slot 27, linear),
    // blurred (5), the lit colours (6, 7), the scene depth (0) and the second depth (1). Type 0
    // (stencil state 14) where the rays ran, the IBL alone (15) elsewhere unless the coating
    // variant already drew it.
    SetPixelTexture(buffer, 27, m_Textures[0].m_TextureSlot, m_LinearSampler);
    if (!m_SkipsResolve) {
        {
            s32 current = buffer.m_Current;
            const nn::gfx::BlendState* blend = m_BlendsAdditive ? &m_Blend1 : &m_Blend0;
            buffer.m_Buffers[current].SetBlendState(blend);
        }
        buffer.current().SetDepthStencilState(&m_StencilState12);
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
            frame->setColorTarget(buffer, 0, frameDepthTarget);
        }
        m_Manager->setScreenViewport(buffer);
        ResolveTextures resolveTextures = {this, &m_Textures[0], lightSlot, lightSlot2, frameDepthSlot, planeDepthSlot};
        resolveTextures.bind(buffer);
        if (!m_SkipsSsrResolve) {
            buffer.current().SetDepthStencilState(&m_StencilState14);
            LoadShader(buffer, resolveShader);
            DrawScreenTriangle(buffer);
        }
        if (!m_SkipsIblResolve && !drawsIblFirst) {
            buffer.current().SetDepthStencilState(&m_StencilState15);
            LoadShader(buffer, iblShader);
            DrawScreenTriangle(buffer);
        }
        nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
    }
    _drawStencilFilter(buffer);

    // The model reflections the forward faces show, drawn after the resolve; then the scene
    // camera again.
    if (reflectsForward && _drawRealReflection(buffer)) {
        nvnCommandBufferBarrier(buffer.currentNvn(), BARRIER_DRAWN_TEXTURES);
        SetSceneConstants(buffer, m_Camera);
    }
}

/**
 * Draws the reflection coating: the shapes with a "reflection_plane" coating, nearest first, once more with the
 * coating constants (m_CoatingUniforms) into the lit colour and its second target, where the depth is theirs.
 * Returns false when there is nothing to draw.
 */
bool ReflectionObj::_drawReflectionCoating(CommandBuffer& buffer, ColorBuffer* color, ColorBuffer* color2) {
    bool isDrawn = false;
    if (color != nullptr) {
        {
            s32 current = buffer.m_Current;
            nn::gfx::ColorTargetView* target = color->m_Targets.get();
            buffer.m_Buffers[current].ClearColor(target, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
        }
        {
            s32 current = buffer.m_Current;
            nn::gfx::ColorTargetView* target = color2->m_Targets.get();
            buffer.m_Buffers[current].ClearColor(target, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
        }
        u32 mask = Shape::SPECIAL_MASK_COATING_PLANE;
        // FAKE: a loop that draws at most once. Its first round only takes the address of the list of
        // targets, before the filter is built; the second one draws.
        const nn::gfx::ColorTargetView** list = nullptr;
        while (list == nullptr || m_Scene->m_ElementManager->pickup(
                                      [mask](const element::Element* e) {
                                          // FAKE: the tests are combined at the end instead of with `&&`.
                                          Shape* shape = e->m_Owner.get<Shape>();
                                          bool isOther = shape == nullptr;
                                          bool isSet;
                                          if (!isOther) {
                                              isSet = (e->m_CollectType & element::COLLECT_DEFAULT) != 0 &&
                                                      (shape->m_SpecialMask & mask) != 0;
                                          }
                                          return !isOther && isSet;
                                      },
                                      [](const element::Element* a, const element::Element* b) {
                                          return a->m_Depth < b->m_Depth;
                                      }) > 0) {
            const nn::gfx::BlendState* blend = &m_EqualBlend;
            const nn::gfx::DepthStencilState* depthStencil = &m_EqualDepth;
            {
                ColorTargetPair targets;
                if (list == nullptr) {
                    list = targets.m_Targets;
                    continue;
                }
                targets.begin(buffer);
                targets.add(color->m_Targets.get());
                targets.add(color2->m_Targets.get());
                std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
                const nn::gfx::DepthStencilView* depth = frame->getDepthBuffer()->m_Targets.get();
                buffer.current().SetRenderTargets(targets.m_Count, list, depth);
            }
            m_Manager->setScreenViewport(buffer);
            SetCameraConstants(buffer, m_Camera);
            buffer.current().SetBlendState(blend);
            buffer.current().SetDepthStencilState(depthStencil);
            SetUniformConstants(buffer, m_CoatingUniforms, sizeof(CoatingConstants));
            ClearDrawCache(m_Manager->m_Renderer);
            m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_COATING);
            SetUniformConstants(buffer, m_SceneUniforms, sizeof(ReflectionConstants));
            isDrawn = true;
            break;
        }
    }
    return isDrawn;
}

/**
 * Draws the "ReflectionFaceTarget" shapes into the images the model reflections show: the face target when it
 * is on, and the real target, seen by the scene's camera mirrored in the plane. Fills their mip levels.
 * Returns whether anything was drawn.
 */
bool ReflectionObj::_drawRealReflection(CommandBuffer& buffer) {
    bool isDrawn = false;
    if (isFaceTargetEnabled() && m_FaceTargetRenderSize._v[0] > 0.0f && m_FaceTargetRenderSize._v[1] > 0.0f &&
        m_FaceTargetRenderSize._v[2] > 0.0f) {
        if (m_RealFrame != nullptr) {
            s32 count = m_Scene->m_ElementManager->pickup(
                [](const element::Element* e) {
                    if (e->m_CollectType == element::COLLECT_DEFAULT && IsReflectedCategory(e->m_RenderCategory) &&
                        (e->m_Flags & Shape::SPECIAL_MASK_REFLECTION_FACE_TARGET) != 0) {
                        return true;
                    }
                    return false;
                },
                0);
            m_RealFrame->clearColors(buffer);
            if (count > 0) {
                m_RealFrame->clearDepthStencil(buffer);
                m_RealFrame->setRenderTargets(buffer);
                m_RealFrame->setViewport(buffer);
                SetCameraConstants(buffer, m_RealCamera);
                ClearDrawCache(m_Manager->m_Renderer);
                m_Scene->m_ElementManager->drawPicked(buffer, 0, MODEL_SHADER_AUTO);
                // The compute shader fills mip levels 1 to 3 from the first.
                LoadShader(buffer, m_RealMipShader);
                nn::gfx::DescriptorSlot source = m_RealFrame->m_Colors[0]->getImageSlot(0);
                SetComputeTexture(buffer, 0, source, m_LinearSampler);
                SetComputeImage(buffer, 0, m_RealFrame->m_Colors[0]->getImageSlot(1));
                SetComputeImage(buffer, 1, m_RealFrame->m_Colors[0]->getImageSlot(2));
                SetComputeImage(buffer, 2, m_RealFrame->m_Colors[0]->getImageSlot(3));
                DispatchHalf(buffer, m_RealFrame->m_Colors[0]->m_Info->GetWidth() / 2,
                             m_RealFrame->m_Colors[0]->m_Info->GetHeight() / 2);
                isDrawn = true;
            }
        }
    }
    if (!isRealTargetEnabled()) {
        return isDrawn;
    }
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) {
            if (e->m_CollectType == element::COLLECT_DEFAULT && IsReflectedCategory(e->m_RenderCategory) &&
                (e->m_Flags & Shape::SPECIAL_MASK_REFLECTION_FACE_TARGET) != 0) {
                return true;
            }
            return false;
        },
        element::Manager::PICKUP_SORTED);
    {
        s32 current = buffer.m_Current;
        nn::gfx::ColorTargetView* target = m_RealPlaneColor->m_Targets.get();
        buffer.m_Buffers[current].ClearColor(target, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
    }
    if (count > 0) {
        {
            s32 current = buffer.m_Current;
            nn::gfx::DepthStencilView* depth = m_RealPlaneDepth->m_Targets.get();
            buffer.m_Buffers[current].ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil,
                                                        nullptr);
        }
        SetColorTarget(buffer, m_RealPlaneColor->m_Targets.get(), m_RealPlaneDepth->m_Targets.get());
        // The depth buffer's size is read whole before it is limited to the plane's.
        s32 depthWidth = m_RealPlaneDepth->m_Info->GetWidth();
        s32 depthHeight = m_RealPlaneDepth->m_Info->GetHeight();
        s32 width = std::min(depthWidth, m_RealPlaneWidth);
        s32 height = std::min(depthHeight, m_RealPlaneHeight);
        m_Manager->setViewport(buffer, width, height);
        SetCameraConstants(buffer, m_RealPlaneCamera);
        ClearDrawCache(m_Manager->m_Renderer);
        bool usesShading = m_RealTargetUsesShading;
        m_Scene->m_ElementManager->drawPicked(buffer, 0, usesShading ? MODEL_SHADER_REFLECTION : MODEL_SHADER_AUTO);
        isDrawn = true;
    }
    if (m_RealTargetUsesMipmap && m_RealPlaneColor->m_ViewCount >= 4) {
        LoadShader(buffer, m_RealPlaneMipShader);
        nn::gfx::DescriptorSlot source = m_RealPlaneColor->getImageSlot(0);
        SetComputeTexture(buffer, 0, source, m_LinearSampler);
        SetComputeImage(buffer, 0, m_RealPlaneColor->getImageSlot(1));
        SetComputeImage(buffer, 1, m_RealPlaneColor->getImageSlot(2));
        SetComputeImage(buffer, 2, m_RealPlaneColor->getImageSlot(3));
        DispatchHalf(buffer, m_RealPlaneWidth / 2, m_RealPlaneHeight / 2);
    }
    return isDrawn;
}

/**
 * Draws the depth of the plane-reflection shapes into m_RealPlaneFrame, seen from m_PlaneDepthCamera (the scene
 * camera mirrored in y); then sets the scene camera and the blend state again.
 */
void ReflectionObj::_drawPlaneReflectionDepth(CommandBuffer& buffer) {
    {
        element::List list;
        s32 count = m_Scene->m_ElementManager->pickup(
            &list,
            [](const element::Element* e) {
                if (!IsPlaneReflectedCategory(e->m_RenderCategory) || e->m_CollectType != element::COLLECT_DEFAULT) {
                    return false;
                }
                Shape* shape = e->m_Owner.get<Shape>();
                return shape != nullptr && shape->m_PlaneReflectionCount > 0;
            });
        if (count > 0) {
            m_RealPlaneFrame->clearDepthStencil(buffer);
            m_RealPlaneFrame->setDepthTarget(buffer);
            m_Manager->setViewport(buffer, static_cast<f32>(m_RealPlaneFrame->m_Width),
                                   static_cast<f32>(m_RealPlaneFrame->m_Height));
            SetCameraConstants(buffer, m_PlaneDepthCamera);
            buffer.current().SetBlendState(&m_DepthBlend);
            buffer.current().SetDepthStencilState(&m_DepthState0);
            SetForwardView(m_Manager, m_Camera);
            m_Manager->m_Renderer->clearDrawCache();
            list.draw(buffer, 0, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_SHADOW);
        }
    }
    buffer.current().SetBlendState(&m_Blend);
    SetSceneConstants(buffer, m_Camera);
}

/** Picks the elements of the "SsrFace" shapes, nearest first; returns how many there are. */
s32 ReflectionObj::_pickupForForward() const {
    return m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) {
            return HasSpecialMask(e, Shape::SPECIAL_MASK_SSR_FACE);
        },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
}

/** Whether a "ReflectionFace" shape is drawn in the forward pass this frame. */
bool ReflectionObj::_isExistForwardReflectionFace() const {
    return m_Scene->m_ElementManager->pickup(
               [](const element::Element* e) {
                   return e->m_CollectType == element::COLLECT_LAYER && IsReflectedCategory(e->m_RenderCategory) &&
                          (e->m_Flags & Shape::SPECIAL_MASK_REFLECTION_FACE) != 0;
               },
               0) > 0;
}

/** Exchanges the "ssr" parameters and their groups with `archive`. */
void ReflectionObj::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        resetParams();
    }
    archive.pushPrefix("ssr");
    exchangeVisible(archive);
    archive.exchange("isActiveSSR", &m_IsSsrEnabled, m_IsSsrEnabled);
    archive.exchange("isActiveDefferd", &m_IsDeferredEnabled, m_IsDeferredEnabled);
    archive.exchange("isActiveOnForward", &m_IsForwardEnabled, m_IsForwardEnabled);
    archive.exchange("isActiveModelReflection", &m_IsModelReflectionEnabled, m_IsModelReflectionEnabled);
    archive.exchange("isActiveModelReflectionFaceTarget", &m_IsFaceTargetEnabled, m_IsFaceTargetEnabled);
    archive.exchange("isActiveModelReflectionRealTarget", &m_IsRealTargetEnabled, m_IsRealTargetEnabled);
    archive.exchange("colorRange", &m_ColorRange, m_ColorRange);
    archive.exchange("rayMaxLength", &m_RayMaxLength, m_RayMaxLength);
    archive.exchange("rayStepLength", &m_RayStepLength, m_RayStepLength);
    archive.exchange("rayMaxLength2", &m_RayMaxLength2, m_RayMaxLength2);
    archive.exchange("rayStepLength2", &m_RayStepLength2, m_RayStepLength2);
    archive.exchange("maxTickness", &m_MaxThickness, m_MaxThickness);
    archive.exchange("maxTicknessLong", &m_MaxThicknessLong, m_MaxThicknessLong);
    archive.exchange("maskByDetail", &m_MasksByDetail, m_MasksByDetail);
    archive.exchange("normalYThreshold", &m_NormalYThreshold, m_NormalYThreshold);
    archive.exchange("normalYAbs", &m_IsNormalYAbs, m_IsNormalYAbs);
    archive.exchange("rayZThreshold", &m_RayZThreshold, m_RayZThreshold);
    archive.pushPrefix("new");
    archive.exchange("bufferDiv", &m_BufferDiv, m_BufferDiv);
    archive.exchange("bufferDivY", &m_BufferDivY, m_BufferDivY);
    archive.exchange("skipSunSpecular", &m_SkipsSunSpecular, m_SkipsSunSpecular);
    archive.exchange("skipSunSpecular_ssr", &m_SkipsSunSpecularSsr, m_SkipsSunSpecularSsr);
    archive.exchange("prevOtherReflection", &m_UsesPrevOtherReflection, m_UsesPrevOtherReflection);
    archive.exchange("onlyIBL", &m_IsOnlyIbl, m_IsOnlyIbl);
    archive.exchange("skipARPixel", &m_SkipsArPixel, m_SkipsArPixel);
    archive.exchange("useFillEdge", &m_UsesFillEdge, m_UsesFillEdge);
    archive.exchange("baseBlurMin", &m_BaseBlurMin, m_BaseBlurMin);
    archive.exchange("baseBlurMax", &m_BaseBlurMax, m_BaseBlurMax);
    archive.exchange("incBlurPer1cm", &m_IncBlurPer1cm, m_IncBlurPer1cm);
    archive.exchange("blurSizeMax", &m_BlurSizeMax, m_BlurSizeMax);
    archive.exchange("blurSampleCountMax", &m_BlurSampleCountMax, m_BlurSampleCountMax);
    archive.exchange("blurEx", &m_IsBlurEx, m_IsBlurEx);
    archive.exchange("rayMaxLength_short", &m_RayMaxLengthShort, m_RayMaxLengthShort);
    archive.exchange("rayThickness_short", &m_RayThicknessShort, m_RayThicknessShort);
    archive.exchange("rayMaxLength_long", &m_RayMaxLengthLong, m_RayMaxLengthLong);
    archive.exchange("rayThickness_long", &m_RayThicknessLong, m_RayThicknessLong);
    archive.exchange("rayMaxLength_side", &m_RayMaxLengthSide, m_RayMaxLengthSide);
    archive.exchange("colorIntensity_begin", &m_ColorIntensityBegin, m_ColorIntensityBegin);
    archive.exchange("colorIntensity_end", &m_ColorIntensityEnd, m_ColorIntensityEnd);
    archive.exchange("colorIntensity_distance", &m_ColorIntensityDistance, m_ColorIntensityDistance);
    archive.exchange("colorIntensity_linearRatio", &m_ColorIntensityLinearRatio, m_ColorIntensityLinearRatio);
    archive.exchange("colorIntensity_chara_enable", &m_IsCharaColorIntensityEnabled,
                     m_IsCharaColorIntensityEnabled);
    archive.exchange("colorIntensity_chara_onlyAR", &m_IsCharaColorIntensityOnlyAr, m_IsCharaColorIntensityOnlyAr);
    archive.exchange("colorIntensity_chara_begin", &m_CharaColorIntensityBegin, m_CharaColorIntensityBegin);
    archive.exchange("colorIntensity_chara_end", &m_CharaColorIntensityEnd, m_CharaColorIntensityEnd);
    archive.exchange("colorIntensity_chara_distance", &m_CharaColorIntensityDistance,
                     m_CharaColorIntensityDistance);
    archive.exchange("directColorRatio", &m_DirectColorRatio, m_DirectColorRatio);
    archive.exchange("sideFaceBrightness", &m_SideFaceBrightness, m_SideFaceBrightness);
    archive.exchange("hideShortStep", &m_HideShortStep, m_HideShortStep);
    archive.exchange("blockingSlipThrough", &m_IsBlockingSlipThrough, m_IsBlockingSlipThrough);
    archive.exchange("lengthFade_short", &m_LengthFadeShort, m_LengthFadeShort);
    archive.exchange("lengthFade_long", &m_LengthFadeLong, m_LengthFadeLong);
    archive.exchange("strideNearLength", &m_StrideNearLength, m_StrideNearLength);
    archive.exchange("strideShort", &m_StrideShort, m_StrideShort);
    archive.exchange("strideLong", &m_StrideLong, m_StrideLong);
    archive.exchange("startStep", &m_StartStep, m_StartStep);
    archive.exchange("stepLoopLimit", &m_StepLoopLimit, m_StepLoopLimit);
    archive.exchange("disableUpperRange", &m_DisableUpperRange, m_DisableUpperRange);
    archive.exchange("screenFadeRange", &m_ScreenFadeRange, m_ScreenFadeRange);
    archive.exchange("screenEndCorrect", &m_CorrectsScreenEnd, m_CorrectsScreenEnd);
    archive.exchange("clearColorAlpha", &m_ClearColorAlpha, m_ClearColorAlpha);
    archive.pushPrefix("ar");
    archive.exchange("chara_use", &m_UsesChara, m_UsesChara);
    archive.exchange("chara_length", &m_CharaLength, m_CharaLength);
    archive.exchange("chara_lengthHeightScale", &m_CharaLengthHeightScale, m_CharaLengthHeightScale);
    archive.popPrefix();
    archive.pushPrefix("model_ref");
    archive.exchange("rayMaxLength", &m_ModelRayMaxLength, m_ModelRayMaxLength);
    archive.exchange("lengthFade", &m_ModelLengthFade, m_ModelLengthFade);
    archive.exchange("mref_baseAlpha", &m_ModelBaseAlpha, m_ModelBaseAlpha);
    archive.exchange("shadowIntensity", &m_ModelShadowIntensity, m_ModelShadowIntensity);
    archive.exchange("colorIntensity_distance", &m_ModelColorIntensityDistance, m_ModelColorIntensityDistance);
    archive.exchange("colorIntensity_begin", &m_ModelColorIntensityBegin, m_ModelColorIntensityBegin);
    archive.exchange("colorIntensity_end", &m_ModelColorIntensityEnd, m_ModelColorIntensityEnd);
    archive.exchange("colorIntensity_chara", &m_ModelCharaColorIntensity, m_ModelCharaColorIntensity);
    archive.exchange("useCharaFront", &m_ModelUsesCharaFront, m_ModelUsesCharaFront);
    archive.exchange("mipOfs", &m_ModelMipOffset, m_ModelMipOffset);
    archive.exchange("mipScale", &m_ModelMipScale, m_ModelMipScale);
    archive.exchange("chara_mipOfs", &m_ModelCharaMipOffset, m_ModelCharaMipOffset);
    archive.exchange("chara_mipScale", &m_ModelCharaMipScale, m_ModelCharaMipScale);
    archive.exchange("chara_mipUse", &m_ModelUsesCharaMip, m_ModelUsesCharaMip);
    archive.exchange("ambient", &m_ModelAmbient, m_ModelAmbient);
    bool isReading = false;
    if (m_IsFaceTargetEnabled || archive.m_IsReading) {
        archive.exchange("faceTarget_eye", &m_FaceTargetEye, m_FaceTargetEye);
        archive.exchange("faceTarget_at", &m_FaceTargetAt, m_FaceTargetAt);
        archive.exchange("faceTarget_renderSize", &m_FaceTargetRenderSize, m_FaceTargetRenderSize);
        isReading = archive.m_IsReading;
    }
    if (m_IsRealTargetEnabled || isReading) {
        archive.exchange("realTarget_normal", &m_RealTargetNormal, m_RealTargetNormal);
        archive.exchange("realTarget_point", &m_RealTargetPoint, m_RealTargetPoint);
        archive.exchange("realTarget_useMipmap", &m_RealTargetUsesMipmap, m_RealTargetUsesMipmap);
        archive.exchange("realTarget_useShading", &m_RealTargetUsesShading, m_RealTargetUsesShading);
        archive.exchange("realTarget_resolution_level", &m_RealTargetResolutionLevel, m_RealTargetResolutionLevel);
    }
    archive.popPrefix();
    archive.pushPrefix("plane_depth");
    if (archive.m_IsReading || m_IsPlaneDepthEnabled) {
        archive.exchange("planeDepth_enable", &m_IsPlaneDepthEnabled, m_IsPlaneDepthEnabled);
        archive.exchange("planeDepth_yBase", &m_PlaneDepthYBase, m_PlaneDepthYBase);
        archive.exchange("planeDepth_yRange", &m_PlaneDepthYRange, m_PlaneDepthYRange);
    }
    archive.popPrefix();
    archive.popPrefix();
    archive.exchange("rmap_intensity", &m_RmapIntensity, m_RmapIntensity);
    archive.exchange("rmap_intensity_v", &m_RmapIntensityV, m_RmapIntensityV);
    archive.exchange("rmap_useDetailTex", &m_RmapUsesDetailTex, m_RmapUsesDetailTex);
    archive.exchange("rmap_bakeShadowIntensity", &m_RmapBakeShadowIntensity, m_RmapBakeShadowIntensity);
    archive.exchange("rmap_dynamicShadowIntensity", &m_RmapDynamicShadowIntensity, m_RmapDynamicShadowIntensity);
    archive.popPrefix();
}

namespace {

/** Sets the stencil part of `arg` and hands it on. */
const ScreenSpaceObj::InitArg& SetStencil(ScreenSpaceObj::InitArg&& arg, bool test, u8 ref, u8 readMask,
                                          u8 writeMask, nn::gfx::ComparisonFunction function, bool clears) {
    arg.m_Stencil = {test, ref, readMask, writeMask, function, clears};
    return arg;
}

}  // namespace

/**
 * Makes the shaders, the traced targets, the face target, the plane depth and the cameras, the three constant
 * buffers, then the blend, depth-stencil and sampler states, and gives the parameters their default values.
 */
ReflectionObj::ReflectionObj(Manager& manager)
    : ScreenSpaceObj(manager, SetStencil(InitArg(), true, 0, 7, 7, nn::gfx::ComparisonFunction_Always, true)),
      m_Scene(nullptr),
      m_Camera(nullptr),
      m_PhaseShaders(),
      m_ForceShaders(),
      m_DepthShaders(),
      m_ShadingShaders(),
      reserved_708(0),
      m_FaceTargetIndex(0),
      m_FilterShaders(),
      m_RealMipShader(),
      m_RealPlaneMipShader(),
      m_SkipsTrace(false),
      reserved_751(false),
      m_SkipsResolve(false),
      reserved_753(false),
      m_SkipsSsrResolve(false),
      m_SkipsIblResolve(false),
      reserved_756(false),
      m_SkipsStencilMarks(false),
      m_SkipsStencilClear(false),
      m_SkipsCoating(false),
      m_SkipsReflectionMapTargets(false),
      m_SkipsFaceMarks(false),
      m_SkipsSpecialMaskMarks(false),
      m_SkipsBlur(false),
      m_SkipsSecondDepth(false),
      m_BlendsAdditive(false),
      m_CoatingPlanesAsImages(false),
      m_ForcesOnlyIbl(false),
      reserved_762(),
      m_RealCamera(nullptr),
      m_RealPlaneCamera(nullptr),
      m_PlaneDepth(nullptr),
      m_RealPlaneColor(nullptr),
      m_RealPlaneDepth(nullptr),
      m_CoatingShapeCount(0),
      m_RmapImageCount(0),
      m_RmapStopCounts(),
      m_ReflectionFaceShapeCount(0),
      m_HasCubeBase(false),
      m_FaceShapeCount(0) {
    m_BufferScale[0] = 1.0f;
    m_BufferScale[1] = 1.0f;
    m_BufferWidth = 0;
    m_BufferHeight = 0;
    m_BufferWidthF = 0.0f;
    m_BufferHeightF = 0.0f;
    m_SkipsSunSpecular = false;
    m_SkipsSunSpecularSsr = false;
    m_UsesPrevOtherReflection = false;
    m_IsOnlyIbl = false;
    m_SkipsArPixel = false;
    m_UsesFillEdge = false;
    reserved_1188 = 1.0f;
    m_BlurSampleCountMax = 32;
    m_RealTargetConstants[0] = 1.0f;
    m_RealTargetConstants[1] = 0.0f;
    m_PlaneDepthYBase = 0.0f;
    m_PlaneDepthYRange = 0.1f;
    m_UsesStencilCheck = true;
    m_ShaderDebugValue = 0;
    m_IsCharaColorIntensityEnabled = false;
    m_IsBlockingSlipThrough = false;
    m_UsesSingleDepth = false;
    m_CorrectsScreenEnd = false;
    m_SwapsBlurPasses = false;
    m_IsBlurEx = false;
    m_RealPlaneWidth = 0;
    m_RealPlaneHeight = 0;
    m_IsPlaneDepthEnabled = false;
    m_RayZThreshold = 0.0f;
    m_RayZRange = 0.3f;
    m_NormalYThreshold = 0.9f;
    m_IsNormalYAbs = false;
    m_MasksByDetail = false;
    m_IsSsrEnabled = true;
    reserved_130f = true;
    m_IsDeferredEnabled = true;
    // The stencil of the scene's frame is not cleared by default.
    m_SkipsStencilClear = true;
    m_IsForwardEnabled = false;
    m_IsModelReflectionEnabled = false;
    m_IsFaceTargetEnabled = false;
    m_IsRealTargetEnabled = false;
    m_BufferDiv = 3;
    m_BufferDivY = 0;
    m_PlaneDepthCamera = nullptr;

    // "ssr_main" by "phase": 0 and 1 the blur directions, 2 the normal-threshold mask, 3 the stencil copy at
    // the traced size, 4 and 5 the edge fill, 7 the "blurEx" blur. Kept (possibly original): the pragma keeps
    // the loop from being unrolled.
#pragma clang loop unroll(disable)
    for (s32 i = 0; i < 8; i++) {
        m_PhaseShaders[i] = std::make_shared<Shader>("reflection", "ssr_main");
        m_PhaseShaders[i]->addOption("phase", i);
        m_PhaseShaders[i]->selectProgram();
    }
    // "ssr_mask": the stencil marks.
    {
        ShaderVariations variations;
        variations.m_Options.reserve(16);
        variations.addOption("with_force", 10, 2);
        variations.addOption("only_force", 10, 2);
        variations.addOption("mask_by_detail", 14, 2);
        m_ForceShaders = std::move(variations.build(m_Manager, "reflection", 10, "ssr_mask"));
    }
    // FAKE: the addresses of the four textures are taken into locals here and below; FAKE_VALUE has no effect.
    util::TextureSet* tex0 = &m_Textures[0];
    FAKE_VALUE(tex0);
    // "ssr_raytrace": the ray trace.
    {
        ShaderVariations variations;
        variations.m_Options.reserve(16);
        variations.addOption("single_depth", 12, 2);
        variations.addOption("use_rmap_stop", 13, 2);
        variations.addOption("use_rmap_image", 14, 2);
        variations.addOption("use_chara_param", 15, 2);
        variations.addOption("use_plane_depth", 15, 2);
        variations.addOption("stencil_check", 13, 2);
        variations.addOption("blocking_slip_through", 21, 2);
        m_DepthShaders = std::move(variations.build(m_Manager, "reflection", 10, "ssr_raytrace"));
    }
    // "ssr_blend": the resolve.
    {
        ShaderVariations variations;
        variations.m_Options.reserve(16);
        variations.addOption("type", 4, 3);
        variations.addOption("apply_sun_shading", 17, 2);
        variations.addOption("use_parallax_corrected", 22, 2);
        variations.addOption("is_ortho", 8, 2);
        variations.addOption("exist_coating", 13, 2);
        m_ShadingShaders = std::move(variations.build(m_Manager, "reflection", 10, "ssr_blend"));
    }
    // "pass" draws the stencil filter; "copy" is not used here.
    m_FilterShaders[0] = std::make_shared<Shader>("filter", "pass");
    m_FilterShaders[0]->selectProgram();
    m_FilterShaders[1] = std::make_shared<Shader>("filter", "copy");
    m_FilterShaders[1]->selectProgram();
    // The mips of the face target ("exclude_alpha0" 1) and of the real target (0).
    m_RealMipShader = std::make_shared<Shader>("reflection", "make_mipmap");
    m_RealMipShader->addOption("exclude_alpha0", 1);
    m_RealMipShader->selectProgram();
    m_RealPlaneMipShader = std::make_shared<Shader>("reflection", "make_mipmap");
    m_RealPlaneMipShader->addOption("exclude_alpha0", 0);
    m_RealPlaneMipShader->selectProgram();

    // The traced colour and weight, the ping-pong of the blur and the edge fill, the blur radius
    // (onEvent sizes them to the screen) and a 1/64-height R16G16 float buffer.
    tex0->initialize(1600, 900, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, nullptr, nullptr);
    // FAKE: the address in a local; FAKE_VALUE has no effect.
    util::TextureSet* tex1 = &m_Textures[1];
    FAKE_VALUE(tex1);
    EnableImageSlots(tex0->m_Texture.get());
    m_Finalizer += tex0;
    tex1->initialize(1600, 900, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, nullptr, nullptr);
    // FAKE: the address in a local; FAKE_VALUE has no effect.
    util::TextureSet* tex2 = &m_Textures[2];
    FAKE_VALUE(tex2);
    EnableImageSlots(tex1->m_Texture.get());
    m_Finalizer += tex1;
    tex2->initialize(1600, 900, nn::gfx::ImageFormat_R8_Unorm, nullptr, nullptr);
    // FAKE: the address in a local; FAKE_VALUE has no effect.
    util::TextureSet* tex3 = &m_Textures[3];
    FAKE_VALUE(tex3);
    EnableImageSlots(tex2->m_Texture.get());
    m_Finalizer += tex2;
    tex3->initialize(1600, 14, nn::gfx::ImageFormat_R16_G16_Float, nullptr, nullptr);
    EnableImageSlots(tex3->m_Texture.get());
    m_Finalizer += tex3;
    m_PlaneDepth = m_Manager->findDepthBuffer("full_d24s8");
    m_RealPlaneColor = m_Manager->findColorBuffer("full_r10g10b10a2");
    m_RealPlaneDepth = m_Manager->findDepthBuffer("full_d24s8");
    // The plane depth: depth only, 800 x 450.
    {
        // Only the arrays are cleared.
        FrameBuffer::Info info;
        info.m_Width = 800;
        info.m_Height = 450;
        std::memset(info.m_ColorFormats, 0, sizeof(info.m_ColorFormats));
        info.m_ColorFormats[0] = nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm;
        info.m_ColorCount = 1;
        info.m_ArrayLength = 1;
        std::memset(info.m_MipCounts, 0, sizeof(info.m_MipCounts));
        info.m_DepthFormat = nn::gfx::ImageFormat_D24_Unorm_S8_Uint;
        info.m_HasColor = false;
        info.m_HasDepth = true;
        info.m_MipCounts[0] = 1;
        Manager* manager = m_Manager;
        m_RealPlaneFrame = std::unique_ptr<FrameBuffer>(new FrameBuffer(manager));
        m_RealPlaneFrame->initialize(info, nullptr);
        SetClearColor(m_RealPlaneFrame.get(), 0.0f, 0.0f, 0.0f, 0.0f);
        m_Finalizer += m_RealPlaneFrame.get();
    }
    // The face target: 512 x 64 with 4 mips, which the mip shader writes as images.
    {
        // Only the arrays are cleared.
        FrameBuffer::Info info;
        info.m_Width = 512;
        info.m_Height = 64;
        info.m_HasColor = true;
        info.m_HasDepth = true;
        std::memset(info.m_ColorFormats, 0, sizeof(info.m_ColorFormats));
        info.m_ColorCount = 1;
        info.m_ArrayLength = 1;
        std::memset(info.m_MipCounts, 0, sizeof(info.m_MipCounts));
        info.m_ColorFormats[0] = nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm;
        info.m_MipCounts[0] = 4;
        info.m_DepthFormat = nn::gfx::ImageFormat_D24_Unorm_S8_Uint;
        Manager* manager = m_Manager;
        m_RealFrame = std::unique_ptr<FrameBuffer>(new FrameBuffer(manager));
        m_RealFrame->initialize(info, nullptr);
        SetClearColor(m_RealFrame.get(), 0.0f, 0.0f, 0.0f, 0.0f);
        m_Finalizer += m_RealFrame.get();
        EnableImageSlots(m_RealFrame->m_Colors[0].get());
    }
    // The cameras: the face target's (orthographic, from z -35 towards +z), the real target's and
    // the plane depth's. calc sets them each frame; the manager does not calc them.
    f32 fovy = nn::util::DegreeToRadian(45.0f);
    {
        Camera::InitArg arg;
        arg.m_FovyRad = fovy;
        arg.m_Aspect = 16.0f / 9.0f;
        arg.reserved_2c = 0.0f;
        arg.m_Scale = 1.0f;
        arg.m_Memory = nullptr;
        arg.m_Name = "ReflectionFaceTarget";
        arg.m_Left = -15.0f;
        arg.m_Right = 15.0f;
        arg.m_Bottom = 5.0f;
        arg.m_Top = 0.0f;
        arg.m_Near = 1.0f;
        arg.m_Far = 100.0f;
        arg.m_IsOrtho = true;
        Manager* manager = m_Manager;
        Camera* camera = new Camera(manager, arg);
        manager->addCamera(camera);
        cam::View* view = camera->m_View;
        nn::util::VectorSet(&view->m_At, 0.0f, 0.0f, 100.0f);
        nn::util::VectorSet(&view->m_Up, 0.0f, 1.0f, 0.0f);
        nn::util::VectorSet(&view->m_Eye, 0.0f, 0.0f, -35.0f);
        view->calcLookAt();
        camera->calc();
        camera->m_IsCalcedByOwner = true;
        m_RealCamera = camera;
    }
    {
        Camera::InitArg arg;
        Manager* manager = m_Manager;
        arg.m_FovyRad = fovy;
        arg.m_Aspect = 16.0f / 9.0f;
        arg.reserved_2c = 0.0f;
        arg.m_Scale = 1.0f;
        arg.m_Memory = nullptr;
        arg.m_Name = "ReflectionRealTarget";
        arg.m_Left = -5.0f;
        arg.m_Right = 5.0f;
        arg.m_Bottom = -5.0f;
        arg.m_Top = 5.0f;
        arg.m_Near = 1.0f;
        arg.m_Far = 100.0f;
        arg.m_IsOrtho = true;
        Camera* camera = new Camera(manager, arg);
        manager->addCamera(camera);
        cam::View* view = camera->m_View;
        nn::util::VectorSet(&view->m_Eye, 0.0f, 0.0f, 0.0f);
        nn::util::VectorSet(&view->m_At, 0.0f, 0.0f, 100.0f);
        nn::util::VectorSet(&view->m_Up, 0.0f, 1.0f, 0.0f);
        view->calcLookAt();
        camera->calc();
        camera->m_IsCalcedByOwner = true;
        m_RealPlaneCamera = camera;
    }
    {
        Camera::InitArg arg;
        arg.m_IsOrtho = false;
        arg.m_FovyRad = fovy;
        arg.m_Aspect = 16.0f / 9.0f;
        arg.m_Near = 0.01f;
        arg.m_Far = 1000.0f;
        arg.m_Left = -960.0f;
        arg.m_Right = 960.0f;
        arg.m_Bottom = -540.0f;
        arg.m_Top = 540.0f;
        arg.reserved_2c = 0.0f;
        arg.m_Scale = 1.0f;
        arg.m_Memory = nullptr;
        arg.m_Name = "PlaneReflectionDepth";
        Manager* manager = m_Manager;
        Camera* camera = new Camera(manager, arg);
        manager->addCamera(camera);
        camera->calc();
        camera->m_IsCalcedByOwner = true;
        m_PlaneDepthCamera = camera;
    }
    // The reflection constants of the scene and of the model reflections, and the coating's.
    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_SceneUniforms.initialize(memory, sizeof(ReflectionConstants));
    m_SceneUniforms.clear<ReflectionConstants>();
    m_Finalizer += &m_SceneUniforms;
    m_ModelUniforms.initialize(memory, sizeof(ReflectionConstants));
    m_ModelUniforms.clear<ReflectionConstants>();
    m_Finalizer += &m_ModelUniforms;
    m_CoatingUniforms.initialize(memory, sizeof(CoatingConstants));
    m_CoatingUniforms.clear<CoatingConstants>();
    m_Finalizer += &m_CoatingUniforms;

    // The blend states: the resolve (the sum, or opaque with m_BlendsAdditive), two unused ones,
    // the mask and the depth passes.
    util::InitializeBlendState(&m_Blend0, util::BLEND_MODE_SUM, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
    util::InitializeBlendState(&m_Blend1, util::BLEND_MODE_OPAQUE, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
    util::InitializeBlendState(&m_Blend2, util::BLEND_MODE_ADD, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
    util::InitializeBlendState(&m_Blend3, util::BLEND_MODE_ALPHA, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
    util::InitializeBlendState(&m_MaskBlend, util::BLEND_MODE_OPAQUE, 1, nn::gfx::ChannelMask_All, false,
                               &m_Finalizer);
    util::InitializeBlendState(&m_DepthBlend, util::BLEND_MODE_OPAQUE, 1, nn::gfx::ChannelMask_All, false,
                               &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState0,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState1,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0x46);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState2,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0x44);
            info.SetStencilWriteMask(5);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState3,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState4,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0x46);
            info.SetStencilWriteMask(5);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(3);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState5,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(6);
            info.SetStencilWriteMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState11,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(5);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(0);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState12,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState13,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0);
            info.SetStencilWriteMask(0xf);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(0);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState9,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(5);
            info.SetStencilWriteMask(4);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Invert);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(0);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState10,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(2);
            info.SetStencilWriteMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState14,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(0);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState15,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0xb);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(0);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState16,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(5);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(0);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState17,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState18,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(8);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(9);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_MaskStencil,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState6,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0);
            info.SetStencilWriteMask(4);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(4);
            back.SetStencilRef(4);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState7,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(4);
            info.SetStencilWriteMask(4);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(4);
            back.SetStencilRef(4);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState8,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(2);
            back.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthState0,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthState1,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(7);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            front.SetStencilRef(1);
            back.SetStencilRef(1);
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthState2,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilState19,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_EqualBlend, util::BLEND_MODE_OPAQUE, 1, nn::gfx::ChannelMask_All, false,
                               &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_EqualDepth,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
        },
        &m_Finalizer);
    m_PointSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    m_BilinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipPoint);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    m_IsVisible = false;
    resetParams();
}

/** Mirrors `point` in the plane through `planePoint` with the unit normal `normal`. */
static inline float32x4_t MirrorPoint(float32x4_t point, float32x4_t planePoint, float32x4_t normal) {
    using namespace nn::util::neon;
    f32 distance = vget_lane_f32(VectorDot(vsubq_f32(point, planePoint), normal), 0);
    return vsubq_f32(point, vmulq_n_f32(normal, 2.0f * distance));
}

/**
 * Sets `view` to the scene camera's `eye` and `at`, mirrored in the plane through `planePoint` with the unit
 * normal `normal`, y up (the real target and the plane depth).
 */
static inline void SetMirroredView(cam::View* view, float32x4_t eye, float32x4_t at, float32x4_t planePoint,
                                   float32x4_t normal) {
    float32x4_t mirroredEye = MirrorPoint(eye, planePoint, normal);
    float32x4_t mirroredAt = MirrorPoint(at, planePoint, normal);
    view->m_At._v = mirroredAt;
    view->m_Up._v = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f, 0.0f);
    view->m_Eye._v = mirroredEye;
    view->calcLookAt(false);
}

/**
 * Prepares the frame: sets the cameras of the face target, the real target and the plane depth, then collects
 * the shapes the rays are tested against (the reflection-map shapes and the characters drawn from their own
 * images) and writes them with the parameters into the constants of the scene's reflections (m_SceneUniforms),
 * of the model reflections (m_ModelUniforms) and of the coating pass (m_CoatingUniforms).
 */
void ReflectionObj::calc() {
    ScreenSpaceObj::calc();
    nn::gfx::Device* device = &m_Manager->m_Device;

    // The real target is drawn at 1 / 2^(level - 1) of the plane buffers; the shaders get the
    // scale and the mip offset.
    bool enablesAfterReflection = m_Manager->m_Renderer->m_EnablesAfterReflection;
    const nn::gfx::TextureInfo* planeInfo = m_RealPlaneDepth->m_Info.get();
    s32 planeWidth = planeInfo->GetWidth();
    s32 planeHeight = planeInfo->GetHeight();
    f32 planeScale = 1.0f;
    f32 planeMipOffset = 0.0f;
    for (s32 level = 1; level < m_RealTargetResolutionLevel; level++) {
        planeScale *= 0.5f;
        planeMipOffset += -1.0f;
        planeWidth /= 2;
        planeHeight /= 2;
    }
    m_RealPlaneWidth = planeWidth;
    m_RealPlaneHeight = planeHeight;
    m_RealTargetConstants[0] = planeScale;
    m_RealTargetConstants[1] = planeMipOffset;

    if (isFaceTargetEnabled() && m_FaceTargetRenderSize._v[0] > 0.0f && m_FaceTargetRenderSize._v[1] > 0.0f &&
        m_FaceTargetRenderSize._v[2] > 0.0f) {
        // The face target: an orthographic box of m_FaceTargetRenderSize from m_FaceTargetEye to
        // m_FaceTargetAt (up is z when the two are above each other).
        float32x4_t up = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f, 0.0f);
        if (m_FaceTargetEye._v[0] == m_FaceTargetAt._v[0] && m_FaceTargetEye._v[2] == m_FaceTargetAt._v[2]) {
            up = nn::util::neon::VectorSet(0.0f, 0.0f, 1.0f, 0.0f);
        }
        cam::View* view = m_RealCamera->m_View;
        view->m_At = static_cast<const nn::util::Vector3f&>(m_FaceTargetAt);
        view->m_Up._v = up;
        view->m_Eye = static_cast<const nn::util::Vector3f&>(m_FaceTargetEye);
        view->calcLookAt(false);
        float32x4_t size = m_FaceTargetRenderSize._v;
        f32 halfWidth = 0.5f * size[0];
        f32 halfHeight = 0.5f * size[1];
        f32 left = 0.0f - halfWidth;
        f32 right = halfWidth + 0.0f;
        f32 bottom = 0.0f - halfHeight;
        f32 top = halfHeight + 0.0f;
        cam::Projection* projection = m_RealCamera->m_Projection;
        projection->m_OrthoLeft = left;
        projection->m_OrthoRight = right;
        projection->m_OrthoBottom = bottom;
        projection->m_OrthoTop = top;
        projection->m_Near = 0.1f;
        projection->m_Far = size[2];
        projection->setTypeToOrtho(false);
        m_RealCamera->calc();
    } else if (isRealTargetEnabled()) {
        // The real target: the scene camera mirrored in the plane, its shake and zoom mirrored in x.
        float32x4_t eye = m_Camera->m_View->m_Eye._v;
        float32x4_t at = m_Camera->m_View->m_At._v;
        m_RealPlaneCamera->copyTo(m_Camera);
        float32x4_t normal = m_RealTargetNormal._v;
        f32 lengthSquared;
        normal = nn::util::neon::VectorNormalize(&lengthSquared, normal);
        float32x4_t point = m_RealTargetPoint._v;
        SetMirroredView(m_RealPlaneCamera->m_View, eye, at, point, normal);
        float32x4_t shake = m_Camera->m_Shake->m_Offset._v;
        m_RealPlaneCamera->m_Shake->m_Blurring = true;
        m_RealPlaneCamera->m_Shake->m_Offset._v = vsetq_lane_f32(-vgetq_lane_f32(shake, 0), shake, 0);
        float32x4_t zoom = m_Camera->m_Projection->m_ZoomResult._v;
        cam::Projection* projection = m_RealPlaneCamera->m_Projection;
        float32x4_t mirrored = vsetq_lane_f32(-vgetq_lane_f32(zoom, 0), zoom, 0);
        projection->m_ZoomResult._v = mirrored;
        projection->setZoom(vgetq_lane_f32(mirrored, 0), vgetq_lane_f32(zoom, 1), 1.0f / vgetq_lane_f32(zoom, 2), 1.0f,
                            false);
        m_RealPlaneCamera->copyTo(m_RealPlaneCamera);
        m_RealPlaneCamera->calc();
    }
    if (m_IsPlaneDepthEnabled) {
        // The plane depth: the scene camera mirrored in the plane y = m_PlaneDepthYBase, its shake
        // and zoom mirrored in y.
        Camera* camera = m_PlaneDepthCamera;
        float32x4_t eye = m_Camera->m_View->m_Eye._v;
        float32x4_t at = m_Camera->m_View->m_At._v;
        camera->copyTo(m_Camera);
        float32x4_t point = vsetq_lane_f32(m_PlaneDepthYBase, vdupq_n_f32(0.0f), 1);
        float32x4_t normal = nn::util::Vector3f::ConstantUnitY._v;
        SetMirroredView(camera->m_View, eye, at, point, normal);
        float32x4_t shake = m_Camera->m_Shake->m_Offset._v;
        camera->m_Shake->m_Blurring = true;
        camera->m_Shake->m_Offset._v = vsetq_lane_f32(-vgetq_lane_f32(shake, 1), shake, 1);
        float32x4_t zoom = m_Camera->m_Projection->m_ZoomResult._v;
        f32 y = -vgetq_lane_f32(zoom, 1);
        cam::Projection* projection = camera->m_Projection;
        // FAKE: setZoom written out, with m_ZoomResult set in the middle.
        projection->m_ZoomCenterY = y;
        float32x4_t mirrored = vsetq_lane_f32(y, zoom, 1);
        f32 z = vgetq_lane_f32(zoom, 2);
        projection->m_ZoomResult._v = mirrored;
        projection->m_ZoomCenterX = vgetq_lane_f32(zoom, 0);
        f32 scale = 1.0f / z;
        projection->m_ZoomScale = scale;
        projection->m_ZoomAlpha = 1.0f;
        projection->m_ZoomClipping = false;
        camera->copyTo(camera);
        camera->calc();
    }

    // The lists: the scene's reflections, the model reflections and the coating pass.
    m_FaceShapeCount = 0;
    m_CoatingShapeCount = 0;
    m_RmapImageCount = 0;
    m_RmapStopCounts[0] = 0;
    m_RmapStopCounts[1] = 0;
    m_ReflectionFaceShapeCount = 0;
    m_HasCubeBase = false;
    ReflectionShapeList sceneList(ReflectionConstants::IMAGE_COUNT, ReflectionConstants::VOLUME_COUNT);
    ReflectionShapeList modelList(ReflectionConstants::IMAGE_COUNT, ReflectionConstants::VOLUME_COUNT);
    ReflectionShapeList coatingList(CoatingConstants::SHAPE_COUNT, CoatingConstants::SHAPE_COUNT);
    bool addsCharaFront = enablesAfterReflection && m_ModelUsesCharaFront;

    {
        // The reflection-map shapes shown this frame, by target, and the after-reflection
        // characters with their opacity (those with a negative order first).
        typedef std::pair<ReflectionMapComponent*, ReflectionMapComponent::Shape*> MapShape;
        typedef std::pair<AfterReflectionComponent*, f32> Chara;
        std::vector<MapShape> coatingPlanes;
        std::vector<MapShape> images;
        std::vector<MapShape> stops;
        std::vector<MapShape> ends;
        std::vector<MapShape> faces;
        std::vector<Chara> firstCharas;
        std::vector<Chara> charas;
        SceneObj* scene = m_Scene;
        scene->waitUpdateTask();
        for (ModelObj* const& model : scene->m_Models) {
            if (model->isHidden()) {
                continue;
            }
            if (enablesAfterReflection) {
                AfterReflectionComponent* component = FindComponent<AfterReflectionComponent>(model);
                if (component != nullptr && component->isEnabled()) {
                    f32 alpha = util::CalcModelAlpha(model);
                    if (component->m_Setting->m_Order < 0) {
                        firstCharas.push_back(std::make_pair(component, alpha));
                    } else {
                        charas.push_back(std::make_pair(component, alpha));
                    }
                }
            }
            ReflectionMapComponent* component = FindComponent<ReflectionMapComponent>(model);
            if (component == nullptr) {
                continue;
            }
            for (ReflectionMapComponent::Shape& shape : component->m_Shapes) {
                if (shape.m_IsCulled) {
                    continue;
                }
                nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel());
                const nn::g3d::ResShape* res = g3d->GetShape(shape.m_ShapeIndex)->GetResource();
                if (!g3d->IsMatVisible(res->GetMaterialIndex()) || !g3d->IsBoneVisible(res->GetBoneIndex())) {
                    continue;
                }
                g3d = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel());
                s32 bone = g3d->GetShape(shape.m_ShapeIndex)->GetResource()->GetBoneIndex();
                if (!component->m_Model->m_Locators->isBoneVisible(bone, true)) {
                    continue;
                }
                if ((shape.m_Targets & ReflectionMapComponent::TARGET_BASE) &&
                    shape.m_Type == ReflectionMapComponent::TYPE_CUBE) {
                    m_HasCubeBase = true;
                }
                if (m_SkipsReflectionMapTargets) {
                    continue;
                }
                u32 targets = shape.m_Targets;
                if (targets & ReflectionMapComponent::TARGET_COATING) {
                    if (shape.m_Type == ReflectionMapComponent::TYPE_PLANE) {
                        if (m_CoatingPlanesAsImages) {
                            images.push_back(std::make_pair(component, &shape));
                        } else {
                            coatingPlanes.push_back(std::make_pair(component, &shape));
                        }
                    }
                } else if (targets & ReflectionMapComponent::TARGET_REFLECTION_FACE) {
                    faces.push_back(std::make_pair(component, &shape));
                } else if (targets & ReflectionMapComponent::TARGET_SSR_IMAGE) {
                    images.push_back(std::make_pair(component, &shape));
                } else if (targets & ReflectionMapComponent::TARGET_SSR_STOP) {
                    stops.push_back(std::make_pair(component, &shape));
                } else if (targets & ReflectionMapComponent::TARGET_SSR_END) {
                    ends.push_back(std::make_pair(component, &shape));
                }
            }
        }
        std::sort(firstCharas.begin(), firstCharas.end(), [](const Chara& a, const Chara& b) {
            return a.first->getOrder() < b.first->getOrder();
        });
        std::sort(charas.begin(), charas.end(), [](const Chara& a, const Chara& b) {
            return a.first->getOrder() < b.first->getOrder();
        });

        for (const MapShape& entry : coatingPlanes) {
            AddFaceShape(&coatingList, entry.first, entry.second);
        }
        m_CoatingShapeCount = coatingList.takeShapeCount();
        // The scene's list: the first characters (also given to the model reflections from the
        // front), the image shapes, the other characters, then the shapes that stop the rays.
        for (const Chara chara : firstCharas) {
            AddForwardShape(1.0f, chara.second, &sceneList, chara.first, true);
            if (addsCharaFront) {
                AddForwardShape(m_ModelCharaColorIntensity, chara.second, &modelList, chara.first, false);
            }
        }
        for (const MapShape& entry : images) {
            AddFaceShape(&sceneList, entry.first, entry.second);
        }
        for (const Chara chara : charas) {
            AddForwardShape(1.0f, chara.second, &sceneList, chara.first, true);
        }
        m_RmapImageCount = sceneList.takeShapeCount();
        for (const MapShape& entry : stops) {
            AddPlaneShape(&sceneList, entry.first, entry.second);
        }
        m_RmapStopCounts[0] = sceneList.takeShapeCount();
        for (const MapShape& entry : ends) {
            AddPlaneShape(&sceneList, entry.first, entry.second);
        }
        m_RmapStopCounts[1] = sceneList.takeShapeCount();
        m_ReflectionFaceShapeCount = faces.size();

        if (m_IsModelReflectionEnabled) {
            // The model reflections' list: every shown model with a model reflection, drawn from its
            // image (from the front with "useCharaFront"), the reflection faces and the face target.
            SceneObj* scene = m_Scene;
            scene->waitUpdateTask();
            for (ModelObj* model : scene->m_Models) {
                if (model->isHidden()) {
                    continue;
                }
                ModelReflectionComponent* component = FindComponent<ModelReflectionComponent>(model);
                if (component == nullptr || component->m_Model->isHidden() || !component->m_Ctrl->m_Enable) {
                    continue;
                }
                f32 alpha = util::CalcModelAlpha(model);
                if (alpha <= 0.0f || modelList.isFull()) {
                    continue;
                }
                nn::gfx::DescriptorSlot slot = component->m_Ctrl->m_Source->m_Rect->m_ImageSlot;
                if (!slot.IsValid()) {
                    continue;
                }
                ReflectionShapeList::Image& image = modelList.m_Images[modelList.m_VolumeCount];
                image.m_Texture = slot;
                std::memcpy(&modelList.m_Volumes[modelList.m_VolumeCount], component->m_Ctrl->m_ScreenMatrix,
                            sizeof(ReflectionShapeList::Volume));
                InvertVolume(modelList.m_Volumes[modelList.m_VolumeCount]);
                image.m_Params.x = addsCharaFront ? -1.0f : 0.0f;
                image.m_Params.y = 0.0f;
                image.m_Size = 1.0f;
                image.m_Height = 0.0f;
                image.m_Params.z = m_ModelCharaColorIntensity - 1.0f;
                image.m_Params.w = alpha;
                image.m_Weight = 1.0f;
                s32 index = modelList.m_VolumeCount;
                modelList.m_Images[index].m_Bounds = DefaultImageBounds();
                modelList.m_VolumeCount = index + 1;
                modelList.m_ImageCount++;
                modelList.m_ShapeCount++;
            }
            for (const MapShape& entry : faces) {
                AddFaceShape(&modelList, entry.first, entry.second);
            }
            if (isFaceTargetEnabled() && m_FaceTargetRenderSize._v[0] > 0.0f && m_FaceTargetRenderSize._v[1] > 0.0f &&
                m_FaceTargetRenderSize._v[2] > 0.0f && m_RealFrame != nullptr) {
                // The face target: its image covers the box of the render size at the target point.
                nn::gfx::DescriptorSlot slot = m_RealFrame->m_Colors[0]->getSlot();
                if (!modelList.isFull() && slot.IsValid()) {
                    using namespace nn::util::neon;
                    f32 width = m_FaceTargetRenderSize._v[0];
                    f32 height = m_FaceTargetRenderSize._v[1];
                    float32x4_t scale = VectorSet(width, -height, 1.0f, 0.0f);
                    // FAKE: `box` times the camera's inverse view matrix (MatrixMultiply4x3) with its steps
                    // in another order.
                    const float32x4x4_t& invView = m_RealCamera->m_InvViewMtx._m;
                    float32x4x4_t view;
                    view.val[0] = invView.val[0];
                    view.val[2] = invView.val[2];
                    view.val[3] = invView.val[3];
                    const uint32x4_t maskX = {0xffffffff, 0, 0, 0};
                    const uint32x4_t maskY = {0, 0xffffffff, 0, 0};
                    const uint32x4_t maskZ = {0, 0, 0xffffffff, 0};
                    float32x4x4_t box;
                    box.val[2] = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(scale), maskZ));
                    box.val[1] = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(scale), maskY));
                    ReflectionShapeList::Image& image = modelList.m_Images[modelList.m_VolumeCount];
                    // FAKE: `zero` is 0 and only decides the order in which constants are loaded.
                    uintptr_t address = reinterpret_cast<uintptr_t>(&image.m_Texture);
                    s32 zero = __builtin_annotation(address, "fake") - __builtin_annotation(address, "fake");
                    box.val[0] = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(scale), maskX));
                    view.val[1] = invView.val[1];
                    image.m_Texture = slot;
                    f32 distance = VectorLength(vsubq_f32(m_FaceTargetEye._v, m_FaceTargetAt._v));
                    box.val[3] = VectorSet(0.0f, 0.0f, -distance, 1.0f);
                    float32x4x4_t matrix;
                    matrix.val[3] = VectorTransformNormal(box.val[3], view);
                    matrix.val[1] = VectorTransformNormal(box.val[1], view);
                    ReflectionShapeList::Volume& volume = modelList.m_Volumes[modelList.m_VolumeCount];
                    matrix.val[3] = vaddq_f32(view.val[3], matrix.val[3]);
                    matrix.val[2] = VectorTransformNormal(box.val[2], view);
                    matrix.val[0] = VectorTransformNormal(box.val[0], view);
                    vst1q_f32(&volume.m_Rows[0].x, matrix.val[0]);
                    vst1q_f32(&volume.m_Rows[1].x, matrix.val[1]);
                    vst1q_f32(&volume.m_Rows[2].x, matrix.val[2]);
                    vst1q_f32(&volume.m_Rows[3].x, matrix.val[3]);
                    InvertVolume(modelList.m_Volumes[modelList.m_VolumeCount]);
                    image.m_Size = 0.0f;
                    image.m_Params.x = 0.0f;
                    image.m_Params.y = 0.0f;
                    image.m_Params.z = 0.0f;
                    image.m_Params.w = 1.0f;
                    s32 index = modelList.m_VolumeCount;
                    modelList.m_ImageCount += 1 + zero;
                    modelList.m_VolumeCount = index + 1;
                    modelList.m_Images[index].m_Bounds = DefaultImageBounds();
                    modelList.m_ShapeCount++;
                }
            }
            m_FaceShapeCount = modelList.takeShapeCount();
        }
    }

    // Writes the constants of the reflection shaders into the next buffer of `buffer`: the parameters, the
    // screen and traced-buffer sizes, the textures and `shapes`. `forModels` gives the second buffer, the
    // model reflections' (SsrFaceComponent binds it for "ReflectionFace" shapes), which takes its ray length,
    // fades and intensities from "model_ref".
    auto upload = [this, device](UniformBuffer& buffer, const ReflectionShapeList& shapes, bool forModels) {
        ReflectionConstants* constants = buffer.map<ReflectionConstants>();

        // The rays are traced in a buffer m_BufferDiv (and m_BufferDivY, or the same) times smaller.
        s32 divY = m_BufferDivY != 0 ? m_BufferDivY : m_BufferDiv;
        s32 div = m_BufferDiv;
        ColorBuffer* color0;
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
            color0 = frame->m_Colors[0].get();
        }
        const nn::gfx::TextureInfo* info = color0->m_Info.get();
        s32 screenWidth = info->GetWidth();
        s32 screenHeight = info->GetHeight();
        s32 bufferWidth = (div + screenWidth - 1) / div;
        s32 bufferHeight = (divY + screenHeight - 1) / divY;
        m_BufferWidth = bufferWidth;
        m_BufferHeight = bufferHeight;
        f32 bufferWidthF = bufferWidth;
        f32 bufferHeightF = bufferHeight;
        f32 width = screenWidth;
        m_BufferWidthF = bufferWidthF;
        m_BufferHeightF = bufferHeightF;
        m_BufferScale[0] = bufferWidthF / width;
        f32 height = screenHeight;
        m_BufferScale[1] = bufferHeightF / height;
        f32 widthInv = 1.0f / width;
        f32 heightInv = 1.0f / height;
        constants->m_ScreenSize[0] = width;
        f32 bufferWidthInv = 1.0f / bufferWidthF;
        constants->m_ScreenSize[1] = height;
        constants->m_ScreenSizeInv[1] = heightInv;
        constants->m_ScreenSizeInv[0] = widthInv;
        f32 bufferHeightInv = 1.0f / bufferHeightF;
        constants->m_BufferSize[0] = bufferWidthF;
        constants->m_BufferSize[1] = bufferHeightF;
        constants->m_BufferSizeInv[0] = bufferWidthInv;
        constants->m_BufferSizeInv[1] = bufferHeightInv;
        f32 scaleX = m_BufferScale[0];
        f32 scaleY = m_BufferScale[1];
        constants->m_BufferDiv = div;
        constants->m_BufferDivY = divY;
        constants->m_BufferScale[0] = scaleX;
        constants->m_BufferScale[1] = scaleY;
        constants->m_DebugValue = m_ShaderDebugValue;

        // The parameters ("ssr/..."). The first lengths and thicknesses are replaced below.
        constants->m_RayMaxLengthShort = m_RayMaxLength;
        constants->m_RayStepLength = m_RayStepLength;
        constants->m_RayMaxLengthLong = m_RayMaxLength2;
        constants->m_RayStepLength2 = m_RayStepLength2;
        constants->m_RayThicknessShort = m_MaxThickness;
        constants->m_RayThicknessLong = m_MaxThicknessLong;
        f32 colorRange = m_ColorRange;
        if (colorRange <= 0.1f) {
            colorRange = 0.1f;
        }
        f32 colorRangeInv = 1.0f / colorRange;
        constants->m_ColorRange = colorRange;
        constants->m_ColorRangeInv = colorRangeInv;
        constants->m_RayMaxLengthSide = m_RayMaxLengthSide;
        constants->m_ColorIntensityBegin = m_ColorIntensityBegin;
        constants->m_ColorIntensityEnd = m_ColorIntensityEnd;
        constants->m_ColorIntensityDistance = m_ColorIntensityDistance;
        constants->m_ColorIntensityLinearRatio = m_ColorIntensityLinearRatio;
        // Characters follow their own curve when "colorIntensity_chara_enable" is on.
        constants->m_CharaColorIntensityBegin =
            m_IsCharaColorIntensityEnabled ? m_CharaColorIntensityBegin : m_ColorIntensityBegin;
        constants->m_CharaColorIntensityEnd =
            m_IsCharaColorIntensityEnabled ? m_CharaColorIntensityEnd : m_ColorIntensityEnd;
        constants->m_CharaColorIntensityDistance =
            m_IsCharaColorIntensityEnabled ? m_CharaColorIntensityDistance : m_ColorIntensityDistance;
        f32 directColorRatio = m_DirectColorRatio > 0.0f ? m_DirectColorRatio : -1.0f;
        constants->m_DirectColorRatio = directColorRatio;
        constants->m_SideFaceBrightness = m_SideFaceBrightness;
        constants->m_HideShortStep = m_HideShortStep != 0 ? static_cast<f32>(m_HideShortStep) : 100.0f;
        f32 strideNear = m_StrideNearLength;
        f32 startStep = m_StartStep;
        f32 strideShort = m_StrideShort;
        f32 strideLong = m_StrideLong;
        constants->m_StrideShort = strideShort;
        constants->m_StrideLong = strideLong;
        constants->m_StrideNearLength = strideNear;
        constants->m_StartStep = startStep;
        f32 stepLoopLimit = m_StepLoopLimit;
        constants->m_Zero[0] = 0.0f;
        constants->m_Zero[1] = 0.0f;
        constants->m_Zero[2] = 0.0f;
        constants->m_StepLoopLimit = stepLoopLimit;
        constants->m_LengthFadeShort = m_LengthFadeShort;
        constants->m_LengthFadeLong = m_LengthFadeLong;
        constants->m_BaseAlpha = 1.0f;
        constants->m_ShadowIntensity = 0.0f;
        constants->m_ScreenFadeRange = m_ScreenFadeRange;
        constants->m_DisableUpperRange = m_DisableUpperRange;
        constants->m_CorrectsScreenEnd = m_CorrectsScreenEnd ? 1.0f : 0.0f;
        // The rays fade out over a range above m_RayZThreshold that narrows as the threshold grows.
        f32 zRange = m_RayZRange;
        f32 threshold = m_RayZThreshold;
        f32 range = std::fmax(zRange * (std::abs(threshold) * -0.9f + 1.0f), 0.01f);
        f32 zEnd = std::fmax(threshold - range, -1.0f);
        f32 zStart = std::fmax(threshold, -0.999f);
        constants->m_RayZRangeInv = 1.0f / (zStart - zEnd);
        constants->m_RayZThreshold = m_RayZThreshold;
        constants->m_NormalYThreshold = m_NormalYThreshold;
        constants->m_IsNormalYAbs = m_IsNormalYAbs ? 1.0f : 0.0f;
        constants->m_BlurSampleCountMax = m_BlurSampleCountMax;
        constants->m_BaseBlurMin = m_BaseBlurMin;
        constants->m_BaseBlurMax = m_BaseBlurMax;
        constants->m_IncBlurPer1cm = m_IncBlurPer1cm;
        constants->m_BlurSizeMax = m_BlurSizeMax;
        // The lengths and thicknesses of the two ranges, at least 0.01.
        constants->m_RayMaxLengthShort = m_RayMaxLengthShort <= 0.01f ? 0.01f : m_RayMaxLengthShort;
        constants->m_RayMaxLengthLong = m_RayMaxLengthLong <= 0.01f ? 0.01f : m_RayMaxLengthLong;
        constants->m_RayThicknessShort = m_RayThicknessShort <= 0.01f ? 0.01f : m_RayThicknessShort;
        constants->m_RayThicknessLong = m_RayThicknessLong <= 0.01f ? 0.01f : m_RayThicknessLong;

        // The G-buffer: colours 0 to 2 and the depth.
        {
            std::shared_ptr<FrameBuffer> gbuffer = m_Manager->m_GBuffer;
            nn::gfx::DescriptorSlot colorSlot0 = gbuffer->m_Colors[0]->getSlot();
            nn::gfx::DescriptorSlot colorSlot1 = gbuffer->m_Colors[1]->getSlot();
            nn::gfx::DescriptorSlot colorSlot2 = gbuffer->m_Colors[2]->getSlot();
            nn::gfx::DescriptorSlot depthSlot = gbuffer->getDepthBuffer()->getSlot();
            constants->m_GBufferTextures[0] = nvnDeviceGetTextureHandle(device->ToNvnDevice(), colorSlot0.GetIndex(),
                                                                        m_BilinearSampler.m_Slot.GetIndex());
            constants->m_GBufferTextures[1] =
                nvnDeviceGetTextureHandle(device->ToNvnDevice(), colorSlot1.GetIndex(), m_PointSampler.m_Slot.GetIndex());
            constants->m_GBufferTextures[2] =
                nvnDeviceGetTextureHandle(device->ToNvnDevice(), colorSlot2.GetIndex(), m_PointSampler.m_Slot.GetIndex());
            constants->m_GBufferTextures[3] =
                nvnDeviceGetTextureHandle(device->ToNvnDevice(), depthSlot.GetIndex(), m_PointSampler.m_Slot.GetIndex());
            constants->m_RealPlaneColor = 0;
            constants->m_RealPlaneDepth = 0;
            u32 planeDepthIdx = m_RealPlaneFrame->getDepthBuffer()->getSlot().GetIndex();
            constants->m_PlaneDepth = nvnDeviceGetTextureHandle(device->ToNvnDevice(), planeDepthIdx,
                                                                m_PointSampler.m_Slot.GetIndex());
        }

        // The shapes: up to 16 images and 20 volumes.
        for (s32 i = 0; i < ReflectionConstants::VOLUME_COUNT; i++) {
            const ReflectionShapeList::Image& image = shapes.m_Images[i];
            if (i < ReflectionConstants::IMAGE_COUNT) {
                if (i < shapes.m_ImageCount) {
                    auto* imageDevice = device;
                    s32 texture = image.m_Texture.GetIndex();
                    constants->m_ImageTextures[i] = nvnDeviceGetTextureHandle(imageDevice->ToNvnDevice(), texture,
                                                                              m_LinearSampler.m_Slot.GetIndex());
                } else {
                    constants->m_ImageTextures[i] = 0;
                }
                f32 pz = image.m_Params.z;
                f32 pw = image.m_Params.w;
                f32 px = image.m_Params.x;
                f32 py = image.m_Params.y;
                constants->m_ImagePositions[i].x = px;
                constants->m_ImagePositions[i].y = py;
                constants->m_ImagePositions[i].z = pz;
                constants->m_ImagePositions[i].w = pw;
                // An image is hit by rays of "ar/chara_length" plus its height scaled, or else of
                // the short range.
                f32 length = 0.0f;
                if (image.m_Size > 0.0f) {
                    if (m_UsesChara) {
                        length = m_CharaLength + image.m_Height * m_CharaLengthHeightScale;
                    } else {
                        length = m_RayMaxLengthShort;
                    }
                }
                f32 weight = image.m_Weight;
                constants->m_ImageRays[i].x = image.m_Size;
                constants->m_ImageRays[i].y = length;
                constants->m_ImageRays[i].w = 0.0f;
                constants->m_ImageRays[i].z = weight;
                f32 bx = vgetq_lane_f32(image.m_Bounds._v, 0);
                f32 by = vgetq_lane_f32(image.m_Bounds._v, 1);
                f32 bz = vgetq_lane_f32(image.m_Bounds._v, 2);
                f32 bw = vgetq_lane_f32(image.m_Bounds._v, 3);
                constants->m_ImageBounds[i].x = bx;
                constants->m_ImageBounds[i].y = by;
                constants->m_ImageBounds[i].z = bz;
                constants->m_ImageBounds[i].w = bw;
            } else {
                f32 weight = image.m_Weight;
                constants->m_ImageRays[i].x = 0.0f;
                constants->m_ImageRays[i].y = 0.0f;
                constants->m_ImageRays[i].w = 0.0f;
                constants->m_ImageRays[i].z = weight;
            }
            if (i < shapes.m_VolumeCount) {
                StoreVolumeMtx(&constants->m_VolumeMtx[i], shapes.m_Volumes[i]);
            }
        }

        // The mip choice when only the image is used, and the reflection map ("rmap_...").
        constants->m_MipOffset = m_ModelMipOffset;
        constants->m_MipScale = m_ModelMipScale;
        // FAKE: FAKE_VALUE has no effect; it decides how the members' addresses are formed.
        bool usesCharaMipOffset = m_ModelUsesCharaMip;
        f32 ReflectionObj::* charaMipOffset = &ReflectionObj::m_ModelCharaMipOffset;
        FAKE_VALUE(charaMipOffset);
        constants->m_CharaMipOffset = this->*(usesCharaMipOffset ? charaMipOffset : &ReflectionObj::m_ModelMipOffset);
        bool usesCharaMipScale = m_ModelUsesCharaMip;
        f32 ReflectionObj::* charaMipScale = &ReflectionObj::m_ModelCharaMipScale;
        // FAKE: no effect on the value.
        FAKE_VALUE(charaMipScale);
        constants->m_CharaMipScale = this->*(usesCharaMipScale ? charaMipScale : &ReflectionObj::m_ModelMipScale);
        f32 intensity = m_RmapIntensity;
        nn::util::Vector3fType rmapIntensity;
        nn::util::VectorMultiply(&rmapIntensity, m_RmapIntensityV, intensity);
        nn::util::VectorStore(&constants->m_RmapIntensity, rmapIntensity);
        constants->m_RmapBakeShadowIntensity = m_RmapBakeShadowIntensity;
        constants->m_RmapDynamicShadowIntensity = m_RmapDynamicShadowIntensity;
        bool usesDetail = m_RmapUsesDetailTex;
        constants->m_RealTargetConstants[0] = 0.0f;
        constants->m_RealTargetConstants[1] = 0.0f;
        constants->m_RealTargetMipCount = 0.0f;
        constants->m_ModelAmbient[0] = 0.0f;
        constants->m_ModelAmbient[1] = 0.0f;
        constants->m_ModelAmbient[2] = 0.0f;
        constants->m_RmapUsesDetailTex = usesDetail ? 1.0f : 0.0f;

        if (!forModels) {
            constants->m_ShapeCounts[0] = m_RmapImageCount;
            constants->m_ShapeCounts[1] = m_RmapStopCounts[0];
            constants->m_ShapeCounts[2] = m_RmapStopCounts[1];
        } else {
            // The model reflections: the face shapes, and "model_ref"'s lengths, fades and curve.
            constants->m_ShapeCounts[0] = m_FaceShapeCount;
            constants->m_ShapeCounts[1] = 0;
            constants->m_ShapeCounts[2] = 0;
            constants->m_RayMaxLengthShort = m_ModelRayMaxLength;
            constants->m_RayMaxLengthLong = m_ModelRayMaxLength;
            constants->m_LengthFadeShort = m_ModelLengthFade;
            constants->m_LengthFadeLong = m_ModelLengthFade;
            constants->m_BaseAlpha = m_ModelBaseAlpha;
            constants->m_ShadowIntensity = m_ModelShadowIntensity;
            constants->m_ColorIntensityBegin = m_ModelColorIntensityBegin;
            constants->m_ColorIntensityEnd = m_ModelColorIntensityEnd;
            constants->m_ColorIntensityDistance = m_ModelColorIntensityDistance;
            constants->m_CharaColorIntensityBegin = m_ModelColorIntensityBegin;
            constants->m_CharaColorIntensityEnd = m_ModelColorIntensityEnd;
            constants->m_CharaColorIntensityDistance = m_ModelColorIntensityDistance;
            constants->m_ModelAmbient[0] = m_ModelAmbient._v[0];
            constants->m_ModelAmbient[1] = m_ModelAmbient._v[1];
            constants->m_ModelAmbient[2] = m_ModelAmbient._v[2];
            if (isRealTargetEnabled()) {
                nn::gfx::DescriptorSlot realColorSlot = m_RealPlaneColor->getSlot();
                nn::gfx::DescriptorSlot realDepthSlot = m_RealPlaneDepth->getSlot();
                constants->m_RealPlaneColor = nvnDeviceGetTextureHandle(device->ToNvnDevice(), realColorSlot.GetIndex(),
                                                                        m_LinearSampler.m_Slot.GetIndex());
                constants->m_RealPlaneDepth = nvnDeviceGetTextureHandle(device->ToNvnDevice(), realDepthSlot.GetIndex(),
                                                                        m_PointSampler.m_Slot.GetIndex());
                constants->m_RealTargetConstants[0] = m_RealTargetConstants[0];
                constants->m_RealTargetConstants[1] = m_RealTargetConstants[1];
                constants->m_RealTargetMipCount = m_RealTargetUsesMipmap ? 3.0f : 0.0f;
            }
        }
        constants->m_IsForward = m_IsForwardEnabled ? 1.0f : 0.0f;
        constants->m_PlaneDepthYBase = m_PlaneDepthYBase;
        constants->m_PlaneDepthYRange = m_PlaneDepthYRange;
        buffer.unmap();
    };
    upload(m_SceneUniforms, sceneList, false);
    upload(m_ModelUniforms, modelList, true);

    // The constants of the coating pass.
    CoatingConstants* coating = m_CoatingUniforms.map<CoatingConstants>();
    for (s32 i = 0; i < CoatingConstants::SHAPE_COUNT; i++) {
        coating->m_Textures[i] = 0;
        if (i >= m_CoatingShapeCount) {
            continue;
        }
        coating->m_Textures[i] =
            i < coatingList.m_ImageCount
                ? nvnDeviceGetTextureHandle(device->ToNvnDevice(), coatingList.m_Images[i].m_Texture.GetIndex(),
                                            m_LinearSampler.m_Slot.GetIndex())
                : 0;
        StoreVolumeMtx(&coating->m_VolumeMtx[i], coatingList.m_Volumes[i]);
    }
    coating->m_ShapeCount = m_CoatingShapeCount;
    f32 intensity = m_RmapIntensity;
    nn::util::Vector3fType rmapIntensity;
    nn::util::VectorMultiply(&rmapIntensity, m_RmapIntensityV, intensity);
    nn::util::VectorStore(&coating->m_RmapIntensity, rmapIntensity);
    coating->m_RmapUsesDetailTex = m_RmapUsesDetailTex ? 1.0f : 0.0f;
    m_CoatingUniforms.unmap();
    reserved_708 = -1;
    m_FaceTargetIndex = -1;
}

/** Hands back what the finalizer holds: the textures, targets, constants, states and samplers. */
ReflectionObj::~ReflectionObj() {
    m_Finalizer.finalize();
}

}  // namespace gfx
