#pragma once

// gfx::Shape (RTTI name): one shape of a model, as the draw elements point to it. Only the
// fields the decompiled element filters read are mapped; the names are invented
// (NAME_PROVENANCE.md).

#include "gfx/handle.h"
#include "nn/gfx/gfx_GpuAddress.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_IntrusiveList.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace nn {
namespace g3d {
class ResModel;
class ResShaderAssign;
class ResShadingModel;
class ResShape;
class ResVertexAttr;
}  // namespace g3d
}  // namespace nn

namespace gfx {

namespace models {
class DefaultObj;
}

class Shape;

// Something that draws a shape in place of its own draw (DefaultObj::drawShape calls slot 4 of
// each; Shape's destructor deletes them). The class and its list node base are named by the RTTI.
class ShapeObj : public nn::util::IntrusiveListBaseNode<ShapeObj>,  // 0x10
                 public HandlePtr {                                 // 0x00
public:
    ShapeObj(Shape* shape, models::DefaultObj* model) : HandlePtr(0), m_Shape(shape), m_Model(model) {}
    virtual ~ShapeObj() = default;
    virtual void update() {}
    // Draws the shape into `buffer` (slot 4).
    virtual void draw(class CommandBuffer& buffer) {}

    Shape* m_Shape;               // 0x20: the shape of the model it is drawn on
    models::DefaultObj* m_Model;  // 0x28
};
static_assert(sizeof(ShapeObj) == 0x30, "ShapeObj layout");
static_assert(offsetof(ShapeObj, m_Shape) == 0x20, "ShapeObj layout");
static_assert(offsetof(ShapeObj, m_Model) == 0x28, "ShapeObj layout");

using ShapeObjList = nn::util::IntrusiveList<ShapeObj, nn::util::IntrusiveListBaseNodeTraits<ShapeObj>>;

class Shape {
public:
    // What a shape is built from (the model's setup builds it on the stack).
    // DefaultObj's constructor fills it: m_ShaderAssign from the shape's material, m_ShadingModel from
    // the material's main shader.
    struct CreateArg {
        s32 m_Index;             // 0x00: the shape's index in the model
        u8 pad_4[0x8 - 0x4];
        const nn::g3d::ResModel* m_Model;  // 0x08
        const nn::g3d::ResShape* m_Res;  // 0x10
        const nn::g3d::ResShaderAssign* m_ShaderAssign;  // 0x18
        const nn::g3d::ResShadingModel* m_ShadingModel = nullptr;  // 0x20
    };

    // Builds the shape of `model` (0x7100273484).
    Shape(models::DefaultObj* model, const CreateArg& arg);
    // Deletes the drawers and finalizes the vertex state (0x7100274904).
    ~Shape();

    // The last two steps of the constructor, inlined into it by the link: the vertex attributes and buffers,
    // and the vertex state made from them.
    void _collectVertexBuffers();
    void _initializeVertexState();

    // A m_SpecialMask bit: the shape is drawn by the model's DepthWriteTranslucentComponent.
    static const u32 SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT = 0x200;

