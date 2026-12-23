#pragma once

// gfx::element: the draw elements that models collect each frame (ModelObj::collect) and that
// the render objects pick and sort with std::function<bool(const gfx::element::Element*)>
// filters (main's RTTI), and the lists the scenes pick them into. Only the parts the decompiled
// code reads are mapped; the names are invented (NAME_PROVENANCE.md).

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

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

// A step of a render pass (RTTI names the type in element::Manager's draw hook and depth-stencil setup). Only the value
// the hooks compare is named; its name is provisional.
enum SubRenderPass : s32 {
    SUB_RENDER_PASS_DEPTH = 1,
};

namespace element {

// A pointer to the object that made an element, with the object's type.
class Owner {
public:
    // The object, if it is a T.
    template <class T>
    T* get() const {
        return m_Type == &typeid(T) ? static_cast<T*>(m_Object) : nullptr;
    }

    void* m_Object;                // 0x00
    const std::type_info* m_Type;  // 0x08
};
static_assert(sizeof(Owner) == 0x10, "Owner layout");
static_assert(offsetof(Owner, m_Type) == 0x8, "Owner layout");

// Draws an element's model.
typedef std::function<void(CommandBuffer&, ModelShaderType)> DrawFunc;

class Element {
public:
    // Where the element goes in the scenes' draw order: 0 for the opaque ones, 1 and 2 for the
    // blended ones by blend type, last (0xff) the elements with other render flags. Only inlined
    // copies exist (ThinLTO imports it into the scenes' sort functions).
    u32 getBlendRank() const;

    // m_Flags: the element is drawn into gfx::post::Bloom's mask.
    static const u8 FLAG_BLOOM_MASK = 1 << 5;
    // m_FilterFlags: the element is drawn into gfx::GlowFilter's stencil mask.
    static const u8 FILTER_FLAG_GLOW = 1 << 6;
    // m_FilterFlags: the element takes no sun shadow (gfx::ShadowReceiver's mask; provisional name).
    static const u8 FILTER_FLAG_NO_SUN_SHADOW = 1 << 7;

