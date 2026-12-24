#pragma once

// gfx::models::DefaultObj, the model object most of the game shows (RTTI; derived from gfx::ModelObj), and
// what it is made of: materials, shape constants, lights, stencil shadows. It holds an nn::g3d model, its
// animations, the locators on its bones and the components that change how it is drawn. The names are
// invented after what the functions do, except those the scripts name.

#include "gfx/anim/anim_set.h"
#include <array>
#include <cfloat>
#include <cstddef>
#include <functional>
#include <memory>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

#include "gfx/extra_materials.h"
#include "gfx/light_base.h"
#include "gfx/shader.h"
#include "gfx/model_obj.h"
#include "gfx/shape.h"
#include "gfx/srt.h"
#include "gfx/uniform_buffer.h"
#include "mem/manager.h"
#include "nn/g3d/g3d_Bounding.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "types.h"

namespace fs {
class ResFile;
}

namespace nn {
namespace g3d {
class MaterialObj;
class ResFile;
}  // namespace g3d
namespace gfx {
class ResTextureFile;
}
}  // namespace nn

namespace gfx {
class ChargeComponent;
class ExtraSampler;
class GobjFile;
class MemoryPoolSet;
class Shape;
class Srt;
class SrtOrderVec3;
class SrtOrderMtx43;
class SrtOrderRotateVec3;
namespace lct {
class Locator;
class Manager;
}  // namespace lct
struct ExtraSampler;
namespace models {

class BatchObj;
class DefaultObj;

/**
 * Writes (0, 0, `ratio`, 0) into shader parameter `index` of `material` (PeraChara::calc's "resolution"; in
 * default_obj.cpp).
 */
void SetResolutionRatio(nn::g3d::MaterialObj* material, s32 index, f32 ratio);

/**
 * The bounding box of shape `index` of `shapes`: the submesh boxes merged for a rigid shape, the box around
 * the bounding sphere otherwise.
 */
nn::g3d::Aabb GetShapeAabb(const nn::g3d::ShapeObj* shapes, s32 index);

/**
 * Render categories of a model's nodes (gfx::util::SetNodeCategory), named after the chr natives that set
 * them.
 */
enum NodeCategory : u32 {
    NODE_CATEGORY_NONE = 0,
    NODE_CATEGORY_GFX_FILTER_MASK = 0x21,  // chr::MaskFromGfxFilter_Node
    NODE_CATEGORY_AFTER_UI = 0x25,         // chr::MaskFromAfterUI_Node
    NODE_CATEGORY_ALBEDO_AND_EMISSION = 0x28,  // chr::AlbedoAndEmissionToTargetNode
};

/**
 * The draw settings of one of the model's materials (DefaultObj::m_Materials): its shaders, its blend,
 * culling and render path, the resource sampler each shader sampler takes, and its row of the renderer's
 * extra-material table.
 */
struct ModelMaterial {
    /** What a material is set up from (built by DefaultObj::_createMaterials). */
    struct CreateArg {
        const nn::g3d::ResMaterial* m_Res;               // 0x00
        const nn::g3d::ResShaderAssign* m_ShaderAssign;  // 0x08
        // The material's own shading model (null when the archive has none): its samplers and
        // material block are bound to the resource.
        const nn::g3d::ResShadingModel* m_DefaultShadingModel;  // 0x10
        std::array<std::shared_ptr<Shader>, MODEL_SHADER_TYPE_COUNT> m_Shaders;  // 0x18
        const char* m_ModelName;  // 0x258: the resource model's (the material keeps a copy)
    };
    // The size DefaultObj::_createMaterials allocates.
    static const size_t ALLOC_SIZE = 0x3e0;

    /**
     * Takes the shaders and resources of `arg`, binds the resource's samplers, reads the material's render
     * infos, shader options and user data, and registers its extra-material row.
     */
    explicit ModelMaterial(const CreateArg& arg);
    ~ModelMaterial();
    /** How the material is drawn over what is behind it, an element::BlendType. */
    s32 getDrawType() const;
    /** Whether the material's shader archive is "layerd_tracing_paper". */
    bool isLayeredTracingPaper() const;
    /** Whether the material's shading model is "bubble_blower". */
    bool isBubbleBlower() const;
    /** The name of the material's shading model. */
    std::string getShadingModelName() const;
    /** The name of the material's shader archive. */
    std::string getShaderArchiveName() const;
    /** m_DrawType values (DRAW_TYPE_DEFAULT: use m_DefaultDrawType). */
    enum DrawType : s32 {
        DRAW_TYPE_DEFAULT = -1,
        DRAW_TYPE_OPAQUE = 0,
        DRAW_TYPE_DEPTH_WRITE_TRANSLUCENT = 2,  // DefaultObj::setDepthWriteTranslucentOpacity
        // The others as in element::BlendType.
    };
    /** m_DefaultDrawType values, from the "blend" render info (an int render info gives the value itself). */
    enum Blend : u32 {
        BLEND_OPAQUE = 0,       // "opaque", an empty render info, or none
        BLEND_TRANSLUCENT = 1,  // "blend" (keeps depth writes) and "trans" (without)
        BLEND_OTHER = 2,        // any other string
        BLEND_MUL = 3,          // "mul"
        BLEND_ADD_MUL = 13,     // "addmul"
        BLEND_G_TRANS = 14,     // "g_trans"
    };
    /** m_CullMode values, from the "culling" render info. */
    enum CullMode : s32 {
        CULL_NONE = 0,   // "none" (any string but "b..." and "f..."), or the int 2
        CULL_FRONT = 1,  // "front", or the int 1
        CULL_BACK = 2,   // "back", the int 0, an empty render info, or none
    };
    /** m_PostProcessType values. */
    enum PostProcessType : s32 {
        POST_PROCESS_DEFAULT = 0,
        POST_PROCESS_TYPE_A = 1,  // options type_a "1", type_b "0"
        // options type_a "0", type_b "1"; also any "no_post_process" render info when the
        // shader has no type_a / type_b pair
        POST_PROCESS_TYPE_B = 2,
    };
    /** m_CameraType values, from the "camera_type" render info. */
    enum CameraType : s32 {
        CAMERA_TYPE_NONE = 0,      // no render info
        CAMERA_TYPE_OWN = 1,       // a non-zero value: the material draws with its own camera
        CAMERA_TYPE_DEFAULT = 2,   // the value 0
    };
    /** m_RenderPath values: the path the material is drawn by, also the element::COLLECT_* of its elements. */
    enum RenderPath : s32 {
        RENDER_PATH_DEFERRED = 1,  // the G-buffer (COLLECT_DEFAULT)
        RENDER_PATH_FORWARD = 2,   // forward, after the deferred scene (COLLECT_LAYER)
        RENDER_PATH_CAMERA = 8,    // the camera-type path (CAMERA_TYPE_OWN; COLLECT_PERSPECTIVE_2D)
    };

