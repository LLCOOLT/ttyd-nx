#pragma once

// gfx::Shape (RTTI name): one shape of a model, as the draw elements point to it. Only the
// fields the decompiled element filters read are mapped; the names are invented
// (NAME_PROVENANCE.md).

#include "types.h"

namespace gfx {

class Shape {
public:
    // A m_SpecialMask bit: the shape is drawn by the model's DepthWriteTranslucentComponent.
    static const u32 SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT = 0x200;

    // What the shape belongs to; the forward scenes order the shapes of one owner by their
    // element flags (provisional name, the type is not traced).
    const void* m_Model;  // 0x000
    u8 pad_008[0x689 - 0x008];
    // Cleared to hide the shape (HouseDoorFilter shows and hides a map's shapes with it).
    bool m_Visible;  // 0x689
    u8 pad_68a[0x69a - 0x68a];
    // gfx::DepthShadowObj's filters: the shape casts no depth shadow (unless the object draws
    // hidden shapes too), or casts it in the second pass.
    bool m_HidesDepthShadow;     // 0x69a
    bool m_CastsLateDepthShadow;  // 0x69b
    u8 pad_69c[0x6a0 - 0x69c];
    // The pass the shape is drawn in (RENDER_CATEGORY_*; set by the chr decal, masked-offscreen
    // and darkness natives).
    s32 m_RenderCategory;  // 0x6a0
    // The render category of the shape's node (a models::NodeCategory; DefaultObj::setNodeCategory).
    u32 m_Category;  // 0x6a4
    // Bits that select the shape for special passes (set by gfx::util::SetSpecialMaskBit,
    // 0x7100252670); gfx::ReflectionObj's filters test bits 0-3, 7 and 8, and
    // DefaultObj::setDepthWriteTranslucentOpacity sets SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT.
    u32 m_SpecialMask;           // 0x6a8
    u8 pad_6ac[0x6b0 - 0x6ac];
    s32 m_PlaneReflectionCount;  // 0x6b0: positive for a shape drawn into the plane reflection
    // The layer gfx::TracingPaperObj draws the shape in, -1 for none (provisional name).
    s32 m_TracingPaperGroup;     // 0x6b4
    u8 pad_6b8[0x6e0 - 0x6b8];
    s32 m_DepthRWType;           // 0x6e0 (chr::SetDepthRWType)

    // m_RenderCategory values.
    static const s32 RENDER_CATEGORY_NONE = 0;
    static const s32 RENDER_CATEGORY_DECAL = 5;               // chr::SetOpacityToDecal
    static const s32 RENDER_CATEGORY_MASKED_OFFSCREEN = 0x2b;  // chr::SetMaskedOffscreenEnable
    static const s32 RENDER_CATEGORY_DARKNESS_HAND = 0x2c;    // chr::SetupDarknessEvent
    // m_SpecialMask bits the chr natives set.
    static const u32 SPECIAL_MASK_MASKED_OFFSCREEN_INVERSE = 0x40;  // chr::SetMaskedOffscreenEnable
    static const u32 SPECIAL_MASK_FOREMOST_COATING = 0x2000;        // chr::SetForemostDrawCoating
};

}  // namespace gfx
