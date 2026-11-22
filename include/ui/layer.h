#pragma once

// ui::Layer: one layout of the HUD (a "bfres" model under contents:/ that the layer loads, builds
// and animates). The class name comes from the RTTI of ui::hud::KeyModel::setup(ui::Layer*); it
// has no vtable. Its code is the run of functions at 0x71002e8800 (not decompiled yet; member
// names are invented, see NAME_PROVENANCE.md). Only the members the HUD code uses are mapped.

#include <arm_neon.h>

#include <functional>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "gfx/models/default_obj.h"
#include "math/vector.h"
#include "nn/util/util_Vector.h"
#include "types.h"
#include "ui/ui.h"

namespace fs {
class File;
}

namespace gfx {
class SceneObj;
namespace lct {
class Locator;
}
namespace models {
class DefaultObj;
}
}

namespace ui {

// The model a built layer shows (RTTI ui::BindModel; its destructor is 0x71002f09f8).
class BindModel {
public:
    virtual ~BindModel();

    gfx::models::DefaultObj* m_Obj;  // 0x8
    float32x4_t m_Translate;         // 0x10
    float32x4_t m_Rotate;            // 0x20
    float32x4_t m_Scale;             // 0x30
    bool m_Visible;                  // 0x40
};

class Layer {
public:
    // What a part of the layout points at: the flags a refresh sets live at 0x68.
    struct Object {
        u8 pad_0[0x68];
        u32 m_Flags;  // OBJECT_*
    };

    static const u32 OBJECT_DIRTY = 0x1;
    static const u32 OBJECT_PART_DIRTY = 0x4;

    ~Layer();  // 0x71002e8800

    // Releases the loaded layout (0x71002e8a9c).
    void finalize();
    // Starts loading the layout named m_Name (0x71002e94d8).
    void load();
    // Whether the layout finished loading (0x71002e9a04), and builds it once it has (0x71002ea1fc).
    bool isLoaded();
    void build();
    // Plays animation `name` on channel `channel` (0x71002ebd84), or on the part on locator
    // `part` (0x71002ebfa8).
    void playAnim(const char* name, s32 channel, bool force, bool sync, bool stop);
    void playPartAnim(const char* part, const char* name, s32 channel, bool force, bool sync, bool stop);
    // The locator named `name` in the layout (0x71002ec14c).
    gfx::lct::Locator* findLocator(const char* name);
    // Shows or hides the locator `lct` (0x71002ec3a8, 0x71002ec5bc).
    void showLocator(const char* lct);
    void hideLocator(const char* lct);
    // Sets the text of node `node` from message `msgLabel` and up to five values (0x71002ee15c).
    void setText(const char* node, const char* msgLabel, s32 value0, s32 value1, s32 value2, s32 value3,
                 s32 value4);
    // Turns the node `node` (null: the whole layout) towards the camera (0x71002f044c).
    void setBillboard(const char* node);
    // Clips the layout between the two locators (0x71002ed488).
    void setScissor(const char* top, const char* bottom);
    // Runs the layout for a frame (0x71002eadd8).
    void update();
    // Puts layer `child` on locator `locator` of this layout (0x71002f056c).
    void attach(const char* locator, Layer* child, math::Vec3 offset = math::Vec3Static::Zero());

    Layer() {}

    void setup(const char* name, SceneNode* root, gfx::SceneObj* scene, bool visible = true) {
        finalize();
        m_Root = root;
        m_Scene = scene;
        m_Name = name;
        m_Visible = visible;
        m_Model = nullptr;
        m_State = 0;
        load();
    }

    void setOnLoaded(const std::function<void()>& onLoaded) { m_OnLoaded = onLoaded; }

    // Marks every part and both scissor objects for a redraw. A part's flags are its model's
    // gfx::RenderObj::m_HideFlags (DefaultObj + 0x68, its RenderObj base being at 0x10).
    void refresh() {
        for (BindModel* part : m_Parts) {
            part->m_Obj->m_HideFlags |= OBJECT_PART_DIRTY;
        }
        if (m_ScissorTop != nullptr) {
            m_ScissorTop->m_Flags |= OBJECT_DIRTY;
        }
        if (m_ScissorBottom != nullptr) {
            m_ScissorBottom->m_Flags |= OBJECT_DIRTY;
        }
    }

    // A layer put on a locator of this one (attach).
    struct Attachment {
        Layer* m_Child;
        std::string m_Locator;  // 0x08
        bool m_IsAttached;      // 0x20
        u8 pad_21[0x30 - 0x21];
        math::Vec3 m_Offset;    // 0x30
    };

    // An animation played once the layout has built (the queue update() works through).
    struct AnimRequest {
        std::string m_Part;  // "" for the whole layout
        std::string m_Anim;  // 0x18
        s32 m_Channel;       // 0x30
    };

    std::list<std::unique_ptr<Attachment> > m_Attachments;  // 0x00
    SceneNode* m_Root = nullptr;       // 0x18
    gfx::SceneObj* m_Scene = nullptr;  // 0x20
    u64 pad_28 = 0;
    const char* m_Name = nullptr;      // 0x30
    bool m_Visible;                    // 0x38
    u8 pad_39[0x40 - 0x39];
    BindModel* m_Model = nullptr;      // 0x40: once built
    s32 m_State = 0;                   // 0x48
    u8 pad_4c[0x50 - 0x4c];
    std::vector<fs::File*> m_Files;    // 0x50: the layout's model files, while loading
    // The models of the layout's parts, the layout's own model first.
    std::vector<BindModel*> m_Parts;   // 0x68
    std::map<gfx::lct::Locator*, BindModel*> m_PartModels;  // 0x80: the models on its locators
    std::vector<AnimRequest> m_AnimQueue;                   // 0x98
    nn::util::MatrixRowMajor4x3f m_Matrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;  // 0xb0
    std::function<void()> m_OnLoaded;  // 0xf0
    Object* m_ScissorTop = nullptr;     // 0x120
    Object* m_ScissorBottom = nullptr;  // 0x128
    gfx::lct::Locator* m_ScissorTopLocator = nullptr;     // 0x130
    gfx::lct::Locator* m_ScissorBottomLocator = nullptr;  // 0x138
    // Freed by the destructor; nothing in the layer's own code fills it.
    std::vector<void*> m_Reserved;     // 0x140
    bool m_IsAttached = false;         // 0x158: put on another layer's locator
    // 0x159: build() makes a second pass over the model (DefaultObj + 0x5c0) when set.
    bool m_ExtraSetup = false;         // 0x159
    u8 pad_15a[0x160 - 0x15a];
};
static_assert(sizeof(Layer) == 0x160, "Layer layout");

}  // namespace ui