    /** Whether `drawType`, a Blend, draws the material as translucent. */
    static bool IsTranslucentDrawType(u32 drawType) {
        switch (drawType) {
        case BLEND_TRANSLUCENT:
        case BLEND_OTHER:
        case BLEND_MUL:
        case BLEND_ADD_MUL:
        case BLEND_G_TRANS:
            return true;
        default:
            return false;
        }
    }

    // The shader of each ModelShaderType (null where the material has none).
    std::array<std::shared_ptr<Shader>, MODEL_SHADER_TYPE_COUNT> m_Shaders;  // 0x000
    const nn::g3d::ResMaterial* m_Res;  // 0x240
    // The shader of the material's resource.
    const nn::g3d::ResShaderAssign* m_ShaderAssign;  // 0x248
    // The sampler of the resource bound to each sampler of the default shader, -1 for none.
    s32 m_SamplerSlots[16];  // 0x250
    u32 m_DefaultDrawType = BLEND_OPAQUE;  // 0x290: the material's own draw type (Blend)
    // Clear for a BLEND_TRANSLUCENT material that writes no depth.
    bool m_WritesDepth = true;  // 0x294
    u8 pad_295[0x298 - 0x295];
    // CullMode (gfx::grass::GrassModel picks its rasterizer and program by it).
    s32 m_CullMode = CULL_BACK;  // 0x298
    s32 m_DrawType = DRAW_TYPE_DEFAULT;  // 0x29c: a DrawType (chr::SetDrawType, SetDefaultDrawType)
    // The name of the model the material belongs to.
    std::string m_ModelName;  // 0x2a0
    s32 m_PostProcessType = POST_PROCESS_DEFAULT;  // 0x2b8: PostProcessType
    s32 m_CameraType = CAMERA_TYPE_NONE;  // 0x2bc: CameraType
    // The shader option alpha_test is "1": the material is cut out by alpha (gfx::grass::GrassModel
    // takes the alpha-test half of its programs).
    bool m_UsesAltProgram = false;  // 0x2c0
    u8 pad_2c1[0x2c4 - 0x2c1];
    s32 m_RenderPath = RENDER_PATH_DEFERRED;  // 0x2c4: a RenderPath
    // The slot of the material's settings in the renderer's table (ExtraMaterials::add returns it);
    // calcModelWorld hands it to the shapes' constants.
    s32 m_SettingSlot = 0;  // 0x2c8
    // The material's row of the renderer's extra-material table: its key is the resource, its name
    // "<model>-<material>", the rest comes from the use_extra / ext_* render infos.
    ExtraMaterials::Entry m_Extra;  // 0x2d0
};
static_assert(offsetof(ModelMaterial, m_SamplerSlots) == 0x250, "ModelMaterial layout");
static_assert(offsetof(ModelMaterial, m_CullMode) == 0x298, "ModelMaterial layout");
static_assert(offsetof(ModelMaterial, m_ModelName) == 0x2a0, "ModelMaterial layout");
static_assert(offsetof(ModelMaterial, m_PostProcessType) == 0x2b8, "ModelMaterial layout");
static_assert(offsetof(ModelMaterial, m_UsesAltProgram) == 0x2c0, "ModelMaterial layout");
static_assert(offsetof(ModelMaterial, m_RenderPath) == 0x2c4, "ModelMaterial layout");
static_assert(offsetof(ModelMaterial, m_SettingSlot) == 0x2c8, "ModelMaterial layout");
static_assert(offsetof(ModelMaterial, m_Extra) == 0x2d0, "ModelMaterial layout");
static_assert(sizeof(ModelMaterial) == ModelMaterial::ALLOC_SIZE, "ModelMaterial size");
static_assert(sizeof(ModelMaterial::CreateArg) == 0x260, "ModelMaterial::CreateArg layout");
static_assert(offsetof(ModelMaterial::CreateArg, m_ModelName) == 0x258, "ModelMaterial::CreateArg layout");

/**
 * DefaultObj::m_Materials: a vector of owning pointers whose elements read as plain ones (`m_Materials[i]`
 * gives the ModelMaterial*).
 */
class MaterialList : public std::vector<std::unique_ptr<ModelMaterial>> {
public:
    ModelMaterial* operator[](size_t index) const {
        return std::vector<std::unique_ptr<ModelMaterial>>::operator[](index).get();
    }
};
static_assert(sizeof(MaterialList) == 0x18, "MaterialList size");

/** An owning pointer of DefaultObj that its users read as a plain one. */
template <class T, class D = std::default_delete<T>>
class OwnedPtr : public std::unique_ptr<T, D> {
public:
    using std::unique_ptr<T, D>::unique_ptr;
    using std::unique_ptr<T, D>::operator=;
    operator T*() const { return this->get(); }
};

/** DefaultObj::m_Shapes, read like MaterialList. */
class ShapeList : public std::vector<std::unique_ptr<Shape>> {
public:
    Shape* operator[](size_t index) const { return std::vector<std::unique_ptr<Shape>>::operator[](index).get(); }
};

/** Hands the pools of a model's own pool set back to the manager and deletes the set. */
struct MemoryPoolSetDeleter {
    void operator()(MemoryPoolSet* pools) const;
};

/**
 * DefaultObj::m_WorldSphere: a bounding sphere that starts at the origin with no radius (the constructor
 * writes the centre and the radius, not the padding after them).
 */
struct WorldSphere : nn::g3d::Sphere {
    WorldSphere() {
        center = {};
        radius = 0.0f;
    }
    WorldSphere& operator=(const nn::g3d::Sphere& sphere) {
        nn::g3d::Sphere::operator=(sphere);
        return *this;
    }
};

/** One of the model's stencil shadows (0x1c bytes; chr::SetStencilShadow*). */
struct StencilShadow {
    StencilShadow() : m_InvertsLength(false) {}
    /** The shape of the shadow, from the "ShadowType" of the bone. */
    enum Kind : s32 {
        KIND_BOX,       // "ShadowType" 3
        KIND_CIRCLE,    // 4
        KIND_ELLIPSE,   // 2
        KIND_RICH_BOX,  // 5
        KIND_COUNT,
    };
    bool m_Kinds[KIND_COUNT] = {};  // 0x00: the one of the bone is set
    // The shadow is cast the other way: DefaultObj::calcView hands -m_Length on.
    u32 m_InvertsLength : 8;  // 0x04
    u32 pad_5 : 24;
    s32 m_BoneIndex;           // 0x08: the bone the shadow follows
    f32 m_Length = 6.0f;       // 0x0c: 0.5 to 1000
    f32 m_Darkness = 0.5f;     // 0x10: 0 to 1
    f32 m_Blur = 0.5f;         // 0x14: 0 to 1
    f32 m_Radius = 0.0f;       // 0x18: at least 0
};

/**
 * One of the model's lights (0x70 bytes; DefaultObj::m_Lights). A bone's "pointLight" or "spotLight" user
 * data makes one handle valid; the other stays empty.
 */
struct ModelLight {
    PointLight m_PointLight;  // 0x00
    SpotLight m_SpotLight;    // 0x20
    lct::Locator* m_Locator = nullptr;  // 0x40: on the light's bone
    // The bone's name without its "Lct_" prefix (empty for an old "PointLight" bone); the light
    // itself is named "<model>.<bone>".
    std::string m_Name;  // 0x48
    u32 m_NameHash = 0;  // 0x60: crc32 of m_Name (0 with no name)
    f32 m_Fade = 1.0f;     // 0x64: 0 (out) to 1 (in)
    f32 m_FadeStep = 0.0f;  // 0x68: added each frame
};
static_assert(sizeof(ModelLight) == 0x70, "ModelLight size");
static_assert(offsetof(ModelLight, m_Name) == 0x48, "ModelLight layout");
static_assert(offsetof(ModelLight, m_Fade) == 0x64, "ModelLight layout");

/** The constants of one shape's draw (ShapeDraw::m_Params; only what the components set is mapped). */
struct ShapeParams {
    // The clip of the shape: the plane (PlaneClipComponent) or the fill colour and its use
    // (OceanClipComponent).
    f32 m_ClipParams[4];  // 0x00
    // Three values for the components' effects: the grey-scale rate (UiGrayScaleComponent) or
    // the fog range (MeshFogComponent).
    f32 m_EffectParams[3];  // 0x10
    s32 m_MaterialSlot;     // 0x1c: the material's ModelMaterial::m_SettingSlot
    u8 pad_20[0x50 - 0x20];
};
static_assert(offsetof(ShapeParams, m_MaterialSlot) == 0x1c, "ShapeParams layout");

/** The shape's constants as its buffers hold them: the start of ShapeParams. */
struct ShapeParamBlock {
    f32 m_ClipParams[4];    // 0x00
    f32 m_EffectParams[3];  // 0x10
    s32 m_MaterialSlot;     // 0x1c
};
static_assert(offsetof(ShapeParamBlock, m_MaterialSlot) == 0x1c, "ShapeParamBlock layout");

/** What the GPU writes into a sample-count buffer (a counter query's 16 bytes). */
struct SampleCountBlock {
    u64 m_SampleCount;  // 0x00
    u64 pad_08;
};
static_assert(sizeof(SampleCountBlock) == 0x10, "SampleCountBlock layout");

/** The draw data of one of the model's shapes (DefaultObj::m_ShapeDraws; the size is not known). */
struct ShapeDraw {
    /** Sets up the shape's sample-count buffers in `memory`. */
    void initializeQuery(MemoryPoolSet* pools);
    /** Allocates the constants and gives them a 0x20-byte double buffer of `memory`, cleared. */
    void initializeParams(MemoryPoolSet* pools);
    ~ShapeDraw();

