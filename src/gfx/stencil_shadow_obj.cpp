// gfx::StencilShadowObj, the stencil shadows of the map.
//
// Lambda numbers: the constructor's skeleton fills are $_0-$_3 and _initializeVolumePrimitive's
// state lambdas $_6-$_13 ($_4 and $_5 are the local lambdas of calc and draw, so those come first).

#include <algorithm>
#include <cfloat>
#include <cmath>

#include "gfx/camera.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/state.h"
#include "math/vector.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/util/util_MathTypes.h"

extern "C" {
extern void (*pfnc_nvnCommandBufferBindPolygonState)(NVNcommandBuffer* commandBuffer,
                                                     const NVNpolygonState* state);  // 0x7102501f18
inline void nvnCommandBufferBindPolygonState(NVNcommandBuffer* commandBuffer, const NVNpolygonState* state) {
    pfnc_nvnCommandBufferBindPolygonState(commandBuffer, state);
}
}

namespace gfx {

namespace {

// The per-instance constants of the box casters: a 3x4 matrix and a vector per instance.
struct BoxSkeletonBlock {
    static const s32 BONE_COUNT = 0x400;
    nn::util::FloatColumnMajor4x3 m_Matrices[BONE_COUNT];  // 0x0000
    nn::util::Float4 m_Params[BONE_COUNT];                 // 0xc000
};
static_assert(sizeof(BoxSkeletonBlock) == StencilShadowObj::BOX_SKELETON_SIZE, "BoxSkeletonBlock size");

// The per-instance constants of the circle, ellipse and richbox casters: a 3x4 matrix and three
// vectors per instance (the footprint, then darkness and length, then the soft edge and the top
// offset; calc writes them).
struct RichShapeSkeletonBlock {
    static const s32 BONE_COUNT = 0x200;
    nn::util::FloatColumnMajor4x3 m_Matrices[BONE_COUNT];  // 0x0000
    nn::util::Float4 m_Params[BONE_COUNT];                 // 0x6000
    nn::util::Float4 m_Params2[BONE_COUNT];                // 0x8000
    nn::util::Float4 m_Params3[BONE_COUNT];                // 0xa000
};
static_assert(sizeof(RichShapeSkeletonBlock) == StencilShadowObj::RICH_SKELETON_SIZE, "RichShapeSkeletonBlock size");

// Identity matrices and zero vectors (the constructor's fills leave m_Params3 alone).
void ResetBlock(BoxSkeletonBlock* block) {
    for (s32 i = 0; i < BoxSkeletonBlock::BONE_COUNT; i++) {
        nn::util::MatrixStore(&block->m_Matrices[i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        nn::util::VectorStore(&block->m_Params[i], nn::util::Vector4f::ConstantZero);
    }
}

void ResetBlock(RichShapeSkeletonBlock* block) {
    for (s32 i = 0; i < RichShapeSkeletonBlock::BONE_COUNT; i++) {
        nn::util::MatrixStore(&block->m_Matrices[i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        nn::util::VectorStore(&block->m_Params[i], nn::util::Vector4f::ConstantZero);
        nn::util::VectorStore(&block->m_Params2[i], nn::util::Vector4f::ConstantZero);
    }
}

}  // namespace

// 0x710036a85c
// Incomplete: the shaders, the volume primitive's buffers and the other states are not written;
// the skeleton buffers and the volume states are.
StencilShadowObj::StencilShadowObj(Manager& manager) : RenderObj(manager) {
    // TODO: the members before 0x6c8, the shaders and the rasterizer at 0xdf8.
    m_Kinds[KIND_BOX].m_Skeleton.initialize(m_Manager->m_BufferMemory, sizeof(BoxSkeletonBlock));
    // 0x710036edd8
    m_Kinds[KIND_BOX].m_Skeleton.fill<BoxSkeletonBlock>([](BoxSkeletonBlock* block) { ResetBlock(block); });
    m_Kinds[KIND_CIRCLE].m_Skeleton.initialize(m_Manager->m_BufferMemory, sizeof(RichShapeSkeletonBlock));
    // 0x710036ef0c
    m_Kinds[KIND_CIRCLE].m_Skeleton.fill<RichShapeSkeletonBlock>(
        [](RichShapeSkeletonBlock* block) { ResetBlock(block); });
    m_Kinds[KIND_ELLIPSE].m_Skeleton.initialize(m_Manager->m_BufferMemory, sizeof(RichShapeSkeletonBlock));
    // 0x710036f050
    m_Kinds[KIND_ELLIPSE].m_Skeleton.fill<RichShapeSkeletonBlock>(
        [](RichShapeSkeletonBlock* block) { ResetBlock(block); });
    m_Kinds[KIND_RICHBOX].m_Skeleton.initialize(m_Manager->m_BufferMemory, sizeof(RichShapeSkeletonBlock));
    // 0x710036f190
    m_Kinds[KIND_RICHBOX].m_Skeleton.fill<RichShapeSkeletonBlock>(
        [](RichShapeSkeletonBlock* block) { ResetBlock(block); });
    _initializeVolumePrimitive();
    // TODO: the rest.
}

// 0x710036bfc8
// Incomplete: the states and buffers are finalized; the members before 0x7b0 are not mapped.
StencilShadowObj::~StencilShadowObj() {
    nn::gfx::Device* device = &g_Manager->m_Device;
    m_ClearState.Finalize(device);
    for (nn::gfx::DepthStencilState& state : m_VolumeStates2) {
        state.Finalize(device);
    }
    for (nn::gfx::DepthStencilState& state : m_VolumeStates) {
        state.Finalize(device);
    }
    m_VolumeRasterizer.Finalize(device);
    m_Rasterizer.Finalize(device);
    for (VolumeKind& kind : m_Kinds) {
        kind.m_Skeleton.finalize();
    }
    // TODO: the shaders, the primitive's buffers and the caster lists.
}

// Slot 2 is ScreenSpaceObj::destroy in main (identical code; see the header).
bool StencilShadowObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

static inline __attribute__((always_inline)) void GatherStencilCasters(SceneObj* scene, models::CalcViewArg* arg,
                                                                      models::CalcViewArg::Type type) {
    arg->m_Type = type;
    arg->m_HasBounds = false;
    arg->m_Boxes.clear();
    arg->m_BoxMtxs.clear();
    arg->m_BoxShapes.clear();
    arg->m_BoxDarkness.clear();
    arg->m_BoxBlurs.clear();
    arg->m_BoxRadii.clear();
    arg->m_Count = 0;
    arg->m_Bounds.min = {{FLT_MAX, FLT_MAX, FLT_MAX, 0.0f}};
    arg->m_Bounds.max = {{-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f}};
    scene->waitUpdateTask();
    for (ModelObj* model : scene->m_Models) {
        if ((model->m_HideFlags & 7) == 0) {
            model->calcView(arg);
        }
    }
}

static inline __attribute__((always_inline)) nn::g3d::Aabb ComputeCasterAabb(
    const nn::util::MatrixRowMajor4x3fType& mtx, f32 length) {
    float32x4_t x = mtx._m.val[0];
    float32x4_t y = mtx._m.val[1];
    float32x4_t z = mtx._m.val[2];
    float32x4_t w = mtx._m.val[3];
    float32x4_t minV = vdupq_n_f32(FLT_MAX);
    float32x4_t maxV = vdupq_n_f32(-FLT_MAX);
    for (s32 sx = -1; sx <= 1; sx += 2) {
        for (s32 sy = -1; sy <= 1; sy += 2) {
            for (s32 sz = -1; sz <= 1; sz += 2) {
                float32x4_t p = vaddq_f32(w, vmlaq_n_f32(vmlaq_n_f32(vmulq_n_f32(x, sx * 0.5f), y, sy * 0.5f),
                                                        z, sz * 0.5f));
                minV = vminq_f32(minV, p);
                maxV = vmaxq_f32(maxV, p);
            }
        }
    }
    nn::g3d::Aabb aabb;
    aabb.min._v = minV;
    aabb.max._v = maxV;
    aabb.min._v[1] -= std::fabs(length);
    aabb.max._v[3] = 0.0f;
    return aabb;
}

static inline __attribute__((always_inline)) f32 DistanceSqPointAabb(const math::Vec3& p, const nn::g3d::Aabb& aabb) {
    f32 dx = 0.0f;
    if (p.get_x() > aabb.max._v[0]) {
        dx = p.get_x() - aabb.max._v[0];
    } else if (p.get_x() < aabb.min._v[0]) {
        dx = aabb.min._v[0] - p.get_x();
    }
    f32 dy = 0.0f;
    if (p.get_y() > aabb.max._v[1]) {
        dy = p.get_y() - aabb.max._v[1];
    } else if (p.get_y() < aabb.min._v[1]) {
        dy = aabb.min._v[1] - p.get_y();
    }
    f32 dz = 0.0f;
    if (p.get_z() > aabb.max._v[2]) {
        dz = p.get_z() - aabb.max._v[2];
    } else if (p.get_z() < aabb.min._v[2]) {
        dz = aabb.min._v[2] - p.get_z();
    }
    return dx * dx + dy * dy + dz * dz;
}

// 0x710036ca14
void StencilShadowObj::calc() {
    s32& width = *reinterpret_cast<s32*>(pad_60c);
    s32& height = *reinterpret_cast<s32*>(pad_60c + 4);
    if (g_Manager->m_Width != width || g_Manager->m_Height != height) {
        width = g_Manager->m_Width;
        height = g_Manager->m_Height;
    }

    SceneObj* scene = *reinterpret_cast<SceneObj**>(pad_60c + 0xc);
    models::CalcViewArg* boxArg = reinterpret_cast<models::CalcViewArg*>(pad_a08 + 0x08);
    models::CalcViewArg* circleArg = reinterpret_cast<models::CalcViewArg*>(pad_a08 + 0xd8);
    models::CalcViewArg* ellipseArg = reinterpret_cast<models::CalcViewArg*>(pad_a08 + 0x1a8);
    models::CalcViewArg* richBoxArg = reinterpret_cast<models::CalcViewArg*>(pad_a08 + 0x278);

    GatherStencilCasters(scene, ellipseArg, models::CalcViewArg::TYPE_STENCIL_SHADOW_2);
    GatherStencilCasters(scene, boxArg, models::CalcViewArg::TYPE_STENCIL_SHADOW_3);
    GatherStencilCasters(scene, circleArg, models::CalcViewArg::TYPE_STENCIL_SHADOW_4);
    GatherStencilCasters(scene, richBoxArg, models::CalcViewArg::TYPE_STENCIL_SHADOW_5);

    m_Kinds[KIND_ELLIPSE].m_Skeleton.m_Current ^= 1;
    m_Kinds[KIND_CIRCLE].m_Skeleton.m_Current ^= 1;
    m_Kinds[KIND_BOX].m_Skeleton.m_Current ^= 1;
    m_Kinds[KIND_RICHBOX].m_Skeleton.m_Current ^= 1;
    m_ParamBuffer.m_Current ^= 1;

    math::Vec3 eye, dir;
    m_Camera->m_View->getEyeAndDir(&eye, &dir);
    math::Vec3 nearEye = eye + dir * m_Camera->m_Projection->m_Near;
    math::Vec3 worldZero(0.0f, 0.0f, 0.0f);
    m_Camera->calcWorldPos(&worldZero, math::Vec3(0.0f, 0.0f, 0.0f), 0.0f);
    f32 nearDist = (worldZero - nearEye).Length();
    f32 nearDistSq = nearDist * nearDist;

    auto fillRichKind = [&](Kind kind, models::CalcViewArg* arg, bool isRichBox,
                            bool isCircle) __attribute__((always_inline)) {
        VolumeKind& vk = m_Kinds[kind];
        vk.m_Count = 0;
        nn::gfx::Buffer& buf = vk.m_Skeleton.m_Buffers[vk.m_Skeleton.m_Current].m_Buffer;
        RichShapeSkeletonBlock* block = static_cast<RichShapeSkeletonBlock*>(buf.Map());
        size_t n = std::min<size_t>(arg->m_BoxMtxs.size(), RichShapeSkeletonBlock::BONE_COUNT);
        for (size_t i = 0; i < n; i++) {
            const nn::util::MatrixRowMajor4x3fType& mtx = arg->m_BoxMtxs[i];
            nn::g3d::Aabb aabb = ComputeCasterAabb(mtx, arg->m_BoxShapes[i]);
            if (!m_Camera->m_RenderView.TestIntersection(aabb)) {
                continue;
            }
            f32 distSq = DistanceSqPointAabb(nearEye, aabb);
            f32 topOffset = (distSq > nearDistSq) ? 0.0f : (aabb.max._v[1] - worldZero.get_y());
            s32 idx = vk.m_Count++;
            nn::util::MatrixStore(&block->m_Matrices[idx], mtx);

            math::Vec3 axX(mtx._m.val[0][0], 0.0f, mtx._m.val[0][2]);
            math::Vec3 axY(mtx._m.val[1][0], 0.0f, mtx._m.val[1][2]);
            math::Vec3 axZ(mtx._m.val[2][0], 0.0f, mtx._m.val[2][2]);
            f32 lenX = axX.Length();
            f32 lenY = axY.Length();
            f32 lenZ = axZ.Length();
            math::Vec3 major = axX;
            f32 majorLen = lenX;
            if (lenY > majorLen) {
                major = axY;
                majorLen = lenY;
            }
            if (lenZ > majorLen) {
                major = axZ;
            }
            major.Normalize();
            math::Vec3 perp(major.get_z(), 0.0f, -major.get_x());
            f32 e0 = std::fabs(axX.Dot(perp));
            f32 e1 = std::fabs(axY.Dot(perp));
            f32 e2 = std::fabs(axZ.Dot(perp));
            f32 minExt = std::min({e0, e1, e2});
            f32 radius = arg->m_BoxRadii[i];
            f32 blur = arg->m_BoxBlurs[i];
            f32 darkness = arg->m_BoxDarkness[i];
            f32 length = arg->m_BoxShapes[i];

            if (isCircle) {
                f32 invX = 1.0f / (0.5f * lenX);
                f32 invZ = 1.0f / (0.5f * lenZ);
                block->m_Params[idx] = {mtx._m.val[3][0], mtx._m.val[3][2], invX, invZ};
                block->m_Params2[idx] = {darkness, length, 0.0f, 0.0f};
                f32 soft = (blur > 1e-4f) ? (1.0f / blur) : 0.0f;
                block->m_Params3[idx] = {soft, topOffset, 1.0f, 0.0f};
            } else if (isRichBox) {
                f32 halfExt = minExt * 0.5f;
                f32 halfRad = radius * 0.5f;
                block->m_Params[idx] = {mtx._m.val[3][0], mtx._m.val[3][2], halfExt, halfRad};
                block->m_Params2[idx] = {darkness, length, major.get_x(), major.get_z()};
                f32 minR = std::min(halfRad, halfExt);
                arg->m_BoxRadii[i] = minR;
                f32 soft = (blur * minR > 0.0f) ? (1.0f / (blur * minR)) : 0.0f;
                block->m_Params3[idx] = {soft, topOffset, 1.0f, 0.0f};
            } else {
                f32 halfExt = minExt * 0.5f;
                f32 halfRad = radius * 0.5f;
                block->m_Params[idx] = {mtx._m.val[3][0], mtx._m.val[3][2], 1.0f / halfExt, halfExt / halfRad};
                block->m_Params2[idx] = {darkness, length, major.get_x(), major.get_z()};
                f32 soft = (blur > 1e-4f) ? (1.0f / blur) : 0.0f;
                block->m_Params3[idx] = {soft, topOffset, 1.0f, 0.0f};
            }
        }
        buf.FlushMappedRange(0, vk.m_Skeleton.m_Size);
        buf.Unmap();
    };

    fillRichKind(KIND_ELLIPSE, ellipseArg, false, false);
    fillRichKind(KIND_RICHBOX, richBoxArg, true, false);

    {
        VolumeKind& vk = m_Kinds[KIND_BOX];
        vk.m_Count = 0;
        nn::gfx::Buffer& buf = vk.m_Skeleton.m_Buffers[vk.m_Skeleton.m_Current].m_Buffer;
        BoxSkeletonBlock* block = static_cast<BoxSkeletonBlock*>(buf.Map());
        size_t n = std::min<size_t>(boxArg->m_BoxMtxs.size(), BoxSkeletonBlock::BONE_COUNT);
        for (size_t i = 0; i < n; i++) {
            const nn::util::MatrixRowMajor4x3fType& mtx = boxArg->m_BoxMtxs[i];
            nn::g3d::Aabb aabb = ComputeCasterAabb(mtx, boxArg->m_BoxShapes[i]);
            if (!m_Camera->m_RenderView.TestIntersection(aabb)) {
                continue;
            }
            f32 distSq = DistanceSqPointAabb(nearEye, aabb);
            f32 topOffset = (distSq > nearDistSq) ? 0.0f : (aabb.max._v[1] - worldZero.get_y());
            s32 idx = vk.m_Count++;
            nn::util::MatrixStore(&block->m_Matrices[idx], mtx);
            block->m_Params[idx] = {boxArg->m_BoxDarkness[i], topOffset, 0.0f, boxArg->m_BoxShapes[i]};
        }
        buf.FlushMappedRange(0, vk.m_Skeleton.m_Size);
        buf.Unmap();
    }

    fillRichKind(KIND_CIRCLE, circleArg, false, true);

    {
        nn::gfx::Buffer& buf = m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].m_Buffer;
        f32* params = static_cast<f32*>(buf.Map());
        const f32* src = reinterpret_cast<const f32*>(pad_fd4 + (0xfe0 - 0xfd4));
        params[0] = src[0];
        params[1] = src[1];
        params[2] = src[2];
        params[3] = m_Darkness;
        buf.FlushMappedRange(0, m_ParamBuffer.m_Size);
        buf.Unmap();
    }
}

// 0x710036de50
void StencilShadowObj::draw(CommandBuffer& buffer) {
    if (m_Kinds[KIND_BOX].m_Count + m_Kinds[KIND_CIRCLE].m_Count + m_Kinds[KIND_ELLIPSE].m_Count +
            m_Kinds[KIND_RICHBOX].m_Count ==
        0) {
        return;
    }

    nvnCommandBufferBarrier(buffer.currentNvn(), 1);
    buffer.current().ClearColor(m_ShadowTexture->m_Targets.get(), 0.0f, 0.0f, 0.0f, 0.0f, nullptr);

    nn::gfx::ColorTargetView* colorTarget = m_ShadowTexture->m_Targets.get();
    std::shared_ptr<FrameBuffer> frameBuffer = m_Manager->m_FrameBuffer;
    nn::gfx::DepthStencilView* depthTarget = frameBuffer->getDepthTarget();
    buffer.current().SetRenderTargets(1, &colorTarget, depthTarget);
    m_Manager->setScreenViewport(buffer);

    nn::gfx::GpuAddress viewAddr;
    m_Camera->m_Uniform.getGpuAddress(&viewAddr);
    buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, viewAddr, 0x1f0);
    buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, viewAddr, 0x1f0);

    nn::gfx::GpuAddress paramAddr;
    m_ParamBuffer.getGpuAddress(&paramAddr);
    buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, paramAddr, 0x10);
    buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, paramAddr, 0x10);

