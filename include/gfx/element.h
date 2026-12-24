#pragma once

// gfx::element: the draw elements that models collect each frame (ModelObj::collect) and that the render
// objects pick and sort with std::function<bool(const gfx::element::Element*)> filters, and the lists the
// scenes pick them into.

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

#include "gfx/render_category.h"
#include "mem/manager.h"
#include "math/vector.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "nn/os/os_LightEvent.h"
#include "nn/os/os_Thread.h"
#include "nn/os/os_ThreadLocalStorage.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"

namespace gfx {

class CommandBuffer;
enum ModelShaderType : u64;

/** What a scene draws of its elements at once: everything, or their depth first and then their colours. */
enum SubRenderPass : s32 {
    SUB_RENDER_PASS_ALL = 0,
    SUB_RENDER_PASS_DEPTH = 1,
    SUB_RENDER_PASS_COLOR = 2,  // where the depth is the one SUB_RENDER_PASS_DEPTH left
};

namespace element {

/** A pointer to the object that made an element, with the object's type. */
class Owner {
public:
    /** The object, if it is a T. */
    template <class T>
    T* get() const {
        return m_Type == &typeid(T) ? static_cast<T*>(m_Object) : nullptr;
    }

    void* m_Object;                // 0x00
    const std::type_info* m_Type;  // 0x08
};
static_assert(sizeof(Owner) == 0x10, "Owner layout");
static_assert(offsetof(Owner, m_Type) == 0x8, "Owner layout");

/** Draws an element's model. */
typedef std::function<void(CommandBuffer&, ModelShaderType)> DrawFunc;

/**
 * Which scenes draw an element (one bit in Element::m_CollectType): a scene picks the elements whose bit is in
 * its m_CollectMask. A layer model chooses the bit itself (models::DefaultObj::RenderPass). The names follow
 * the scenes wld::GfxObj::initialize makes.
 */
static const s32 COLLECT_DEFAULT = 1;                 // the 3D scenes, which fill the G-buffer
static const s32 COLLECT_LAYER = 2;                   // the forward scenes
static const s32 COLLECT_AFTER_PP = 4;                // "fldAfterPP", "btlAfterPP": after the post effects
static const s32 COLLECT_PERSPECTIVE_2D = 8;          // "fldPerspective2d", "btlPerspective2d"
static const s32 COLLECT_AFTER_2D = 0x10;             // "btl3dAfter2d"
static const s32 COLLECT_LDR = 0x20;                  // "fldLdr", "btlLdr"
static const s32 COLLECT_AFTER_PP_2D = 0x40;          // "fld2DAfterPP"
static const s32 COLLECT_CAPTURE_UI = 0x80;           // drawn into the captures by gfx::CaptureImageUI
static const s32 COLLECT_AFTER_REFLECTION = 0x100;    // "AfterReflection"
static const s32 COLLECT_AFTER_PP_LATE = 0x200;       // "AfterPPLate"
static const s32 COLLECT_COMBINE_ALBEDO = 0x400;      // gfx::TracingPaperObj
// Every kind but COLLECT_COMBINE_ALBEDO: the mask of the 2D and off-screen scenes.
static const s32 COLLECT_ALL = 0x3ff;

/** What a draw of elements leaves as it is (the state masks of Manager::drawPicked and List::draw). */
enum StateMask : s32 {
    KEEP_BLEND = 1 << 0,
    KEEP_RASTERIZER = 1 << 1,
    KEEP_DEPTH_STENCIL = 1 << 2,
    KEEP_BLEND_AND_DEPTH = KEEP_BLEND | KEEP_DEPTH_STENCIL,
};

/**
 * How an element is mixed with the picture behind it (Element::m_BlendType). The materials give it
 * (models::ModelMaterial::getDrawType).
 */
enum BlendType : s32 {
    BLEND_TYPE_OPAQUE = 0,
    BLEND_TYPE_TRANSLUCENT_DEPTH_WRITE = 1,  // translucent, and its material writes the depth
    BLEND_TYPE_TRANSLUCENT = 2,
    BLEND_TYPE_OTHER = 3,  // the material's "blend" names none of the known kinds
    BLEND_TYPE_MUL = 4,
    BLEND_TYPE_ADD_MUL = 5,
    BLEND_TYPE_G_TRANS = 6,
};

/**
 * What an element writes into the stencil where it is drawn (Element::m_RenderFlags); later passes tell by it
 * what a pixel belongs to. models::DefaultObj::collect sets most of them.
 */
enum RenderFlag : s32 {
    RENDER_FLAG_AFTER_REFLECTION = 0x08,  // the element is COLLECT_AFTER_REFLECTION
    RENDER_FLAG_STENCIL_SHADOW = 0x10,    // casts a stencil shadow, or takes none
    RENDER_FLAG_OMNI_SHADOW = 0x20,       // casts shadows from the point and spot lights
    RENDER_FLAG_CHARA = 0x40,             // a paper character
    RENDER_FLAG_SCENERY = 0x80,           // the map or a battle stage
    // The elements of RENDER_CATEGORY_IGNORE_PAPER_WATER_FILTER and AFTER_UI, which are drawn last.
    RENDER_FLAGS_LAST = 2,
};

/** How the depth test and write of an element are forced (chr::SetDepthRWType). The names are invented. */
enum DepthMode : s32 {
    DEPTH_MODE_BY_BLEND = 0,  // as the element's kind and blend type ask
    DEPTH_MODE_NO_TEST = 1,
    DEPTH_MODE_READ = 2,  // tested, not written
    DEPTH_MODE_READ_WRITE = 3,
};

/** One thing to draw this frame: a shape of a model, with the states it needs and its place in the order. */
class Element {
public:
    /**
     * Where the element goes in the scenes' draw order: 0 for the opaque ones, 1 and 2 for the blended ones
     * by blend type, last (0xff) the elements with other render flags.
     */
    u32 getBlendRank() const;

