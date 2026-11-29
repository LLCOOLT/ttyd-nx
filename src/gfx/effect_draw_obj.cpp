// gfx::EffectDrawObj, gfx::EffectDrawObjFakeShadow.
//
// Lambda numbers: main numbers the two draws' element filters and sorts first ($_0-$_1 and
// $_2-$_3, made at parse time through element::MakeFilter/MakeCompare, a FAKE: FAKES.md), then the
// depth-stencil lambdas in this order: setupMeshMask's $_4-$_6, _createDepthStencilStates'
// $_7-$_10 and the FakeShadow constructor's $_11-$_14.
//
// Outside the constructor main hands each state to the finalizer after building it
// (`m_Finalizer += InitializeDepthStencilState(...)`): the finalizer's address is then computed
// after the first state's Initialize, as main does; passing &m_Finalizer computes it first.

#include "gfx/effect_draw_obj.h"

#include "eft/manager.h"
#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/util/state.h"
#include "nn/vfx/vfx_Emitter.h"

namespace gfx {

static_assert(offsetof(EffectDrawObj, m_DrawState) == 0x5e0, "");
static_assert(offsetof(EffectDrawObj, m_Scene) == 0x660, "");
static_assert(offsetof(EffectDrawObj, m_MaskWriteState) == 0x66c, "");
static_assert(offsetof(EffectDrawObj, m_StencilEqualState) == 0x6c0, "");
static_assert(offsetof(EffectDrawObj, m_ReplacementDepth) == 0x5c8, "");
static_assert(offsetof(EffectDrawObj, m_DepthCapture) == 0x5d8, "");
static_assert(offsetof(EffectDrawObj, m_SortsEmitters) == 0x6e0, "");
static_assert(offsetof(EffectDrawObj, m_IsMeshMaskEmpty) == 0x6e2, "");
static_assert(offsetof(EffectDrawObjFakeShadow, m_StencilWriteState) == 0x5c0, "");
static_assert(offsetof(EffectDrawObjFakeShadow, m_BlendState) == 0x630, "");

// 0x7100256214
EffectDrawObj::EffectDrawObj(Manager& manager, u32 drawFlags) : RenderObj(manager) {
    m_Camera = nullptr;
    m_Scene = nullptr;
    m_MeshMaskFlag = static_cast<SpecialMaskFlag>(0);
    m_DrawFlags = drawFlags;
    m_SortsEmitters = (drawFlags & 0x11909) != 0;
    m_SkipsHidden = false;
    m_DrawsFromHook = false;
    m_IsMeshMaskEmpty = false;
    // Each draw path gets its states. TODO: only the first branch (path 3, alpha blending) is
    // written with its body; main also writes the NVN colour-state, blend and channel-mask objects
    // of m_BlendState directly after building it (0x1e0-0x2b0), and the branches for the paths in
    // bits 0x10, 0x100, 0x800, 0x1000 and 0x10000 build other blend modes the same way.
    if ((drawFlags & 0x40) != 0 || (drawFlags & 0x80) != 0 || (drawFlags & 0x8000) != 0) {
        _createDepthStencilStates();
    }
    if ((drawFlags & 0x8) != 0) {
        util::InitializeBlendState(&m_BlendState, 1, 1, nn::gfx::ChannelMask_All, false);
        m_Finalizer += &m_BlendState;
        _createDepthStencilStates();
    }
}

// 0x7100256aa8
EffectDrawObj::~EffectDrawObj() {
    m_Finalizer.finalize();
}

bool EffectDrawObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

void EffectDrawObj::calc() {}

void EffectDrawObj::drawHidden(CommandBuffer& buffer) {
    eft::Manager* manager = eft::g_Manager;
    if (manager->m_HasStreamOut) {
        manager->m_System->DispatchStreamOutEmitters(&buffer.current(), nullptr, 0xffffffff);
        manager->m_HasStreamOut = false;
    }
}

// Draws the effects of this object's draw paths into its frame buffer, after the scene.
//  1. Does nothing while the manager is hidden or none of the object's draw paths has an emitter.
//  2. Hands the effects the camera, binds the frame buffer (with the replacement depth target when
//     the object has one, restored at the end) and sets its viewport.
//  3. When an emitter of these paths has a custom action shader, copies the depth target into a
//     texture and hands the effects its descriptor slot (eft::Manager::m_DrawUserParam1); when one
//     has a custom shader, the same with the colour target (m_DrawUserParam0). Both are -1
//     otherwise. That is how particles sample the scene (soft depth fade, refraction).
//  4. For the object that draws the drawable paths 0x8, 0x100, 0x800 and 0x1000, asks the renderer
//     (event 12) to prepare, then runs any pending stream-out emitters once.
//  5. Without a mesh mask the effects are drawn as they are. With one, the elements of the mask's
//     shader type are drawn first with the stencil written to 1 where they pass the depth test, the
//     effects are then drawn only where the stencil is 1 (m_MaskedDrawState), and the stencil is
//     cleared by drawing the mask elements again (m_MaskClearState). Effects are not drawn at
//     all there when no element has that shader type.
// TODO: steps 2 to 4 are not written: the render target and viewport calls, the two copies (an
// nn::gfx command buffer copy into the textures at 0x5d0 and 0x5d8), the renderer event and the
// camera constant buffer rebind that the mask passes make. Main's frame is 0xd0 bytes.
// 0x7100256cf0
void EffectDrawObj::draw(CommandBuffer& buffer) {
    eft::Manager* manager = eft::g_Manager;
    if (manager->m_IsHidden) {
        return;
    }
    s32 groupId = manager->m_Categories.empty() ? 0 : static_cast<s32>(manager->m_Categories.size()) - 1;
    if (!manager->m_System->IsHasRenderingEmitter(groupId, m_DrawFlags)) {
        return;
    }
    manager->setCamera(m_Camera->m_ViewMtx, m_Camera->m_ProjMtx, m_Camera->m_View, m_Camera->m_Projection->m_Near,
                       m_Camera->m_Projection->m_Far);
    // TODO: bind the frame buffer m_FrameBuffer with the depth target m_ReplacementDepth, set its
    // viewport, copy the colour and depth into m_ColorCapture and m_DepthCapture and publish their
    // slots in manager->m_DrawUserParam0 and manager->m_DrawUserParam1.
    if ((m_DrawFlags & 0x1908) != 0) {
        // TODO: renderer event 12 (a request for the effects' pass); its answer is logged.
    }
    if (manager->m_HasStreamOut) {
        manager->m_System->DispatchStreamOutEmitters(&buffer.current(), nullptr, 0xffffffff);
        manager->m_HasStreamOut = false;
    }
    if (m_MeshMaskFlag == 0) {
        m_IsMeshMaskEmpty = false;
        manager->draw(&buffer.current(), m_DrawFlags, m_SortsEmitters, this);
        return;
    }
    s32 count = m_Scene->m_ElementManager->pickup(
        element::MakeFilter([this](const element::Element* e) { return m_MeshMaskFlag == e->m_ShaderType; }),
        element::MakeCompare(
            [](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; }));
    if (count < 1) {
        m_IsMeshMaskEmpty = true;
        manager->draw(&buffer.current(), m_DrawFlags, m_SortsEmitters, this);
        return;
    }
    // The mask: its elements write 1 into the stencil.
    m_IsMeshMaskEmpty = false;
    buffer.current().SetDepthStencilState(&m_MaskWriteState);
    m_Scene->m_ElementManager->drawPicked(buffer, 4, 0x25);
    // The effects, only where the stencil is 1 (getDrawDepthStencilState gives m_MaskedDrawState).
    manager->draw(&buffer.current(), m_DrawFlags, m_SortsEmitters, this);
    // Clearing the stencil.
    buffer.current().SetDepthStencilState(&m_MaskClearState);
    m_Scene->m_ElementManager->drawPicked(buffer, 4, 0x25);
}

void EffectDrawObj::setupMeshMask(SpecialMaskFlag flag) {
    m_MeshMaskFlag = flag;
    m_Finalizer += util::InitializeDepthStencilState(
        &m_MaskWriteState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(1);
        });
    m_Finalizer += util::InitializeDepthStencilState(
        &m_MaskedDrawState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetStencilRef(1);
        });
    m_Finalizer += util::InitializeDepthStencilState(
        &m_MaskClearState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        });
}

