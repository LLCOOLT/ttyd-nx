// gfx::StencilShadowObj, the stencil shadows of the map.
//
// Lambda numbers: the constructor's skeleton fills are $_0-$_3 and _initializeVolumePrimitive's
// state lambdas $_6-$_13 ($_4/$_5 are not traced).

#include "gfx/camera.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/script_targets.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/state.h"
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

void StencilShadowObj::_initializeVolumePrimitive() {
    // 0x710036f2d0
    util::InitializeRasterizerState(&m_VolumeRasterizer, [](nn::gfx::RasterizerStateInfo& info) {
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetDepthClipEnabled(true);
    });
    // 0x710036f3b0
    // VS0: front faces in front of the surface count up (z-pass), only where (s & 0x17) < 7.
    util::InitializeDepthStencilState(&m_VolumeStates[0], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetStencilReadMask(0x17);
        info.SetStencilWriteMask(0x17);
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthPassOperation(nn::gfx::StencilOperation_IncrementClamp);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        front.SetStencilRef(7);
    });
    // 0x710036f4ac
    // VS1: back faces in front of the surface count down.
    util::InitializeDepthStencilState(&m_VolumeStates[1], [](nn::gfx::DepthStencilStateInfo& info) {
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilRef(0);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetStencilReadMask(7);
        info.SetStencilWriteMask(7);
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_DecrementClamp);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Less);
    });
    // 0x710036f5a8
    // Built but never bound.
    util::InitializeDepthStencilState(&m_VolumeStates[2], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.SetStencilReadMask(0x17);
        info.SetStencilWriteMask(0x17);
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilRef(7);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_IncrementClamp);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
    });
    // 0x710036f6a0
    // RS0: marks 1 where a front face lies in front of the surface and (s & 0x17) == 0.
    util::InitializeDepthStencilState(&m_VolumeStates2[0], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetStencilReadMask(0x17);
        info.SetStencilWriteMask(7);
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetStencilRef(1);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
    });
    // 0x710036f798
    // RS1: back faces behind the surface on marked pixels.
    util::InitializeDepthStencilState(&m_VolumeStates2[1], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        info.SetDepthTestEnabled(true);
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
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.SetStencilReadMask(0x17);
        info.SetStencilWriteMask(7);
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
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

// 0x710036ca14
// TODO: not written (5180 bytes): gathers the casters of the scene in use and writes their
// bones into the skeleton buffers.
void StencilShadowObj::calc() {}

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

// 0x710036ed1c
bool StencilShadowObj::onEvent(s32 event, const void* arg) {
    return event == 0;
}

}  // namespace gfx