    // m_Flags: the element is drawn into gfx::post::Bloom's mask.
    static const u8 FLAG_BLOOM_MASK = 1 << 5;
    // m_FilterFlags: the element is drawn into gfx::GlowFilter's stencil mask.
    static const u8 FILTER_FLAG_GLOW = 1 << 6;
    // m_FilterFlags: the element takes no sun shadow (gfx::ShadowReceiver's mask).
    static const u8 FILTER_FLAG_NO_SUN_SHADOW = 1 << 7;

    const char* m_Name = nullptr;  // 0x00: the model's render object name, or null
    s32 m_CollectType = COLLECT_DEFAULT;  // 0x08: COLLECT_*
    // A BLEND_TYPE_*. The scenes' sorts put BLEND_TYPE_TRANSLUCENT_DEPTH_WRITE before the other blended ones
    // and BLEND_TYPE_ADD_MUL with the opaque ones.
    s32 m_BlendType = BLEND_TYPE_OPAQUE;  // 0x0c
    DrawFunc m_Draw;    // 0x10: draws the element's model
    s32 m_CullMode = 2;  // 0x40: a models::ModelMaterial::CullMode, here CULL_BACK
    // RENDER_FLAG_* bits. gfx::DepthShadowObj reads the low byte as a signed layer, negative for the elements
    // it always skips.
    union {
        u32 m_RenderFlags = 0;  // 0x44
        s8 m_Layer;         // 0x44
    };
    s32 m_DepthMode = DEPTH_MODE_BY_BLEND;  // 0x48: a DEPTH_MODE_*
    s32 m_RenderCategory = RENDER_CATEGORY_DEFAULT;  // 0x4c: a RENDER_CATEGORY_* value (render_category.h)
    // The shape's special mask (Shape::SPECIAL_MASK_*); gfx::GlowFilter reads its second byte.
    union {
        u32 m_Flags = 0;  // 0x50
        struct {
            u8 pad_50;         // 0x50
            u8 m_FilterFlags;  // 0x51
        };
    };
    f32 m_Depth = 0.0f;  // 0x54: the sort key
    // Drawn in the depth pass too (SUB_RENDER_PASS_DEPTH), so that the colour pass only has to match its depth.
    bool m_IsSorted = true;  // 0x58
    s32 m_SortOrder = -1;  // 0x5c: the forward scenes draw the higher orders first
    s32 m_Priority = 0;    // 0x60: the default scene draws the lower priorities first
    u8 pad_64[0x68 - 0x64];
    Owner m_Owner = {};  // 0x68
    u8 pad_78[0x80 - 0x78];
};
static_assert(sizeof(Element) == 0x80, "Element layout");
static_assert(offsetof(Element, m_RenderCategory) == 0x4c, "Element layout");
static_assert(offsetof(Element, m_Owner) == 0x68, "Element layout");

typedef std::function<bool(const Element*)> Filter;
typedef std::function<bool(const Element*, const Element*)> Compare;

/**
 * The first part of an ElementArg: the element's name and how it is drawn. ElementArg's constructor clears it
 * before the fields are set.
 */
struct ElementArgHead {
    const char* m_Name;   // 0x00: the model's render object name; Element 0x00
    s32 m_CollectType;    // 0x08: Element::m_CollectType
    s32 m_BlendType;      // 0x0c: these six are copied to the Element's members of the same name
    s32 m_CullMode;       // 0x10: a models::ModelMaterial::CullMode
    s32 m_RenderFlags;    // 0x14
    s32 m_DepthMode;      // 0x18
    s32 m_RenderCategory;  // 0x1c
    s32 m_Flags;          // 0x20
    s32 pad_24;           // 0x24: zeroed with the rest, never read
};
static_assert(sizeof(ElementArgHead) == 0x28, "ElementArgHead layout");
static_assert(offsetof(ElementArgHead, m_Flags) == 0x20, "ElementArgHead layout");

/** The second part of an ElementArg: where the element sorts. */
struct ElementArgDepth {
    const math::Vec3* m_Position;  // 0x00: the point the depth is measured to, if any
    f32 m_Depth;                   // 0x08: the depth without a position
    bool m_IsSorted;               // 0x0c: Element 0x58
    u8 pad_35[3];                  // 0x0d
};
static_assert(sizeof(ElementArgDepth) == 0x10, "ElementArgDepth layout");
static_assert(offsetof(ElementArgDepth, m_IsSorted) == 0xc, "ElementArgDepth layout");

/** What a model's collect gives Manager::add for one element. */
struct ElementArg : ElementArgHead, ElementArgDepth {
    ElementArg();

