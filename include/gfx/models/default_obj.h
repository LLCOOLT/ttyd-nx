#pragma once

// gfx::models::DefaultObj, the model object most of the game shows (RTTI; derived from
// gfx::ModelObj). It holds a g3d model at 0x600 and its animations at 0x7a0. Only the virtual
// slots and the members other areas read are declared so far; their names are invented after
// what the functions do (NAME_PROVENANCE.md).

#include "gfx/anim/anim_set.h"
#include <functional>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "gfx/light_base.h"
#include "gfx/model_obj.h"
#include "gfx/shape.h"
#include "gfx/srt.h"
#include "gfx/uniform_buffer.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "types.h"

namespace gfx {
class Shape;
class Srt;
class SrtOrderVec3;
class SrtOrderMtx43;
namespace lct {
class Locator;
class Manager;
}
namespace models {

class BatchObj;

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
    // m_DrawType values (DRAW_TYPE_DEFAULT: use m_DefaultDrawType).
    enum DrawType : s32 {
        DRAW_TYPE_DEFAULT = -1,
        DRAW_TYPE_OPAQUE = 0,
        DRAW_TYPE_DEPTH_WRITE_TRANSLUCENT = 2,  // DefaultObj::setDepthWriteTranslucentOpacity
    };

    // Whether `drawType`, a m_DefaultDrawType, draws the material as translucent (1-3, 13, 14).
    static bool IsTranslucentDrawType(u32 drawType) {
        switch (drawType) {
        case 1:
        case 2:
        case 3:
        case 13:
        case 14:
            return true;
        default:
            return false;
        }
    }

    u8 pad_0[0x248];
    // The shader of the material's resource.
    const nn::g3d::ResShaderAssign* m_ShaderAssign;  // 0x248
    u8 pad_250[0x290 - 0x250];
    u32 m_DefaultDrawType;  // 0x290: the material's own draw type
    u8 pad_294[0x29c - 0x294];
    s32 m_DrawType;     // 0x29c: DRAW_TYPE_DEFAULT for the default (chr::SetDrawType, SetDefaultDrawType)
    u8 pad_2a0[0x2c4 - 0x2a0];
    s32 m_DisplayType;  // 0x2c4: compared with DefaultObj::DISPLAY_TYPE_LAYER
    // The slot of the material's settings in the renderer's table (0x7100381e9c returns it);
    // calcModelWorld hands it to the shapes' constants.
    s32 m_SettingSlot;  // 0x2c8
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
    // The clip of the shape: the plane (PlaneClipComponent) or the fill colour and its use
    // (OceanClipComponent).
    f32 m_ClipParams[4];  // 0x00
    // Three values for the components' effects: the grey-scale rate (UiGrayScaleComponent) or
    // the fog range (MeshFogComponent).
    f32 m_EffectParams[3];  // 0x10
    s32 m_MaterialSlot;     // 0x1c: the material's ModelMaterial::m_SettingSlot
};

// The draw data of one of the model's shapes (DefaultObj::m_ShapeDraws; the size is not known).
struct ShapeDraw {
    // Sets up the shape's sample-count buffers in `memory` (0x7100274a3c).
    void initializeQuery(GpuMemory* memory);

    // The sample counts the GPU writes for the shape drawn as the silhouette's visibility source:
    // samples that pass the depth test and samples that fail it (updateQueryResults).
    UniformBuffer m_VisibleSamples;  // 0x000
    UniformBuffer m_HiddenSamples;   // 0x0a0
    bool m_CountsSamples;            // 0x140
    u8 pad_141[0x148 - 0x141];
    ShapeParams* m_Params;  // 0x148: the copy the constant buffers are written from
    UniformBuffer m_ParamBuffer;  // 0x150: the shape's constants
    // Frames left in which m_Params is written to the constant buffers (2 after a change).
    s32 m_ParamsWriteCount;  // 0x1f0
};

// What calcView is given (its first field picks the query; only the bounds are mapped):
// gfx::TracingPaperObj and gfx::models::ExtObj gather the bounding boxes of shapes in one.
struct CalcViewArg {
    // Grows the bounds by `box` and keeps the box in the list unless the list is off
    // (0x710026b9ac).
    void addBox(const nn::g3d::Aabb& box);

    s32 m_Type;  // 0x00
    bool m_HasBounds;  // 0x04: a box was added
    u8 pad_05[0x10 - 0x05];
    nn::g3d::Aabb m_Bounds;  // 0x10: around every box added
    std::vector<nn::g3d::Aabb> m_Boxes;  // 0x30
    u8 pad_48[0xc4 - 0x48];
    bool m_SkipsBoxList;  // 0xc4: the boxes are not kept
};

class DefaultObj : public ModelObj {
public:
    // What the model is built from (0x28 bytes, built on the stack by the callers). Not mapped.
    struct CreateArg;

