#pragma once

// ui::Layer: one layout of the HUD (a "bfres" model under contents:/ that the layer loads, builds
// and animates). The class name comes from the RTTI of ui::hud::KeyModel::setup(ui::Layer*); it
// has no vtable. Its code is the run of functions at 0x71002e8800 (not decompiled yet; member
// names are invented, see NAME_PROVENANCE.md). Only the members the HUD code uses are mapped.

#include <arm_neon.h>

#include <cstring>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "math/vector.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "snd/handle_ptr.h"
#include "types.h"
#include "ui/sound_signal_target.h"
#include "ui/ui.h"

namespace msg {
class TextWriter;
}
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

// A model of a built layer (RTTI ui::BindModel; its destructor is 0x71002f09f8). It plays the
// sounds of its animations through a sound signal that follows it.
class BindModel {
public:
    // A model of `obj` with an identity transform (inlined into Layer::createModel).
    explicit BindModel(gfx::models::DefaultObj* obj);
    // Releases the sound signal and its target.
    virtual ~BindModel();

    // The locator on the bone called `name` of the model, or null; createLocator makes one.
    gfx::lct::Locator* findLocator(const char* name) { return m_Obj->m_Locators->findLocator(name); }
    gfx::lct::Locator* createLocator(const char* name) { return m_Obj->m_Locators->createLocator(name); }

    gfx::models::DefaultObj* m_Obj;  // 0x8
    float32x4_t m_Translate;         // 0x10
    float32x4_t m_Rotate;            // 0x20
    float32x4_t m_Scale;             // 0x30
    bool m_Visible;                  // 0x40
    u8 pad_41[0x44 - 0x41];
    u32 m_Unused44;                     // 0x44: zeroed by the layer, never read
    SoundSignalTarget* m_SignalTarget;  // 0x48: what the signal follows
    snd::Handle m_SoundSignal;          // 0x50: the snd::SoundSignal

    // Takes the handle by value: main's createModel keeps the returned handle in its own frame
    // slot (a by-value argument temporary has no lifetime markers, so no slot is shared).
    void setSoundSignal(snd::Handle signal) { m_SoundSignal = signal; }
};
static_assert(sizeof(BindModel) == 0x60, "BindModel layout");

