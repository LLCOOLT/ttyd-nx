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

namespace gfx {

static_assert(offsetof(EffectDrawObj, m_DepthStencilStates) == 0x5e0, "");
static_assert(offsetof(EffectDrawObj, m_Scene) == 0x660, "");
static_assert(offsetof(EffectDrawObj, m_MeshMaskStates) == 0x66c, "");
static_assert(offsetof(EffectDrawObj, m_StencilEqualState) == 0x6c0, "");
static_assert(offsetof(EffectDrawObj, m_IsMeshMaskEmpty) == 0x6e2, "");
static_assert(offsetof(EffectDrawObjFakeShadow, m_DepthStencilStates) == 0x5c0, "");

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

// Incomplete: only the pickup of the mesh-mask elements is written; the frame buffer binding,
// the captures, the effects' own drawing and the mask passes around it are not decompiled yet,
// so the function stays U.
void EffectDrawObj::draw(CommandBuffer& buffer) {
    if (m_MeshMaskFlag == 0) {
        m_IsMeshMaskEmpty = false;
    } else {
        s32 count = m_Scene->m_ElementManager->pickup(
            element::MakeFilter([this](const element::Element* e) { return m_MeshMaskFlag == e->m_ShaderType; }),
            element::MakeCompare(
                [](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; }));
        m_IsMeshMaskEmpty = count < 1;
    }
}

void EffectDrawObj::setupMeshMask(SpecialMaskFlag flag) {
    m_MeshMaskFlag = flag;
    m_Finalizer += util::InitializeDepthStencilState(
        &m_MeshMaskStates[0],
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
        &m_MeshMaskStates[1],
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
        &m_MeshMaskStates[2],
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
        &m_DepthStencilStates[0],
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
        &m_DepthStencilStates[1],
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
        &m_DepthStencilStates[2],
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

namespace {

// The vfx draw-path callback of the fake shadows: the effects are drawn where the mask was
// written, with the object's blend state.
void SetFakeShadowRenderState(nn::vfx::RenderStateSetArg& arg) {
    EffectDrawObjFakeShadow* obj = static_cast<EffectDrawObjFakeShadow*>(arg.pUserParam);
    arg.pCommandBuffer->SetDepthStencilState(&obj->m_DepthStencilStates[1]);
    arg.pCommandBuffer->SetBlendState(&obj->m_BlendState);
}

}  // namespace

EffectDrawObjFakeShadow::EffectDrawObjFakeShadow(Manager& manager) : RenderObj(manager) {
    m_SkipsHidden = false;
    util::InitializeDepthStencilState(
        &m_DepthStencilStates[0],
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
        &m_DepthStencilStates[1],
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
        &m_DepthStencilStates[2],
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
        &m_DepthStencilStates[3],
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

// Incomplete: only the pickup of the shadow mask's elements is written; the mask pass, the
// effects' drawing and the clearing pass are not decompiled yet, so the function stays U.
void EffectDrawObjFakeShadow::draw(CommandBuffer& buffer) {
    m_Scene->m_ElementManager->pickup(
        element::MakeFilter([](const element::Element* e) { return e->m_ShaderType == 0x10; }),
        element::MakeCompare(
            [](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; }));
}

}  // namespace gfx
