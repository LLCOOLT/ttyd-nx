// gfx::element::Manager and gfx::element::List.

#include <algorithm>

#include "gfx/command_buffer.h"
#include "gfx/element.h"

namespace gfx {
namespace element {

// Marks the commands that draw `element` with its name.
static inline void InsertDebugMarker(CommandBuffer& buffer, const Element* element) {
    nvnCommandBufferInsertDebugMarker(buffer.current().GetNvnCommandBuffer(),
                                      element->m_Name ? element->m_Name : "(unknown)");
}

void List::add(const Element* element) {
    m_Elements.emplace_back(element);
}

s32 List::draw(CommandBuffer& buffer, s32 variant, s32 stateMask, u64 shaderType) const {
    s32 count = 0;
    const Element* previous = nullptr;
    auto it = m_Elements.begin();
    auto end = m_Elements.end();
    if (it == end) {
        return 0;
    }
    const Manager* manager = m_Manager;
    for (; it != end; ++it) {
        if (m_DrawStep == 1 && !(*it)->m_IsSorted) {
            continue;
        }
        InsertDebugMarker(buffer, *it);
        m_Manager->applyStates(buffer, *it, previous, stateMask, m_DrawStep, variant < 0 ? 0 : variant);
        previous = *it;
        previous->m_Draw(buffer, static_cast<ModelShaderType>(shaderType));
        if (manager->m_DrawHook) {
            manager->m_DrawHook(buffer, *it, static_cast<SubRenderPass>(m_DrawStep));
        }
        count++;
    }
    return count;
}

s32 Manager::pickup(const Filter& filter, s32 mode) {
    m_DrawsAll = false;
    m_Picked.clear();
    s32 count = 0;
    for (s32 i = 0; i < m_ElementCount; i++) {
        const Element* element = &m_Elements[i];
        if (filter(element)) {
            m_Picked.emplace_back(element);
            count++;
        }
    }
    if (mode & 1) {
        std::sort(m_Picked.begin(), m_Picked.end(),
                  [](const Element* a, const Element* b) { return a->m_Depth > b->m_Depth; });
    }
    return count;
}

s32 Manager::pickup(const Filter& filter, const Compare& compare) {
    m_DrawsAll = false;
    m_Picked.clear();
    s32 count = 0;
    for (s32 i = 0; i < m_ElementCount; i++) {
        const Element* element = &m_Elements[i];
        if (filter(element)) {
            m_Picked.emplace_back(element);
            count++;
        }
    }
    std::sort(m_Picked.begin(), m_Picked.end(),
              [&compare](const Element* const& a, const Element* const& b) { return compare(a, b); });
    return count;
}

s32 Manager::pickupAll(const Compare& compare) {
    m_DrawsAll = false;
    m_Picked.clear();
    s32 count = 0;
    for (s32 i = 0; i < m_ElementCount; i++) {
        m_Picked.emplace_back(&m_Elements[i]);
        count++;
    }
    std::sort(m_Picked.begin(), m_Picked.end(),
              [&compare](const Element* const& a, const Element* const& b) { return compare(a, b); });
    return count;
}

s32 Manager::pickup(List* list, const Filter& filter, const Compare& compare) const {
    list->m_Elements.clear();
    list->m_Manager = this;
    list->m_DrawStep = m_DrawStep;
    list->m_IsDrawn = false;
    for (s32 i = 0; i < m_ElementCount; i++) {
        const Element* element = &m_Elements[i];
        if (filter(element)) {
            list->add(element);
        }
    }
    std::sort(list->m_Elements.begin(), list->m_Elements.end(),
              [&compare](const Element* const& a, const Element* const& b) { return compare(a, b); });
    return list->m_Elements.size();
}

s32 Manager::drawPicked(CommandBuffer& buffer, s32 stateMask, u64 shaderType) {
    const Element* previous = nullptr;
    s32 count = 0;
    if (m_DrawsAll) {
        for (s32 i = 0; i < m_ElementCount; i++) {
            const Element* element = &m_Elements[i];
            if (m_DrawStep == 1 && !element->m_IsSorted) {
                continue;
            }
            NVNcommandBuffer* nvn = buffer.current().GetNvnCommandBuffer();
            nvnCommandBufferInsertDebugMarker(nvn, element->m_Name ? element->m_Name : "(unknown)");
            applyStates(buffer, element, previous, stateMask, m_DrawStep, 0);
            element->m_Draw(buffer, static_cast<ModelShaderType>(shaderType));
            count++;
            previous = element;
        }
    } else {
        for (auto it = m_Picked.begin(), end = m_Picked.end(); it != end; ++it) {
            if (m_DrawStep == 1 && !(*it)->m_IsSorted) {
                continue;
            }
            InsertDebugMarker(buffer, *it);
            applyStates(buffer, *it, previous, stateMask, m_DrawStep, 0);
            previous = *it;
            previous->m_Draw(buffer, static_cast<ModelShaderType>(shaderType));
            if (m_DrawHook) {
                m_DrawHook(buffer, *it, static_cast<SubRenderPass>(m_DrawStep));
            }
            count++;
        }
    }
    return count;
}

void Manager::add(DrawFunc&& draw, const ElementArg& arg) {
    if (m_ElementCount >= m_Capacity) {
        return;
    }
    Element* element = &m_Elements[m_ElementCount];
    element->m_Name = arg.m_Name;
    element->m_CollectType = arg.m_CollectType;
    element->m_BlendType = arg.m_SubType;
    element->m_Group = arg.m_Group;
    element->m_Draw.swap(draw);
    element->m_Pass = arg.m_Pass;
    element->m_RenderFlags = arg.m_Priority;
    element->m_ShaderType = arg.m_ShaderType;
    element->m_Flags = arg.m_Flags;
    element->m_IsSorted = arg.m_IsSorted;
    element->m_Owner.m_Object = arg.m_Owner.m_Object;
    element->m_Owner.m_Type = arg.m_Owner.m_Type;
    element->m_SortOrder = arg.m_SortIndex;
    element->m_Priority = arg.m_SortOffset;
    m_ElementCount++;
    const math::Vec3* position = arg.m_Position;
    f32 depth;
    if (position == nullptr) {
        depth = arg.m_Depth;
    } else {
        switch (m_ViewMode) {
        case 0:
            depth = m_ViewProjMtx.m[0][2] * position->get_x() + m_ViewProjMtx.m[1][2] * position->get_y() +
                    m_ViewProjMtx.m[2][2] * position->get_z();
            depth = m_ViewProjMtx.m[3][2] + depth;
            break;
        case 1: {
            float32x4_t point = nn::util::neon::VectorClearW(position->_v);
            depth = nn::util::neon::VectorLengthSquared(vsubq_f32(m_Eye._v, point));
            break;
        }
        case 2:
            depth = position->get_z();
            break;
        default:
            return;
        }
    }
    element->m_Depth = depth;
}

}  // namespace element
}  // namespace gfx

