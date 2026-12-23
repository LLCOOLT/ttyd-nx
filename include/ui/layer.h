#pragma once

// ui::Layer: one layout of the HUD (a "bfres" model under contents:/ that the layer loads, builds and
// animates). The class name comes from the RTTI of ui::hud::KeyModel::setup(ui::Layer*); it has no vtable.
// Member names are invented (NAME_PROVENANCE.md).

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
#include "gfx/models/scissor_obj.h"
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

/**
 * A model of a built layer (RTTI ui::BindModel; its destructor is). It plays the sounds of its animations
 * through a sound signal that follows it.
 */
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

/** The text locator setup build gives each part's "Txt_" node. */
void SetupTextUI(UI* ui, const UIModelData::Part* part);

class Layer {
public:
    ~Layer();

    // Releases the loaded layout.
    void finalize();
    // Starts loading the layout named m_Name.
    void load();
    // Whether the layout finished loading, and builds it once it has.
    bool isLoaded();
    void build();
    // Plays animation `name` on channel `channel`, or on the part on locator `part`.
    void playAnim(const char* name, s32 channel, bool force, bool sync, bool stop);
    void playPartAnim(const char* part, const char* name, s32 channel, bool force, bool sync, bool stop);
    // The locator named `name` in the layout.
    gfx::lct::Locator* findLocator(const char* name);
    // Shows or hides the locator `lct`.
    void showLocator(const char* lct);
    void hideLocator(const char* lct);
    // Sets the text of node `node` from message `msgLabel` and up to five values.
    void setText(const char* node, const char* msgLabel, s32 value0, s32 value1, s32 value2, s32 value3,
                 s32 value4);
    // Sets the text of node `node` from message `msgLabel`.
    void setText(const char* node, const char* msgLabel);
    // The same with four texts for the message's values, and on node `node` of the model on locator `part`
    // (the layout's own when null).
    void setText(const char* node, const char* msgLabel, const char* text0, const char* text1,
                 const char* text2, const char* text3);
    void setText(const char* part, const char* node, const char* msgLabel, const char* text0,
                 const char* text1, const char* text2, const char* text3);
    // Prints message `msgLabel` at (x, y) of node `node`, and message `msgLabel2` (if any) on the line below.
    // FAKE: the parameter order of the two floats is a guess.
    void setText(const char* node, const char* msgLabel, const char* msgLabel2, f32 x, f32 y);
    // The four-text setText and its `part` form, printed from (x, y).
    void setText(const char* node, const char* msgLabel, const char* text0, const char* text1,
                 const char* text2, const char* text3, f32 x, f32 y);
    // The `part` form takes (x, y) after the message label: main copies the floats before the
    // texts at entry.
    void setText(const char* part, const char* node, const char* msgLabel, f32 x, f32 y, const char* text0,
                 const char* text1, const char* text2, const char* text3);
    // setPartText with one value for the message.
    void setPartText(const char* part, const char* node, const char* msgLabel, s32 value);
    // The same with the node as a path, "part/node" for a node of the model on locator `part`.
    void setText(const std::string& node, const std::string& msgLabel);
    // Sets the text of node `node` of the model on locator `part` (null: the layout's own model) from message
    // `msgLabel`.
    void setPartText(const char* part, const char* node, const char* msgLabel);
    // The same with up to four values for the message.
    void setPartText(const char* part, const char* node, const char* msgLabel, s32 value0, s32 value1,
                     s32 value2, s32 value3);
    // Stops and deletes the animation on channel `index`, of the layout or of the part on locator `lct`.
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
    // Sets the text of node `node` ("part/node" as in setText) from message `msgLabel` with one value, or
    // with the print starting at `origin`, the two print options and the style `style`.
    void setText(const std::string& node, const std::string& msgLabel, s32 value);
    void setTextBox(const std::string& node, const std::string& msgLabel, math::Vec3 origin,
                    s32 option0, s32 option1, const std::string& style);
    // Turns the model on locator `node` (null: the layout's own model) towards the field's camera.
    void setBillboard(const char* node);
    // Clips the layout between the two locators.
    void setScissor(const char* top, const char* bottom);
    // Runs the layout for a frame.
    void update();
    // Puts layer `child` on locator `locator` of this layout.
    void attach(const char* locator, Layer* child, math::Vec3 offset = math::Vec3Static::Zero());

    // Defined in src/ui/layer.cpp: main unrolled the loops over arrays of layers while the
    // constructor was still a call, and inlined it at link time.
    Layer();

    // Releases what the layer held and starts loading layout `name` under `root` in `scene`.
    // Defined in src/ui/layer.cpp and inlined at link time, like the constructor.
    void setup(const char* name, SceneNode* root, gfx::SceneObj* scene, bool visible = true);

