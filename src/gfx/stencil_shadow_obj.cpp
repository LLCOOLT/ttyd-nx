// gfx::StencilShadowObj, the stencil shadows of the map.
//
// Lambda numbers: the constructor's skeleton fills are $_0-$_3 and _initializeVolumePrimitive's
// state lambdas $_6-$_13 ($_4/$_5 are not traced).

#include "gfx/manager.h"
#include "gfx/script_targets.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/state.h"
#include "nn/util/util_MathTypes.h"

namespace gfx {

namespace {

// The skeleton constants of the box casters: a 3x4 matrix and a vector per bone.
struct BoxSkeletonBlock {
    static const s32 BONE_COUNT = 0x400;
    nn::util::FloatColumnMajor4x3 m_Matrices[BONE_COUNT];  // 0x0000
    nn::util::Float4 m_Params[BONE_COUNT];                 // 0xc000
};

// The skeleton constants of the rich shape casters: a matrix and two vectors per bone.
struct RichShapeSkeletonBlock {
    static const s32 BONE_COUNT = 0x200;
    nn::util::FloatColumnMajor4x3 m_Matrices[BONE_COUNT];  // 0x0000
    nn::util::Float4 m_Params[BONE_COUNT];                 // 0x6000
    nn::util::Float4 m_Params2[BONE_COUNT];                // 0x8000
};

// Identity matrices and zero vectors.
template <class Block>
void ResetBlock(Block* block) {
    for (s32 i = 0; i < Block::BONE_COUNT; i++) {
        nn::util::MatrixStore(&block->m_Matrices[i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        nn::util::VectorStore(&block->m_Params[i], nn::util::Vector4f::ConstantZero);
    }
}

}  // namespace

// 0x710036a85c
// Incomplete: the shaders, the volume primitive's buffers and the other states are not written;
// the skeleton buffers and the volume states are.
StencilShadowObj::StencilShadowObj(Manager& manager) : RenderObj(manager) {
    // TODO: the members before 0x7b0, the shaders and the rasterizer at 0xdf8.
    m_SkeletonBuffers[0].m_Buffer.initialize(m_Manager->m_BufferMemory, sizeof(BoxSkeletonBlock));
    // 0x710036edd8
    m_SkeletonBuffers[0].m_Buffer.fill<BoxSkeletonBlock>([](BoxSkeletonBlock* block) { ResetBlock(block); });
    m_SkeletonBuffers[1].m_Buffer.initialize(m_Manager->m_BufferMemory, sizeof(RichShapeSkeletonBlock));
    // 0x710036ef0c
    m_SkeletonBuffers[1].m_Buffer.fill<RichShapeSkeletonBlock>([](RichShapeSkeletonBlock* block) {
        for (s32 i = 0; i < RichShapeSkeletonBlock::BONE_COUNT; i++) {
            nn::util::MatrixStore(&block->m_Matrices[i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
            nn::util::VectorStore(&block->m_Params[i], nn::util::Vector4f::ConstantZero);
            nn::util::VectorStore(&block->m_Params2[i], nn::util::Vector4f::ConstantZero);
        }
    });
    m_SkeletonBuffers[2].m_Buffer.initialize(m_Manager->m_BufferMemory, sizeof(RichShapeSkeletonBlock));
    // 0x710036f050
    m_SkeletonBuffers[2].m_Buffer.fill<RichShapeSkeletonBlock>([](RichShapeSkeletonBlock* block) {
        for (s32 i = 0; i < RichShapeSkeletonBlock::BONE_COUNT; i++) {
            nn::util::MatrixStore(&block->m_Matrices[i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
            nn::util::VectorStore(&block->m_Params[i], nn::util::Vector4f::ConstantZero);
            nn::util::VectorStore(&block->m_Params2[i], nn::util::Vector4f::ConstantZero);
        }
    });
    _initializeVolumePrimitive();
    // TODO: the rest (0x710036f190, the $_3 fill, resets a rich shape skeleton built later).
}

// 0x710036f190
// The constructor's fourth skeleton fill, used by the part not written yet.
static void ResetRichShapeSkeleton(UniformBuffer& buffer) {
    buffer.fill<RichShapeSkeletonBlock>([](RichShapeSkeletonBlock* block) {
        for (s32 i = 0; i < RichShapeSkeletonBlock::BONE_COUNT; i++) {
            nn::util::MatrixStore(&block->m_Matrices[i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
            nn::util::VectorStore(&block->m_Params[i], nn::util::Vector4f::ConstantZero);
            nn::util::VectorStore(&block->m_Params2[i], nn::util::Vector4f::ConstantZero);
        }
    });
}

void StencilShadowObj::_initializeVolumePrimitive() {
    // 0x710036f2d0
    util::InitializeRasterizerState(&m_VolumeRasterizer, [](nn::gfx::RasterizerStateInfo& info) {
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetDepthClipEnabled(true);
    });
    // 0x710036f3b0
    // Front faces count up where the depth test passes.
    util::InitializeDepthStencilState(&m_VolumeStates[0], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(false);
        info.SetStencilReadMask(0x17);
        info.SetStencilWriteMask(0x17);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthPassOperation(nn::gfx::StencilOperation_IncrementClamp);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        front.SetStencilRef(7);
    });
    // 0x710036f4ac
    // Back faces count down.
    util::InitializeDepthStencilState(&m_VolumeStates[1], [](nn::gfx::DepthStencilStateInfo& info) {
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilRef(0);
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(false);
        info.SetStencilReadMask(7);
        info.SetStencilWriteMask(7);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_DecrementClamp);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Less);
    });
    // 0x710036f5a8
    util::InitializeDepthStencilState(&m_VolumeStates[2], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilReadMask(0x17);
        info.SetStencilWriteMask(0x17);
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(true);
        info.SetStencilTestEnabled(true);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilRef(7);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_IncrementClamp);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
    });
    // 0x710036f6a0
    util::InitializeDepthStencilState(&m_VolumeStates2[0], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilReadMask(0x17);
        info.SetStencilWriteMask(7);
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(false);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetStencilRef(1);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
    });
    // 0x710036f798
    util::InitializeDepthStencilState(&m_VolumeStates2[1], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
        info.SetStencilReadMask(7);
        info.SetStencilWriteMask(7);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Less);
        back.SetStencilRef(0);
    });
    // 0x710036f88c
    util::InitializeDepthStencilState(&m_VolumeStates2[2], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(true);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(0x17);
        info.SetStencilWriteMask(7);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        back.SetStencilRef(1);
    });
    // 0x710036f988
    // Clears the counts.
    util::InitializeDepthStencilState(&m_ClearState, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Greater);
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
    for (SkeletonBuffer& skeleton : m_SkeletonBuffers) {
        skeleton.m_Buffer.finalize();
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
// TODO: not written (3788 bytes): draws the volumes with m_VolumeRasterizer and the volume
// states into the stencil, then darkens the marked pixels by m_Darkness and clears them with
// m_ClearState.
void StencilShadowObj::draw(CommandBuffer& buffer) {}

// 0x710036ed1c
bool StencilShadowObj::onEvent(s32 event, const void* arg) {
    return event == 0;
}

}  // namespace gfx