    // The sample counts the GPU writes for the shape drawn as the silhouette's visibility source:
    // samples that pass the depth test and samples that fail it (updateQueryResults).
    UniformBuffer m_VisibleSamples;  // 0x000
    UniformBuffer m_HiddenSamples;   // 0x0a0
    bool m_CountsSamples = false;    // 0x140
    u8 pad_141[0x148 - 0x141];
    std::unique_ptr<ShapeParams> m_Params;  // 0x148: the copy the constant buffers are written from
    UniformBuffer m_ParamBuffer;  // 0x150: the shape's constants
    // Frames left in which m_Params is written to the constant buffers (2 after a change).
    s32 m_ParamsWriteCount = 0;  // 0x1f0
};
static_assert(offsetof(ShapeDraw, m_ParamsWriteCount) == 0x1f0, "ShapeDraw layout");

/**
 * What calcView is given: its first field picks the query (gfx::TracingPaperObj and gfx::models::ExtObj
 * gather the bounding boxes of shapes in one).
 */
struct CalcViewArg {
    /** m_Type values. */
    enum Type : s32 {
        // The boxes of the shapes that cast the sun's shadow (any of the four asks for all of them).
        TYPE_CASTER_BOUNDS = 1,
        TYPE_CASTER_BOUNDS_7 = 7,
        TYPE_CASTER_BOUNDS_8 = 8,
        TYPE_CASTER_BOUNDS_9 = 9,
        // The stencil shadows of one StencilShadow::Kind.
        TYPE_STENCIL_ELLIPSE = 2,
        TYPE_STENCIL_BOX = 3,
        TYPE_STENCIL_CIRCLE = 4,
        TYPE_STENCIL_RICH_BOX = 5,
        // The shadow bones of the shapes of Shape::DRAW_PASS_SHADOW_10 and _11.
        TYPE_SHADOW_DRAW_PASS_10 = 10,
        TYPE_SHADOW_DRAW_PASS_11 = 11,
        // The boxes and shadow bones of a paper shadow's shapes.
        TYPE_PERA_SHADOW = 12,
    };