// The text locator setup build() gives each part's "Txt_" node (0x71002e9fec; name invented).
void SetupTextUI(UI* ui, const UIModelData::Part* part);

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
    // Sets the text of node `node` from message `msgLabel` (0x71002ed60c).
    void setText(const char* node, const char* msgLabel);
    // The same with four texts for the message's values (0x71002ed6d4), and on node `node` of the
    // model on locator `part` (the layout's own when null; 0x71002edb3c).
    void setText(const char* node, const char* msgLabel, const char* text0, const char* text1,
                 const char* text2, const char* text3);
    void setText(const char* part, const char* node, const char* msgLabel, const char* text0,
                 const char* text1, const char* text2, const char* text3);
    // Prints message `msgLabel` at (x, y) of node `node`, and message `msgLabel2` (if any) on the
    // line below (0x71002ee8cc).
    // FAKE: the parameter order of the two floats is a guess.
    void setText(const char* node, const char* msgLabel, const char* msgLabel2, f32 x, f32 y);
    // The four-text setText and its `part` form, printed from (x, y) (0x71002eea08, 0x71002eee68).
    void setText(const char* node, const char* msgLabel, const char* text0, const char* text1,
                 const char* text2, const char* text3, f32 x, f32 y);
    // The `part` form takes (x, y) after the message label: main copies the floats before the
    // texts at entry.
    void setText(const char* part, const char* node, const char* msgLabel, f32 x, f32 y, const char* text0,
                 const char* text1, const char* text2, const char* text3);
    // setPartText with one value for the message (0x71002ee678).
    void setPartText(const char* part, const char* node, const char* msgLabel, s32 value);
    // The same with the node as a path, "part/node" for a node of the model on locator `part`
    // (0x71002ef348).
    void setText(const std::string& node, const std::string& msgLabel);
    // Sets the text of node `node` of the model on locator `part` (null: the layout's own model)
    // from message `msgLabel` (0x71002ee00c).
    void setPartText(const char* part, const char* node, const char* msgLabel);
    // The same with up to four values for the message (0x71002ee3b0).
    void setPartText(const char* part, const char* node, const char* msgLabel, s32 value0, s32 value1,
                     s32 value2, s32 value3);
    // Stops and deletes the animation on channel `index`, of the layout (0x71002ec9dc) or of the
    // part on locator `lct` (0x71002ecaa8).
    void removeAnime(s32 index);
    void removeAnime(const char* lct, s32 index);
    // The model on the locator called `lct`; it must exist.
    BindModel* getPartModel(const char* lct) {
        std::map<gfx::lct::Locator*, BindModel*>::iterator it = m_PartModels.begin();
        while (std::strcmp(lct, it->first->m_Name) != 0) {
            ++it;
        }
        return it->second;
    }
    // Sets the text of node `node` ("part/node" as in setText) from message `msgLabel` with one
    // value (0x71002eff70), or with the print starting at `origin`, the two print options and
    // the style `style` (0x71002efaac).
    void setText(const std::string& node, const std::string& msgLabel, s32 value);
    void setTextBox(const std::string& node, const std::string& msgLabel, math::Vec3 origin,
                    s32 option0, s32 option1, const std::string& style);
    // Turns the model on locator `node` (null: the layout's own model) towards the field's
    // camera (0x71002f044c).
    void setBillboard(const char* node);
    // Clips the layout between the two locators (0x71002ed488).
    void setScissor(const char* top, const char* bottom);
    // Runs the layout for a frame (0x71002eadd8).
    void update();
    // Puts layer `child` on locator `locator` of this layout (0x71002f056c).
    void attach(const char* locator, Layer* child, math::Vec3 offset = math::Vec3Static::Zero());

    // Defined in src/ui/layer.cpp: main unrolled the loops over arrays of layers while the
    // constructor was still a call, and inlined it at link time.
    Layer();

    // Releases what the layer held and starts loading layout `name` under `root` in `scene`.
    // Defined in src/ui/layer.cpp and inlined at link time, like the constructor.
    void setup(const char* name, SceneNode* root, gfx::SceneObj* scene, bool visible = true);

    // Calls `onLoaded` once the layout is built (0x71002e9964).
    void setOnLoaded(const std::function<void()>& onLoaded);

    // The locator node of the scene called `name` on the layout's model (0x71002eac04), or on the
    // model on locator `part` (0x71002eac9c; null: the layout's own model).
    UI* findUI(const char* name);
    UI* findUI(const char* part, const char* name);
    // The model on locator `part` (0x71002ec2fc).
    BindModel* findPartModel(const char* part);
    // Whether the animation on channel `channel` of the model on locator `part` has ended, true
    // when there is none (0x71002ebec4).
    bool isPartAnimEnd(const char* part, s32 channel);
    // Shows every part and both scissor objects again (0x71002ec7c4); refresh() hides them.
    void show();
    // The place of locator `lct` of the model on locator `part`, or of locator `part` of the
    // layout when `lct` is null; zero when there is none (0x71002ec818).
    const nn::util::Vector3f& getLocatorPos(const char* part, const char* lct);
    // Queues animation `name` on channel `channel` of the layout (0x71002eced8).
    void queueAnim(const char* name, s32 channel);
    // The name of the animation on channel `channel` of the model on locator `part`, "" when
    // there is none (0x71002ecf90).
    const char* getPartAnimName(const char* part, s32 channel);
    // Puts the animation on channel `channel` at `frame` (0x71002ed080) or at its end
    // (0x71002ed1cc), on the layout or on the model on locator `part` (0x71002ed0dc,
    // 0x71002ed22c); sets the speed of a part's animation (0x71002ed3b8).
    void setAnimFrame(s32 channel, f32 frame);
    void setAnimSpeed(s32 channel, f32 speed);
    void setPartAnimFrame(const char* part, s32 channel, f32 frame);
    void setAnimEnd(s32 channel);
    void setPartAnimEnd(const char* part, s32 channel);
    void setPartAnimSpeed(const char* part, s32 channel, f32 speed);

    // Hides every part and both scissor objects. A part's flags are its model's
    // gfx::RenderObj::m_HideFlags (DefaultObj + 0x68, its RenderObj base being at 0x10).
    void refresh() {
        for (const std::unique_ptr<BindModel>& part : m_Parts) {
            part->m_Obj->m_HideFlags |= gfx::RenderObj::HIDE_BY_LAYER;
        }
        if (m_ScissorTop != nullptr) {
            m_ScissorTop->m_Flags |= OBJECT_DIRTY;
        }
        if (m_ScissorBottom != nullptr) {
            m_ScissorBottom->m_Flags |= OBJECT_DIRTY;
        }
    }

    // refresh() as a call: defined in src/ui/layer.cpp and inlined at link time, so that loops
    // over layers that hide them are unrolled as main's are.
    void hide();

    // The layout is built and none of its model's hide flags is set.
    bool isShown() const { return m_Model != nullptr && !m_Model->m_Obj->isHidden(); }

    // isShown() as a call: defined in src/ui/layer.cpp and inlined at link time (as hide()), so that a
    // loop skipping hidden layers has one skip edge while its unit is optimised.
    // FAKE: a second name for isShown, defined in another file.
    bool isVisible() const;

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

    // The locator node called `name` on `model`.
    UI* findUI(BindModel* model, const char* name);

    // Makes the model of layout file `file` (0x71002ea6f0; name invented).
    std::unique_ptr<BindModel> createModel(fs::File* file);

    // Prints `text` (or `label` then `text`) on node `node` ("part/node" for a part's) from
    // `pos`, within width and height (0x71002ef6d8; name and parameter names invented).
    void printText(const std::string& node, const std::string& text, math::Vec3 pos, s32 width,
                   s32 height, const char* label);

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
    // The models of the layout's parts, the layout's own model first; owned.
    std::vector<std::unique_ptr<BindModel> > m_Parts;  // 0x68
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
static_assert(sizeof(Layer::Attachment) == 0x40, "Layer::Attachment layout");
static_assert(offsetof(Layer::Attachment, m_Offset) == 0x30, "Layer::Attachment layout");
static_assert(sizeof(Layer::AnimRequest) == 0x38, "Layer::AnimRequest layout");
static_assert(offsetof(Layer::AnimRequest, m_Channel) == 0x30, "Layer::AnimRequest layout");

}  // namespace ui