    // What the shape belongs to; the forward scenes order the shapes of one owner by their
    // element flags (provisional name, the type is not traced).
    const void* m_Model;  // 0x000
    const nn::g3d::ResShape* m_Res;                  // 0x008
    const nn::g3d::ResShaderAssign* m_ShaderAssign;  // 0x010
    const nn::g3d::ResShadingModel* m_ShadingModel;  // 0x018
    // The vertex attribute of the resource for each attribute of the shading model (null without one).
    const nn::g3d::ResVertexAttr* m_VertexAttrs[16];  // 0x020
    const nn::gfx::Buffer* m_VertexBuffers[16];       // 0x0a0
    // The shape's vertex buffers, bound before each draw.
    size_t m_VertexBufferSizes[16];                   // 0x120
    ptrdiff_t m_VertexStrides[16];                     // 0x1a0
    // FAKE: u64 for GpuAddress. The addresses of the vertex buffers (an address is 8 bytes here; the registers of the
    // original pass the GpuAddress as 16).
    u64 m_VertexBufferAddresses[16];  // 0x220
    nn::gfx::GpuAddress vertexBufferAddress(s32 index) const {
        nn::gfx::GpuAddress address;
        address.ToData()->value = m_VertexBufferAddresses[index];
        return address;
    }
    s32 m_VertexBufferCount;  // 0x2a0
    s32 m_VertexFlags;  // 0x2a4: special vertex flags (raised to 4/8 by the vertex setup)
    nn::gfx::VertexState m_VertexState;  // 0x2a8
    // What the constructor makes m_VertexState from.
    nn::gfx::VertexStateInfo m_VertexStateInfo;                    // 0x2c8
    nn::gfx::VertexBufferStateInfo m_VertexBufferInfos[16];        // 0x2f8
    nn::gfx::VertexAttributeStateInfo m_VertexAttributeInfos[16];  // 0x3f8
    ShapeObjList m_Drawers;  // 0x678
    u8 pad_688[0x689 - 0x688];
    // Cleared to hide the shape (HouseDoorFilter shows and hides a map's shapes with it).
    bool m_Visible;  // 0x689
    u8 pad_68a[0x68c - 0x68a];
    // The kind of pass the shape draws in, as gfx::grass::GrassModel::drawShapes tests it
    // (bits 1, 7, 8 and 9 for the shadow pass, 2-7 and 9-11 not for the main pass; provisional
    // name).
    u32 m_DrawPass;  // 0x68c
    // The bone's "ShadowType" (or "shadow"), which m_DrawPass starts as.
    s32 m_ShadowType;  // 0x690
    // Negative for a shape that casts no pera shadow (gfx::PeraShadowComponent; provisional name).
    s32 m_ShadowBoneIndex;  // 0x694
    // The second value of the bone's "ShadowSettings" is 1: a "StaticShadow" shape of a model
    // that keeps its static shadows (DefaultObj::m_IsOpaque) still casts into the cascades
    // (provisional name).
    bool m_CastsDynamicShadow;  // 0x698
    // Drawn as translucent (cleared for every shape by wld::btl::ui::UIModel::setOpaque).
    bool m_StaticShadow;  // 0x699
    // gfx::DepthShadowObj's filters: the shape casts no depth shadow (unless the object draws
    // hidden shapes too), or casts it in the second pass.
    bool m_HidesDepthShadow;     // 0x69a
    bool m_CastsLateDepthShadow;  // 0x69b
    // The bone's "OmniShadowSettings" is 1 (DefaultObj::collect then leaves out the omni-shadow
    // render flag of the shape; provisional name).
    bool m_OmniShadowSetting;  // 0x69c
    u8 pad_69d[0x6a0 - 0x69d];
    // The pass the shape is drawn in (RENDER_CATEGORY_*; set by the chr decal, masked-offscreen
    // and darkness natives).
    s32 m_RenderCategory;  // 0x6a0
    // The render category of the shape's node (a models::NodeCategory; DefaultObj::setNodeCategory).
    u32 m_Category;  // 0x6a4
    // Bits that select the shape for special passes (set by gfx::util::SetSpecialMaskBit,
    // 0x7100252670); gfx::ReflectionObj's filters test bits 0-3, 7 and 8, and
    // DefaultObj::setDepthWriteTranslucentOpacity sets SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT.
    u32 m_SpecialMask;           // 0x6a8
    // The shape takes shader type 0x12 in a scene of draw step 2 (DefaultObj::resolveShaderType).
    bool m_UsesSceneShader;  // 0x6ac
    u8 pad_6ad[0x6b0 - 0x6ad];
    s32 m_PlaneReflectionCount;  // 0x6b0: positive for a shape drawn into the plane reflection
    // The layer gfx::TracingPaperObj draws the shape in, -1 for none (provisional name).
    s32 m_TracingPaperGroup;     // 0x6b4
    // A bone of the shape's bone chain has "PivotSort": the shape's elements are sorted by that
    // bone's position (m_PivotSortBone, -1 without one).
    bool m_HasPivotSort;   // 0x6b8
    u8 pad_6b9[0x6bc - 0x6b9];
    s32 m_PivotSortBone;   // 0x6bc
    // The "SubPriority" user data of the shape's bone chain: the elements' draw priority among
    // equals (element::ElementArg::m_SortOffset).
    s32 m_SubPriority;     // 0x6c0
    u8 pad_6c4[0x6d0 - 0x6c4];
    // Where the shape's submesh boxes sit from the model (chr::GetBoudingBox adds it to them).
    nn::util::Vector3fType m_BoundsOffset;  // 0x6d0
    s32 m_DepthRWType;           // 0x6e0 (chr::SetDepthRWType)
    u8 pad_6e4[0x6f0 - 0x6e4];
    u8 pad_6f0[0x724 - 0x6f0];
    u8 pad_724[0x730 - 0x724];
    u8 pad_730[0x742 - 0x730];
    u8 pad_742[0x750 - 0x742];