    CalcViewArg() = default;
    CalcViewArg(const CalcViewArg&) = default;
    CalcViewArg(CalcViewArg&&) = default;
    CalcViewArg& operator=(const CalcViewArg&) = default;
    // FAKE: noinline: the original calls it.
    __attribute__((noinline)) CalcViewArg& operator=(CalcViewArg&&) = default;

    /** Grows the bounds by `box` and keeps the box in the list unless the list is off. */
    void addBox(const nn::g3d::Aabb& box) {
        if (!m_SkipsBoxList) {
            m_Boxes.emplace_back(box);
        }
        m_HasBounds = true;
        m_Bounds.min._v = vminq_f32(box.min._v, m_Bounds.min._v);
        m_Bounds.max._v = vmaxq_f32(box.max._v, m_Bounds.max._v);
    }
    /** Adds the matrix of a box, or its shadow length, alone. */
    inline void addBoxMtx(const nn::util::MatrixRowMajor4x3fType& mtx) { m_BoxMtxs.emplace_back(mtx); }
    inline void addBoxLength(f32 length) { m_BoxLengths.emplace_back(length); }
    /**
     * Adds the box of a shape placed by `mtx`, with the length, darkness, blur and
     * radius of its shadow.
     */
    void addShapeBox(const nn::g3d::Aabb& box, const nn::util::MatrixRowMajor4x3fType& mtx, f32 length,
                     f32 darkness, f32 blur, f32 radius);

    s32 m_Type = 1;  // 0x00
    bool m_HasBounds = false;  // 0x04: a box was added
    u8 pad_05[0x10 - 0x05];
    nn::g3d::Aabb m_Bounds;  // 0x10: around every box added
    std::vector<nn::g3d::Aabb> m_Boxes;  // 0x30
    std::vector<nn::util::MatrixRowMajor4x3fType> m_BoxMtxs;  // 0x48: what addShapeBox placed each box by
    // A value per matrix of m_BoxMtxs: the stencil shadow's length (negative: cast the other way). For
    // TYPE_SHADOW_DRAW_PASS_10 and _11: 0 for a shape of DRAW_PASS_SHADOW_10, 1 for one of _11.
    std::vector<f32> m_BoxLengths;        // 0x60
    // What addShapeBox is given besides the box, one value per matrix of m_BoxMtxs: the shadow's
    // darkness, blur and radius (StencilShadow's).
    std::vector<f32> m_BoxDarkness;      // 0x78
    std::vector<f32> m_BoxBlurs;         // 0x90
    std::vector<f32> m_BoxRadii;         // 0xa8
    s32 m_Count = 0;                     // 0xc0: Unknown: only moved with the rest
    bool m_SkipsBoxList = false;  // 0xc4: the boxes are not kept
    // The caster bounds leave out the scenery (DefaultObj::isScenery).
    bool m_SkipsScenery = false;  // 0xc5

    /** Empties the bounds and every list. */
    void reset() {
        m_HasBounds = false;
        m_Count = 0;
        m_Boxes.clear();
        m_BoxMtxs.clear();
        m_Bounds.min = {{FLT_MAX, FLT_MAX, FLT_MAX, 0.0f}};
        m_Bounds.max = {{-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f}};
        m_BoxLengths.clear();
        m_BoxDarkness.clear();
        m_BoxBlurs.clear();
        m_BoxRadii.clear();
    }
};

/**
 * A model of the game: an nn::g3d model with its transform, animations, locators, lights, stencil shadows and
 * components. collect gives the draw elements of its shapes to the pass that asks; the rest of the settings
 * decide which shapes those are and which shader they get.
 */
class DefaultObj : public ModelObj {
public:
    /**
     * What the model is built from (0x28 bytes, built on the stack by the callers; mapped from
     * wld::base::ModelUnit's constructor).
     */
    struct CreateArg {
        const char* m_Name;               // 0x00
        const void* m_File;               // 0x08: the model resource's file (wld::res::ResModel)
        const void* m_Option;             // 0x10: null from wld::base::Model
        u32 m_Flags;                      // 0x18: 0 from wld::base::Model
        MemoryPoolSet* m_MemoryPoolSet;   // 0x20: the scene's
    };
    /** The lights of a model's setup (a loaded file; see gfx/light_base.h). */
    typedef gfx::LightSetting LightSetting;

    DefaultObj(Manager& manager, SceneObj* scene, const CreateArg& arg);
    ~DefaultObj() override;
    /** Releases the model's textures, then ModelObj::destroy. */
    bool destroy() override;
    void calcWorld() override;
    void drawShapes(CommandBuffer& buffer, s32 count) override;
    bool collect(element::Manager& manager, CollectType type) const override;
    void calcView(const void* view) override;
    bool isShapeVisible(s32 shapeIndex) const override;
    nn::util::MatrixRowMajor4x3fType getShapeMatrix(s32 shapeIndex) const override;
    const char* getShapeBoneName(s32 shapeIndex) const override;
    float32x4_t getShapeBoundingSphere(s32 shapeIndex) const override;
    bool isScenery() const override;
    u32 getTriangleCount() const override;
    s32 getShapeCount() const override;
    void* getResFile() const override;
    void* getG3dModel() override;
    /**
     * Updates the model for the frame: its animations (unless they already ran), then its lights, bounds and
     * level of detail.
     */
    void calc() override;
    void draw(CommandBuffer& buffer) override;  // (empty)
    /** Whether the model is a paper character (PeraChara). */
    virtual bool isPeraChara() const { return false; }
    /**
     * The steps of drawing one shape, each given what it was collected for (`type`; drawShapes gives
     * COLLECT_TYPE_DEFAULT) and the shape: its vertex data and matrices, its material's constants, and its
     * textures.
     */
    virtual void setupShape(CommandBuffer& buffer, CollectType type, s32 shapeIndex);
    virtual void bindMaterial(CommandBuffer& buffer, CollectType type, s32 shapeIndex);
    virtual void bindTextures(CommandBuffer& buffer, CollectType type, s32 shapeIndex);
    /**
     * Binds the shape's constants and draws its mesh at the level of detail; with `useLod` only the submeshes
     * in view are drawn when the manager asks for that.
     */
    virtual void drawShape(CommandBuffer& buffer, ModelShaderType shaderType, CollectType type, s32 shapeIndex,
                           bool useLod);