    s32 m_SortOrder;  // 0x38: these three too
    s32 m_Priority;   // 0x3c
    Owner m_Owner;    // 0x40
};
static_assert(offsetof(ElementArg, m_RenderFlags) == 0x14, "ElementArg layout");
static_assert(offsetof(ElementArg, m_Position) == 0x28, "ElementArg layout");
static_assert(offsetof(ElementArg, m_SortOrder) == 0x38, "ElementArg layout");
static_assert(offsetof(ElementArg, m_Owner) == 0x40, "ElementArg layout");
static_assert(sizeof(ElementArg) == 0x50, "ElementArg layout");

// FAKE: a template that only turns a lambda into its std::function; it keeps the numbering of the file's
// lambdas.
template <class F>
auto MakeFilter(F filter) {
    return Filter(static_cast<F&&>(filter));
}
template <class F>
auto MakeCompare(F&& compare) {
    return Compare(static_cast<F&&>(compare));
}

class List;

/** The elements the models of a scene collected this frame, and the part of them picked to be drawn next. */
class Manager {
public:
    /** What the depth of an element with a position is (m_ViewMode). The names are invented. */
    enum ViewMode : s32 {
        VIEW_MODE_MATRIX = 0,       // the depth m_ViewProjMtx projects the position to
        VIEW_MODE_EYE = 1,          // the square of its distance from m_Eye
        VIEW_MODE_ORTHOGRAPHIC = 2,  // its z
    };
    // Bit of pickup's `mode`: the picked elements are sorted, farthest first.
    static const s32 PICKUP_SORTED = 1 << 0;

    /** Adds an element drawn by `draw`. */
    void add(DrawFunc&& draw, const ElementArg& arg);
    /** How a manager is built (passed to the constructor). */
    struct InitArg {
        bool m_IsParallel;          // 0x00: drawPickedParallel splits the draw between two threads
        s32 m_FrontFace;            // 0x04: of the rasterizer states
        bool m_DisablesDepthClip;   // 0x08
        s32 m_Capacity;             // 0x0c: the number of elements
        const char* m_Name;         // 0x10
    };

    explicit Manager(const InitArg& arg);
    ~Manager();

