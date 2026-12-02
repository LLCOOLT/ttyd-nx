// gfx::util's state helpers.

#include "gfx/util/state.h"

#include <cstring>

namespace gfx {
namespace util {

// 0x71002510a0
void InitializeBlendState(nn::gfx::BlendState* state, s32 mode, s32 targetCount, u8 channelMask,
                          bool independentBlend,
                          const std::function<void(nn::gfx::BlendTargetStateInfo&, int)>& setup) {
    using namespace nn::gfx;
    BlendStateInfo info;
    info.SetDefault();
    BlendTargetStateInfo* targets = static_cast<BlendTargetStateInfo*>(
        mem::g_Manager->Alloc(sizeof(BlendTargetStateInfo) * targetCount, 0x10, 0));
    std::memset(targets, 0, sizeof(BlendTargetStateInfo) * targetCount);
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
            if (i == 2) {
                target.SetBlendEnabled(true);
                target.SetColorBlendFunction(BlendFunction_Add);
                target.SetSourceColorBlendFactor(BlendFactor_SourceAlpha);
                target.SetDestinationColorBlendFactor(BlendFactor_OneMinusSourceAlpha);
                target.SetAlphaBlendFunction(BlendFunction_Add);
                target.SetSourceAlphaBlendFactor(BlendFactor_Zero);
                target.SetDestinationAlphaBlendFactor(BlendFactor_Zero);
            } else if (i == 0) {
                target.SetBlendEnabled(true);
                target.SetColorBlendFunction(BlendFunction_Add);
                target.SetSourceColorBlendFactor(BlendFactor_SourceAlpha);
                target.SetDestinationColorBlendFactor(BlendFactor_OneMinusSourceAlpha);
                target.SetAlphaBlendFunction(BlendFunction_Add);
                target.SetSourceAlphaBlendFactor(BlendFactor_One);
                target.SetDestinationAlphaBlendFactor(BlendFactor_OneMinusSourceAlpha);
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
            if (i == 2) {
                target.SetBlendEnabled(true);
                target.SetSourceColorBlendFactor(BlendFactor_Zero);
                target.SetDestinationColorBlendFactor(BlendFactor_Zero);
                target.SetColorBlendFunction(BlendFunction_Max);
                target.SetAlphaBlendFunction(BlendFunction_Add);
                target.SetSourceAlphaBlendFactor(BlendFactor_Zero);
                target.SetDestinationAlphaBlendFactor(BlendFactor_One);
            } else if (i == 0) {
                target.SetBlendEnabled(true);
                target.SetColorBlendFunction(BlendFunction_Add);
                target.SetSourceColorBlendFactor(BlendFactor_Zero);
                target.SetDestinationColorBlendFactor(BlendFactor_One);
                target.SetSourceAlphaBlendFactor(BlendFactor_One);
                target.SetDestinationAlphaBlendFactor(BlendFactor_One);
                target.SetAlphaBlendFunction(BlendFunction_Min);
            }
            break;
        case 10:  // the smaller of both
            target.SetBlendEnabled(true);
            target.SetSourceColorBlendFactor(BlendFactor_One);
            target.SetDestinationColorBlendFactor(BlendFactor_One);
            target.SetColorBlendFunction(BlendFunction_Min);
            target.SetSourceAlphaBlendFactor(BlendFactor_One);
            target.SetDestinationAlphaBlendFactor(BlendFactor_One);
            target.SetAlphaBlendFunction(BlendFunction_Min);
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
    if (targets != nullptr) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(targets);
    }
}

// 0x7100251714
void VertexLayout::addAttribute(s32 location, nn::gfx::AttributeFormat format) {
    m_Attributes.push_back(Attribute{location, format});
}

// 0x710025185c
void VertexLayout::initialize(s32 stride) {
    nn::gfx::VertexStateInfo info;
    info.SetDefault();
    std::vector<nn::gfx::VertexAttributeStateInfo> attributes(m_Attributes.size());
    s32 offset = 0;
    for (size_t i = 0; i < m_Attributes.size(); i++) {
        nn::gfx::VertexAttributeStateInfo& attribute = attributes[i];
        attribute.SetDefault();
        attribute.SetBufferIndex(0);
        attribute.SetOffset(offset);
        attribute.SetFormat(m_Attributes[i].m_Format);
        attribute.SetShaderSlot(m_Attributes[i].m_Location);
        s32 size = 0;
        switch (m_Attributes[i].m_Format) {
        case nn::gfx::AttributeFormat_32_32_Float:
            size = 8;
            break;
        case nn::gfx::AttributeFormat_32_32_32_32_Float:
            size = 16;
            break;
        case nn::gfx::AttributeFormat_32_32_32_Float:
            size = 12;
            break;
        default:
            break;
        }
        offset += size;
    }
    nn::gfx::VertexBufferStateInfo buffer;
    buffer.SetDefault();
    buffer.SetStride(stride);
    info.SetVertexAttributeStateInfoArray(attributes.data(), static_cast<int>(m_Attributes.size()));
    info.SetVertexBufferStateInfoArray(&buffer, 1);
    size_t size = nn::gfx::VertexState::GetRequiredMemorySize(info);
    m_State.SetMemory(mem::g_Manager->Alloc(size, 8, Manager::HEAP), size);
    m_State.Initialize(&g_Manager->m_Device, info, nullptr);
}

void FinalizeBlendState(nn::gfx::BlendState* state) {
    void* memory = state->GetMemory();
    state->Finalize(&g_Manager->m_Device);
    if (memory != nullptr) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(memory);
    }
}

}  // namespace util
}  // namespace gfx
