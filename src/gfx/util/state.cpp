// gfx::util's helpers that build nn::gfx state objects: a default description, adjusted by the caller's
// function, then the state.

#include "gfx/util/state.h"

#include <cstring>

namespace gfx {
namespace util {

/**
 * Builds `state` (one target description per render target, allocated from the manager's heap) for blend mode
 * `mode`, then lets `setup` change each target.
 */
void InitializeBlendState(nn::gfx::BlendState* state, s32 mode, s32 targetCount, u8 channelMask,
                          bool independentBlend,
                          const std::function<void(nn::gfx::BlendTargetStateInfo&, int)>& setup) {
    using namespace nn::gfx;
    BlendStateInfo info = {};
    info.SetDefault();
    BlendTargetStateInfo* targets = new BlendTargetStateInfo[targetCount];
    if (targetCount != 0) {
        std::memset(targets, 0, sizeof(BlendTargetStateInfo) * targetCount);
    }
    if (mode == 6 || mode == 9 || independentBlend) {
        info.SetIndependentBlendEnabled(true);
    }
    for (s32 i = 0; i < targetCount; i++) {
        BlendTargetStateInfo& target = targets[i];
        target.SetDefault();
        target.SetChannelMask(channelMask);
        switch (mode) {
        case 1:  // alpha blending
            target.SetBlendEnabled(true);
            target.SetColorBlendFunction(BlendFunction_Add);
            target.SetSourceColorBlendFactor(BlendFactor_SourceAlpha);
            target.SetDestinationColorBlendFactor(BlendFactor_OneMinusSourceAlpha);
            target.SetAlphaBlendFunction(BlendFunction_Add);
            target.SetSourceAlphaBlendFactor(BlendFactor_One);
            target.SetDestinationAlphaBlendFactor(BlendFactor_Zero);
            break;
        case 2:  // additive
            target.SetBlendEnabled(true);
            target.SetColorBlendFunction(BlendFunction_Add);
            target.SetSourceColorBlendFactor(BlendFactor_SourceAlpha);
            target.SetDestinationColorBlendFactor(BlendFactor_One);
            target.SetAlphaBlendFunction(BlendFunction_Add);
            target.SetSourceAlphaBlendFactor(BlendFactor_One);
            target.SetDestinationAlphaBlendFactor(BlendFactor_Zero);
            break;
        case 3:  // multiplicative
            target.SetBlendEnabled(true);
            target.SetColorBlendFunction(BlendFunction_Add);
            target.SetSourceColorBlendFactor(BlendFactor_Zero);
            target.SetDestinationColorBlendFactor(BlendFactor_SourceColor);
            target.SetAlphaBlendFunction(BlendFunction_Add);
            target.SetSourceAlphaBlendFactor(BlendFactor_One);
            target.SetDestinationAlphaBlendFactor(BlendFactor_Zero);
            break;
        case 4:  // the constant colour, opaque black
            info.SetBlendConstant(0.0f, 0.0f, 0.0f, 1.0f);
            target.SetBlendEnabled(true);
            target.SetSourceColorBlendFactor(BlendFactor_ConstantColor);
            break;
        case 5:  // every bit set
            info.SetLogicOperationEnabled(true);
            info.SetLogicOperation(BlendStateInfo::LogicOperation_Set);
            break;
        case 6:  // alpha blending of targets 0 and 2
            if (i == 0) {
                target.SetBlendEnabled(true);
                target.SetColorBlendFunction(BlendFunction_Add);
                target.SetSourceColorBlendFactor(BlendFactor_SourceAlpha);
                target.SetDestinationColorBlendFactor(BlendFactor_OneMinusSourceAlpha);
                target.SetAlphaBlendFunction(BlendFunction_Add);
                target.SetSourceAlphaBlendFactor(BlendFactor_One);
                target.SetDestinationAlphaBlendFactor(BlendFactor_OneMinusSourceAlpha);
            } else if (i == 2) {
                target.SetBlendEnabled(true);
                target.SetColorBlendFunction(BlendFunction_Add);
                target.SetSourceColorBlendFactor(BlendFactor_SourceAlpha);
                target.SetDestinationColorBlendFactor(BlendFactor_OneMinusSourceAlpha);
                target.SetAlphaBlendFunction(BlendFunction_Add);
                target.SetSourceAlphaBlendFactor(BlendFactor_Zero);
                target.SetDestinationAlphaBlendFactor(BlendFactor_Zero);
            }
            break;
        case 7:  // alpha blending of target 0
            if (i == 0) {
                target.SetBlendEnabled(true);
                target.SetSourceColorBlendFactor(BlendFactor_SourceAlpha);
                target.SetDestinationColorBlendFactor(BlendFactor_OneMinusSourceAlpha);
                target.SetColorBlendFunction(BlendFunction_Add);
                target.SetSourceAlphaBlendFactor(BlendFactor_One);
                target.SetDestinationAlphaBlendFactor(BlendFactor_OneMinusSourceAlpha);
                target.SetAlphaBlendFunction(BlendFunction_Add);
            }
            break;
        case 8:  // target 0 kept, the smaller alpha
            if (i == 0) {
                target.SetBlendEnabled(true);
                target.SetSourceColorBlendFactor(BlendFactor_Zero);
                target.SetDestinationColorBlendFactor(BlendFactor_One);
                target.SetColorBlendFunction(BlendFunction_Add);
                target.SetSourceAlphaBlendFactor(BlendFactor_One);
                target.SetDestinationAlphaBlendFactor(BlendFactor_One);
                target.SetAlphaBlendFunction(BlendFunction_Min);
            }
            break;
        case 9:  // the smaller alpha in target 0, the larger colour in target 2
            if (i == 0) {
                target.SetBlendEnabled(true);
                target.SetColorBlendFunction(BlendFunction_Add);
                target.SetSourceColorBlendFactor(BlendFactor_Zero);
                target.SetDestinationColorBlendFactor(BlendFactor_One);
                target.SetSourceAlphaBlendFactor(BlendFactor_One);
                target.SetDestinationAlphaBlendFactor(BlendFactor_One);
                target.SetAlphaBlendFunction(BlendFunction_Min);
            } else if (i == 2) {
                target.SetSourceColorBlendFactor(BlendFactor_Zero);
                target.SetDestinationColorBlendFactor(BlendFactor_Zero);
                target.SetColorBlendFunction(BlendFunction_Max);
                target.SetAlphaBlendFunction(BlendFunction_Add);
                target.SetBlendEnabled(true);
                target.SetSourceAlphaBlendFactor(BlendFactor_Zero);
                target.SetDestinationAlphaBlendFactor(BlendFactor_One);
            }
            break;
        case 10:  // the smaller of both
            target.SetSourceColorBlendFactor(BlendFactor_One);
            target.SetDestinationColorBlendFactor(BlendFactor_One);
            target.SetColorBlendFunction(BlendFunction_Min);
            target.SetBlendEnabled(true);
            target.SetAlphaBlendFunction(BlendFunction_Min);
            target.SetSourceAlphaBlendFactor(BlendFactor_One);
            target.SetDestinationAlphaBlendFactor(BlendFactor_One);
            break;
        case 11:  // the larger colour
            target.SetBlendEnabled(true);
            target.SetSourceColorBlendFactor(BlendFactor_One);
            target.SetDestinationColorBlendFactor(BlendFactor_One);
            target.SetColorBlendFunction(BlendFunction_Max);
            break;
        case 12:  // the sum
            target.SetBlendEnabled(true);
            target.SetColorBlendFunction(BlendFunction_Add);
            target.SetSourceColorBlendFactor(BlendFactor_One);
            target.SetDestinationColorBlendFactor(BlendFactor_One);
            target.SetAlphaBlendFunction(BlendFunction_Add);
            target.SetSourceAlphaBlendFactor(BlendFactor_One);
            target.SetDestinationAlphaBlendFactor(BlendFactor_One);
            break;
        case 13:  // the source by its alpha, times the target
            target.SetBlendEnabled(true);
            target.SetColorBlendFunction(BlendFunction_Add);
            target.SetSourceColorBlendFactor(BlendFactor_SourceAlpha);
            target.SetDestinationColorBlendFactor(BlendFactor_SourceColor);
            target.SetAlphaBlendFunction(BlendFunction_Add);
            target.SetSourceAlphaBlendFactor(BlendFactor_One);
            target.SetDestinationAlphaBlendFactor(BlendFactor_One);
            break;
        case 14:  // alpha blending of the colour channels only
            target.SetBlendEnabled(true);
            target.SetColorBlendFunction(BlendFunction_Add);
            target.SetSourceColorBlendFactor(BlendFactor_SourceAlpha);
            target.SetDestinationColorBlendFactor(BlendFactor_OneMinusSourceAlpha);
            target.SetSourceAlphaBlendFactor(BlendFactor_Zero);
            target.SetDestinationAlphaBlendFactor(BlendFactor_One);
            target.SetAlphaBlendFunction(BlendFunction_Add);
            target.SetChannelMask(ChannelMask_Red | ChannelMask_Green | ChannelMask_Blue);
            break;
        default:
            break;
        }
        if (setup) {
            setup(target, i);
        }
    }
    info.SetBlendTargetStateInfoArray(targets, targetCount);
    size_t size = BlendState::GetRequiredMemorySize(info);
    state->SetMemory(mem::g_Manager->Alloc(size, 8, Manager::HEAP), size);
    state->Initialize(&g_Manager->m_Device, info);
    delete[] targets;
}

/** Adds an attribute after the others. */
void VertexLayout::addAttribute(s32 location, nn::gfx::AttributeFormat format) {
    m_Attributes.push_back(Attribute{location, format});
}

/** Builds the vertex state from the attributes, one buffer of `stride` bytes. */
void VertexLayout::initialize(size_t stride) {
    nn::gfx::Device* device = &g_Manager->m_Device;
    nn::gfx::VertexStateInfo info = {};
    info.SetDefault();
    size_t count = m_Attributes.size();
    nn::gfx::VertexAttributeStateInfo* attributes = new nn::gfx::VertexAttributeStateInfo[count];
    // Each element is cleared as the SDK's constructor does (array new: skipped for no element).
    if (count != 0) {
        nn::gfx::VertexAttributeStateInfo* p = attributes;
        do {
            *p = {};
        } while (++p != attributes + count);
    }
    size_t i = 0;
    ptrdiff_t offset = 0;
    for (; i < m_Attributes.size(); i++) {
        nn::gfx::VertexAttributeStateInfo& attribute = attributes[i];
        attribute.SetDefault();
        attribute.SetBufferIndex(0);
        attribute.SetFormat(m_Attributes[i].m_Format);
        attribute.SetOffset(offset);
        attribute.SetShaderSlot(m_Attributes[i].m_Location);
        ptrdiff_t size = 0;
        nn::gfx::AttributeFormat format = m_Attributes[i].m_Format;
        if (format == nn::gfx::AttributeFormat_32_32_Float) {
            size = 8;
        } else if (format == nn::gfx::AttributeFormat_32_32_32_Float) {
            size = 12;
        } else if (format == nn::gfx::AttributeFormat_32_32_32_32_Float) {
            size = 16;
        }
        offset += size;
    }
    nn::gfx::VertexBufferStateInfo buffer = {};
    buffer.SetDefault();
    buffer.SetStride(stride);
    info.SetVertexAttributeStateInfoArray(attributes, static_cast<int>(m_Attributes.size()));
    info.SetVertexBufferStateInfoArray(&buffer, 1);
    size_t size = nn::gfx::VertexState::GetRequiredMemorySize(info);
    void* memory = mem::g_Manager->Alloc(size, 8, Manager::HEAP);
    m_State.SetMemory(memory, size);
    m_State.Initialize(device, info, nullptr);
    delete[] attributes;
}

/** Finalizes a blend state and frees the memory of its target descriptions. */
void FinalizeBlendState(nn::gfx::BlendState* state) {
    void* memory = state->GetMemory();
    state->Finalize(&g_Manager->m_Device);
    if (memory != nullptr) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(memory);
    }
}

}  // namespace util
}  // namespace gfx
