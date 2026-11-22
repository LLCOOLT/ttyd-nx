#pragma once

// gfx::models::DefaultObj, the model object most of the game shows (RTTI; derived from
// gfx::ModelObj). It holds a g3d model at 0x600 and its animations at 0x7a0. Only the virtual
// slots and the members other areas read are declared so far; their names are invented after
// what the functions do (NAME_PROVENANCE.md).

#include "gfx/anim/anim_set.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "gfx/light_base.h"
#include "gfx/model_obj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "types.h"

namespace gfx {
namespace lct {
class Manager;
}
namespace models {

// Render categories of a model's nodes (DefaultObj::setNodeCategory), named after the chr
// natives that set them.
enum NodeCategory : u32 {
    NODE_CATEGORY_NONE = 0,
    NODE_CATEGORY_GFX_FILTER_MASK = 0x21,  // chr::MaskFromGfxFilter_Node
    NODE_CATEGORY_AFTER_UI = 0x25,         // chr::MaskFromAfterUI_Node
    NODE_CATEGORY_ALBEDO_AND_EMISSION = 0x28,  // chr::AlbedoAndEmissionToTargetNode
};

// The draw settings of one of the model's materials (DefaultObj::m_Materials).
struct ModelMaterial {
    u8 pad_0[0x29c];
    s32 m_DrawType;     // 0x29c: -1 for the default (chr::SetDrawType, SetDefaultDrawType)
    u8 pad_2a0[0x2c4 - 0x2a0];
    s32 m_DisplayType;  // 0x2c4: compared with DefaultObj::DISPLAY_TYPE_LAYER
};

// One of the model's stencil shadows (0x1c bytes; chr::SetStencilShadow*).
struct StencilShadow {
    u8 pad_0[0xc];
    f32 m_Length;    // 0x0c: 0.5 to 1000
    f32 m_Darkness;  // 0x10: 0 to 1
    f32 m_Blur;      // 0x14: 0 to 1
    f32 m_Radius;    // 0x18: at least 0
};

// One of the model's lights (0x70 bytes; DefaultObj::m_Lights).
struct ModelLight {
    u8 pad_0[0x8];
    std::weak_ptr<LightBase> m_Light;  // 0x08: the scene light, while it lives
    LightInfo* m_Info;                 // 0x18: its settings
    u8 pad_20[0x38 - 0x20];
    LightInfo* m_DefaultInfo;          // 0x38: the settings used once the light is gone
    u8 pad_40[0x48 - 0x40];
    std::string m_Name;  // 0x48
    u8 pad_60[0x64 - 0x60];
    f32 m_Fade;      // 0x64: 0 (out) to 1 (in)
    f32 m_FadeStep;  // 0x68: added each frame
    u8 pad_6c[0x70 - 0x6c];
};

// The constants of one shape's draw (ShapeDraw::m_Params; only what the components set is mapped).
struct ShapeParams {
    u8 pad_0[0x10];
    // Three values for the components' effects: the grey-scale rate (UiGrayScaleComponent) or
    // the fog range (MeshFogComponent).
    f32 m_EffectParams[3];  // 0x10
};

// The draw data of one of the model's shapes (DefaultObj::m_ShapeDraws; the size is not known).
struct ShapeDraw {
    u8 pad_0[0x148];
    ShapeParams* m_Params;  // 0x148: the copy the constant buffers are written from
    u8 pad_150[0x1f0 - 0x150];
    // Frames left in which m_Params is written to the constant buffers (2 after a change).
    s32 m_ParamsWriteCount;  // 0x1f0
};

class DefaultObj : public ModelObj {
public:
    ~DefaultObj() override;  // 0x7100263c28
    // Releases the model's textures, then ModelObj::destroy (0x7100264778).
    bool destroy() override;
    void calcWorld() override;                                        // 0x7100265514
    void drawShapes(CommandBuffer& buffer, s32 count) override;       // 0x7100266194
    bool collect(element::Manager& manager, CollectType type) const override;  // 0x710026747c
    void calcView(const void* view) override;                         // 0x710026a360
    bool isShapeVisible(s32 shapeIndex) const override;               // 0x710026bd48
    nn::util::MatrixRowMajor4x3fType getShapeMatrix(s32 shapeIndex) const override;  // 0x710026bd90
    const char* getShapeBoneName(s32 shapeIndex) const override;      // 0x710026bdec
    float32x4_t getShapeBoundingSphere(s32 shapeIndex) const override;  // 0x710026be38
    bool isOpaque() const override;                                   // 0x710026cfdc
    u32 getDrawFlags() const override;                                // 0x710026e55c
    s32 getShapeCount() const override;                               // 0x710026e564
    void* getResFile() const override;                                // 0x710026f1c8
    void* getG3dModel() override;                                     // 0x710026f1d0
    // RenderObj's calc and draw (slots 18-19 here, 3 and 7 of the RenderObj vtable).
    void calc() override;                     // 0x7100264828
    void draw(CommandBuffer& buffer) override;  // 0x710026618c (empty)
    // Slot 20 (false here).
    virtual bool isBatched() const { return false; }
    // The per-shape steps of drawShapes, each given the shader type and the shape (slots 21-23).
    virtual void setupShape(CommandBuffer& buffer, ModelShaderType type, s32 shapeIndex);     // 0x71002668bc
    virtual void bindMaterial(CommandBuffer& buffer, ModelShaderType type, s32 shapeIndex);   // 0x7100266adc
    virtual void bindTextures(CommandBuffer& buffer, ModelShaderType type, s32 shapeIndex);   // 0x7100266b08
    // Slot 24 (0x7100266de4).
    virtual void drawShape(CommandBuffer& buffer, ModelShaderType type, s32 shapeIndex);