    /**
     * Gathers the elements `filter` accepts into the picked list, farthest first with PICKUP_SORTED in `mode`,
     * and returns their number.
     */
    s32 pickup(const Filter& filter, s32 mode);
    /**
     * Gathers the elements `filter` accepts into the picked list, sorts it with `compare` and returns their
     * number.
     */
    s32 pickup(const Filter& filter, const Compare& compare);
    /** Picks every element, sorted with `compare`, and returns their number. */
    s32 pickupAll(const Compare& compare);
    /**
     * Gathers the elements `filter` accepts into `list`, sorts them with `compare` and returns their number.
     */
    s32 pickup(List* list, const Filter& filter, const Compare& compare) const;
    /** Gathers the elements `filter` accepts into `list`, farthest first, and returns their number. */
    s32 pickup(List* list, const Filter& filter) const;
    /** Gathers the elements `filter` accepts into `list` in the manager's order and returns their number. */
    s32 pickupUnsorted(List* list, const Filter& filter) const;
    /**
     * Draws the picked elements with model shader `shaderType` (a ModelShaderType), leaving alone the states
     * in `stateMask` (KEEP_*); returns how many were drawn.
     */
    s32 drawPicked(CommandBuffer& buffer, s32 stateMask, u64 shaderType);
    /**
     * Draws the picked elements. A parallel manager has its two worker threads record half of them each (or of
     * m_List's elements when that is set) and plays both halves into `buffer`; any other one leaves it to
     * drawPicked.
     */
    void drawPickedParallel(CommandBuffer& buffer, s32 stateMask, u64 shaderType);
    /**
     * The body of the two worker threads of a parallel manager: each draws its half of the picked elements
     * into its own command buffer when drawPickedParallel starts it (the argument is a TaskArg).
     */
    static void drawTask(void* arg);
    /** Sets what is drawn next, a SUB_RENDER_PASS_*. */
    void setDrawStep(s32 step) { m_DrawStep = step; }
    /** Sets the blend state of `element` in state set `variant`. */
    // FAKE: always_inline; the index is read before the choice.
    __attribute__((always_inline)) inline void setBlendState(CommandBuffer& buffer, const Element* element,
                                                             s32 variant) const;
    /**
     * Sets the blend, rasterizer and depth-stencil states `element` needs, only those that differ from the
     * `previous` element's, and none that `stateMask` names (KEEP_*).
     */
    void applyStates(CommandBuffer& buffer, const Element* element, const Element* previous, s32 stateMask,
                     s32 drawStep, s32 variant) const;