    /** Replaces the texture called `base` with the one called `sub`. */
    void replaceTexture(const char* base, const char* sub);

    /** Sets how strongly the material called `name` glows (0 to 10). */
    void setEmission(const char* name, f32 emission);
    void setEmissionAllMaterial(f32 emission);
    void setOpacity(const char* name, f32 opacity);
    void setBakeFade(const char* name, f32 bake_fade);
    void setParam0f(const char* name, f32 param);
    void setFakeHighlightAnisoSpin(const char* name, f32 rate);
    void setTranslucentOpacity(f32 opacity);
    void setDepthWriteTranslucentOpacity(f32 opacity);
    /** Gives shape `shapeIndex` image-based lighting textures of its own, each left as it is when null. */
    void setChangeIbl(s32 shapeIndex, const char* specular, const char* diffuse, const char* metalSpecular);
    /** Sets the effect parameters of shape `shapeIndex` and has them written to its constant buffers. */
    void setShapeEffectParams(s32 shapeIndex, f32 x, f32 y, f32 z) {
        ShapeDraw* draw = m_ShapeDraws[shapeIndex].get();
        draw->m_Params->m_EffectParams[0] = x;
        draw->m_Params->m_EffectParams[1] = y;
        draw->m_Params->m_EffectParams[2] = z;
        draw->m_ParamsWriteCount = 2;
    }
    /** Sets the clip parameters of shape `shapeIndex` and has them written to its constant buffers. */
    void setShapeClipParams(s32 shapeIndex, f32 x, f32 y, f32 z, f32 w) {
        ShapeDraw* draw = m_ShapeDraws[shapeIndex].get();
        draw->m_Params->m_ClipParams[0] = x;
        draw->m_Params->m_ClipParams[1] = y;
        draw->m_Params->m_ClipParams[2] = z;
        draw->m_Params->m_ClipParams[3] = w;
        draw->m_ParamsWriteCount = 2;
    }
    /** The draw data of shape `shapeIndex`, or null when the model has none or the index is out of range. */
    ShapeDraw* findShapeDraw(s32 shapeIndex) {
        if (m_ShapeDraws.size() == 0 || shapeIndex < 0 || shapeIndex >= m_G3dModel.GetShapeCount()) {
            return nullptr;
        }
        return m_ShapeDraws[shapeIndex].get();
    }
    /** Runs the animations now, unless they already ran this frame (calc then skips them once). */
    void calcAnimOnce() {
        if (!m_SkipsAnim) {
            calcAnim();
            m_SkipsAnim = true;
        }
    }
    /** Calls `func` with the name and settings of each light. */
    void forEachLight(const std::function<void(const std::string&, LightInfo&)>& func);

    /** Gives each light of the model the settings its namesake has in the light animation that plays. */
    void updateLightAnim();
    /**
     * Writes the constants of the shapes that have changed to their buffers (a step of calcModelWorld;
     * gfx::grass::GrassModel calls it alone).
     */
    void writeShapeParams();
    /**
     * Moves the bones that have locators, works out the model's matrices and moves the locators that follow a
     * bone.
     */
    void calcLocators();
    /** Places the model at `mtx`. */
    // FAKE: noinline: the original calls it where the compiler would inline it.
    __attribute__((noinline)) void setMatrix(const nn::util::MatrixRowMajor4x3fType& mtx);
    /** Does what setMatrix does, for wld::base::Model::calc. */
    // FAKE: a second copy without noinline, because the original inlines the function there.
    void setMatrixLate(const nn::util::MatrixRowMajor4x3fType& mtx);
    /**
     * Has the model cast a paper shadow (PeraShadowComponent, made if needed): always with `castsAlways`, else
     * only in the limit break mode.
     */
    void enablePeraShadow(bool castsAlways);
    /** Starts fade `type` (FADE_IN or FADE_OUT) on the model's ModelFadeComponent. */
    void startFade(s32 type);
    /**
     * Sets texture file `slot` (0 or 1) and binds its textures to the materials' samplers of the same name.
     */
    void setTextureFile(s32 slot, nn::gfx::ResTextureFile* file);
    /** The texture called `name` in the last of the texture files that has one, or an empty reference. */
    nn::g3d::TextureRef findTexture(const char* name);
    /** Makes the point and spot lights of the light file `setting` and starts its light animations. */
    void createLights(const LightSetting& setting);
    /** Whether a stencil shadow is cast and one of them is on a visible bone. */
    bool hasVisibleStencilShadow() const;
    /** Whether the model has a PeraShadowComponent that casts. */
    bool castsPeraShadow() const;