    const char* m_Name = nullptr;  // 0x00: the model's render object name, or null
    s32 m_CollectType = 1;  // 0x08: what the element was collected for (1, 2, 0x100 are seen)
    // How the element blends: 0 for an opaque element; the scenes' sorts put 1 before 2-4 and 6,
    // 5 with the opaque ones.
    s32 m_BlendType = 0;    // 0x0c
    DrawFunc m_Draw;    // 0x10: draws the element's model
    s32 m_Pass = 2;     // 0x40: ElementArg::m_Pass; the cull mode the rasterizer state is given
    // The scenes read the word as render flags (only elements with none but 0x08, 0x40 and one of
    // 0x20 or 0x80 are sorted by their blend type, the others after every such element);
    // gfx::DepthShadowObj reads its low byte as a signed layer, negative for the elements it
    // always skips.
    union {
        u32 m_RenderFlags = 0;  // 0x44
        s8 m_Layer;         // 0x44
    };
    s32 m_Group = 0;    // 0x48: ElementArg::m_Group
    s32 m_ShaderType = 0;  // 0x4c: the model shader the element draws with
    // The scenes and gfx::ReflectionObj test bits of the word; gfx::GlowFilter reads its second
    // byte.
    union {
        u32 m_Flags = 0;  // 0x50
        struct {
            u8 pad_50;         // 0x50
            u8 m_FilterFlags;  // 0x51
        };
    };
    f32 m_Depth = 0.0f;  // 0x54: the sort key
    bool m_IsSorted = true;  // 0x58: ElementArg::m_IsSorted; draw step 1 skips the others
    s32 m_SortOrder = -1;  // 0x5c: the forward scenes draw the higher orders first
    s32 m_Priority = 0;    // 0x60: the default scene draws the lower priorities first
    u8 pad_64[0x68 - 0x64];
    Owner m_Owner = {};  // 0x68
    u8 pad_78[0x80 - 0x78];
};
static_assert(sizeof(Element) == 0x80, "Element layout");
static_assert(offsetof(Element, m_ShaderType) == 0x4c, "Element layout");
static_assert(offsetof(Element, m_Owner) == 0x68, "Element layout");

typedef std::function<bool(const Element*)> Filter;
typedef std::function<bool(const Element*, const Element*)> Compare;

// The first part of an ElementArg: the element's name and how it is drawn (0x28 bytes).
// ElementArg's constructor value-initialises it (one 0x28-byte zeroing before the fields are set).
struct ElementArgHead {
    const char* m_Name;   // 0x00: the model's render object name; Element 0x00
    s32 m_CollectType;    // 0x08: Element::m_CollectType
    s32 m_SubType;        // 0x0c: Element 0x0c
    s32 m_Pass;           // 0x10: Element 0x40
    s32 m_Priority;       // 0x14: Element 0x44
    s32 m_Group;          // 0x18: Element 0x48
    s32 m_ShaderType;     // 0x1c: Element::m_ShaderType
    s32 m_Flags;          // 0x20: Element::m_Flags
    s32 pad_24;           // 0x24: zeroed with the rest, never read
};
static_assert(sizeof(ElementArgHead) == 0x28, "ElementArgHead layout");
static_assert(offsetof(ElementArgHead, m_Flags) == 0x20, "ElementArgHead layout");

// The second part of an ElementArg: where the element sorts (0x10 bytes, its padding a member so
// the value-initialisation zeroes all 16 bytes).
struct ElementArgDepth {
    const math::Vec3* m_Position;  // 0x00: the point the depth is measured to, if any
    f32 m_Depth;                   // 0x08: the depth without a position
    bool m_IsSorted;               // 0x0c: Element 0x58
    u8 pad_35[3];                  // 0x0d
};
static_assert(sizeof(ElementArgDepth) == 0x10, "ElementArgDepth layout");
static_assert(offsetof(ElementArgDepth, m_IsSorted) == 0xc, "ElementArgDepth layout");

// What a model's collect gives Manager::add for one element (0x50 bytes; copied into the
// Element, where the offsets differ). The constructor is out of line (element_manager.cpp): main
// zeroes both parts, then stores every default after them, the zero ones included; inlined only
// at the link, the stores keep MemCpyOpt from folding the zeroing into one block
struct ElementArg : ElementArgHead, ElementArgDepth {
    ElementArg();

    s32 m_SortIndex;   // 0x38: Element 0x5c
    s32 m_SortOffset;  // 0x3c: Element 0x60
    Owner m_Owner;     // 0x40: Element::m_Owner
};
static_assert(offsetof(ElementArg, m_Priority) == 0x14, "ElementArg layout");
static_assert(offsetof(ElementArg, m_Position) == 0x28, "ElementArg layout");
static_assert(offsetof(ElementArg, m_SortIndex) == 0x38, "ElementArg layout");
static_assert(offsetof(ElementArg, m_Owner) == 0x40, "ElementArg layout");
static_assert(sizeof(ElementArg) == 0x50, "ElementArg layout");

// FAKE: a filter or compare lambda turned into its std::function by a function template with a
// deduced return type, which clang instantiates (and mangles with the lambda's type) while the
// caller is parsed. Main numbers such lambdas before the file's other lambdas, the order this
// gives. The filter is taken by value: a filter lambda with padding (VirtualScene::draw's [this,
// i]) built in a loop otherwise keeps the previous iteration's padding bits.
template <class F>
auto MakeFilter(F filter) {
    return Filter(static_cast<F&&>(filter));
}
template <class F>
auto MakeCompare(F&& compare) {
    return Compare(static_cast<F&&>(compare));
}

class List;

class Manager {
public:
    // Adds an element drawn by `draw` (0x71002439f8).
    void add(DrawFunc&& draw, const ElementArg& arg);
    // How a manager is built (passed to the constructor).
    struct InitArg {
        bool m_Flag;                // 0x00: kept at 0x8a0; its use is not traced
        s32 m_FrontFace;            // 0x04: of the rasterizer states
        bool m_DisablesDepthClip;   // 0x08
        s32 m_Capacity;             // 0x0c: the number of elements
        const char* m_Name;         // 0x10
    };