    // Replaces the texture called `base` with the one called `sub` (0x710026d6b8).
    void replaceTexture(const char* base, const char* sub);

    // Material parameters of the material called `name` (chr::SetEmission, SetOpacity, ...).
    void setEmission(const char* name, f32 emission);           // 0x710026e570
    void setEmissionAllMaterial(f32 emission);                 // 0x710026e680
    void setOpacity(const char* name, f32 opacity);             // 0x710026e7c0
    void setBakeFade(const char* name, f32 bake_fade);          // 0x710026e8d0
    void setParam0f(const char* name, f32 param);               // 0x710026e9c0
    void setFakeHighlightAnisoSpin(const char* name, f32 rate);  // 0x710026eab0
    void setTranslucentOpacity(f32 opacity);                    // 0x710026eba0
    void setDepthWriteTranslucentOpacity(f32 opacity);          // 0x710026ee40
    // Puts the node called `name` in render category `category` (0 for none; 0x7100252510).
    void setNodeCategory(const std::string& name, u32 category);
    // Sets the effect parameters of shape `shapeIndex` and has them written to its constant
    // buffers (inlined into the components' calc).
    void setShapeEffectParams(s32 shapeIndex, f32 x, f32 y, f32 z) {
        ShapeDraw* draw = m_ShapeDraws[shapeIndex].get();
        draw->m_Params->m_EffectParams[0] = x;
        draw->m_Params->m_EffectParams[1] = y;
        draw->m_Params->m_EffectParams[2] = z;
        draw->m_ParamsWriteCount = 2;
    }
    // Calls `func` with the name and settings of each light (0x710026cfe4).
    void forEachLight(const std::function<void(const std::string&, LightInfo&)>& func);

    // m_DisplayType values the character natives set.
    enum DisplayType : s32 {
        DISPLAY_TYPE_DEFAULT = 0,
        DISPLAY_TYPE_LAYER = 2,  // chr::ChangeLayer
        DISPLAY_TYPE_PHOTO = 3,  // chr::ChangeDisplayTypeToPhoto
    };
    // The m_MenuDrawMode and m_DisplayType the pause menu gives its models.
    static const s32 MENU_DRAW_MODE = 3;
    static const s32 DISPLAY_TYPE_MENU_STONE = 13;
    // m_RenderPass values.
    enum RenderPass : s32 {
        RENDER_PASS_LAYER = 2,
        RENDER_PASS_AFTER_2D = 0x10,  // chr::RenderPassAfter2D
        // ui::model::ChangeLayer_Ldr, ChangeLayer_AfterPP2D and ChangeLayer_AfterPPLate.
        RENDER_PASS_LDR = 0x20,
        RENDER_PASS_AFTER_PP_2D = 0x40,
        RENDER_PASS_AFTER_PP_LATE = 0x200,
    };

private:
    // The material called `name`, or null (inlined into the setters).
    nn::g3d::MaterialObj* findMaterial(const char* name);

