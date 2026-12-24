// gfx::element::Manager and gfx::element::List: the elements the models of a scene collect in a frame, and
// the choice, order and drawing of a part of them.

#include <algorithm>

#include <cstdio>

#include "gfx/command_buffer.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/models/debug_element.h"
#include "gfx/util/state.h"

namespace gfx {
namespace element {

/** Marks the commands that draw `element` with its name. */
static inline void InsertDebugMarker(CommandBuffer& buffer, const Element* element) {
    nvnCommandBufferInsertDebugMarker(buffer.current().GetNvnCommandBuffer(),
                                      element->m_Name ? element->m_Name : "(unknown)");
}

/** Appends `element` to the list. */
void List::add(const Element* element) {
    m_Elements.emplace_back(element);
}

/**
 * Draws the elements with the manager's state set `variant` and model shader `shaderType`; returns how many
 * were drawn.
 */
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
        if (m_DrawStep == SUB_RENDER_PASS_DEPTH && !(*it)->m_IsSorted) {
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

/**
 * Gathers the elements `filter` accepts into the picked list, farthest first with PICKUP_SORTED in `mode`, and
 * returns their number.
 */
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
    if (mode & PICKUP_SORTED) {
        std::sort(m_Picked.begin(), m_Picked.end(),
                  [](const Element* a, const Element* b) { return a->m_Depth > b->m_Depth; });
    }
    return count;
}

/**
 * Gathers the elements `filter` accepts into the picked list, sorts it with `compare` and returns their number.
 */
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

/** Picks every element, sorted with `compare`, and returns their number. */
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

/** Gathers the elements `filter` accepts into `list`, sorts them with `compare` and returns their number. */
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

/** Gathers the elements `filter` accepts into `list`, farthest first, and returns their number. */
s32 Manager::pickup(List* list, const Filter& filter) const {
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
              [](const Element* a, const Element* b) { return a->m_Depth > b->m_Depth; });
    return list->m_Elements.size();
}

/** Gathers the elements `filter` accepts into `list` in the order they were collected; returns their number. */
s32 Manager::pickupUnsorted(List* list, const Filter& filter) const {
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
    return list->m_Elements.size();
}

/**
 * Draws the picked elements (or all of them, with m_DrawsAll) with model shader `shaderType`, leaving
 * alone the states in `stateMask` (KEEP_*); returns how many were drawn.
 */
s32 Manager::drawPicked(CommandBuffer& buffer, s32 stateMask, u64 shaderType) {
    const Element* previous = nullptr;
    s32 count = 0;
    if (m_DrawsAll) {
        for (s32 i = 0; i < m_ElementCount; i++) {
            const Element* element = &m_Elements[i];
            if (m_DrawStep == SUB_RENDER_PASS_DEPTH && !element->m_IsSorted) {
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
            if (m_DrawStep == SUB_RENDER_PASS_DEPTH && !(*it)->m_IsSorted) {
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

ElementArg::ElementArg() : ElementArgHead(), ElementArgDepth() {
    m_CollectType = COLLECT_DEFAULT;
    m_BlendType = BLEND_TYPE_OPAQUE;
    m_CullMode = 2;  // models::ModelMaterial::CULL_BACK
    m_Depth = 0.0f;
    m_RenderFlags = 0;
    m_DepthMode = DEPTH_MODE_BY_BLEND;
    m_RenderCategory = RENDER_CATEGORY_DEFAULT;
    m_Flags = 0;
    m_IsSorted = true;
    m_SortOrder = -1;
    m_Priority = 0;
    m_Owner = {};
}

/**
 * Adds an element drawn by `draw`, with the depth of its position in the camera's view (m_ViewMode), or
 * `arg`'s own depth when it has no position. Nothing when the manager is full.
 */
void Manager::add(DrawFunc&& draw, const ElementArg& arg) {
    if (m_ElementCount >= m_Capacity) {
        return;
    }
    Element* element = &m_Elements[m_ElementCount];
    element->m_Name = arg.m_Name;
    element->m_CollectType = arg.m_CollectType;
    element->m_BlendType = arg.m_BlendType;
    element->m_DepthMode = arg.m_DepthMode;
    element->m_Draw.swap(draw);
    element->m_CullMode = arg.m_CullMode;
    element->m_RenderFlags = arg.m_RenderFlags;
    element->m_RenderCategory = arg.m_RenderCategory;
    element->m_Flags = arg.m_Flags;
    element->m_IsSorted = arg.m_IsSorted;
    element->m_Owner.m_Object = arg.m_Owner.m_Object;
    element->m_Owner.m_Type = arg.m_Owner.m_Type;
    element->m_SortOrder = arg.m_SortOrder;
    element->m_Priority = arg.m_Priority;
    m_ElementCount++;
    const math::Vec3* position = arg.m_Position;
    f32 depth;
    if (position == nullptr) {
        depth = arg.m_Depth;
    } else {
        switch (m_ViewMode) {
        case VIEW_MODE_MATRIX:
            depth = m_ViewProjMtx.m[0][2] * position->get_x() + m_ViewProjMtx.m[1][2] * position->get_y() +
                    m_ViewProjMtx.m[2][2] * position->get_z();
            depth = m_ViewProjMtx.m[3][2] + depth;
            break;
        case VIEW_MODE_EYE: {
            float32x4_t point = nn::util::neon::VectorClearW(position->_v);
            depth = nn::util::neon::VectorLengthSquared(vsubq_f32(m_Eye._v, point));
            break;
        }
        case VIEW_MODE_ORTHOGRAPHIC:
            depth = position->get_z();
            break;
        default:
            return;
        }
    }
    element->m_Depth = depth;
}

/**
 * Sets the depth and stencil tests of `state` for `element` drawn in `drawStep` (a SUB_RENDER_PASS_*): the
 * colour pass draws where the depth is the element's own, the others where nothing nearer is. Elements write
 * their render flags into the stencil; the default and after-reflection ones without any write 0.
 */
void SetupDepthStencilState(s32 drawStep, nn::gfx::DepthStencilState* state, const Element* element, bool depthTest) {
    bool depthWrite;
    if (element->m_BlendType == BLEND_TYPE_G_TRANS) {
        depthWrite = false;
    } else if (element->m_CollectType == COLLECT_DEFAULT || element->m_CollectType == COLLECT_AFTER_REFLECTION) {
        depthWrite = true;
    } else {
        depthWrite = static_cast<u32>(element->m_BlendType - BLEND_TYPE_TRANSLUCENT) > 2;
    }
    nvnDepthStencilStateSetDepthWriteEnable(state->GetNvnDepthStencilState(), depthWrite);
    nvnDepthStencilStateSetDepthTestEnable(state->GetNvnDepthStencilState(), depthTest);
    state->ToData()->nvnStencilMask = 0xff;
    if (drawStep == SUB_RENDER_PASS_COLOR && element->m_IsSorted) {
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
    } else if (element->m_CollectType == COLLECT_AFTER_REFLECTION || element->m_CollectType == COLLECT_DEFAULT) {
        nvnDepthStencilStateSetStencilTestEnable(state->GetNvnDepthStencilState(), true);
        nvnDepthStencilStateSetStencilOp(state->GetNvnDepthStencilState(), NVN_FACE_BACK, NVN_STENCIL_OP_KEEP,
                                         NVN_STENCIL_OP_KEEP, NVN_STENCIL_OP_ZERO);
        nvnDepthStencilStateSetStencilOp(state->GetNvnDepthStencilState(), NVN_FACE_FRONT, NVN_STENCIL_OP_KEEP,
                                         NVN_STENCIL_OP_KEEP, NVN_STENCIL_OP_ZERO);
    } else {
        nvnDepthStencilStateSetStencilTestEnable(state->GetNvnDepthStencilState(), false);
    }
    switch (element->m_DepthMode) {
    case DEPTH_MODE_READ:
        nvnDepthStencilStateSetDepthTestEnable(state->GetNvnDepthStencilState(), true);
        if (drawStep == SUB_RENDER_PASS_ALL) {
            nvnDepthStencilStateSetDepthWriteEnable(state->GetNvnDepthStencilState(), false);
        }
        break;
    case DEPTH_MODE_NO_TEST:
        nvnDepthStencilStateSetDepthTestEnable(state->GetNvnDepthStencilState(), false);
        if (drawStep == SUB_RENDER_PASS_ALL) {
            nvnDepthStencilStateSetDepthWriteEnable(state->GetNvnDepthStencilState(), true);
        }
        break;
    case DEPTH_MODE_READ_WRITE:
        nvnDepthStencilStateSetDepthTestEnable(state->GetNvnDepthStencilState(), true);
        if (drawStep == SUB_RENDER_PASS_ALL) {
            nvnDepthStencilStateSetDepthWriteEnable(state->GetNvnDepthStencilState(), true);
        }
        break;
    }
}

/** Sets the blend state `element` needs, for its kind of pass and blend type, from state set `variant`. */
void Manager::setBlendState(CommandBuffer& buffer, const Element* element, s32 variant) const {
    s32 current = buffer.m_Current;
    const nn::gfx::BlendState* state;
    switch (element->m_CollectType) {
    case COLLECT_DEFAULT:
    case COLLECT_AFTER_REFLECTION:
        switch (element->m_BlendType) {
        case BLEND_TYPE_TRANSLUCENT_DEPTH_WRITE:
        case BLEND_TYPE_TRANSLUCENT:
            state = &m_BlendStates[variant][BLEND_STATE_OPAQUE];
            goto set;
        case BLEND_TYPE_G_TRANS:
            state = &m_BlendStates[variant][BLEND_STATE_G_TRANS];
            goto set;
        }
        break;
    }
    switch (element->m_BlendType) {
    case BLEND_TYPE_TRANSLUCENT_DEPTH_WRITE:
    case BLEND_TYPE_TRANSLUCENT:
    case BLEND_TYPE_G_TRANS:
        state = &m_BlendStates[variant][BLEND_STATE_TRANSLUCENT];
        break;
    case BLEND_TYPE_OTHER:
        state = &m_BlendStates[variant][BLEND_STATE_OTHER];
        break;
    case BLEND_TYPE_MUL:
        state = &m_BlendStates[variant][BLEND_STATE_MUL];
        break;
    case BLEND_TYPE_ADD_MUL:
        state = &m_BlendStates[variant][BLEND_STATE_ADD_MUL];
        break;
    default:
        state = &m_BlendStates[variant][BLEND_STATE_OPAQUE];
        break;
    }
set:
    buffer.m_Buffers[current].SetBlendState(state);
}

/**
 * Sets the blend, rasterizer and depth-stencil states an element needs, only those that differ from the
 * element drawn before it. `stateMask` names states to leave alone (KEEP_*).
 */
void Manager::applyStates(CommandBuffer& buffer, const Element* element, const Element* previous, s32 stateMask,
                          s32 drawStep, s32 variant) const {
    if (previous == nullptr) {
        if (!(stateMask & KEEP_BLEND)) {
            setBlendState(buffer, element, variant);
        }
        if (!(stateMask & KEEP_RASTERIZER)) {
            nn::gfx::RasterizerState* rasterizer = &m_RasterizerStates[variant];
            nvnPolygonStateSetCullFace(rasterizer->GetNvnPolygonState(), element->m_CullMode);
            nvnPolygonStateSetPolygonMode(rasterizer->GetNvnPolygonState(), NVN_POLYGON_MODE_FILL);
            buffer.current().SetRasterizerState(rasterizer);
        }
        if (!(stateMask & KEEP_DEPTH_STENCIL)) {
            nn::gfx::DepthStencilState* state =
                m_DepthStencilOverride ? m_DepthStencilOverride : &m_DepthStencilStates[variant];
            if (m_DepthStencilSetup) {
                m_DepthStencilSetup(static_cast<SubRenderPass>(drawStep), *state, element, nullptr, m_DepthTest);
            } else {
                SetupDepthStencilState(drawStep, &m_DepthStencilStates[variant], element, m_DepthTest);
            }
            buffer.current().SetDepthStencilState(state);
        }
    } else {
        if (!(stateMask & KEEP_BLEND) && element->m_BlendType != previous->m_BlendType) {
            setBlendState(buffer, element, variant);
        }
        if (!(stateMask & KEEP_RASTERIZER) && element->m_CullMode != previous->m_CullMode) {
            nn::gfx::RasterizerState* rasterizer = &m_RasterizerStates[variant];
            nvnPolygonStateSetCullFace(rasterizer->GetNvnPolygonState(), element->m_CullMode);
            nvnPolygonStateSetPolygonMode(rasterizer->GetNvnPolygonState(), NVN_POLYGON_MODE_FILL);
            buffer.current().SetRasterizerState(rasterizer);
        }
        if (!(stateMask & KEEP_DEPTH_STENCIL)) {
            if (m_DepthStencilSetup && m_DepthStencilOverride) {
                m_DepthStencilSetup(static_cast<SubRenderPass>(drawStep), *m_DepthStencilOverride, element, previous, m_DepthTest);
                nn::gfx::DepthStencilState* state = m_DepthStencilOverride;
                buffer.current().SetDepthStencilState(state);
            } else if (element->m_BlendType != previous->m_BlendType ||
                       element->m_RenderFlags != previous->m_RenderFlags ||
                       element->m_IsSorted != previous->m_IsSorted || element->m_DepthMode != previous->m_DepthMode) {
                nn::gfx::DepthStencilState* state = &m_DepthStencilStates[variant];
                SetupDepthStencilState(drawStep, state, element, m_DepthTest);
                buffer.current().SetDepthStencilState(state);
            }
        }
    }
}

/**
 * Makes room for the elements and builds the states they are drawn with; a parallel manager also starts its two
 * worker threads.
 */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) Manager::Manager(const InitArg& arg)
    : m_Capacity(arg.m_Capacity),
      m_Name(arg.m_Name ? arg.m_Name : ""),
      m_Elements(),
      m_Picked(),
      m_List(nullptr),
      m_ElementCount(0),
      m_DrawsAll(false),
      m_ViewMode(VIEW_MODE_MATRIX),
      m_Eye(),
      m_DrawStep(SUB_RENDER_PASS_ALL),
      m_TaskStateMask(0),
      m_TaskShaderType(MODEL_SHADER_AUTO),
      m_IsParallel(arg.m_IsParallel),
      // FAKE: the stacks are cleared one by one, which keeps the order of the original's writes.
      m_TaskStacks{nullptr, nullptr},
      // FAKE: __builtin_assume makes no code; it keeps the order of the writes.
      m_IsRunning((__builtin_assume(arg.m_FrontFace != -1), false)),
      m_FrontFace(arg.m_FrontFace),
      m_DepthTest(true),
      m_DepthStencilOverride(nullptr) {
    m_Elements.reset(new Element[m_Capacity]());
    m_Picked.reserve(m_Capacity);
    {
        nn::util::MatrixRowMajor4x4fType identity;
        nn::util::MatrixIdentity(&identity);
        nn::util::MatrixStore(&m_ViewProjMtx, identity);
    }
    m_ElementCount = 0;

    // The blend states of each variant, one per blend mode, for the shared frame buffer's targets.
    for (s32 variant = 0; variant < VARIANT_COUNT; variant++) {
        for (s32 mode = 0; mode < BLEND_STATE_COUNT; mode++) {
            std::shared_ptr<FrameBuffer> frameBuffer = g_Manager->m_GBuffer;
            util::InitializeBlendState(&m_BlendStates[variant][mode], mode, frameBuffer->m_ColorCount, 0xf, false);
        }
    }

    {
        bool depthClip = !arg.m_DisablesDepthClip;
        nn::gfx::RasterizerStateInfo rasterizer = {};
        rasterizer.SetDefault();
        rasterizer.SetCullMode(nn::gfx::CullMode_Back);
        rasterizer.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        rasterizer.SetFillMode(nn::gfx::FillMode_Solid);
        rasterizer.SetFrontFace(static_cast<nn::gfx::FrontFace>(m_FrontFace));
        rasterizer.SetDepthClipEnabled(depthClip);
        rasterizer.SetScissorEnabled(true);
        for (s32 variant = 0; variant < VARIANT_COUNT; variant++) {
            m_RasterizerStates[variant].Initialize(&g_Manager->m_Device, rasterizer);
        }
    }
    {
        nn::gfx::DepthStencilStateInfo depthStencil = {};
        depthStencil.SetDefault();
        depthStencil.SetDepthTestEnabled(true);
        depthStencil.SetDepthWriteEnabled(true);
        depthStencil.SetStencilTestEnabled(false);
        depthStencil.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        nn::gfx::StencilStateInfo* faces[] = {&depthStencil.EditFrontStencilStateInfo(),
                                              &depthStencil.EditBackStencilStateInfo()};
        for (nn::gfx::StencilStateInfo* face : faces) {
            face->SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
            face->SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            face->SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            face->SetStencilRef(0);
        }
        for (s32 variant = 0; variant < VARIANT_COUNT; variant++) {
            m_DepthStencilStates[variant].Initialize(&g_Manager->m_Device, depthStencil);
        }
    }

    if (!m_IsParallel) {
        return;
    }
    // FAKE: a function object called in place, which decides where the name buffer is on the stack.
    [this] {
        CommandBuffer::InitArg bufferArg;
        bufferArg.m_Name = nullptr;
        bufferArg.m_Type = nn::gfx::CommandBufferType_Nested;  // nested: drawPickedParallel calls them
        bufferArg.m_CommandSize = 0x40000;
        bufferArg.m_ControlSize = 0x2000;
        for (s32 i = 0; i < TASK_COUNT; i++) {
            char name[0x20];
            sprintf(name, "element_%d", i);
            bufferArg.m_Name = name;
            gfx::Manager* manager = g_Manager;
            CommandBuffer* buffer = new CommandBuffer(manager, bufferArg);
            manager->addCommandBuffer(buffer);
            m_TaskBuffers[i] = buffer;
        }
    }();
    m_IsRunning = true;
    nn::os::AllocateTlsSlot(&m_TaskSlot, nullptr);
    for (s32 i = 0; i < TASK_COUNT; i++) {
        auto* taskArg = &m_TaskArgs[i];
        nn::os::ThreadType* thread = &m_Threads[i];
        taskArg->m_Index = i;
        taskArg->m_Manager = this;
        m_TaskStacks[i].reset(static_cast<u8*>(mem::g_Manager->Alloc(0x100000, 0x1000, 0)));
        // FAKE: the stack is read back through another address.
        nn::os::CreateThread(thread, drawTask, &m_TaskArgs[i], reinterpret_cast<std::unique_ptr<u8[]>*>(&m_TaskArgs[TASK_COUNT])[i].get(), 0x100000, 0x10);
        nn::os::SetThreadCoreMask(thread, i, 1 << i);
        char name[0x20];
        sprintf(name, "element_%d", i);
        nn::os::SetThreadName(thread, name);
    }
    nn::os::SetThreadCoreMask(nn::os::GetCurrentThread(), 0, 1);
    nn::os::SetTlsValue(m_TaskSlot, 0);
    nn::os::InitializeLightEvent(&m_StartEvents[0], false, nn::os::EventClearMode_AutoClear);
    nn::os::InitializeLightEvent(&m_DoneEvents[0], false, nn::os::EventClearMode_AutoClear);
    nn::os::InitializeLightEvent(&m_StartEvents[1], false, nn::os::EventClearMode_AutoClear);
    nn::os::InitializeLightEvent(&m_DoneEvents[1], false, nn::os::EventClearMode_AutoClear);
    nn::os::StartThread(&m_Threads[0]);
    nn::os::StartThread(&m_Threads[1]);
}

/** Ends the worker threads of a parallel manager and deletes the states and the elements. */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) Manager::~Manager() {
    if (m_IsParallel) {
        m_IsRunning = false;
        nn::os::SignalLightEvent(&m_StartEvents[0]);
        nn::os::SignalLightEvent(&m_StartEvents[1]);
        nn::os::WaitLightEvent(&m_DoneEvents[0]);
        nn::os::WaitLightEvent(&m_DoneEvents[1]);
        nn::os::FinalizeLightEvent(&m_StartEvents[0]);
        nn::os::FinalizeLightEvent(&m_DoneEvents[0]);
        nn::os::FinalizeLightEvent(&m_StartEvents[1]);
        nn::os::FinalizeLightEvent(&m_DoneEvents[1]);
        nn::os::DestroyThread(&m_Threads[0]);
        nn::os::DestroyThread(&m_Threads[1]);
        nn::os::FreeTlsSlot(m_TaskSlot);
        m_TaskBuffers[0]->destroy();
        m_TaskBuffers[1]->destroy();
    }
    for (s32 variant = 0; variant < VARIANT_COUNT; variant++) {
        for (s32 mode = 0; mode < BLEND_STATE_COUNT; mode++) {
            util::FinalizeBlendState(&m_BlendStates[variant][mode]);
        }
    }
    for (s32 variant = 0; variant < VARIANT_COUNT; variant++) {
        gfx::Manager* manager = g_Manager;
        m_RasterizerStates[variant].Finalize(&manager->m_Device);
    }
    for (s32 variant = 0; variant < VARIANT_COUNT; variant++) {
        gfx::Manager* manager = g_Manager;
        m_DepthStencilStates[variant].Finalize(&manager->m_Device);
    }
    m_ElementCount = 0;
    m_Picked.clear();
    m_Elements.reset();
}

/**
 * Draws the picked elements. A parallel manager has its two worker threads record half of them each (or of
 * m_List's elements when that is set) and plays both halves into `buffer`; any other one leaves it to
 * drawPicked.
 */
void Manager::drawPickedParallel(CommandBuffer& buffer, s32 stateMask, u64 shaderType) {
    if (!m_IsParallel) {
        drawPicked(buffer, stateMask, shaderType);
        return;
    }
    m_TaskStateMask = stateMask;
    m_TaskShaderType = shaderType;
    // The workers' threads may not use the renderer's draw caches.
    Renderer* renderer = g_Manager->m_Renderer;
    renderer->m_UsesDrawCache[0] = false;
    renderer->m_UsesDrawCache[1] = false;
    renderer->m_UsesDrawCache[2] = false;
    nn::os::SignalLightEvent(&m_StartEvents[0]);
    nn::os::SignalLightEvent(&m_StartEvents[1]);
    nn::os::WaitLightEvent(&m_DoneEvents[0]);
    nn::os::WaitLightEvent(&m_DoneEvents[1]);
    for (s32 i = 0; i < TASK_COUNT; i++) {
        s32 index = buffer.m_Current;
        CommandBuffer* taskBuffer = m_TaskBuffers[i];
        s32 taskIndex = taskBuffer->m_Current;
        buffer.m_Buffers[index].CallCommandBuffer(&taskBuffer->m_Buffers[taskIndex]);
    }
    renderer = g_Manager->m_Renderer;
    renderer->m_UsesDrawCache[2] = true;
    renderer->m_UsesDrawCache[0] = true;
    renderer->m_UsesDrawCache[1] = true;
    m_TaskStateMask = 0;
    m_TaskShaderType = MODEL_SHADER_AUTO;
}

/**
 * The body of the two worker threads of a parallel manager: each draws its half of the picked elements into
 * its own command buffer when drawPickedParallel starts it (the argument is a TaskArg).
 */
void Manager::drawTask(void* arg) {
    TaskArg* task = static_cast<TaskArg*>(arg);
    Manager* manager = task->m_Manager;
    s32 index = task->m_Index;
    nn::os::SetTlsValue(manager->m_TaskSlot, index);
    nn::os::LightEventType* startEvent = &manager->m_StartEvents[index];
    nn::os::LightEventType* doneEvent = &manager->m_DoneEvents[index];
    while (manager->m_IsRunning) {
        nn::os::WaitLightEvent(startEvent);
        if (manager->m_IsRunning) {
            const std::vector<const Element*>& elements =
                manager->m_List == nullptr ? manager->m_Picked : manager->m_List->m_Elements;
            s32 taskIndex = static_cast<s32>(nn::os::GetTlsValue(manager->m_TaskSlot));
            // Each worker draws its half; the second also takes the element an odd count leaves.
            s32 count = elements.size();
            s32 half = count / 2;
            s32 begin = half * taskIndex;
            s32 end = begin + half;
            if (taskIndex == 1 || end > count) {
                end = count;
            }
            manager->m_TaskBuffers[taskIndex]->reset();
            nn::gfx::CommandBuffer& cmd = manager->m_TaskBuffers[taskIndex]->current();
            cmd.Begin();
            const Element* previous = nullptr;
            for (s32 i = begin; i < end; i++) {
                const Element* element = elements.at(i);
                if (manager->m_DrawStep == SUB_RENDER_PASS_DEPTH && !element->m_IsSorted) {
                    continue;
                }
                manager->applyStates(*manager->m_TaskBuffers[taskIndex], element, previous, manager->m_TaskStateMask,
                                     manager->m_DrawStep, taskIndex);
                element->m_Draw(*manager->m_TaskBuffers[taskIndex],
                                static_cast<ModelShaderType>(manager->m_TaskShaderType));
                previous = element;
            }
            cmd.End();
        }
        nn::os::SignalLightEvent(doneEvent);
    }
}

}  // namespace element

namespace models {

/** Whether the debug element is drawn: never in this version. */
bool IsDebugElementShown() {
    return false;
}

}  // namespace models
}  // namespace gfx