    explicit Manager(const InitArg& arg);  // 0x7100241624
    ~Manager();                            // 0x7100241f84

    // Gathers the elements `filter` accepts into the picked list and returns their number
    // (0x7100242e98).
    s32 pickup(const Filter& filter, s32 mode);
    // The same, then sorts the picked list with `compare` (0x7100243054).
    s32 pickup(const Filter& filter, const Compare& compare);
    // Picks every element, sorted with `compare`, and returns their number (0x7100243224).
    s32 pickupAll(const Compare& compare);
    // Gathers the elements `filter` accepts into `list`, sorts them with `compare` and returns
    // their number (0x71002433b4).
    s32 pickup(List* list, const Filter& filter, const Compare& compare) const;
    // The same, sorted farthest first. Only inlined copies exist: every caller imports it at
    // link time, and its sort (0x7100244040) is local to element_manager.cpp.
    s32 pickup(List* list, const Filter& filter) const;
    // The same without a sort: `list` keeps the manager's order. Only inlined copies exist.
    s32 pickupUnsorted(List* list, const Filter& filter) const;
    // Draws the picked elements with model shader `shaderType`; returns how many were drawn
    // (0x7100243498).
    s32 drawPicked(CommandBuffer& buffer, s32 shaderType, u64 flags);
    // The same on the worker pool when the manager is parallel (0x71002436b8; provisional name).
    void drawPickedParallel(CommandBuffer& buffer, s32 shaderType, u64 flags);
    // The body of the two worker threads of a parallel manager: each draws its half of the
    // picked elements into its own command buffer when drawPickedParallel starts it
    // (0x71002437b4; the argument is a TaskArg).
    static void drawTask(void* arg);
    void setDrawStep(s32 step) { m_DrawStep = step; }
    // Sets the blend, rasterizer and depth-stencil states `element` needs after `previous` (null
    // for the first element drawn); `stateMask` bits 0-2 skip one of the three (0x71002411f0).
    // Sets the blend state of `element` in state set `variant` (inlined into applyStates).
    // FAKE: always_inline, and the index read before the choice.
    __attribute__((always_inline)) inline void setBlendState(CommandBuffer& buffer, const Element* element,
                                                             s32 variant) const;
    void applyStates(CommandBuffer& buffer, const Element* element, const Element* previous, s32 stateMask,
                     s32 drawStep, s32 variant) const;