    s32 m_Capacity;       // 0x00: the size of m_Elements
    std::string m_Name;   // 0x08: InitArg::m_Name
    std::unique_ptr<Element[]> m_Elements;  // 0x20: what the models collected
    std::vector<const Element*> m_Picked;  // 0x28: what the last pickup chose, in draw order
    // A list drawPickedParallel draws in place of the picked elements, if set.
    const List* m_List;   // 0x40
    s32 m_ElementCount;   // 0x48
    // The camera's view times its projection, for VIEW_MODE_MATRIX (set by SceneObj::_update).
    nn::util::FloatRowMajor4x4 m_ViewProjMtx;  // 0x4c
    // drawPicked draws every element. Each pickup clears it and nothing sets it.
    bool m_DrawsAll;  // 0x8c
    u8 pad_8d[0x90 - 0x8d];
    // The states of a draw, one set per variant (List::draw chooses it).
    static const s32 VARIANT_COUNT = 3;
    static const s32 BLEND_STATE_COUNT = 15;
    // Where m_BlendStates has the state of each blend type (the blend modes of util::InitializeBlendState).
    static const s32 BLEND_STATE_OPAQUE = 0;
    static const s32 BLEND_STATE_TRANSLUCENT = 1;
    static const s32 BLEND_STATE_OTHER = 2;
    static const s32 BLEND_STATE_MUL = 3;
    static const s32 BLEND_STATE_ADD_MUL = 13;
    static const s32 BLEND_STATE_G_TRANS = 14;
    mutable std::array<nn::gfx::BlendState, BLEND_STATE_COUNT> m_BlendStates[VARIANT_COUNT];  // 0x90
    // Changed in place for each element: the cull mode, the depth and stencil tests.
    mutable nn::gfx::RasterizerState m_RasterizerStates[VARIANT_COUNT];      // 0x798
    mutable nn::gfx::DepthStencilState m_DepthStencilStates[VARIANT_COUNT];  // 0x828
    s32 m_ViewMode;  // 0x87c: a VIEW_MODE_*, set by the scenes' calc
    // The camera's eye, for VIEW_MODE_EYE (set by SceneObj::_update).
    nn::util::Vector3fType m_Eye;  // 0x880
    // The part of the scene's drawing in progress, a SUB_RENDER_PASS_*; copied into the lists picked from the
    // manager.
    s32 m_DrawStep;  // 0x890
    // What drawPickedParallel hands the worker threads: the state mask and the model shader.
    s32 m_TaskStateMask;   // 0x894
    u64 m_TaskShaderType;  // 0x898
    bool m_IsParallel;  // 0x8a0: InitArg::m_IsParallel
    // The command buffers the worker threads record into ("element_%d").
    static const s32 TASK_COUNT = 2;
    CommandBuffer* m_TaskBuffers[TASK_COUNT];  // 0x8a8
    /** A worker thread's argument. */
    struct TaskArg {
        s32 m_Index;         // 0x00
        Manager* m_Manager;  // 0x08
    };
    TaskArg m_TaskArgs[TASK_COUNT];  // 0x8b8
    std::unique_ptr<u8[]> m_TaskStacks[TASK_COUNT];  // 0x8d8: 1 MB each
    nn::os::ThreadType m_Threads[TASK_COUNT];  // 0x8e8
    // Signalled by drawPickedParallel to start a worker and by the worker when it is done.
    nn::os::LightEventType m_StartEvents[TASK_COUNT];  // 0xc68
    nn::os::LightEventType m_DoneEvents[TASK_COUNT];   // 0xc80
    bool m_IsRunning;  // 0xc98: cleared by the destructor to stop the workers
    // Holds each worker's index (drawTask reads it back to pick its half).
    nn::os::TlsSlot m_TaskSlot;  // 0xc9c
    s32 m_FrontFace;   // 0xca0: InitArg::m_FrontFace
    bool m_DepthTest;  // 0xca4: the elements are depth tested
    u8 pad_ca5[0xcb0 - 0xca5];
    /** Sets up the depth-stencil state of an element instead of the manager's own rules, when set. */
    std::function<void(SubRenderPass, nn::gfx::DepthStencilState&, const Element*, const Element*, bool)>
        m_DepthStencilSetup;  // 0xcb0
    // The state the setup function is given, instead of the variant's.
    nn::gfx::DepthStencilState* m_DepthStencilOverride;  // 0xce0
    u8 pad_ce8[0xcf0 - 0xce8];
    /** Called for each element drawn (wld::GfxObj sets one on the field's 2D scene). */
    std::function<void(CommandBuffer&, const Element*, SubRenderPass)> m_DrawHook;  // 0xcf0
};
static_assert(offsetof(Manager, m_Threads) == 0x8e8, "element::Manager layout");
static_assert(offsetof(Manager, m_StartEvents) == 0xc68, "element::Manager layout");
static_assert(offsetof(Manager, m_DrawHook) == 0xcf0, "element::Manager layout");
static_assert(sizeof(Manager::InitArg) == 0x18, "Manager::InitArg layout");
static_assert(offsetof(Manager::InitArg, m_Name) == 0x10, "Manager::InitArg layout");
static_assert(sizeof(Manager::TaskArg) == 0x10, "Manager::TaskArg layout");
static_assert(offsetof(Manager::TaskArg, m_Manager) == 0x8, "Manager::TaskArg layout");

/** The elements a scene picked from a manager, in draw order. */
class List {
public:
    /** Appends `element`. */
    void add(const Element* element);
    /**
     * Draws the elements with the manager's state set `variant` and model shader `shaderType`; returns how
     * many were drawn.
     */
    s32 draw(CommandBuffer& buffer, s32 variant, s32 stateMask, u64 shaderType) const;
    /** Sets what is drawn next, a SUB_RENDER_PASS_*. */
    void setDrawStep(s32 step) { m_DrawStep = step; }

    // FAKE: the global operator new written out as one of the class.
    static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }

    std::vector<const Element*> m_Elements;  // 0x00
    const Manager* m_Manager = nullptr;  // 0x18: the manager the elements were picked from
    s32 m_DrawStep = 0;                  // 0x20: the manager's when they were picked
    bool m_IsDrawn = false;  // 0x24: cleared by each pickup
};
static_assert(sizeof(List) == 0x28, "List layout");
static_assert(offsetof(List, m_IsDrawn) == 0x24, "List layout");

}  // namespace element
}  // namespace gfx