void EffectDrawObj::_createDepthStencilStates() {
    m_Finalizer += util::InitializeDepthStencilState(
        &m_DrawState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        });
    m_Finalizer += util::InitializeDepthStencilState(
        &m_DepthFailState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
            front.SetStencilRef(3);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            back.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
            back.SetStencilRef(3);
        });
    m_Finalizer += util::InitializeDepthStencilState(
        &m_StencilMarkState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(6);
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(6);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        });
    m_Finalizer += util::InitializeDepthStencilState(
        &m_StencilEqualState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_GreaterEqual);
            info.SetDepthTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetStencilRef(0x80);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetStencilRef(0x80);
        });
}

bool EffectDrawObj::onEvent(s32 event, const void* arg) {
    return event == 0;
}

// 0x7100256000
void EffectDrawObj::SetDepthStencilStateCallback(nn::vfx::RenderStateSetArg& arg) {
    EffectDrawObj* obj = static_cast<EffectDrawObj*>(arg.pUserParam);
    arg.pCommandBuffer->SetDepthStencilState(obj->getDrawDepthStencilState());
}

// 0x7100256060
void EffectDrawObj::SetRenderStateCallback(nn::vfx::RenderStateSetArg& arg) {
    EffectDrawObj* obj = static_cast<EffectDrawObj*>(arg.pUserParam);
    arg.pCommandBuffer->SetDepthStencilState(obj->getDrawDepthStencilState());
    if (arg.pEmitter->m_pEmitterResource->m_UsesDrawObjBlend) {
        arg.pCommandBuffer->SetBlendState(&obj->m_BlendState);
    }
}