    // m_RenderCategory values.
    static const s32 RENDER_CATEGORY_NONE = 0;
    static const s32 RENDER_CATEGORY_DECAL = 5;               // chr::SetOpacityToDecal
    // Categories set by the constructor from the "SpecialMask", "Coating", "ReflectionMap" and
    // "DecalShield" user data, which DefaultObj::_createComponents gives a component (names
    // after the user data strings).
    static const s32 RENDER_CATEGORY_ANISO_COATING = 0x11;     // "Coating" "aniso"
    static const s32 RENDER_CATEGORY_SPARKLY_COATING = 0x12;
    static const s32 RENDER_CATEGORY_HIGHLIGHT_COATING = 0x13;
    static const s32 RENDER_CATEGORY_REFLECTION_MAP = 0x16;    // "ReflectionMap"
    static const s32 RENDER_CATEGORY_TWO_PASS_TRANSPARENT = 0x17;  // "TwoPassTransparent"
    static const s32 RENDER_CATEGORY_MESH_FOG = 0x26;          // "MeshFog"
    static const s32 RENDER_CATEGORY_AURORA_COATING = 0x29;    // "Coating" "aurora"
    static const s32 RENDER_CATEGORY_DECAL_SHIELD = 0x2d;      // "DecalShield"
    // m_SpecialMask bits the constructor sets from the same user data.
    static const u32 SPECIAL_MASK_SSR_FACE = 0x1;               // "SsrFace"
    static const u32 SPECIAL_MASK_REFLECTION_FACE = 0x2;        // "ReflectionFace"
    static const u32 SPECIAL_MASK_COATING_CUBE = 0x4;           // "Coating" "reflection_cube"
    static const u32 SPECIAL_MASK_COATING_PLANE = 0x8;          // "Coating" "reflection_plane"
    static const u32 SPECIAL_MASK_AFTER_REFLECTION = 0x800;     // "AfterReflection"
    static const u32 SPECIAL_MASK_DISABLE_AFTER_REFLECTION = 0x1000;  // "DisableAfterReflection"
    static const s32 RENDER_CATEGORY_MASKED_OFFSCREEN = 0x2b;  // chr::SetMaskedOffscreenEnable
    static const s32 RENDER_CATEGORY_DARKNESS_HAND = 0x2c;    // chr::SetupDarknessEvent
    // m_SpecialMask bits the chr natives set.
    static const u32 SPECIAL_MASK_MASKED_OFFSCREEN_INVERSE = 0x40;  // chr::SetMaskedOffscreenEnable
    static const u32 SPECIAL_MASK_FOREMOST_COATING = 0x2000;        // chr::SetForemostDrawCoating
};
static_assert(sizeof(Shape::CreateArg) == 0x28, "Shape::CreateArg layout");
static_assert(offsetof(Shape::CreateArg, m_ShadingModel) == 0x20, "Shape::CreateArg layout");

}  // namespace gfx

static_assert(offsetof(gfx::Shape, m_VertexState) == 0x2a8, "Shape layout");
static_assert(offsetof(gfx::Shape, m_Drawers) == 0x678, "Shape layout");
static_assert(offsetof(gfx::Shape, m_Visible) == 0x689, "Shape layout");
static_assert(offsetof(gfx::Shape, m_HidesDepthShadow) == 0x69a, "Shape layout");
static_assert(offsetof(gfx::Shape, m_RenderCategory) == 0x6a0, "Shape layout");
static_assert(offsetof(gfx::Shape, m_BoundsOffset) == 0x6d0, "Shape layout");
static_assert(offsetof(gfx::Shape, m_CastsDynamicShadow) == 0x698, "Shape layout");
static_assert(offsetof(gfx::Shape, m_OmniShadowSetting) == 0x69c, "Shape layout");
static_assert(offsetof(gfx::Shape, m_PivotSortBone) == 0x6bc, "Shape layout");
static_assert(offsetof(gfx::Shape, m_SubPriority) == 0x6c0, "Shape layout");
static_assert(offsetof(gfx::Shape, m_DepthRWType) == 0x6e0, "Shape layout");
static_assert(sizeof(gfx::Shape) == 0x750, "Shape size");