    /** m_FadeType values: what the model's ModelFadeComponent does. */
    enum FadeType : s32 {
        FADE_NONE = 0,
        FADE_IN = 1,
        FADE_OUT = 2,
        FADE_LOCKED = 3,            // no fade starts (chr::LockModelFade)
        FADE_ORIGINAL_OPACITY = 4,  // chr::EnableModelFade_OriginalOpacity
    };
    /** m_DisplayType values: how the model is shown. */
    enum DisplayType : s32 {
        DISPLAY_TYPE_DEFAULT = 0,
        DISPLAY_TYPE_NEAR_HIDE = 1,  // mobj::IsNearHide
        DISPLAY_TYPE_LAYER = 2,  // chr::ChangeLayer
        DISPLAY_TYPE_PHOTO = 3,  // chr::ChangeDisplayTypeToPhoto
        DISPLAY_TYPE_OCEAN_CLIP = 4,  // chr::ChangeDisplayTypeToOceanClip
        DISPLAY_TYPE_PLANE_CLIP = 5,  // chr::SetPlaneClipLessThan
        DISPLAY_TYPE_COLOR_METAL = 6,  // as coloured metal (gfx::ColorMetalEffectRenderer)
        DISPLAY_TYPE_LOD_FADE = 12,  // the LodChangeComponent fades between two levels of detail
    };
    /** m_BoundingType values. */
    enum BoundingType : s32 {
        BOUNDING_TYPE_DEFAULT = 1,
        BOUNDING_TYPE_DYNAMIC = 2,
        BOUNDING_TYPE_ANIM = 3,   // the box of the animation's bounding table
        BOUNDING_TYPE_FIXED = 4,  // m_FixedBounds
    };
    /** m_PlayerSilhouette values: which silhouette the model takes part in. */
    enum Silhouette : s32 {
        SILHOUETTE_NONE = 0,
        SILHOUETTE_EVENT = 0xfe,   // the event silhouette (nothing found sets it)
        SILHOUETTE_PLAYER = 0xff,  // the player's
    };
    /** m_UpdateOptimizeMode values: what a hidden model leaves out (chr::UpdateOptimizeMode_*). */
    enum UpdateOptimizeMode : s32 {
        UPDATE_OPTIMIZE_NONE = 0,
        UPDATE_OPTIMIZE_SKELETON = 1,
        UPDATE_OPTIMIZE_WORLD_ONLY = 2,
    };
    // The m_MenuDrawMode and m_DisplayType the pause menu gives its models.
    static const s32 MENU_DRAW_MODE = 3;
    static const s32 DISPLAY_TYPE_MENU_STONE = 13;
    // m_ReflectionFlags bits.
    static const u32 REFLECTION_FLAG_FACE_TARGET = 0x10;  // chr::SetReflectionFaceTarget
    /**
     * Which scenes draw a layer model (m_RenderPass): it becomes the collect type of the model's elements, an
     * element::COLLECT_* with the same value.
     */
    enum RenderPass : s32 {
        RENDER_PASS_LAYER = 2,
        RENDER_PASS_AFTER_PP = 4,     // the default
        RENDER_PASS_AFTER_2D = 0x10,  // chr::RenderPassAfter2D
        // ui::model::ChangeLayer_Ldr, ChangeLayer_AfterPP2D and ChangeLayer_AfterPPLate.
        RENDER_PASS_LDR = 0x20,
        RENDER_PASS_AFTER_PP_2D = 0x40,
        RENDER_PASS_CAPTURE_UI = 0x80,  // the off-screen keyboard's
        RENDER_PASS_AFTER_PP_LATE = 0x200,
    };

    /** Moves the model to `pos` and, when that changed its transform, has its locators recomputed. */
    void setTranslate(const nn::util::Vector3fType& pos) {
        m_Translate->set(pos);
        if (!m_LocatorChanged && m_Srt->m_IsDirty) {
            m_LocatorChanged = true;
        }
    }

    /** Steps the model's animations and works out its skeleton; ui::Layer calls it when it adds a locator. */
    void calcAnim();
    /** The locator on bone `boneIndex`, made if there is none yet; its holders count goes up. */
    lct::Locator* addLocator(s32 boneIndex);

private:
    /**
     * Draws shape `shapeIndex` as an element collected for `type` with model shader `shaderType`: its setup,
     * material, textures and components, then drawShape (the function collect's draw lambdas call).
     */
    void drawElement(CommandBuffer& buffer, ModelShaderType shaderType, CollectType type, s32 shapeIndex);
    /**
     * The model shader that shape `shapeIndex` is drawn with when it is collected for `collect` and drawn
     * with `type`: MODEL_SHADER_AUTO lets the model choose, MODEL_SHADER_BASE gives its default shader.
     */
    ModelShaderType resolveShaderType(ModelShaderType type, CollectType collect, s32 shapeIndex);

    /** The material called `name`, or null. */
    nn::g3d::MaterialObj* findMaterial(const char* name);

protected:
    /**
     * Moves the model's lights with their bones, works out the model's bounds and chooses its level of detail
     * (a step of calc).
     */
    void calcAttachments();

private:
    void calcModelWorld();
    void updateQueryResults();