    VolumeKind& box = m_Kinds[KIND_BOX];
    if (box.m_Count >= 1) {
        nn::gfx::GpuAddress skelAddr;
        box.m_Skeleton.getGpuAddress(&skelAddr);
        buffer.current().SetConstantBuffer(5, nn::gfx::ShaderStage_Vertex, skelAddr, BOX_SKELETON_SIZE);
        buffer.current().SetConstantBuffer(5, nn::gfx::ShaderStage_Pixel, skelAddr, BOX_SKELETON_SIZE);

        box.m_StencilShader->load(buffer.current());
        buffer.current().SetBlendState(&m_VolumeBlendState);
        buffer.current().SetVertexState(&m_VertexState);

        nn::gfx::GpuAddress vtxAddr;
        m_VertexBuffer.GetGpuAddress(&vtxAddr);
        buffer.current().SetVertexBuffer(0, vtxAddr, 0x1c, m_VertexCount * 0x1c);

        nn::gfx::GpuAddress idxAddr;
        m_IndexBuffer.GetGpuAddress(&idxAddr);
        buffer.current().SetDepthStencilState(&m_VolumeStates[0]);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32, idxAddr,
                                     m_IndexCount, 0, box.m_Count, 0);

        nvnCommandBufferBarrier(buffer.currentNvn(), 1);
        buffer.current().SetDepthStencilState(&m_VolumeStates[1]);
        nvnPolygonStateSetCullFace(m_Rasterizer.GetNvnPolygonState(), NVN_FACE_FRONT);
        nvnCommandBufferBindPolygonState(buffer.currentNvn(), m_Rasterizer.GetNvnPolygonState());
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32, idxAddr,
                                     m_IndexCount, 0, box.m_Count, 0);

        nvnPolygonStateSetCullFace(m_Rasterizer.GetNvnPolygonState(), NVN_FACE_BACK);
        buffer.current().SetBlendState(&m_DarkenBlendState);
        box.m_ShadeShader->load(buffer.current());
        buffer.current().SetBlendState(&m_ScreenBlend);
        buffer.current().SetDepthStencilState(&m_ScreenDepthStencil);
        buffer.current().SetRasterizerState(&m_ScreenRasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }

    auto drawRichPass = [&](VolumeKind& kind) __attribute__((always_inline)) {
        s32 count = kind.m_Count;
        if (count < 1) {
            return;
        }
        std::shared_ptr<FrameBuffer> gBuffer = m_Manager->m_GBuffer;
        nn::gfx::DescriptorSlot depthSlot = gBuffer->m_Depth->getSlot();
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, depthSlot, m_SamplerSlot);
        buffer.current().SetVertexState(&m_VertexState);

        nn::gfx::GpuAddress vtxAddr;
        m_VertexBuffer.GetGpuAddress(&vtxAddr);
        buffer.current().SetVertexBuffer(0, vtxAddr, 0x1c, m_VertexCount * 0x1c);

        nn::gfx::GpuAddress idxAddr;
        m_IndexBuffer.GetGpuAddress(&idxAddr);

        nn::gfx::GpuAddress skelAddr;
        kind.m_Skeleton.getGpuAddress(&skelAddr);
        buffer.current().SetConstantBuffer(5, nn::gfx::ShaderStage_Vertex, skelAddr, RICH_SKELETON_SIZE);
        buffer.current().SetConstantBuffer(5, nn::gfx::ShaderStage_Pixel, skelAddr, RICH_SKELETON_SIZE);

        nvnCommandBufferBarrier(buffer.currentNvn(), 1);
        kind.m_StencilShader->load(buffer.current());
        nvnPolygonStateSetCullFace(m_Rasterizer.GetNvnPolygonState(), NVN_FACE_BACK);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().SetDepthStencilState(&m_VolumeStates2[0]);
        buffer.current().SetBlendState(&m_VolumeBlendState);
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32, idxAddr,
                                     m_IndexCount, 0, count, 0);

        nvnCommandBufferBarrier(buffer.currentNvn(), 1);
        kind.m_ShadeShader->load(buffer.current());
        nvnPolygonStateSetCullFace(m_Rasterizer.GetNvnPolygonState(), NVN_FACE_FRONT);
        nvnCommandBufferBindPolygonState(buffer.currentNvn(), m_Rasterizer.GetNvnPolygonState());
        buffer.current().SetDepthStencilState(&m_VolumeStates2[1]);
        buffer.current().SetBlendState(&m_DarkenBlendState);
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32, idxAddr,
                                     m_IndexCount, 0, count, 0);

        nvnPolygonStateSetCullFace(m_Rasterizer.GetNvnPolygonState(), NVN_FACE_BACK);
    };

    drawRichPass(m_Kinds[KIND_ELLIPSE]);
    drawRichPass(m_Kinds[KIND_CIRCLE]);
    drawRichPass(m_Kinds[KIND_RICHBOX]);

    nvnCommandBufferBarrier(buffer.currentNvn(), 0x11);
    {
        std::shared_ptr<FrameBuffer> fb = m_Manager->m_FrameBuffer;
        fb->setRenderTargets(buffer);
    }
    m_Manager->setScreenViewport(buffer);
    m_CopyShader->load(buffer.current());
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, m_ShadowTexture->getSlot(),
                                          m_SamplerSlot);
    buffer.current().SetBlendState(&m_ScreenBlend);
    buffer.current().SetDepthStencilState(&m_ScreenDepthStencil);
    buffer.current().SetRasterizerState(&m_ScreenRasterizer);
    buffer.current().SetDepthStencilState(&m_ClearState);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