    DefaultObj(Manager& manager, SceneObj* scene, const CreateArg& arg);  // 0x71002596c4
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
    // Gives shape `shapeIndex` image-based lighting textures of its own, each left as it is when
    // null (0x710026bb28).
    void setChangeIbl(s32 shapeIndex, const char* specular, const char* diffuse, const char* metalSpecular);
    // Sets the effect parameters of shape `shapeIndex` and has them written to its constant
    // buffers (inlined into the components' calc).
    void setShapeEffectParams(s32 shapeIndex, f32 x, f32 y, f32 z) {
        ShapeDraw* draw = m_ShapeDraws[shapeIndex].get();
        draw->m_Params->m_EffectParams[0] = x;
        draw->m_Params->m_EffectParams[1] = y;
        draw->m_Params->m_EffectParams[2] = z;
        draw->m_ParamsWriteCount = 2;
    }
    // Sets the clip parameters of shape `shapeIndex` and has them written to its constant buffers.
    void setShapeClipParams(s32 shapeIndex, f32 x, f32 y, f32 z, f32 w) {
        ShapeDraw* draw = m_ShapeDraws[shapeIndex].get();
        draw->m_Params->m_ClipParams[0] = x;
        draw->m_Params->m_ClipParams[1] = y;
        draw->m_Params->m_ClipParams[2] = z;
        draw->m_Params->m_ClipParams[3] = w;
        draw->m_ParamsWriteCount = 2;
    }
    // The draw data of shape `shapeIndex`, or null when the model has none or the index is out of
    // range (inlined into TwoPassTransparentComponent::setOpacity).
    ShapeDraw* findShapeDraw(s32 shapeIndex) {
        if (m_ShapeDraws.size() == 0 || shapeIndex < 0 || shapeIndex >= m_G3dModel.GetShapeCount()) {
            return nullptr;
        }
        return m_ShapeDraws[shapeIndex].get();
    }
    // Runs the animations now, unless they already ran this frame (calc then skips them once;
    // inlined into wld::base::SoundSignalTarget's bone queries).
    void calcAnimOnce() {
        if (!m_SkipsAnim) {
            calcAnim();
            m_SkipsAnim = true;
        }
    }
    // Calls `func` with the name and settings of each light (0x710026cfe4).
    void forEachLight(const std::function<void(const std::string&, LightInfo&)>& func);

    // m_DisplayType values the character natives set.
    enum DisplayType : s32 {
        DISPLAY_TYPE_DEFAULT = 0,
        DISPLAY_TYPE_NEAR_HIDE = 1,  // mobj::IsNearHide
        DISPLAY_TYPE_LAYER = 2,  // chr::ChangeLayer
        DISPLAY_TYPE_PHOTO = 3,  // chr::ChangeDisplayTypeToPhoto
        DISPLAY_TYPE_OCEAN_CLIP = 4,  // chr::ChangeDisplayTypeToOceanClip
        DISPLAY_TYPE_PLANE_CLIP = 5,  // chr::SetPlaneClipLessThan
    };
    // m_BoundingType values.
    enum BoundingType : s32 {
        BOUNDING_TYPE_DEFAULT = 1,
        BOUNDING_TYPE_DYNAMIC = 2,
    };
    // The m_MenuDrawMode and m_DisplayType the pause menu gives its models.
    static const s32 MENU_DRAW_MODE = 3;
    static const s32 DISPLAY_TYPE_MENU_STONE = 13;
    // m_ReflectionFlags bits.
    static const u32 REFLECTION_FLAG_FACE_TARGET = 0x10;  // chr::SetReflectionFaceTarget
    // m_RenderPass values.
    enum RenderPass : s32 {
        RENDER_PASS_LAYER = 2,
        RENDER_PASS_AFTER_2D = 0x10,  // chr::RenderPassAfter2D
        // ui::model::ChangeLayer_Ldr, ChangeLayer_AfterPP2D and ChangeLayer_AfterPPLate.
        RENDER_PASS_LDR = 0x20,
        RENDER_PASS_AFTER_PP_2D = 0x40,
        RENDER_PASS_AFTER_PP_LATE = 0x200,
    };

    // Moves the model to `pos`; a model whose transform changed has its locators recomputed.
    void setTranslate(const nn::util::Vector3fType& pos) {
        m_Translate->set(pos);
        if (!m_LocatorChanged && m_Srt->m_IsDirty) {
            m_LocatorChanged = true;
        }
    }

    // The animation part of calc (0x7100264868); ui::Layer runs it when it adds a locator.
    void calcAnim();
    // The locator on bone `boneIndex`, made if there is none yet; its holders count goes up
    // (0x710026c1c8).
    lct::Locator* addLocator(s32 boneIndex);

private:
    // Draws shape `shapeIndex` as an element collected for `type` with model shader
    // `shaderType`: its setup, material, textures and components, then drawShape
    // (0x71002665c8; the function collect's draw lambdas call).
    void drawElement(CommandBuffer& buffer, ModelShaderType shaderType, CollectType type, s32 shapeIndex);

    // The material called `name`, or null (inlined into the setters).
    nn::g3d::MaterialObj* findMaterial(const char* name);