    s32 m_Capacity;       // 0x00: the size of m_Elements
    std::string m_Name;   // 0x08: InitArg::m_Name
    std::unique_ptr<Element[]> m_Elements;  // 0x20: what the models collected
    std::vector<const Element*> m_Picked;  // 0x28: what the last pickup chose, in draw order
    // A list drawPickedParallel draws in place of the picked elements, if set.
    const List* m_List;   // 0x40
    s32 m_ElementCount;   // 0x48
    // The camera's view times its projection, for view mode 0 (set by SceneObj::_update).
    nn::util::FloatRowMajor4x4 m_ViewProjMtx;  // 0x4c
    bool m_DrawsAll;  // 0x8c: drawPicked draws every element; cleared by each pickup
    u8 pad_8d[0x90 - 0x8d];
    // The states of a draw, one set per variant (List::draw chooses it).
    static const s32 VARIANT_COUNT = 3;
    static const s32 BLEND_STATE_COUNT = 15;
    static const s32 BLEND_STATE_OPAQUE = 0;
    // Main builds and destroys each row through std::array's constructor and destructor
    // (0x7100243ef8, 0x7100243f84), so the rows are likely std::array in the original.
    mutable std::array<nn::gfx::BlendState, BLEND_STATE_COUNT> m_BlendStates[VARIANT_COUNT];  // 0x90
    // Changed in place for each element: the cull mode, the depth and stencil tests.
    mutable nn::gfx::RasterizerState m_RasterizerStates[VARIANT_COUNT];      // 0x798
    mutable nn::gfx::DepthStencilState m_DepthStencilStates[VARIANT_COUNT];  // 0x828
    // How the elements are viewed: 0 with the camera's matrices, 1 from the camera's eye, 2 for an
    // orthographic scene (set by the scenes' calc; provisional name).
    s32 m_ViewMode;  // 0x87c
    // The camera's eye, for view mode 1 (set by SceneObj::_update).
    nn::util::Vector3fType m_Eye;  // 0x880
    // The step of the scene's drawing in progress (SceneObj::drawMain sets 1, then 2); copied
    // into the lists picked from the manager (provisional name).
    s32 m_DrawStep;  // 0x890
    // What drawPickedParallel hands the worker threads: the state mask and the model shader.
    s32 m_TaskStateMask;   // 0x894
    u64 m_TaskShaderType;  // 0x898
    bool m_IsParallel;  // 0x8a0: InitArg::m_Flag; drawPickedParallel splits the draw into tasks
    // The command buffers the worker threads record into ("element_%d").
    static const s32 TASK_COUNT = 2;
    CommandBuffer* m_TaskBuffers[TASK_COUNT];  // 0x8a8
    // A worker thread's argument.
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
    // Sets up the depth-stencil state of an element instead of the manager's own rules, when set.
    std::function<void(SubRenderPass, nn::gfx::DepthStencilState&, const Element*, const Element*, bool)>
        m_DepthStencilSetup;  // 0xcb0
    // The state the setup function is given, instead of the variant's.
    nn::gfx::DepthStencilState* m_DepthStencilOverride;  // 0xce0
    u8 pad_ce8[0xcf0 - 0xce8];
    // Called for each element drawn (wld::GfxObj sets one on the field's 2D scene; provisional
    // name).
    std::function<void(CommandBuffer&, const Element*, SubRenderPass)> m_DrawHook;  // 0xcf0
};
static_assert(offsetof(Manager, m_Threads) == 0x8e8, "element::Manager layout");
static_assert(offsetof(Manager, m_StartEvents) == 0xc68, "element::Manager layout");
static_assert(offsetof(Manager, m_DrawHook) == 0xcf0, "element::Manager layout");
static_assert(sizeof(Manager::InitArg) == 0x18, "Manager::InitArg layout");
static_assert(offsetof(Manager::InitArg, m_Name) == 0x10, "Manager::InitArg layout");
static_assert(sizeof(Manager::TaskArg) == 0x10, "Manager::TaskArg layout");
static_assert(offsetof(Manager::TaskArg, m_Manager) == 0x8, "Manager::TaskArg layout");

// The elements a scene picked from a manager, in draw order.
class List {
public:
    // Appends `element` (0x7100240f74).
    void add(const Element* element);
    // Draws the elements with the manager's state set `variant` and model shader `shaderType`;
    // returns how many were drawn (0x710024109c).
    s32 draw(CommandBuffer& buffer, s32 variant, s32 stateMask, u64 shaderType) const;
    void setDrawStep(s32 step) { m_DrawStep = step; }

    // FAKE: the global operator new's body as a class one (see eft::Emitter::operator new): main
    // still tests the owning pointer it has just cleared after allocating the list
    // (SceneObjOrthoClipZ's constructor), which the builtin `new` lets the optimiser skip.
    static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }

    std::vector<const Element*> m_Elements;  // 0x00
    const Manager* m_Manager = nullptr;  // 0x18: the manager the elements were picked from
    s32 m_DrawStep = 0;                  // 0x20: the manager's when they were picked
    bool m_IsDrawn = false;              // 0x24: cleared by each pickup (provisional name)
};
static_assert(sizeof(List) == 0x28, "List layout");
static_assert(offsetof(List, m_IsDrawn) == 0x24, "List layout");

}  // namespace element
}  // namespace gfx