void StencilShadowObj::_initializeVolumePrimitive() {
    // 0x710036f2d0
    util::InitializeRasterizerState(&m_VolumeRasterizer, [](nn::gfx::RasterizerStateInfo& info) {
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetDepthClipEnabled(true);
    });
    // 0x710036f3b0
    // VS0: front faces in front of the surface count up (z-pass), only where (s & 0x17) < 7.
    util::InitializeDepthStencilState(&m_VolumeStates[0], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(0x17);
        info.SetStencilWriteMask(0x17);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthPassOperation(nn::gfx::StencilOperation_IncrementClamp);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        front.SetStencilRef(7);
    });
    // 0x710036f4ac
    // VS1: back faces in front of the surface count down.
    util::InitializeDepthStencilState(&m_VolumeStates[1], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(7);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetDepthTestEnabled(true);
        info.SetStencilReadMask(7);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilRef(0);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_DecrementClamp);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Less);
    });
    // 0x710036f5a8
    // Built but never bound.
    util::InitializeDepthStencilState(&m_VolumeStates[2], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(0x17);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.SetDepthTestEnabled(true);
        info.SetStencilReadMask(0x17);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetDepthPassOperation(nn::gfx::StencilOperation_IncrementClamp);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        back.SetStencilRef(7);
    });
    // 0x710036f6a0
    // RS0: marks 1 where a front face lies in front of the surface and (s & 0x17) == 0.
    util::InitializeDepthStencilState(&m_VolumeStates2[0], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(7);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetDepthTestEnabled(true);
        info.SetStencilReadMask(0x17);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        front.SetStencilRef(1);
    });
    // 0x710036f798
    // RS1: back faces behind the surface on marked pixels.
    util::InitializeDepthStencilState(&m_VolumeStates2[1], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(7);
        info.SetStencilWriteMask(7);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Less);
        back.SetStencilRef(0);
    });
    // 0x710036f88c
    // Built but never bound.
    util::InitializeDepthStencilState(&m_VolumeStates2[2], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(7);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.SetDepthTestEnabled(true);
        info.SetStencilReadMask(0x17);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        back.SetStencilRef(1);
    });
    // 0x710036f988
    // Clears the counts: stencil test only, no depth test.
    util::InitializeDepthStencilState(&m_ClearState, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(7);
        info.SetStencilWriteMask(7);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
    });
}

// 0x710036ed1c
bool StencilShadowObj::onEvent(s32 event, const void* arg) {
    return event == 0;
}

}  // namespace gfx