    // The parts of calc (0x7100264c6c) and of calcWorld (0x7100265544, 0x71002656b0).
    void calcAttachments();
    void calcModelWorld();
    void updateQueryResults();

public:
    bool m_MaskFromGfxFilter;  // 0x5d0 (chr::MaskFromGfxFilter)
    u8 pad_5d1[0x5d8 - 0x5d1];
    Renderer* m_Renderer;  // 0x5d8: the manager's
    u8 pad_5e0[0x5f8 - 0x5e0];
    void* m_ResFile;  // 0x5f8: the model's resource file
    nn::g3d::ModelObj m_G3dModel;  // 0x600
    u8 pad_g3d[0x698 - 0x600 - sizeof(nn::g3d::ModelObj)];
    GpuMemory* m_BufferMemory;  // 0x698: the memory of the components' uniform buffers
    Srt* m_Srt;  // 0x6a0: the model's transform (eft::SrtBind copies its world matrix)
    SrtOrderMtx43* m_Matrix;  // 0x6a8: the transform's matrix order (eft::ModelEmitter sets it)
    u8 pad_6b0[0x6b8 - 0x6b0];
    SrtOrderVec3* m_Translate;  // 0x6b8: the transform's translation order

    bool m_LocatorChanged;  // 0x6c0: a locator was moved or shown (the chr locator natives)
    u8 pad_6c1[0x6c4 - 0x6c1];
    s32 m_BoundingType;  // 0x6c4 (BOUNDING_TYPE_*; gmap::SetBoundingTypeDefault, SetBoundingTypeDynamic)
    u8 pad_6c8[0x6f1 - 0x6c8];
    bool m_SilhouetteVisibilitySource;  // 0x6f1 (chr::SetSilhouetteVisibilitySource)
    u8 pad_6f2[0x700 - 0x6f2];
    // The character's hit size, while it is the silhouette's visibility source.
    nn::util::Vector3f m_SilhouetteSize;  // 0x700
    u8 pad_710[0x730 - 0x710];
    s32 m_UpdateOptimizeMode;   // 0x730 (chr::UpdateOptimizeMode_*)
    bool m_SkipFrustumCulling;  // 0x734
    u8 pad_735[0x7a0 - 0x735];
    ModelAnimSet* m_AnimSet;  // 0x7a0: owned (deleted by the destructor)
    LightAnimSet* m_LightAnim;  // 0x7a8: while set, chr::FadeInLight and FadeOutLight do nothing
    lct::Manager* m_Locators;  // 0x7b0
    u8 pad_7b8[0x7d0 - 0x7b8];
    ModelMaterial** m_Materials;  // 0x7d0: one per g3d material
    u8 pad_7d8[0x7e8 - 0x7d8];
    std::vector<Shape*> m_Shapes;  // 0x7e8: one per shape of the resource model
    std::vector<std::unique_ptr<ShapeDraw>> m_ShapeDraws;  // 0x800: one per g3d shape
    u8 pad_818[0x840 - 0x818];
    s32 m_CalcBufferIndex;  // 0x840: the g3d buffer calcModelWorld writes (0 and 1 in turn)
    bool m_SkipsAnim;  // 0x844: calc skips the animations once (cleared by calc)
    u8 pad_845[0x848 - 0x845];
    u32 m_DrawFlags;  // 0x848
    u8 pad_84c[0x878 - 0x84c];
    // The batched models ("GrassGroup") the graphics-object manager made for the model's shapes;
    // destroy hands them back.
    std::vector<BatchObj*> m_BatchObjs;  // 0x878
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
    bool m_VisibilityAnimToScale;  // 0x921 (mobj::SetVisibilityAnimToScaleFlag)
    u8 pad_922[0x924 - 0x922];
    s32 m_TranslucencyRenderOrder;  // 0x924 (btl::unit::SetTranslucencyRenderOrder)
    u8 pad_928[0x92c - 0x928];
    u32 m_ReflectionFlags;  // 0x92c: REFLECTION_FLAG_*
    // Set to MENU_DRAW_MODE by the pause menu for its character and crystal-star models.
    s32 m_MenuDrawMode;  // 0x930
    // The data ends at 0x934 and the size is 0x940 (16-byte alignment): the subclasses put
    // members of their own from 0x934 on (PeraChara, the class built by 0x710093df7c).
};

}  // namespace models

// The component of type T (T::KIND), created and attached to the model when it has none yet
// (inlined in main with T's constructor and attach; DepthWriteTranslucentComponent's is
// specialised in default_obj.cpp).
// FAKE: always_inline, and the component built in storage from a plain call of the global
// operator new, which is not known to return memory no other pointer reaches (docs/FAKES.md).
template <class T>
__attribute__((always_inline)) inline T* ModelObj::getComponent() {
    auto it = m_Components.find(T::KIND);
    if (it != m_Components.end() && it->second != nullptr) {
        return static_cast<T*>(it->second);
    }
    T* component = new (::operator new(sizeof(T))) T;
    m_Components.emplace(T::KIND, component);
    component->attach(static_cast<models::DefaultObj*>(this));
    return component;
}

inline void OverWriteColorComponent::attach(models::DefaultObj* model) {
    m_Model = model;
    m_UniformBuffer.initialize(model->m_BufferMemory, CONSTANTS_SIZE);
    m_UniformBuffer.zero();
}

}  // namespace gfx