    // Calls `onLoaded` once the layout is built.
    void setOnLoaded(const std::function<void()>& onLoaded);

    // The locator node of the scene called `name` on the layout's model, or on the model on locator `part`
    // (null: the layout's own model).
    UI* findUI(const char* name);
    UI* findUI(const char* part, const char* name);
    // The model on locator `part`.
    BindModel* findPartModel(const char* part);
    // Whether the animation on channel `channel` of the model on locator `part` has ended, true when there is
    // none.
    bool isPartAnimEnd(const char* part, s32 channel);
    // Shows every part and both scissor objects again; hide hides them.
    void show();
    // The place of locator `lct` of the model on locator `part`, or of locator `part` of the layout when
    // `lct` is null; zero when there is none.
    const nn::util::Vector3f& getLocatorPos(const char* part, const char* lct);
    // Queues animation `name` on channel `channel` of the layout.
    void queueAnim(const char* name, s32 channel);
    // The name of the animation on channel `channel` of the model on locator `part`, "" when there is none.
    const char* getPartAnimName(const char* part, s32 channel);
    // Puts the animation on channel `channel` at `frame` or at its end, on the layout or on the model on
    // locator `part`; sets the speed of a part's animation.
    void setAnimFrame(s32 channel, f32 frame);
    void setAnimSpeed(s32 channel, f32 speed);
    void setPartAnimFrame(const char* part, s32 channel, f32 frame);
    void setAnimEnd(s32 channel);
    void setPartAnimEnd(const char* part, s32 channel);
    void setPartAnimSpeed(const char* part, s32 channel, f32 speed);

    // Hides every part and both scissor objects (the hide flags of their gfx::RenderObj).
    void hide() {
        for (const std::unique_ptr<BindModel>& part : m_Parts) {
            part->m_Obj->m_HideFlags |= gfx::RenderObj::HIDE_BY_LAYER;
        }
        if (m_ScissorTop != nullptr) {
            m_ScissorTop->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        }
        if (m_ScissorBottom != nullptr) {
            m_ScissorBottom->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        }
    }

    // FAKE: hide as a call: defined in src/ui/layer.cpp and inlined at link time, so that loops over layers that
    // hide them are unrolled as main's are.
    void hideOutOfLine();

    // The layout is built and none of its model's hide flags is set.
    bool isShown() const { return m_Model != nullptr && !m_Model->m_Obj->isHidden(); }

    // isShown as a call: defined in src/ui/layer.cpp and inlined at link time (as hide), so that a loop
    // skipping hidden layers has one skip edge while its unit is optimised.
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

    // An animation played once the layout has built (the queue update works through).
    struct AnimRequest {
        std::string m_Part;  // "" for the whole layout
        std::string m_Anim;  // 0x18
        s32 m_Channel;       // 0x30
    };

    // The locator node called `name` on `model`.
    UI* findUI(BindModel* model, const char* name);

    // Makes the model of layout file `file`.
    std::unique_ptr<BindModel> createModel(fs::File* file);

    // Prints `text` (or `label` then `text`) on node `node` ("part/node" for a part's) from `pos`, within
    // width and height.
    void printText(const std::string& node, const std::string& text, math::Vec3 pos, s32 width,
                   s32 height, const char* label);

    std::list<std::unique_ptr<Attachment> > m_Attachments;  // 0x00
    SceneNode* m_Root = nullptr;       // 0x18
    gfx::SceneObj* m_Scene = nullptr;  // 0x20
    u64 reserved_28 = 0;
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
    // Cut the layout off above and below the two locators.
    gfx::models::ScissorObj* m_ScissorTop = nullptr;     // 0x120
    gfx::models::ScissorObj* m_ScissorBottom = nullptr;  // 0x128
    gfx::lct::Locator* m_ScissorTopLocator = nullptr;     // 0x130
    gfx::lct::Locator* m_ScissorBottomLocator = nullptr;  // 0x138
    // Freed by the destructor; nothing in the layer's own code fills it.
    std::vector<void*> reserved_140;
    bool m_IsAttached = false;         // 0x158: put on another layer's locator
    // 0x159: build makes a second pass over the model (DefaultObj + 0x5c0) when set.
    bool m_ExtraSetup = false;         // 0x159
    u8 pad_15a[0x160 - 0x15a];
};
static_assert(sizeof(Layer) == 0x160, "Layer layout");
static_assert(sizeof(Layer::Attachment) == 0x40, "Layer::Attachment layout");
static_assert(offsetof(Layer::Attachment, m_Offset) == 0x30, "Layer::Attachment layout");
static_assert(sizeof(Layer::AnimRequest) == 0x38, "Layer::AnimRequest layout");
static_assert(offsetof(Layer::AnimRequest, m_Channel) == 0x30, "Layer::AnimRequest layout");

}  // namespace ui