    /**
     * The constructor's setup steps: the draw settings and shaders of each material of `res`, and the
     * components the shapes' render categories and the materials' user data ask for.
     */
    void _createMaterials(nn::g3d::ResModel* res);
    void _createComponents();
    /**
     * Parts of _createComponents: the component of the "ui" materials, the aurora coating and the ones after
     * them.
     */
    void _createUiGrayScale();
    void _createAuroraCoating(s32 shapeIndex);
    /**
     * Makes the g3d model object and the memory pools of its buffers (the first of the constructor's other
     * steps, in the order it runs them).
     */
    void _initializeModel();
    /** A gfx::Shape for every shape of the resource. */
    void _createShapes();
    /** The draw data of every shape. */
    void _createShapeDraws();
    /** The batched models of the archive's graphics objects (grass). */
    void _createBatchObjs(const CreateArg& arg);
    /** The point and spot lights of the bones that ask for one. */
    void _createBoneLights();
    /** The stencil shadows of the bones that ask for one. */
    void _createStencilShadows();
    /** The samplers the materials' "ExtraSampler" user data adds. */
    void _createExtraSamplers();
    /** The materials' "resolution" shader parameter, from their "Thickness" and "PeraSize". */
    void _setResolutionParams();
    /** The GPU addresses of the skeleton's matrix palettes. */
    void _setupSkeletonBlockAddresses();

public:
    bool m_MaskFromGfxFilter;  // 0x5d0 (chr::MaskFromGfxFilter)
    u8 pad_5d1[0x5d8 - 0x5d1];
    Renderer* m_Renderer;  // 0x5d8: the manager's
    fs::ResFile* m_File;  // 0x5e0: the archive the model is from (CreateArg::m_File), or null
    GobjFile* m_GobjFile;  // 0x5e8: the archive's graphics objects, or null
    // The g3d file the model was built from; its name names the render object.
    nn::g3d::ResFile* m_G3dFile;  // 0x5f0
    void* m_ResFile;  // 0x5f8: the model's resource file
    /** The model's resource file, as the type it is. */
    nn::g3d::ResModel* resModel() const { return static_cast<nn::g3d::ResModel*>(m_ResFile); }
    nn::g3d::ModelObj m_G3dModel;  // 0x600
    u8 pad_g3d[0x690 - 0x600 - sizeof(nn::g3d::ModelObj)];
    // The scene's pools the model takes its GPU memory from when they have room (CreateArg).
    MemoryPoolSet* m_SharedPools;  // 0x690
    // The pools the model's GPU buffers come from (m_SharedPools, or a set of the model's own,
    // owned); the components take their uniform buffers from it.
    OwnedPtr<MemoryPoolSet, MemoryPoolSetDeleter> m_BufferMemory;  // 0x698
    OwnedPtr<Srt> m_Srt;  // 0x6a0: the model's transform (eft::SrtBind copies its world matrix)
    SrtOrderMtx43* m_Matrix;  // 0x6a8: the transform's matrix order (eft::ModelEmitter sets it)
    SrtOrderRotateVec3* m_Rotate;  // 0x6b0: the transform's rotation order
    SrtOrderVec3* m_Translate;  // 0x6b8: the transform's translation order

