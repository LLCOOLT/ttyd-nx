// gfx::DarknessFilter.
//
// Lambda numbers: main numbers the element filters of _writeStencilMask and _drawDarknessModel
// $_0-$_2, then three lambdas that left no code ($_3-$_5: here the constant buffers' fills and
// a spare one, FAKE), and the constructor's state lambdas $_6-$_14, so the constructor comes last here.

#include "gfx/darkness_filter.h"

#include <cstring>

#include "gfx/darkness_event_component.h"
#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "fs/file.h"
#include "fs/manager.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(DarknessFilter, m_Shaders) == 0x808, "");
static_assert(offsetof(DarknessFilter, m_ParamBuffer) == 0x938, "");
static_assert(offsetof(DarknessFilter, m_Scene) == 0xb78, "");
static_assert(offsetof(DarknessFilter, m_Blend) == 0xbd0, "");
static_assert(offsetof(DarknessFilter, m_Applied) == 0xc00, "");
static_assert(offsetof(DarknessFilter, m_LoadedFile) == 0xe48, "");

namespace {

// Lets `setup` write both buffers of `buffer`.
void FillBuffers(UniformBuffer& buffer, const std::function<void(void*, size_t)>& setup) {
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        setup(buffer.m_Buffers[buffer.m_Current].Map(), buffer.m_Size);
        buffer.m_Buffers[buffer.m_Current].Unmap();
        buffer.m_Current ^= 1;
    }
}

// The draw element's shape mask type, if it has one.
const DarknessEventComponent::MaskType* GetMaskType(const element::Element* e) {
    return e->m_Owner.get<DarknessEventComponent::MaskType>();
}

}  // namespace

bool DarknessFilter::destroy() {
    LoadedFile* loaded = m_LoadedFile.get();
    if (loaded->m_File != nullptr) {
        loaded->m_File->m_Manager->release(loaded->m_File);
        loaded->m_File = nullptr;
    }
    m_Manager->delayDelete(this);
    return false;
}

// Incomplete: only the pickups and the draws of the picked elements are written; the states set
// around them are not decompiled yet (the function is inlined into draw, which stays U).
void DarknessFilter::_writeStencilMask(CommandBuffer& buffer) {
    element::Manager* elements = m_Scene->m_ElementManager;
    s32 count = elements->pickup(
        [](const element::Element* e) {
            const DarknessEventComponent::MaskType* type = GetMaskType(e);
            return type != nullptr && *type == DarknessEventComponent::MASK_TYPE_FORCE_FAR;
        },
        0);
    if (count >= 1) {
        m_Scene->m_ElementManager->drawPicked(buffer, 5, 1);
    }
    if (m_Applied.m_MasksNearReceivers) {
        count = m_Scene->m_ElementManager->pickup(
            [](const element::Element* e) {
                const DarknessEventComponent::MaskType* type = GetMaskType(e);
                return type != nullptr && *type == DarknessEventComponent::MASK_TYPE_NEAR_FILTER_RECEIVER;
            },
            0);
        if (count >= 1) {
            m_Scene->m_ElementManager->drawPicked(buffer, 5, 1);
        }
    }
}

// Incomplete: only the pickup and the draw of the picked elements are written (inlined into draw,
// which stays U).
void DarknessFilter::_drawDarknessModel(CommandBuffer& buffer) {
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_ShaderType == 0x2c; }, 0);
    if (count >= 1) {
        m_Scene->m_ElementManager->drawPicked(buffer, 5, 0x25);
    }
}

// Incomplete: only the mask passes are written; the darkness passes are not decompiled yet, so
// the function stays U.
void DarknessFilter::draw(CommandBuffer& buffer) {
    _writeStencilMask(buffer);
    _drawDarknessModel(buffer);
}

// Incomplete: the parameters, the shaders and the darkness models are not written yet, only the
// constant buffers, samplers and states, so the function stays U.
DarknessFilter::DarknessFilter(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    // FAKE: main numbers one more lambda before the samplers' and none of its code is left; this
    // one, called in place, takes its number ($_3).
    [] {}();
    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_ParamBuffer.initialize(memory, 0x260);
    FillBuffers(m_ParamBuffer, [](void* data, size_t size) { std::memset(data, 0, size); });
    m_ModelBuffer.initialize(memory, 0x124);
    FillBuffers(m_ModelBuffer, [](void* data, size_t size) { std::memset(data, 0, size); });
    m_Finalizer += &m_ModelBuffer;

    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); });
    m_ClampSampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
        info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
        info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
    });

    util::InitializeDepthStencilState(&m_DepthTest, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
    });
    util::InitializeDepthStencilState(&m_NoDepth, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
    });
    util::InitializeDepthStencilState(
        &m_ForceFarMask,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_ForceFarClear,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_ForceFarTest,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(3);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            back.SetStencilRef(3);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_NearReceiverMask,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(2);
            info.SetStencilWriteMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(2);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            back.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_NearReceiverClear,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilReadMask(2);
            info.SetStencilWriteMask(2);
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(2);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_Blend, 10, 1, 0xf, false);
    m_LdrBuffer = m_Manager->findColorBuffer("full_r8g8b8a8");
    m_R10G10B10A2Buffer = m_Manager->findColorBuffer("full_r10g10b10a2");
    m_IsVisible = false;
}

}  // namespace gfx