namespace gfx {
namespace element {

// Sets the depth and stencil tests of `state` for `element` drawn in `drawStep` (0x7100243c68).
void SetupDepthStencilState(s32 drawStep, nn::gfx::DepthStencilState* state, const Element* element, bool depthTest) {
    bool depthWrite;
    if (element->m_BlendType == 6) {
        depthWrite = false;
    } else if (element->m_CollectType == 1 || element->m_CollectType == 0x100) {
        depthWrite = true;
    } else {
        depthWrite = static_cast<u32>(element->m_BlendType - 2) > 2;
    }
    nvnDepthStencilStateSetDepthWriteEnable(state->GetNvnDepthStencilState(), depthWrite);
    nvnDepthStencilStateSetDepthTestEnable(state->GetNvnDepthStencilState(), depthTest);
    state->ToData()->nvnStencilMask = 0xff;
    if (drawStep == 2 && element->m_IsSorted) {
        nvnDepthStencilStateSetDepthFunc(state->GetNvnDepthStencilState(), NVN_DEPTH_FUNC_EQUAL);
        nvnDepthStencilStateSetDepthWriteEnable(state->GetNvnDepthStencilState(), false);
    } else {
        nvnDepthStencilStateSetDepthFunc(state->GetNvnDepthStencilState(), NVN_DEPTH_FUNC_LESS);
    }
    s32 stencil = element->m_RenderFlags;
    if (stencil != 0 && stencil != 7 && stencil != 0xfe && stencil != 0xff) {
        nvnDepthStencilStateSetStencilTestEnable(state->GetNvnDepthStencilState(), true);
        nvnDepthStencilStateSetStencilOp(state->GetNvnDepthStencilState(), NVN_FACE_BACK, NVN_STENCIL_OP_KEEP,
                                         NVN_STENCIL_OP_KEEP, NVN_STENCIL_OP_REPLACE);
        nvnDepthStencilStateSetStencilOp(state->GetNvnDepthStencilState(), NVN_FACE_FRONT, NVN_STENCIL_OP_KEEP,
                                         NVN_STENCIL_OP_KEEP, NVN_STENCIL_OP_REPLACE);
        state->ToData()->nvnStencilBackRef = element->m_RenderFlags;
        state->ToData()->nvnStencilFrontRef = element->m_RenderFlags;
    } else if (element->m_CollectType == 0x100 || element->m_CollectType == 1) {
        nvnDepthStencilStateSetStencilTestEnable(state->GetNvnDepthStencilState(), true);
        nvnDepthStencilStateSetStencilOp(state->GetNvnDepthStencilState(), NVN_FACE_BACK, NVN_STENCIL_OP_KEEP,
                                         NVN_STENCIL_OP_KEEP, NVN_STENCIL_OP_ZERO);
        nvnDepthStencilStateSetStencilOp(state->GetNvnDepthStencilState(), NVN_FACE_FRONT, NVN_STENCIL_OP_KEEP,
                                         NVN_STENCIL_OP_KEEP, NVN_STENCIL_OP_ZERO);
    } else {
        nvnDepthStencilStateSetStencilTestEnable(state->GetNvnDepthStencilState(), false);
    }
    switch (element->m_Group) {
    case 2:
        nvnDepthStencilStateSetDepthTestEnable(state->GetNvnDepthStencilState(), true);
        if (drawStep == 0) {
            nvnDepthStencilStateSetDepthWriteEnable(state->GetNvnDepthStencilState(), false);
        }
        break;
    case 1:
        nvnDepthStencilStateSetDepthTestEnable(state->GetNvnDepthStencilState(), false);
        if (drawStep == 0) {
            nvnDepthStencilStateSetDepthWriteEnable(state->GetNvnDepthStencilState(), true);
        }
        break;
    case 3:
        nvnDepthStencilStateSetDepthTestEnable(state->GetNvnDepthStencilState(), true);
        if (drawStep == 0) {
            nvnDepthStencilStateSetDepthWriteEnable(state->GetNvnDepthStencilState(), true);
        }
        break;
    }
}

void Manager::setBlendState(CommandBuffer& buffer, const Element* element, s32 variant) const {
    s32 current = buffer.m_Current;
    const nn::gfx::BlendState* state;
    switch (element->m_CollectType) {
    case 1:
    case 0x100:
        switch (element->m_BlendType) {
        case 1:
        case 2:
            state = &m_BlendStates[variant][BLEND_STATE_OPAQUE];
            goto set;
        case 6:
            state = &m_BlendStates[variant][14];
            goto set;
        }
        break;
    }
    switch (element->m_BlendType) {
    case 1:
    case 2:
    case 6:
        state = &m_BlendStates[variant][1];
        break;
    case 3:
        state = &m_BlendStates[variant][2];
        break;
    case 4:
        state = &m_BlendStates[variant][3];
        break;
    case 5:
        state = &m_BlendStates[variant][13];
        break;
    default:
        state = &m_BlendStates[variant][BLEND_STATE_OPAQUE];
        break;
    }
set:
    buffer.m_Buffers[current].SetBlendState(state);
}

void Manager::applyStates(CommandBuffer& buffer, const Element* element, const Element* previous, s32 stateMask,
                          s32 drawStep, s32 variant) const {
    if (previous == nullptr) {
        if (!(stateMask & 1)) {
            setBlendState(buffer, element, variant);
        }
        if (!(stateMask & 2)) {
            nn::gfx::RasterizerState* rasterizer = &m_RasterizerStates[variant];
            nvnPolygonStateSetCullFace(rasterizer->GetNvnPolygonState(), element->m_Pass);
            nvnPolygonStateSetPolygonMode(rasterizer->GetNvnPolygonState(), NVN_POLYGON_MODE_FILL);
            buffer.current().SetRasterizerState(rasterizer);
        }
        if (!(stateMask & 4)) {
            nn::gfx::DepthStencilState* state =
                m_DepthStencilOverride ? m_DepthStencilOverride : &m_DepthStencilStates[variant];
            if (m_DepthStencilSetup) {
                m_DepthStencilSetup(drawStep, *state, element, nullptr, m_DepthTest);
            } else {
                SetupDepthStencilState(drawStep, &m_DepthStencilStates[variant], element, m_DepthTest);
            }
            buffer.current().SetDepthStencilState(state);
        }
    } else {
        if (!(stateMask & 1) && element->m_BlendType != previous->m_BlendType) {
            setBlendState(buffer, element, variant);
        }
        if (!(stateMask & 2) && element->m_Pass != previous->m_Pass) {
            nn::gfx::RasterizerState* rasterizer = &m_RasterizerStates[variant];
            nvnPolygonStateSetCullFace(rasterizer->GetNvnPolygonState(), element->m_Pass);
            nvnPolygonStateSetPolygonMode(rasterizer->GetNvnPolygonState(), NVN_POLYGON_MODE_FILL);
            buffer.current().SetRasterizerState(rasterizer);
        }
        if (!(stateMask & 4)) {
            if (m_DepthStencilSetup && m_DepthStencilOverride) {
                m_DepthStencilSetup(drawStep, *m_DepthStencilOverride, element, previous, m_DepthTest);
                buffer.current().SetDepthStencilState(m_DepthStencilOverride);
            } else if (element->m_BlendType != previous->m_BlendType ||
                       element->m_RenderFlags != previous->m_RenderFlags ||
                       element->m_IsSorted != previous->m_IsSorted || element->m_Group != previous->m_Group) {
                nn::gfx::DepthStencilState* state = &m_DepthStencilStates[variant];
                SetupDepthStencilState(drawStep, state, element, m_DepthTest);
                buffer.current().SetDepthStencilState(state);
            }
        }
    }
}

}  // namespace element
}  // namespace gfx