    bool m_LocatorChanged;  // 0x6c0: a locator was moved or shown (the chr locator natives)
    u8 pad_6c1[0x6c4 - 0x6c1];
    s32 m_BoundingType;  // 0x6c4 (BOUNDING_TYPE_*; gmap::SetBoundingTypeDefault, SetBoundingTypeDynamic)
    u8 pad_6c8[0x6d0 - 0x6c8];
    nn::g3d::Aabb m_FixedBounds;  // 0x6d0: the box of BOUNDING_TYPE_FIXED
    // calcAttachments left the model's bounds as they were (the box of a fixed bounding type, or no
    // recalculation needed).
    bool m_BoundsKept;  // 0x6f0
    bool m_SilhouetteVisibilitySource;  // 0x6f1 (chr::SetSilhouetteVisibilitySource)
    u8 pad_6f2[0x700 - 0x6f2];
    // The character's hit size, while it is the silhouette's visibility source.
    nn::util::Vector3f m_SilhouetteSize;  // 0x700
    // setTextureFile's slots; findTexture looks through them in turn.
    nn::gfx::ResTextureFile* m_TextureFiles[4];  // 0x710
    s32 m_UpdateOptimizeMode;   // 0x730: UPDATE_OPTIMIZE_*
    bool m_SkipFrustumCulling;  // 0x734
    u8 pad_735[0x740 - 0x735];
    // The model's bounding sphere in the world, when it has one (AfterReflectionComponent::calc
    // tests it against the reflection camera).
    bool m_HasWorldSphere;           // 0x740
    u8 pad_741[0x750 - 0x741];
    WorldSphere m_WorldSphere;   // 0x750
    nn::g3d::Aabb m_WorldBounds;  // 0x770: calcWorld's box around the shapes
    nn::util::Vector3fType m_WorldCenter;  // 0x790: m_WorldSphere's centre, kept by calcWorld
    OwnedPtr<ModelAnimSet> m_AnimSet;  // 0x7a0: owned (deleted by the destructor)
    OwnedPtr<LightAnimSet> m_LightAnim;  // 0x7a8: while set, chr::FadeInLight and FadeOutLight do nothing
    OwnedPtr<lct::Manager> m_Locators;  // 0x7b0
    // Per material, its "ExtraSampler" samplers by sampler index (empty without the user data).
    std::vector<std::unordered_map<s32, std::shared_ptr<ExtraSampler>>> m_ExtraSamplers;  // 0x7b8
    MaterialList m_Materials;  // 0x7d0: one per g3d material (_createMaterials fills it)
    ShapeList m_Shapes;  // 0x7e8: one per shape of the resource model
    std::vector<std::unique_ptr<ShapeDraw>> m_ShapeDraws;  // 0x800: one per g3d shape
    // The GPU addresses of the skeleton's matrix palette (its two calculation buffers), and of
    // each g3d shape's two shape blocks (0 for a block not set up).
    u64 m_SkeletonBlockAddresses[2];  // 0x818
    std::vector<std::array<u64, 2>> m_ShapeBlockAddresses;  // 0x828
    s32 m_CalcBufferIndex;  // 0x840: the g3d buffer calcModelWorld writes (0 and 1 in turn)
    bool m_SkipsAnim;  // 0x844: calc skips the animations once (cleared by calc)
    u8 pad_845[0x848 - 0x845];
    u32 m_TriangleCount;  // 0x848: of all shapes at the highest level of detail
    s32 m_LodLevel;        // 0x84c: the submesh level drawn (clamped per shape)
    s32 m_PreviousLodLevel;  // 0x850: the level the model fades from
    s32 m_LodRequest;  // 0x854: the level wanted by the owner (wld::fld::mobj::Mobj::update), -1 for none
    s32 m_MaxLodCount;  // 0x858: the most levels of detail of a shape (m_LodLevel is kept below it)
    u8 pad_85c[0x860 - 0x85c];
    std::vector<s32> m_ShapeLodCounts;  // 0x860: the levels of each shape
    // The batched models ("GrassGroup") the graphics-object manager made for the model's shapes;
    // destroy hands them back.
    std::vector<BatchObj*> m_BatchObjs;  // 0x878
    s32 m_DisplayType;            // 0x890: DISPLAY_TYPE_*
    s32 m_RenderPass;             // 0x894: RENDER_PASS_*
    bool m_CastShadow;            // 0x898
    bool m_CastOmniShadow;        // 0x899
    bool m_CastStencilShadow;     // 0x89a
    bool m_ReceiveStencilShadow;  // 0x89b
    u8 pad_89c[0x8a0 - 0x89c];
    std::vector<StencilShadow> m_StencilShadows;  // 0x8a0
    s32 m_PlayerSilhouette;  // 0x8b8: SILHOUETTE_*
    // calcView takes m_ViewBounds in place of the shapes' boxes while set.
    bool m_HasViewBounds;  // 0x8bc
    u8 pad_8bd[0x8c0 - 0x8bd];
    nn::g3d::Aabb m_ViewBounds;  // 0x8c0
    std::vector<ModelLight> m_Lights;  // 0x8e0
    // calc calls updateLightAnim every frame while it is set and a light animation plays. Nothing in
    // the game sets it, so it is always false.
    bool m_UpdatesLightAnim;  // 0x8f8
    bool m_IsScenery;  // 0x8f9: a map or a battle stage; keeps the static shadows of its "StaticShadow" shapes
    u8 pad_8fa[0x900 - 0x8fa];
    ModelShaderType m_DefaultShaderType;  // 0x900: resolveShaderType's for type 0
    // The model shader (a ModelShaderType) of a model shown as a layer; MODEL_SHADER_AUTO chooses it by the
    // render pass. ui::model::SetBaseToChangeLayer clears it to MODEL_SHADER_BASE.
    void* m_ChangeLayerBase;  // 0x908
    s32 m_FadeType;  // 0x910: a FADE_*
    s32 m_PrevFadeType;  // 0x914
    bool m_UsesAltShadowShader;  // 0x918: MODEL_SHADER_MODEL_FADE is drawn as MODEL_SHADER_MODEL_FADE_GI
    // Tested by collect with the pass's own condition; true from the constructor.
    bool m_CollectEnabled;  // 0x919
    // calcView places the stencil shadows by their bone's bind scale and world position only.
    bool m_StencilShadowUpright;  // 0x91a
    u8 pad_91b[0x91c - 0x91b];
    mutable s32 m_CollectCount;  // 0x91c: collect calls since the last calc
    bool m_IsWorldCalculated;    // 0x920: set by calcWorld, cleared by calc
    bool m_VisibilityAnimToScale;  // 0x921 (mobj::SetVisibilityAnimToScaleFlag)
    u8 pad_922[0x924 - 0x922];
    s32 m_TranslucencyRenderOrder;  // 0x924 (btl::unit::SetTranslucencyRenderOrder)
    // collect places the shapes that follow a locator by it while set; true from the constructor.
    bool m_ShapeLocatorsEnabled;  // 0x928
    u8 pad_929[0x92c - 0x929];
    u32 m_ReflectionFlags;  // 0x92c: REFLECTION_FLAG_*
    // Set to MENU_DRAW_MODE by the pause menu for its character and crystal-star models.
    s32 m_MenuDrawMode;  // 0x930
    // The data ends at 0x934 and the size is 0x940 (16-byte alignment): the subclasses put
    // members of their own from 0x934 on (PeraChara).
};
static_assert(sizeof(DefaultObj::CreateArg) == 0x28, "DefaultObj::CreateArg layout");
static_assert(offsetof(DefaultObj::CreateArg, m_MemoryPoolSet) == 0x20, "DefaultObj::CreateArg layout");

}  // namespace models

static_assert(offsetof(models::DefaultObj, m_File) == 0x5e0, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_SharedPools) == 0x690, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_BufferMemory) == 0x698, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_Rotate) == 0x6b0, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_ExtraSamplers) == 0x7b8, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_Materials) == 0x7d0, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_Shapes) == 0x7e8, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_SkeletonBlockAddresses) == 0x818, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_ShapeBlockAddresses) == 0x828, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_CalcBufferIndex) == 0x840, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_MaxLodCount) == 0x858, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_ShapeLodCounts) == 0x860, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_Lights) == 0x8e0, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_UpdateOptimizeMode) == 0x730, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_WorldBounds) == 0x770, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_AnimSet) == 0x7a0, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_ViewBounds) == 0x8c0, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_CollectEnabled) == 0x919, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_StencilShadowUpright) == 0x91a, "DefaultObj layout");
static_assert(offsetof(models::CalcViewArg, m_BoxLengths) == 0x60, "CalcViewArg layout");
static_assert(offsetof(models::CalcViewArg, m_SkipsScenery) == 0xc5, "CalcViewArg layout");
static_assert(offsetof(models::StencilShadow, m_BoneIndex) == 0x08, "StencilShadow layout");
static_assert(offsetof(models::DefaultObj, m_ShapeLocatorsEnabled) == 0x928, "DefaultObj layout");
static_assert(offsetof(models::DefaultObj, m_MenuDrawMode) == 0x930, "DefaultObj layout");

/** The component of type T (T::KIND), created and attached to the model when it has none yet. */
// FAKE: always_inline, and the component built in storage from a plain call of the global operator new, which
// is not known to return memory no other pointer reaches.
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

/** A new component of type T at T::KIND. */
template <class T>
inline T* ModelObj::addComponent() {
    // FAKE: placement new in the memory manager's storage: with `new T` the optimiser knows the component
    // aliases nothing and keeps the map's members in registers.
    T* component = new (mem::g_Manager->Alloc(sizeof(T), 0x10, 0)) T;
    m_Components.emplace(T::KIND, component);
    return component;
}

inline void OverWriteColorComponent::attach(models::DefaultObj* model) {
    m_Model = model;
    m_UniformBuffer.initialize(model->m_BufferMemory, CONSTANTS_SIZE);
    m_UniformBuffer.zero();
}

inline void ModelFadeComponent::attach(models::DefaultObj* model) {
    m_Model = model;
    m_Constants.initialize(model->m_BufferMemory, sizeof(nn::util::Float4));
    m_Constants.clear<nn::util::Float4>();
}

}  // namespace gfx