// 0x7100256150
void EffectDrawObj::SetBlendStateCallback(nn::vfx::RenderStateSetArg& arg) {
    if (arg.pEmitter->m_pEmitterResource->m_UsesDrawObjBlend) {
        EffectDrawObj* obj = static_cast<EffectDrawObj*>(arg.pUserParam);
        arg.pCommandBuffer->SetBlendState(&obj->m_BlendState);
    }
}

namespace {

// The vfx draw-path callback of the fake shadows: the effects are drawn where the mask was
// written, with the object's blend state.
// 0x71002561e0
void SetFakeShadowRenderState(nn::vfx::RenderStateSetArg& arg) {
    EffectDrawObjFakeShadow* obj = static_cast<EffectDrawObjFakeShadow*>(arg.pUserParam);
    arg.pCommandBuffer->SetDepthStencilState(&obj->m_EffectsState);
    arg.pCommandBuffer->SetBlendState(&obj->m_BlendState);
}

}  // namespace

EffectDrawObjFakeShadow::EffectDrawObjFakeShadow(Manager& manager) : RenderObj(manager) {
    m_SkipsHidden = false;
    util::InitializeDepthStencilState(
        &m_StencilWriteState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_EffectsState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_EffectsDepthWriteState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilClearState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_BlendState, 0, 1, 4, false, &m_Finalizer);
    eft::g_Manager->m_System->SetDrawPathRenderStateSetCallback(nn::vfx::DrawPathCallbackId_7, 1 << 9,
                                                                 SetFakeShadowRenderState);
}

// 0x7100257e40
EffectDrawObjFakeShadow::~EffectDrawObjFakeShadow() {
    m_Finalizer.finalize();
}

bool EffectDrawObjFakeShadow::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

void EffectDrawObjFakeShadow::calc() {}

void EffectDrawObjFakeShadow::drawHidden(CommandBuffer& buffer) {
    eft::Manager* manager = eft::g_Manager;
    if (manager->m_HasStreamOut) {
        manager->m_System->DispatchStreamOutEmitters(&buffer.current(), nullptr, 0xffffffff);
        manager->m_HasStreamOut = false;
    }
}

// Draws the fake shadows: effects of draw path 9 (1 << 9) that are seen only on the surfaces of
// shader type 0x10 (the meshes that receive them). Does nothing when no such element is picked.
//  1. The effects get the camera and any pending stream-out emitters run.
//  2. The picked elements are drawn with the stencil written to 1 where they pass the depth test
//     (m_StencilWriteState; no colour is the point, the shader of the type writes none).
//  3. The effects are drawn with the object's blend state (m_BlendState: mode 0) and the stencil
//     test equal to 1 (m_EffectsState, set by the draw-path callback), with the
//     renderer's own frame buffer bound.
//  4. The stencil is cleared by drawing the picked elements again with m_StencilClearState.
// TODO: the frame buffer binds (the renderer's shared frame buffer's colour and depth), the camera
// constant buffer binds at slot 2 and the renderer pass bookkeeping around each pass are not written.
// 0x710025815c
void EffectDrawObjFakeShadow::draw(CommandBuffer& buffer) {
    eft::Manager* manager = eft::g_Manager;
    manager->setCamera(m_Camera->m_ViewMtx, m_Camera->m_ProjMtx, m_Camera->m_View, m_Camera->m_Projection->m_Near,
                       m_Camera->m_Projection->m_Far);
    if (manager->m_HasStreamOut) {
        manager->m_System->DispatchStreamOutEmitters(&buffer.current(), nullptr, 0xffffffff);
        manager->m_HasStreamOut = false;
    }
    s32 count = m_Scene->m_ElementManager->pickup(
        element::MakeFilter([](const element::Element* e) { return e->m_ShaderType == 0x10; }),
        element::MakeCompare(
            [](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; }));
    if (count < 1) {
        return;
    }
    buffer.current().SetDepthStencilState(&m_StencilWriteState);
    m_Scene->m_ElementManager->drawPicked(buffer, 4, 0x25);
    manager->draw(&buffer.current(), 1 << 9, true, this);
    buffer.current().SetDepthStencilState(&m_StencilClearState);
    m_Scene->m_ElementManager->drawPicked(buffer, 4, 0x25);
}

// 0x71002587e0
bool DrawEffectsOfPath1(CommandBuffer& buffer) {
    return eft::g_Manager->draw(&buffer.current(), 1 << 1, false, nullptr);
}

}  // namespace gfx
