// gfx::ReflectionObj.
//
// Lambda numbers: main numbers the element filters of draw and its helpers $_0-$_12 and the
// constructor's state lambdas $_13-$_40, so the constructor comes last here.

#include "gfx/reflection_obj.h"

#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/shape.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(ReflectionObj, m_Scene) == 0x630, "");
static_assert(offsetof(ReflectionObj, m_StencilStates) == 0xaa0, "");
static_assert(offsetof(ReflectionObj, m_EqualDepth) == 0xdc0, "");
static_assert(offsetof(ReflectionObj, m_UniformBuffers) == 0xdf8, "");
static_assert(offsetof(ReflectionObj, m_PointSampler) == 0xfd8, "");
static_assert(offsetof(ReflectionObj, m_IsForwardEnabled) == 0x1311, "");

namespace {

// The model shaders whose elements take part in the reflections (a bit test in main).
bool IsReflectedShader(s32 type) {
    switch (type) {
    case 0:
    case 2:
    case 4:
    case 15:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 27:
    case 32:
    case 36:
    case 37:
    case 41:
    case 42:
        return true;
    default:
        return false;
    }
}

// The same set and shader 43, for the plane reflection.
bool IsPlaneReflectedShader(s32 type) {
    switch (type) {
    case 0:
    case 2:
    case 4:
    case 15:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 27:
    case 32:
    case 36:
    case 37:
    case 41:
    case 42:
    case 43:
        return true;
    default:
        return false;
    }
}

}  // namespace

// Incomplete: only the element pickups (and their filters, $_0-$_4) are written; the passes
// around them are not decompiled yet, so the function stays U.
void ReflectionObj::draw(CommandBuffer& buffer) {
    if (!m_IsEnabled) {
        return;
    }
    element::Manager* elements = m_Scene->m_ElementManager;
    u32 mask = m_IsForwardEnabled && m_UsesForwardMask ? 0x101 : 0x100;
    bool picksOverlay = m_PicksOverlay;
    elements->pickup(
        [mask, picksOverlay](const element::Element* e) {
            if (e->m_ShaderType == 0x2e) {
                return true;
            }
            if (picksOverlay && e->m_CollectType == 0x100) {
                return true;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && (shape->m_SpecialMask & mask) != 0;
        },
        0);
    elements->pickup(
        [mask, picksOverlay](const element::Element* e) {
            if (e->m_ShaderType == 0x2e) {
                return true;
            }
            if (picksOverlay && e->m_CollectType == 0x100) {
                return true;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && (shape->m_SpecialMask & mask) != 0;
        },
        0);
    elements->pickup(
        [](const element::Element* e) {
            if (!IsReflectedShader(e->m_ShaderType) || e->m_CollectType != 1) {
                return false;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && (shape->m_SpecialMask & 0x80) != 0;
        },
        0);
    elements->pickup(
        [](const element::Element* e) {
            if (e->m_CollectType != 1 || !IsReflectedShader(e->m_ShaderType)) {
                return false;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && (shape->m_SpecialMask & 2) != 0;
        },
        0);
    elements->pickup(
        [](const element::Element* e) {
            if (!IsPlaneReflectedShader(e->m_ShaderType) || e->m_CollectType != 1) {
                return false;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && shape->m_PlaneReflectionCount > 0;
        },
        0);
    if (_isExistForwardReflectionFace()) {
        _pickupForForward();
    }
    _drawPlaneReflectionDepth(buffer);
}

// Incomplete: only the pickup is written (the function stays U).
bool ReflectionObj::_drawReflectionCoating(CommandBuffer& buffer, ColorBuffer* color, ColorBuffer* depth) {
    if (color == nullptr) {
        return false;
    }
    u32 mask = 8;
    s32 count = m_Scene->m_ElementManager->pickup(
        [mask](const element::Element* e) {
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && (e->m_CollectType & 1) != 0 && (shape->m_SpecialMask & mask) != 0;
        },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
    return count >= 1;
}

// Incomplete: only the pickups are written (the function stays U).
bool ReflectionObj::_drawRealReflection(CommandBuffer& buffer) {
    element::Manager* elements = m_Scene->m_ElementManager;
    s32 count = elements->pickup(
        [](const element::Element* e) {
            if (e->m_CollectType == 1 && IsReflectedShader(e->m_ShaderType) && (e->m_Flags & 0x10) != 0) {
                return true;
            }
            return false;
        },
        0);
    count += elements->pickup(
        [](const element::Element* e) {
            if (e->m_CollectType == 1 && IsReflectedShader(e->m_ShaderType) && (e->m_Flags & 0x10) != 0) {
                return true;
            }
            return false;
        },
        0);
    return count >= 1;
}

// Incomplete: only the pickup is written.
void ReflectionObj::_drawPlaneReflectionDepth(CommandBuffer& buffer) {
    m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) {
            if (!IsPlaneReflectedShader(e->m_ShaderType) || e->m_CollectType != 1) {
                return false;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && shape->m_PlaneReflectionCount > 0;
        },
        0);
}

s32 ReflectionObj::_pickupForForward() const {
    return m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) {
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && (shape->m_SpecialMask & 1) != 0;
        },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
}

bool ReflectionObj::_isExistForwardReflectionFace() const {
    return m_Scene->m_ElementManager->pickup(
               [](const element::Element* e) {
                   return e->m_CollectType == 2 && IsReflectedShader(e->m_ShaderType) && (e->m_Flags & 2) != 0;
               },
               0) > 0;
}

// Incomplete: the shaders, uniform buffers, textures and parameters set up before the states are
// not decompiled yet (the function stays U); the states and samplers are in main's order.
ReflectionObj::ReflectionObj(Manager& manager)
    : ScreenSpaceObj(manager, {0, true, 0, 7, 7, nn::gfx::ComparisonFunction_Always, true}) {
    util::InitializeDepthStencilState(
        &m_StencilStates[0],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[1],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0x46);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[2],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0x44);
            info.SetStencilWriteMask(5);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[3],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[4],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0x46);
            info.SetStencilWriteMask(5);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(3);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[5],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(6);
            info.SetStencilWriteMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[11],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(5);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(0);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[12],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[13],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0);
            info.SetStencilWriteMask(0xf);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(0);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[9],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(5);
            info.SetStencilWriteMask(4);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Invert);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(0);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[10],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(2);
            info.SetStencilWriteMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[14],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(0);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[15],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0xb);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(0);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[16],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(5);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(0);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[17],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[18],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(8);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(9);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_MaskStencil,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[6],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0);
            info.SetStencilWriteMask(4);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(4);
            back.SetStencilRef(4);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[7],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(4);
            info.SetStencilWriteMask(4);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(4);
            back.SetStencilRef(4);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[8],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(2);
            back.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthStates[0],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthStates[1],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(7);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            front.SetStencilRef(1);
            back.SetStencilRef(1);
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthStates[2],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[19],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_EqualDepth,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
        },
        &m_Finalizer);
    m_PointSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    m_BilinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipPoint);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
}

ReflectionObj::~ReflectionObj() {
    m_Finalizer.finalize();
}

}  // namespace gfx