    // The parts of calc (0x7100264868, 0x7100264c6c) and of calcWorld (0x7100265544,
    // 0x71002656b0).
    void calcAnim();
    void calcAttachments();
    void calcModelWorld();
    void updateQueryResults();

public:
    bool m_MaskFromGfxFilter;  // 0x5d0 (chr::MaskFromGfxFilter)
    u8 pad_5d1[0x5f8 - 0x5d1];
    void* m_ResFile;  // 0x5f8: the model's resource file
    nn::g3d::ModelObj m_G3dModel;  // 0x600
    u8 pad_g3d[0x6f1 - 0x600 - sizeof(nn::g3d::ModelObj)];
    bool m_SilhouetteVisibilitySource;  // 0x6f1 (chr::SetSilhouetteVisibilitySource)
    u8 pad_6f2[0x730 - 0x6f2];
    s32 m_UpdateOptimizeMode;   // 0x730 (chr::UpdateOptimizeMode_*)
    bool m_SkipFrustumCulling;  // 0x734
    u8 pad_735[0x7a0 - 0x735];
    ModelAnimSet* m_AnimSet;  // 0x7a0: owned (deleted by the destructor)
    void* m_LightAnim;  // 0x7a8: while set, chr::FadeInLight and FadeOutLight do nothing
    lct::Manager* m_Locators;  // 0x7b0
    u8 pad_7b8[0x7d0 - 0x7b8];
    ModelMaterial** m_Materials;  // 0x7d0: one per g3d material
    u8 pad_7d8[0x800 - 0x7d8];
    std::vector<std::unique_ptr<ShapeDraw>> m_ShapeDraws;  // 0x800: one per g3d shape
    u8 pad_818[0x844 - 0x818];
    bool m_SkipsAnim;  // 0x844: calc skips the animations once (cleared by calc)
    u8 pad_845[0x848 - 0x845];
    u32 m_DrawFlags;  // 0x848
    u8 pad_84c[0x890 - 0x84c];
    s32 m_DisplayType;            // 0x890
    s32 m_RenderPass;             // 0x894
    bool m_CastShadow;            // 0x898
    bool m_CastOmniShadow;        // 0x899
    bool m_CastStencilShadow;     // 0x89a
    bool m_ReceiveStencilShadow;  // 0x89b
    u8 pad_89c[0x8a0 - 0x89c];
    std::vector<StencilShadow> m_StencilShadows;  // 0x8a0
    s32 m_PlayerSilhouette;  // 0x8b8: 0xff to use the player's silhouette, 0 not to
    u8 pad_8bc[0x8e0 - 0x8bc];
    std::vector<ModelLight> m_Lights;  // 0x8e0
    u8 pad_8f8[0x8f9 - 0x8f8];
    bool m_IsOpaque;  // 0x8f9
    u8 pad_8fa[0x908 - 0x8fa];
    void* m_ChangeLayerBase;  // 0x908: ui::model::SetBaseToChangeLayer clears it
    u8 pad_910[0x91c - 0x910];
    mutable s32 m_CollectCount;  // 0x91c: collect calls since the last calc
    bool m_IsWorldCalculated;    // 0x920: set by calcWorld, cleared by calc
    u8 pad_921[0x924 - 0x921];
    s32 m_TranslucencyRenderOrder;  // 0x924 (btl::unit::SetTranslucencyRenderOrder)
    u8 pad_928[0x930 - 0x928];
    // Set to MENU_DRAW_MODE by the pause menu for its character and crystal-star models.
    s32 m_MenuDrawMode;  // 0x930
    u8 pad_934[0x938 - 0x934];
};

}  // namespace models
}  // namespace gfx
