// ui::Layer, a HUD layout, and ui::BindModel, the model it shows.

#include "ui/layer.h"

#include <cstring>

#include "fake.h"
#include "font/manager.h"
#include "gfx/camera.h"
#include "gfx/lct/locator.h"
#include "gfx/models/pera_chara.h"
#include "gfx/models/scissor_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/virtual_render_component.h"
#include "fs/gfx_file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/shapes/text_pane.h"
#include "gfx/srt.h"
#include "msg/lms.h"
#include "msg/manager.h"
#include "msg/pm2.h"
#include "msg/text_writer.h"
#include "nn/settings/settings_Language.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "snd/manager.h"
#include "snd/sound_signal.h"
#include "ui/sound_signal_target.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace sys {
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) nn::settings::Language g_Language;
}  // namespace sys

namespace ui {

namespace {

/** The sound signal of `model`, or null. */
inline snd::SoundSignal* GetSoundSignal(BindModel* model) {
    return model->m_SoundSignal.Get<snd::SoundSignal>();
}

/** The locator on the bone called `name` of `model`, made if there is none yet. */
inline gfx::lct::Locator* GetLocator(BindModel* model, const char* name) {
    gfx::lct::Manager* locators = model->m_Obj->m_Locators;
    s32 index = gfx::lct::FindBoneIndex(locators->m_Skeleton, name);
    if (index == 0xffff || index < 0) {
        return nullptr;
    }
    if (gfx::lct::Locator* locator = locators->findLocator(index)) {
        return locator;
    }
    gfx::lct::Locator* locator = model->m_Obj->addLocator(index);
    gfx::models::DefaultObj* obj = model->m_Obj;
    if (!obj->m_SkipsAnim) {
        obj->calcAnim();
        obj->m_SkipsAnim = true;
    }
    return locator;
}

/** The animation on channel `channel` of `model`. */
inline gfx::ModelAnim* GetAnim(BindModel* model, s32 channel) {
    return model->m_Obj->m_AnimSet->m_Anims[channel].get();
}

}  // namespace

/**
 * Puts the animation on channel `channel` of `model` at its end frame, cut to a whole frame (src/ui/ui.cpp).
 * In another file so that playPartAnim's body before the link stays under ThinLTO's import limit (100
 * instructions): the HUD units import it and know it only reads `part`, as main's callers do (they keep a
 * std::string's flag and pointer across the call).
 */
void SetPartAnimToEnd(BindModel* model, s32 channel);
/**
 * The name of the animation on channel `channel` of `model`, "" for none (src/ui/ui.cpp, inlined at link
 * time).
 */
const char* GetPartAnimNameOf(BindModel* model, s32 channel);

Layer::Layer() {}

/** Releases what the layer held and starts loading layout `name` under `root` in `scene`. */
void Layer::setup(const char* name, SceneNode* root, gfx::SceneObj* scene, bool visible) {
    finalize();
    m_Root = root;
    m_Scene = scene;
    m_Name = name;
    m_Visible = visible;
    m_Model = nullptr;
    m_State = 0;
    load();
}

Layer::~Layer() {
    finalize();
}

/** Calls `onLoaded` once the layout is built. */
void Layer::setOnLoaded(const std::function<void()>& onLoaded) {
    m_OnLoaded = onLoaded;
}

/** The locator node of the scene called `name` on the layout's model. */
UI* Layer::findUI(BindModel* model, const char* name) {
    if (model == nullptr || m_Root == nullptr) {
        return nullptr;
    }
    gfx::models::DefaultObj* obj = model->m_Obj;
    UI* ui = m_Root->m_UIs;
    if (obj == nullptr) {
        for (; ui != nullptr; ui = ui->m_Next) {
            if (strcmp(ui->m_Name, name) == 0) {
                return ui;
            }
        }
    } else {
        for (; ui != nullptr; ui = ui->m_Next) {
            if (ui->m_Owner == obj && strcmp(ui->m_Name, name) == 0) {
                return ui;
            }
        }
    }
    return nullptr;
}

/** The locator node called `name` on the model on locator `part` (null: the layout's own model). */
UI* Layer::findUI(const char* name) {
    return findUI(m_Model, name);
}

/** The model on locator `part`. */
BindModel* Layer::findPartModel(const char* part) {
    for (const std::pair<gfx::lct::Locator* const, BindModel*>& entry : m_PartModels) {
        if (strcmp(part, entry.first->m_Name) == 0) {
            return entry.second;
        }
    }
    return nullptr;
}

/**
 * Whether the animation on channel `channel` of the model on locator `part` has ended, true when there is
 * none.
 */
bool Layer::isPartAnimEnd(const char* part, s32 channel) {
    BindModel* model = findPartModel(part);
    if (model == nullptr) {
        return true;
    }
    gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[channel].get();
    if (anim == nullptr) {
        return true;
    }
    return anim->isEnd();
}

/** Plays animation `name` on channel `channel` of the layout; without `force` not if it plays already. */
void Layer::playAnim(const char* name, s32 channel, bool force, bool sync, bool stop) {
    if (m_Parts.empty()) {
        return;
    }
    BindModel* model = m_Model;
    if (!force) {
        gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[channel].get();
        if (strcmp(anim != nullptr ? anim->m_Name : "", name) == 0) {
            return;
        }
    }
    if (model->m_SoundSignal.GetPtr() != nullptr) {
        snd::SoundSignal* signal = GetSoundSignal(m_Model);
        if (stop) {
            snd::SoundSignal::StopAnime(signal, channel, false, 0.0f);
        } else {
            snd::SoundSignal::StartAnime(signal, m_Model->m_SignalTarget, name, channel);
        }
    }
    m_Model->m_Obj->m_AnimSet->play(name, channel, 0);
    if (sync) {
        std::vector<std::unique_ptr<gfx::ModelAnim>>& anims = m_Model->m_Obj->m_AnimSet->m_Anims;
        f32 frame = 0.0f;
        if (anims[0] != nullptr && anims[0]->m_FrameCtrl != nullptr) {
            frame = anims[0]->m_FrameCtrl->m_EndFrame;
        }
        gfx::ModelAnim* anim = anims[channel].get();
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            anim->setFrame(frame);
        }
    }
}

/** The same on the model on locator `part`. */
void Layer::playPartAnim(const char* part, const char* name, s32 channel, bool force, bool sync, bool stop) {
    BindModel* model = findPartModel(part);
    if (model == nullptr) {
        return;
    }
    if (!force) {
        gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[channel].get();
        if (strcmp(anim != nullptr ? anim->m_Name : "", name) == 0) {
            return;
        }
    }
    if (model->m_SoundSignal.GetPtr() != nullptr) {
        snd::SoundSignal* signal = GetSoundSignal(model);
        if (stop) {
            snd::SoundSignal::StopAnime(signal, channel, false, 0.0f);
        } else {
            snd::SoundSignal::StartAnime(signal, model->m_SignalTarget, name, channel);
        }
    }
    model->m_Obj->m_AnimSet->play(name, channel, 0);
    if (sync) {
        SetPartAnimToEnd(model, channel);
    }
}

/** Hides the layout: hide(), as a call. */
// FAKE: out of line in this unit, inlined into the callers at the link; see layer.h.
void Layer::hideOutOfLine() { hide(); }

/** Whether the layout is built and shown, as isShown. */
bool Layer::isVisible() const { return isShown(); }

/** Shows the layout again after hide. */
void Layer::show() {
    for (const std::unique_ptr<BindModel>& part : m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (m_ScissorTop != nullptr) {
        m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    if (m_ScissorBottom != nullptr) {
        m_ScissorBottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
}

/**
 * The place of locator `lct` of the model on locator `part`, or of locator `part` of the layout when `lct` is
 * null; zero when there is none.
 */
const nn::util::Vector3f& Layer::getLocatorPos(const char* part, const char* lct) {
    gfx::lct::Locator* locator;
    if (lct == nullptr) {
        locator = findLocator(part);
        if (locator == nullptr) {
            return nn::util::Vector3f::ConstantZero;
        }
    } else {
        BindModel* model = findPartModel(part);
        if (model == nullptr) {
            return nn::util::Vector3f::ConstantZero;
        }
        locator = model->findLocator(lct);
        if (locator == nullptr) {
            gfx::lct::Manager* locators = model->m_Obj->m_Locators;
            s32 index = gfx::lct::FindBoneIndex(locators->m_Skeleton, lct);
            if (index == 0xffff || index < 0) {
                return nn::util::Vector3f::ConstantZero;
            }
            gfx::lct::LocatorList::iterator it = std::find_if(
                locators->m_Locators.begin(), locators->m_Locators.end(),
                [index](const gfx::lct::Locator& loc) { return loc.m_BoneIndex == index; });
            // FAKE: __builtin_expect_with_probability(..., 0, 0.75) makes addLocator cold (< 2% of
            // entry) so it stays out of line as in main (while findLocator/showLocator/hideLocator
            // still inline it), and FAKE_VALUE(locator) keeps the null check after addLocator.
            if (__builtin_expect_with_probability(it == locators->m_Locators.end(), 0, 0.75)) {
                locator = model->m_Obj->addLocator(index);
                FAKE_VALUE(locator);
                gfx::models::DefaultObj* obj = model->m_Obj;
                if (!obj->m_SkipsAnim) {
                    obj->calcAnim();
                    obj->m_SkipsAnim = true;
                }
                if (locator == nullptr) {
                    return nn::util::Vector3f::ConstantZero;
                }
            } else {
                locator = &*it;
            }
        }
    }
    return static_cast<const nn::util::Vector3f&>(locator->m_WorldPos);
}

/** The name of the animation on channel `channel` of the model on locator `part`, "" when there is none. */
const char* Layer::getPartAnimName(const char* part, s32 channel) {
    const char* name = "";
    if (BindModel* model = findPartModel(part)) {
        name = GetPartAnimNameOf(model, channel);
    }
    return name;
}

/** Puts the layout's animation on channel `channel` at `frame`. */
void Layer::setAnimFrame(s32 channel, f32 frame) {
    if (m_Parts.empty()) {
        return;
    }
    gfx::ModelAnim* anim = GetAnim(m_Model, channel);
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        anim->setFrame(frame);
    }
}

/** Sets the speed of the layout's animation on channel `channel`. */
void Layer::setAnimSpeed(s32 channel, f32 speed) {
    if (m_Parts.empty()) {
        return;
    }
    gfx::ModelAnim* anim = GetAnim(m_Model, channel);
    if (anim != nullptr) {
        anim->m_Speed = speed;
    }
}

/** Puts the animation on channel `channel` of the model on locator `part` at `frame`. */
void Layer::setPartAnimFrame(const char* part, s32 channel, f32 frame) {
    BindModel* model = findPartModel(part);
    if (model == nullptr) {
        return;
    }
    gfx::ModelAnim* anim = GetAnim(model, channel);
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        anim->setFrame(frame);
    }
}

/** Puts the layout's animation on channel `channel` at its end. */
void Layer::setAnimEnd(s32 channel) {
    if (m_Parts.empty()) {
        return;
    }
    gfx::ModelAnim* anim = GetAnim(m_Model, channel);
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        anim->setFrame(anim->m_FrameCtrl->m_EndFrame);
    }
}

/** Puts the animation on channel `channel` of the model on locator `part` at its end. */
void Layer::setPartAnimEnd(const char* part, s32 channel) {
    BindModel* model = findPartModel(part);
    if (model == nullptr) {
        return;
    }
    f32 end = 0.0f;
    if (BindModel* found = findPartModel(part)) {
        gfx::ModelAnim* anim = GetAnim(found, channel);
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            end = anim->m_FrameCtrl->m_EndFrame;
        }
    }
    gfx::ModelAnim* anim = GetAnim(model, channel);
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        anim->setFrame(end);
    }
}

/** Sets the speed of the animation on channel `channel` of the model on locator `part`. */
void Layer::setPartAnimSpeed(const char* part, s32 channel, f32 speed) {
    BindModel* model = findPartModel(part);
    if (model == nullptr) {
        return;
    }
    gfx::ModelAnim* anim = GetAnim(model, channel);
    if (anim != nullptr) {
        anim->m_Speed = speed;
    }
}

/** Puts layer `child` on locator `locator` of this layout. */
void Layer::attach(const char* locator, Layer* child, math::Vec3 offset) {
    child->m_IsAttached = false;
    for (std::unique_ptr<Attachment>& attachment : m_Attachments) {
        if (attachment->m_Child == child) {
            attachment.reset();
            m_Attachments.remove(attachment);
            break;
        }
    }
    child->m_IsAttached = true;
    Attachment* attachment = new Attachment();
    attachment->m_Child = child;
    attachment->m_Locator = locator;
    attachment->m_IsAttached = false;
    attachment->m_Offset = offset;
    m_Attachments.emplace_back(attachment);
}

namespace {

/** The text locator called `node` of `model`; it must exist (the setText family does not test). */
inline UI* GetTextUI(BindModel* model, SceneNode* root, const char* node) {
    UI* ui = root->m_UIs;
    gfx::models::DefaultObj* obj = model->m_Obj;
    if (obj == nullptr) {
        while (strcmp(ui->m_Name, node) != 0) {
            ui = ui->m_Next;
        }
    } else {
        while (ui->m_Owner != obj || strcmp(ui->m_Name, node) != 0) {
            ui = ui->m_Next;
        }
    }
    return ui;
}

/** The text writer of a text locator. */
inline msg::TextWriter* GetWriter(UI* ui) { return ui->m_TextPane.operator->()->m_Writer.get(); }

/** The size of the buffer a message is expanded into. */
const s32 TEXT_SIZE = 0x100;

/** Prints `length` units of `text` from the writer's cursor, through a copy of its base writer. */
inline void PrintText(msg::TextWriter* writer, const char16_t* text, s32 length) {
    nn::font::TextWriterBase<u16> printer(*writer);
    printer.PrintImpl(msg::AsU16(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
}

/** Expands `msgLabel` with `values` and prints it on the text locator `node` of `model`. */
// FAKE: always_inline: main inlines SetExpandedText and SetExpandedTextAt into every setText/setPartText
// overload.
__attribute__((always_inline)) inline void SetExpandedText(BindModel* model, SceneNode* root, const char* node, const char* msgLabel,
                            const msg::pm2::InsertValues& values, char16_t* text) {
    s32 length = msg::pm2::ExpandText(values, text, TEXT_SIZE * sizeof(char16_t), msgLabel);
    msg::TextWriter* writer = GetWriter(GetTextUI(model, root, node));
    writer->resetCursor();
    writer->StartPrint();
    PrintText(writer, text, length);
    writer->EndPrint();
}

/** Prints message `msgLabel` with `values` on node `node` of `model`. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void SetExpandedText(BindModel* model, SceneNode* root, const char* node, const char* msgLabel,
                            const msg::pm2::InsertValues& values) {
    char16_t text[TEXT_SIZE];
    SetExpandedText(model, root, node, msgLabel, values, text);
}

/** The same on the layout's own model: the model and its root are read after the expansion. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void SetExpandedText(Layer* layer, const char* node, const char* msgLabel,
                            const msg::pm2::InsertValues& values, char16_t* text) {
    s32 length = msg::pm2::ExpandText(values, text, TEXT_SIZE * sizeof(char16_t), msgLabel);
    msg::TextWriter* writer = GetWriter(GetTextUI(layer->m_Model, layer->m_Root, node));
    writer->resetCursor();
    writer->StartPrint();
    PrintText(writer, text, length);
    writer->EndPrint();
}

/** The model on locator `part`, or the layout's own when `part` is null. */
inline BindModel* GetPartOrModel(Layer* layer, const char* part) {
    return part != nullptr ? layer->getPartModel(part) : layer->m_Model;
}

/** The same on the model on locator `part` (or the layout's own). */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void SetExpandedTextPart(Layer* layer, const char* part, const char* node, const char* msgLabel,
                            const msg::pm2::InsertValues& values, char16_t* text) {
    s32 length = msg::pm2::ExpandText(values, text, TEXT_SIZE * sizeof(char16_t), msgLabel);
    BindModel** slot = &layer->m_Model;
    if (part != nullptr) {
        std::map<gfx::lct::Locator*, BindModel*>::iterator it = layer->m_PartModels.begin();
        while (std::strcmp(part, it->first->m_Name) != 0) {
            ++it;
        }
        slot = &it->second;
    }
    SceneNode* root = layer->m_Root;
    msg::TextWriter* writer = GetWriter(GetTextUI(*slot, root, node));
    writer->resetCursor();
    writer->StartPrint();
    PrintText(writer, text, length);
    writer->EndPrint();
}

/** The same, printed from (x, y), on the layout's own model. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void SetExpandedTextAt(Layer* layer, const char* node, const char* msgLabel,
                              const msg::pm2::InsertValues& values, f32 x, f32 y, char16_t* text) {
    s32 length = msg::pm2::ExpandText(values, text, TEXT_SIZE * sizeof(char16_t), msgLabel);
    msg::TextWriter* writer = GetWriter(GetTextUI(layer->m_Model, layer->m_Root, node));
    writer->StartPrint();
    writer->setOrigin(x, y);
    PrintText(writer, text, length);
    writer->EndPrint();
}

/** The same, printed from (x, y), on the model on locator `part` (or the layout's own). */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void SetExpandedTextPartAt(Layer* layer, const char* part, const char* node,
                                  const char* msgLabel, const msg::pm2::InsertValues& values, f32 x, f32 y,
                                  char16_t* text) {
    s32 length = msg::pm2::ExpandText(values, text, TEXT_SIZE * sizeof(char16_t), msgLabel);
    BindModel** slot = &layer->m_Model;
    if (part != nullptr) {
        std::map<gfx::lct::Locator*, BindModel*>::iterator it = layer->m_PartModels.begin();
        while (std::strcmp(part, it->first->m_Name) != 0) {
            ++it;
        }
        slot = &it->second;
    }
    SceneNode* root = layer->m_Root;
    msg::TextWriter* writer = GetWriter(GetTextUI(*slot, root, node));
    writer->StartPrint();
    writer->setOrigin(x, y);
    PrintText(writer, text, length);
    writer->EndPrint();
}

/** The same, printed from (x, y). */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void SetExpandedTextAt(BindModel* model, SceneNode* root, const char* node, const char* msgLabel,
                              const msg::pm2::InsertValues& values, f32 x, f32 y) {
    char16_t text[TEXT_SIZE];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    msg::TextWriter* writer = GetWriter(GetTextUI(model, root, node));
    writer->StartPrint();
    writer->setOrigin(x, y);
    PrintText(writer, text, length);
    writer->EndPrint();
}

}  // namespace

namespace {
/** Makes value `i` the text `text`, if there is one. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void SetValue(msg::pm2::InsertValues& values, s32 i, const char* text) {
    if (text != nullptr) {
        values.values[i] = msg::Message::Value(text);
    }
}
}  // namespace

/** The locator node called `name` on `model`. */
UI* Layer::findUI(const char* part, const char* name) {
    BindModel* model;
    if (part == nullptr) {
        // Kept (possibly original): __builtin_expect: raises findUI(model, name)'s loops above the return block, so MachineSink
        // gives each loop's null exit its own block and ui stays in the returned register, as in main.
        if (__builtin_expect(m_Model == nullptr, 0) || m_Root == nullptr) {
            return nullptr;
        }
        model = m_Model;
    } else {
        model = findPartModel(part);
    }
    return findUI(model, name);
}

/** The locator named `name` in the layout. */
gfx::lct::Locator* Layer::findLocator(const char* name) {
    if (m_Model == nullptr) {
        return nullptr;
    }
    if (gfx::lct::Locator* locator = m_Model->findLocator(name)) {
        return locator;
    }
    return GetLocator(m_Model, name);
}

/** Shows the part on locator `lct`, or the locator itself; the whole layout when null. */
void Layer::showLocator(const char* lct) {
    if (lct == nullptr) {
        if (m_Model != nullptr) {
            m_Model->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
        }
        return;
    }
    if (BindModel* part = findPartModel(lct)) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
        return;
    }
    if (gfx::lct::Locator* locator = GetLocator(m_Model, lct)) {
        if (!locator->m_IsVisible) {
            if (!locator->m_IsEnabled) {
                locator->m_IsEnabled = true;
            }
            locator->m_IsVisible = true;
        }
    }
}

/** Hides the part on locator `lct`, or the locator itself; the whole layout when null. */
void Layer::hideLocator(const char* lct) {
    if (lct == nullptr) {
        if (m_Model != nullptr) {
            m_Model->m_Obj->m_HideFlags |= gfx::RenderObj::HIDE_BY_LAYER;
        }
        return;
    }
    if (BindModel* part = findPartModel(lct)) {
        part->m_Obj->m_HideFlags |= gfx::RenderObj::HIDE_BY_LAYER;
        return;
    }
    if (gfx::lct::Locator* locator = GetLocator(m_Model, lct)) {
        if (!locator->m_IsEnabled) {
            locator->m_IsEnabled = true;
        }
        locator->m_IsVisible = false;
    }
}

/** Stops and deletes the animation on channel `index` of `model`. */
static void RemoveAnime(BindModel* model, s32 index) {
    if (model->m_SoundSignal.GetPtr() != nullptr) {
        snd::SoundSignal::StopAnime(GetSoundSignal(model), index, false, 0.0f);
    }
    std::vector<std::unique_ptr<gfx::ModelAnim>>& anims = model->m_Obj->m_AnimSet->m_Anims;
    if (gfx::ModelAnim* anim = anims[index].get()) {
        anim->unbind();
        anims[index].reset();
    }
}

/** Stops and deletes the animation on channel `index`, of the layout or of the part on locator `lct`. */
void Layer::removeAnime(s32 index) {
    if (m_Parts.empty() || GetAnim(m_Model, index) == nullptr) {
        return;
    }
    // The model is read again at each step: the calls between may change it.
    if (m_Model->m_SoundSignal.GetPtr() != nullptr) {
        snd::SoundSignal::StopAnime(GetSoundSignal(m_Model), index, false, 0.0f);
    }
    std::vector<std::unique_ptr<gfx::ModelAnim>>& anims = m_Model->m_Obj->m_AnimSet->m_Anims;
    if (gfx::ModelAnim* anim = anims[index].get()) {
        anim->unbind();
        anims[index].reset();
    }
}

/** Stops and deletes the animation on channel `index`, of the layout or of the part on locator `lct`. */
void Layer::removeAnime(const char* lct, s32 index) {
    BindModel* model = findPartModel(lct);
    if (model == nullptr || GetAnim(model, index) == nullptr) {
        return;
    }
    model = findPartModel(lct);
    if (model != nullptr) {
        RemoveAnime(model, index);
    }
}

/** Queues animation `name` on channel `channel` of the layout. */
void Layer::queueAnim(const char* name, s32 channel) {
    std::vector<AnimRequest>& queue = m_AnimQueue;
    AnimRequest request;
    request.m_Anim = name;
    request.m_Channel = channel;
    queue.push_back(std::move(request));
}

/** Draws the layer only between its nodes `top` and `bottom`. */
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) void Layer::setScissor(const char* top, const char* bottom) {
    if (m_ScissorTop == nullptr) {
        gfx::models::ScissorObj::InitArg arg;
        arg.m_Name = "ScissorObj";
        arg.m_Scissor[0] = 0;
        arg.m_Scissor[1] = 0;
        arg.m_Scissor[2] = 1920;
        arg.m_Scissor[3] = 1080;
        arg.m_Enable = false;
        gfx::SceneObj* topScene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
        gfx::models::ScissorObj* top = new gfx::models::ScissorObj(topScene->m_Manager, topScene, arg);
        topScene->addModel(top);
        m_ScissorTop = top;
        gfx::SceneObj* bottomScene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
        gfx::models::ScissorObj* bottom =
            new gfx::models::ScissorObj(bottomScene->m_Manager, bottomScene, arg);
        bottomScene->addModel(bottom);
        m_ScissorBottom = bottom;
    }
    m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    m_ScissorBottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    if (m_Model->m_Obj->m_Locators->findBoneIndex(top) != -1 &&
        m_Model->m_Obj->m_Locators->findBoneIndex(bottom) != -1) {
        m_ScissorTopLocator = findLocator(top);
        m_ScissorBottomLocator = findLocator(bottom);
    }
}

/** Writes the message `msgLabel` to the text node `node`. */
// FAKE: noinline keeps it from being imported into the callers' units (main's callers reload a std::string
// node's flag byte after the call: winSettingVibeOpen).
__attribute__((noinline)) void Layer::setText(const char* node, const char* msgLabel) {
    msg::TextWriter* writer = GetWriter(GetTextUI(m_Model, m_Root, node));
    writer->StartPrint();
    writer->resetCursor();
    msg::CalcLabelWidth(writer, msgLabel);
    writer->EndPrint();
}

/** Prints message `msgLabel` with up to four texts on node `node`. */
void Layer::setText(const char* node, const char* msgLabel, const char* text0, const char* text1,
                    const char* text2, const char* text3) {
    msg::pm2::InsertValues values;
    SetValue(values, 0, text0);
    SetValue(values, 1, text1);
    SetValue(values, 2, text2);
    SetValue(values, 3, text3);
    char16_t text[TEXT_SIZE];
    SetExpandedText(this, node, msgLabel, values, text);
}

/** The four-text setText on node `node` of the model on locator `part` (or the layout's own). */
void Layer::setText(const char* part, const char* node, const char* msgLabel, const char* text0,
                    const char* text1, const char* text2, const char* text3) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(text0);
    SetValue(values, 1, text1);
    SetValue(values, 2, text2);
    SetValue(values, 3, text3);
    char16_t text[TEXT_SIZE];
    SetExpandedTextPart(this, part, node, msgLabel, values, text);
}

/** Prints message `msgLabel` on node `node` of the model on locator `part` (null: the layout's own model). */
void Layer::setPartText(const char* part, const char* node, const char* msgLabel) {
    BindModel** slot = &m_Model;
    if (part != nullptr) {
        std::map<gfx::lct::Locator*, BindModel*>::iterator it = m_PartModels.begin();
        while (std::strcmp(part, it->first->m_Name) != 0) {
            ++it;
        }
        slot = &it->second;
    }
    SceneNode* root = m_Root;
    msg::TextWriter* writer = GetWriter(GetTextUI(*slot, root, node));
    writer->StartPrint();
    writer->resetCursor();
    msg::CalcLabelWidth(writer, msgLabel);
    writer->EndPrint();
}

/** Writes the message `msgLabel` with the given values put in to the text node `node`. */
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) void Layer::setText(const char* node, const char* msgLabel, s32 value0, s32 value1, s32 value2, s32 value3,
                    s32 value4) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Value(value0);
    values.values[1] = msg::Value(value1);
    values.values[2] = msg::Value(value2);
    values.values[3] = msg::Value(value3);
    values.values[4] = msg::Value(value4);
    char16_t text[TEXT_SIZE];
    SetExpandedText(this, node, msgLabel, values, text);
}

/** The same with up to four numbers. */
void Layer::setPartText(const char* part, const char* node, const char* msgLabel, s32 value0, s32 value1,
                        s32 value2, s32 value3) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Value(value0);
    values.values[1] = msg::Value(value1);
    values.values[2] = msg::Value(value2);
    values.values[3] = msg::Value(value3);
    char16_t text[TEXT_SIZE];
    SetExpandedTextPart(this, part, node, msgLabel, values, text);
}

/** The same with one number. */
void Layer::setPartText(const char* part, const char* node, const char* msgLabel, s32 value) {
    msg::pm2::InsertValues values;
    char16_t text[1024];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    BindModel** slot = &m_Model;
    if (part != nullptr) {
        std::map<gfx::lct::Locator*, BindModel*>::iterator it = m_PartModels.begin();
        while (std::strcmp(part, it->first->m_Name) != 0) {
            ++it;
        }
        slot = &it->second;
    }
    SceneNode* root = m_Root;
    msg::TextWriter* writer = GetWriter(GetTextUI(*slot, root, node));
    writer->resetCursor();
    writer->StartPrint();
    msg::CalcPageWidth(writer, msg::AsU16(text), length, value);
    writer->EndPrint();
}

/** Prints message `msgLabel` at (`x`, `y`) of node `node`, and `msgLabel2`, if any, on the line below. */
void Layer::setText(const char* node, const char* msgLabel, const char* msgLabel2, f32 x, f32 y) {
    msg::TextWriter* writer = GetWriter(GetTextUI(m_Model, m_Root, node));
    writer->StartPrint();
    writer->setOrigin(x, y);
    msg::CalcLabelWidth(writer, msgLabel);
    if (msgLabel2 != nullptr) {
        f32 y2 = writer->GetCursorY();
        writer->SetCursorX(x);
        writer->m_OriginX = x;
        f32 lineFeed = writer->GetFont() != nullptr ? static_cast<f32>(writer->GetFont()->GetLineFeed()) : 0.0f;
        y2 += lineFeed * writer->GetScaleY() + writer->GetLineSpace();
        writer->SetCursorY(y2);
        writer->m_OriginY = y2;
        msg::CalcLabelWidth(writer, msgLabel2);
    }
    writer->EndPrint();
}

/** Prints message `msgLabel` with up to four texts from (`x`, `y`) on node `node`. */
void Layer::setText(const char* node, const char* msgLabel, const char* text0, const char* text1,
                    const char* text2, const char* text3, f32 x, f32 y) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(text0);
    SetValue(values, 1, text1);
    SetValue(values, 2, text2);
    SetValue(values, 3, text3);
    char16_t text[TEXT_SIZE];
    SetExpandedTextAt(this, node, msgLabel, values, x, y, text);
}

/** The same on a node of the model on locator `part` (null: the layout's own model). */
void Layer::setText(const char* part, const char* node, const char* msgLabel, f32 x, f32 y, const char* text0,
                    const char* text1, const char* text2, const char* text3) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(text0);
    SetValue(values, 1, text1);
    SetValue(values, 2, text2);
    SetValue(values, 3, text3);
    char16_t text[TEXT_SIZE];
    SetExpandedTextPartAt(this, part, node, msgLabel, values, x, y, text);
}

/** Prints message `msgLabel` on node `node`, "part/node" for a node of the model on locator `part`. */
void Layer::setText(const std::string& node, const std::string& msgLabel) {
    UI* ui;
    if (node.find("/") == std::string::npos) {
        if (m_Model == nullptr || m_Root == nullptr) {
            return;
        }
        ui = findUI(m_Model, node.c_str());
    } else {
        size_t slash = node.find("/");
        std::string part = node.substr(0, slash);
        std::string name = node.substr(slash + 1);
        const char* p = part.c_str();
        const char* n = name.c_str();
        // findUI(part, name) written out.
        ui = [&]() -> UI* {
            BindModel* model;
            if (p == nullptr) {
                if (m_Model == nullptr || m_Root == nullptr) {
                    return nullptr;
                }
                model = m_Model;
            } else {
                model = findPartModel(p);
            }
            if (model == nullptr || m_Root == nullptr) {
                return nullptr;
            }
            gfx::models::DefaultObj* obj = model->m_Obj;
            UI* found = m_Root->m_UIs;
            if (obj == nullptr) {
                // FAKE: __builtin_expect_with_probability: main places this loop at the end of the function
                // and searches with `ui` in the returned register.
                if (__builtin_expect_with_probability(found == nullptr, 0, 0.95)) {
                    return nullptr;
                }
                for (; found != nullptr; found = found->m_Next) {
                    if (strcmp(found->m_Name, n) == 0) {
                        return found;
                    }
                }
            } else {
                for (; found != nullptr; found = found->m_Next) {
                    if (found->m_Owner == obj && strcmp(found->m_Name, n) == 0) {
                        return found;
                    }
                }
            }
            return nullptr;
        }();
    }
    // FAKE: FAKE_VALUE: both arms' results go through this one null test, as in main.
    FAKE_VALUE(ui);
    if (ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = GetWriter(ui);
    writer->StartPrint();
    writer->resetCursor();
    msg::CalcLabelWidth(writer, msgLabel.c_str());
    writer->EndPrint();
}

namespace {

/** The record of layout `name` in "wld::fld::data::s_uiModelData" (the field data's ELF), or null. */
inline const UIModelData* FindUIModelData(const char* name) {
    wld::res::ResElf* resElf = g_Wld->m_UiData.getAs<wld::res::ResElf>();
    if (resElf->m_File == nullptr) {
        return nullptr;
    }
    const UIModelData* data =
        static_cast<const UIModelData*>(resElf->m_File->getSymbol("wld::fld::data::s_uiModelData"));
    if (data == nullptr) {
        return nullptr;
    }
    for (; data->m_Name != nullptr; data++) {
        if (std::strcmp(data->m_Name, name) == 0) {
            return data;
        }
    }
    return nullptr;
}

}  // namespace

/** Releases the loaded layout. */
void Layer::finalize() {
    if (m_Model != nullptr) {
        while (!m_Attachments.empty()) {
            Layer* child = m_Attachments.front()->m_Child;
            if (child != nullptr) {
                child->m_IsAttached = false;
                for (auto it = m_Attachments.begin(); it != m_Attachments.end(); ++it) {
                    if ((*it)->m_Child == child) {
                        it->reset();
                        m_Attachments.remove(*it);
                        break;
                    }
                }
            }
            std::list<std::unique_ptr<Attachment> >().swap(m_Attachments);
        }
        for (auto& entry : m_PartModels) {
            gfx::lct::Locator* locator = entry.first;
            gfx::lct::Manager* manager = locator->m_Manager;
            if (--locator->m_RefCount <= 0) {
                if (locator->nn::util::IntrusiveListNode::IsLinked()) {
                    manager->m_Locators.erase(gfx::lct::LocatorList::iterator(
                        static_cast<nn::util::IntrusiveListNode*>(locator)));
                }
                delete locator;
            }
            if (auto* root = m_Root) {
                auto* owner = entry.second->m_Obj;
                for (UI* ui = root->m_UIs; ui != nullptr;) {
                    UI* next = ui->m_Next;
                    if (ui->m_Owner == owner) {
                        root->removeUI(ui);
                    }
                    ui = next;
                }
            }
            entry.second->m_Obj->destroy();
        }
        m_PartModels.clear();
        if (auto* root = m_Root) {
            auto* owner = m_Model->m_Obj;
            for (UI* ui = root->m_UIs; ui != nullptr;) {
                UI* next = ui->m_Next;
                if (ui->m_Owner == owner) {
                    root->removeUI(ui);
                }
                ui = next;
            }
        }
        m_Model->m_Obj->destroy();
        m_Parts.clear();
        for (auto it = m_Files.begin(); it != m_Files.end(); ++it) {
            (*it)->m_Manager->release(*it);
        }
        m_Files.clear();
        m_Files.shrink_to_fit();
        std::map<gfx::lct::Locator*, BindModel*>().swap(m_PartModels);
        m_Parts.shrink_to_fit();
        m_Model = nullptr;
        m_State = 0;
        m_Root = nullptr;
        m_Scene = nullptr;
        reserved_28 = 0;
        m_Name = nullptr;
        if (m_ScissorTop != nullptr) {
            m_ScissorTop->destroy();
            m_ScissorTop = nullptr;
        }
        if (m_ScissorBottom != nullptr) {
            m_ScissorBottom->destroy();
            m_ScissorBottom = nullptr;
        }
    } else {
        while (!m_Attachments.empty()) {
            Layer* child = m_Attachments.front()->m_Child;
            if (child != nullptr) {
                child->m_IsAttached = false;
                for (auto it = m_Attachments.begin(); it != m_Attachments.end(); ++it) {
                    if ((*it)->m_Child == child) {
                        it->reset();
                        m_Attachments.remove(*it);
                        break;
                    }
                }
            }
            std::list<std::unique_ptr<Attachment> >().swap(m_Attachments);
        }
        for (auto it = m_Files.begin(); it != m_Files.end(); ++it) {
            (*it)->m_Manager->release(*it);
        }
        m_Files.clear();
        m_PartModels.clear();
        m_Parts.clear();
        m_Files.shrink_to_fit();
        std::map<gfx::lct::Locator*, BindModel*>().swap(m_PartModels);
        m_Parts.shrink_to_fit();
        m_Model = nullptr;
        m_State = 0;
        reserved_28 = 0;
        m_Root = nullptr;
        m_Scene = nullptr;
    }
}

/** Starts loading the layout named m_Name. */
void Layer::load() {
    const char* name = m_Name;
    const UIModelData* data = static_cast<const UIModelData*>(
        g_Wld->m_UiData.getAs<wld::res::ResElf>()->m_File->getSymbol("wld::fld::data::s_uiModelData"));
    while (std::strcmp(data->m_Name, name) != 0) {
        data++;
    }
    std::string path = "contents:/" + std::string(data->m_Dir) + "/" + std::string(data->m_File) + ".bfres";
    fs::File* file = fs::g_Manager->open<fs::ResFile>(path.c_str(), &fs::g_Memory);
    m_Files.push_back(file);
    m_State = 0;
}

/** Whether the layer's files are loaded. Opens the files of its parts once its own file is there. */
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) bool Layer::isLoaded() {
    if (m_Files.empty()) {
        return false;
    }
    if (m_State == 0) {
        if (!m_Files[0]->isFlag(fs::File::FLAG_READY)) {
            return false;
        }
        const UIModelData* data = FindUIModelData(m_Name);
        for (s32 i = 0; i < data->m_PartCount; i++) {
            const UIModelData::Part& part = data->m_Parts[i];
            if (part.m_Locator != nullptr && part.m_Model != nullptr) {
                if (const UIModelData* sub = FindUIModelData(part.m_Model)) {
                    std::string path = "contents:/" + std::string(sub->m_Dir) + "/" + std::string(sub->m_File) + ".bfres";
                    fs::File* file = fs::g_Manager->open<fs::ResFile>(path.c_str(), &fs::g_Memory);
                    m_Files.push_back(file);
                }
            }
        }
        if (m_Files.size() != 1) {
            m_State++;
            return false;
        }
    } else if (m_State == 1) {
        for (fs::File* file : m_Files) {
            if (!file->isFlag(fs::File::FLAG_READY)) {
                return false;
            }
        }
    } else {
        return true;
    }
    m_State = 2;
    return true;
}

/** The text locator setup build gives each part's "Txt_" node. */
void SetupTextUI(UI* ui, const UIModelData::Part* part) {
    if (std::strncmp(part->m_Locator, "Txt_", 4) != 0) {
        return;
    }
    // The part's fields are read before the calls below.
    u32 drawFlag = part->m_DrawFlag;
    const char* label = part->m_FontName;
    f32 scale = part->m_Scale;
    if (ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = GetWriter(ui);
    const char* font = part->m_Font;
    if (font != nullptr) {
        if (std::strcmp(font, "FontMario") == 0) {
            writer->SetFont(font::g_Manager->getFont(2));
        } else if (std::strcmp(font, "FontMarioOutline") == 0) {
            writer->SetFont(font::g_Manager->getFont(4));
        }
    }
    writer->SetDrawFlag(drawFlag);
    writer->m_BaseScaleX = scale;
    writer->m_BaseScaleY = -scale;
    f32 fontSize = writer->GetFontSize();
    writer->SetScale(fontSize * (writer->m_WidthRatio * scale), fontSize * -scale);
    writer->setOrigin(part->m_X, part->m_Y);
    f32 baseline;
    switch (sys::g_Language) {
    case 0:
    case 6:
    case 7:
    case 11:
    case 15:
    case 16:
        baseline = -70.0f;
        break;
    default:
        baseline = -56.0f;
        break;
    }
    f32 lineFeed = writer->GetFont() != nullptr ? static_cast<f32>(writer->GetFont()->GetLineFeed()) : 0.0f;
    f32 scaleY = writer->GetScaleY();
    // FAKE: keeps the order of the product, as main has it.
    FAKE_VALUE_FP(scaleY);
    f32 lineHeight = lineFeed * scaleY;
    writer->SetLineSpace(baseline - lineHeight);
    auto* dispBuf = writer->GetDispStringBuffer();
    dispBuf->m_Visible = !part->m_Hide;
    writer->m_Pane->m_NarrowStyle = part->m_NarrowStyle;
    if (label == nullptr) {
        return;
    }
    // FAKE: hides the writer, so that its font base is formed only here, as in main.
    FAKE_VALUE(writer);
    writer->StartPrint();
    writer->SetTextColor(msg::g_Manager->getTextColor(label));
    if (part->m_Color != nullptr) {
        // FAKE: annotation: the colour is stored off the writer itself.
        auto* w = reinterpret_cast<msg::TextWriter*>(__builtin_annotation(reinterpret_cast<uintptr_t>(writer), "fake"));
        w->SetTextColor(msg::GetColorByLabel(part->m_Color));
    }
    msg::CalcLabelWidth(writer, label);
    writer->EndPrint();
}

/** Makes the models of the layout and of its parts from the loaded files. */
void Layer::build() {
    std::vector<fs::File*>::iterator file = m_Files.begin();
    std::unique_ptr<BindModel> model = createModel(*file++);
    m_Model = model.get();
    const UIModelData* data = FindUIModelData(m_Name);
    if (m_Root != nullptr) {
        m_Root->addUIs(model->m_Obj, data);
    }
    m_Parts.push_back(std::move(model));
    for (s32 i = 0; i < data->m_PartCount; i++) {
        const UIModelData::Part& part = data->m_Parts[i];
        if (part.m_Locator == nullptr) {
            continue;
        }
        UI* ui = findUI(m_Model, part.m_Locator);
        SetupTextUI(ui, &part);
        if (part.m_Model == nullptr) {
            continue;
        }
        const UIModelData* partData = FindUIModelData(part.m_Model);
        if (partData == nullptr) {
            continue;
        }
        std::unique_ptr<BindModel> partModel = createModel(*file++);
        if (m_Root != nullptr) {
            m_Root->addUIs(partModel->m_Obj, partData);
        }
        gfx::lct::Locator* locator = m_Model->m_Obj->m_Locators->find(part.m_Locator);
        m_PartModels[locator] = partModel.get();
        m_Parts.push_back(std::move(partModel));
        for (s32 j = 0; j < partData->m_PartCount; j++) {
            const UIModelData::Part& subPart = partData->m_Parts[j];
            if (subPart.m_Locator == nullptr) {
                continue;
            }
            SetupTextUI(findUI(part.m_Locator, subPart.m_Locator), &subPart);
        }
    }
    if (m_OnLoaded) {
        m_OnLoaded();
        m_OnLoaded = nullptr;
    }
}

/** Sets up a model of `obj` with an identity transform, and its sound signal following it. */
inline BindModel::BindModel(gfx::models::DefaultObj* obj)
    : m_Obj(obj),
      m_Translate{0.0f, 0.0f, 0.0f, 0.0f},
      m_Rotate{0.0f, 0.0f, 0.0f, 0.0f},
      m_Scale{1.0f, 1.0f, 1.0f, 0.0f},
      m_Visible(true),
      reserved_44(0),
      m_SignalTarget(nullptr) {}

/**
 * Wraps `obj` in a BindModel with its sound signal (and the virtual render component when the layer asks for
 * it).
 */
static std::unique_ptr<BindModel> NewBindModel(Layer* layer, gfx::models::DefaultObj* obj) {
    BindModel* bind = new BindModel(obj);
    obj->m_VisibilityAnimToScale = true;
    bind->m_SignalTarget = new SoundSignalTarget(bind);
    bind->setSoundSignal(snd::g_Manager->CreateSoundSignal(obj->m_Name, 8, 1));
    std::unique_ptr<BindModel> model(bind);

    if (layer->m_ExtraSetup) {
        // FAKE: extend `layer` live range into the branch so it beats `bind` (equal 3728 slots) for x19.
        FAKE_USE_VOLATILE(layer);
        gfx::models::DefaultObj* modelObj = bind->m_Obj;
        auto it = modelObj->m_Components.find(gfx::VirtualRenderComponent::KIND);
        if (it == modelObj->m_Components.end() || it->second == nullptr) {
            gfx::VirtualRenderComponent* comp =
                new (::operator new(sizeof(gfx::VirtualRenderComponent))) gfx::VirtualRenderComponent();
            modelObj->m_Components.emplace(gfx::VirtualRenderComponent::KIND, comp);
            comp->m_Model = bind->m_Obj;
            const std::string name = "";
            comp->m_Name = name;
        }
    }

    return model;
}

/** Makes the model of layout file `file`. */
std::unique_ptr<BindModel> Layer::createModel(fs::File* file) {
    gfx::models::DefaultObj* obj;
    if (std::strstr(file->getName(), "/pera/") != nullptr) {
        gfx::models::DefaultObj::CreateArg arg;
        arg.m_File = static_cast<fs::GfxFile*>(file);
        arg.m_Option = nullptr;
        arg.m_MemoryPoolSet = nullptr;
        arg.m_Name = nullptr;
        arg.m_Flags = 0;
        if (m_Visible) {
            arg.m_MemoryPoolSet = m_Scene->m_MemoryPoolSet;
        }
        gfx::SceneObj* scene = m_Scene;
        gfx::models::PeraChara* pera = new gfx::models::PeraChara(*scene->m_Manager, scene, arg);
        scene->addModel(pera);
        bool keepYFlip = pera->m_KeepsYFlipBits;
        if (!keepYFlip) {
            pera->m_YFlipBits[7] = true;
        }
        bool isMario = pouch::g_PouchData->kagemarioMode &&
                       std::strstr(file->getName(), "/pera/MAR") != nullptr;
        if (!keepYFlip) {
            if (pera->m_UsesWhiteBackValue != isMario) {
                pera->m_FirstCalcFlags[2] = true;
            }
            pera->m_UsesWhiteBackValue = isMario;
            pera->m_WhiteBackValue = 0.0f;
        }
        obj = pera;
    } else {
        gfx::models::DefaultObj::CreateArg arg;
        arg.m_File = static_cast<fs::GfxFile*>(file);
        arg.m_Option = nullptr;
        arg.m_MemoryPoolSet = nullptr;
        arg.m_Name = nullptr;
        arg.m_Flags = 0;
        if (m_Visible) {
            arg.m_MemoryPoolSet = m_Scene->m_MemoryPoolSet;
        }
        gfx::SceneObj* scene = m_Scene;
        obj = new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
        scene->addModel(obj);
    }

    return NewBindModel(this, obj);
}

namespace {

/** The SDK's VectorSinCosEst, with the sine's polynomial before the cosine's as update has it. */
// FAKE: that order only steers the schedule.
inline void VectorSinCosEst(float32x4_t* pOutSin, float32x4_t* pOutCos, float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(::nn::util::detail::FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-::nn::util::detail::FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t s = vdupq_n_f32(-SinCoefficients[0]);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[1]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[2]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[3]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[4]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    s = vmulq_f32(x, s);
    float32x4_t c = vdupq_n_f32(-CosCoefficients[0]);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[1]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[2]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[3]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[4]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    *pOutSin = s;
    *pOutCos = c;
}

/**
 * The SDK's MatrixSetScaleRotateXyz: the rotation (radians about x, then y, then z) with its rows times the
 * scale, as update has it inlined twice. The statement order is main's: it decides the schedule and the
 * registers of the whole block.
 */
inline float32x4x4_t MatrixSetScaleRotateXyz(float32x4_t scale, float32x4_t radian) {
    float32x4_t s, c;
    VectorSinCosEst(&s, &c, radian);
    float32x4x4_t m;
    float32x2_t cy = vdup_n_f32(vgetq_lane_f32(c, 1));
    float32x2_t cy_cy = vset_lane_f32(vgetq_lane_f32(c, 1), cy, 1);
    float32x2_t c_hi = vget_high_f32(c);
    float32x2_t czsz = vget_low_f32(vzip2q_f32(c, s));
    float32x2_t s_hi = vget_high_f32(s);
    float32x2_t row0_lo = vmul_f32(czsz, cy_cy);
    float32x2_t sy = vdup_n_f32(vgetq_lane_f32(s, 1));
    float32x2_t sy_0 = vset_lane_f32(0.0f, sy, 1);
    float32x2_t row0_hi = vmul_f32(sy_0, float32x2_t{-1.0f, 0.0f});
    m.val[0] = vmulq_laneq_f32(vcombine_f32(row0_lo, row0_hi), scale, 0);
    float32x2_t sy_sy = vset_lane_f32(vgetq_lane_f32(s, 1), sy, 1);
    float32x2_t q_lo = vmul_f32(sy_sy, czsz);
    float32x2_t cy_0 = vset_lane_f32(0.0f, cy, 1);
    float32x2_t q_hi = vmul_f32(cy_0, float32x2_t{1.0f, 0.0f});
    float32x4_t q = vcombine_f32(q_lo, q_hi);
    float32x2_t szcz2 = vzip1_f32(s_hi, c_hi);
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x4_t q_sx = vmulq_laneq_f32(q, s, 0);
    float32x4_t szcz_cx = vmulq_laneq_f32(szcz, c, 0);
    float32x4_t szcz_cx_n = vmulq_f32(szcz_cx, float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f});
    m.val[1] = vmulq_laneq_f32(vaddq_f32(szcz_cx_n, q_sx), scale, 1);
    float32x4_t szcz_sx = vmulq_laneq_f32(szcz, s, 0);
    float32x4_t q_cx = vmulq_laneq_f32(q, c, 0);
    float32x4_t szcz_sx_n = vmulq_f32(szcz_sx, float32x4_t{1.0f, -1.0f, 0.0f, 0.0f});
    m.val[2] = vmulq_laneq_f32(vaddq_f32(szcz_sx_n, q_cx), scale, 2);
    m.val[3] = vdupq_n_f32(0.0f);
    return m;
}

}  // namespace

/** Sets `obj`'s world matrix and translation without triggering a second SRT dirty pass. */
static inline void SetModelMatrix(gfx::models::DefaultObj* obj, const nn::util::MatrixRowMajor4x3fType& mtx) {
    gfx::SrtOrderMtx43* matrix = obj->m_Matrix;
    matrix->m_Mtx = mtx;
    *matrix->m_OwnerDirty = true;
    bool dirty = obj->m_Srt->m_IsDirty;
    obj->m_Srt->m_IsDirty = false;
    nn::util::Vector3fType translate;
    nn::util::MatrixGetAxisW(&translate, mtx);
    obj->m_Translate->set(translate);
    if (!obj->m_LocatorChanged && obj->m_Srt->m_IsDirty) {
        obj->m_LocatorChanged = true;
    }
    obj->m_Srt->m_IsDirty |= dirty;
}

/** Runs the layout for a frame. */
void Layer::update() {
    bool justBuilt = false;
    if (m_Parts.empty()) {
        if (isLoaded()) {
            build();
            justBuilt = true;
        }
    }
    if (m_Model == nullptr) {
        return;
    }
    const bool hidden = m_Model->m_Obj->isHidden();
    if (!justBuilt && hidden) {
        for (const std::pair<gfx::lct::Locator* const, BindModel*>& entry : m_PartModels) {
            entry.second->m_Obj->m_HideFlags |= gfx::RenderObj::HIDE_BY_PARAMS;
        }
        for (const std::unique_ptr<Attachment>& attachment : m_Attachments) {
            attachment->m_Child->update();
        }
        if (m_ScissorTop != nullptr && m_ScissorTopLocator != nullptr && m_ScissorBottomLocator != nullptr) {
            m_ScissorTop->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        }
        return;
    }

    if (m_AnimQueue.size() != 0) {
        AnimRequest& request = m_AnimQueue.front();
        if (request.m_Part.empty()) {
            gfx::ModelAnim* anim = m_Parts.empty() ? nullptr : m_Model->m_Obj->m_AnimSet->m_Anims[request.m_Channel].get();
            if (anim == nullptr || anim->isEnd()) {
                playAnim(request.m_Anim.c_str(), 0, false, false, false);
                m_AnimQueue.erase(m_AnimQueue.begin());
            }
        } else {
            if (isPartAnimEnd(request.m_Part.c_str(), request.m_Channel)) {
                playPartAnim(request.m_Part.c_str(), request.m_Anim.c_str(), 0, false, false, false);
                m_AnimQueue.erase(m_AnimQueue.begin());
            }
        }
    }

    {
        math::Mtx43 mtx;
        mtx._m = MatrixSetScaleRotateXyz(m_Model->m_Scale, m_Model->m_Rotate);
        mtx.set_axis_w(math::Vec3(m_Model->m_Translate));
        mtx = mtx * math::Mtx43(m_Matrix);
        SetModelMatrix(m_Model->m_Obj, mtx);
    }

    if (!m_PartModels.empty()) {
        gfx::models::DefaultObj* obj = m_Model->m_Obj;
        obj->calcAnim();
        obj->m_SkipsAnim = true;
        for (const std::pair<gfx::lct::Locator* const, BindModel*>& entry : m_PartModels) {
            BindModel* part = entry.second;
            gfx::lct::Locator* locator = entry.first;
            const nn::util::MatrixRowMajor4x3fType& boneMtx =
                locator->m_Skeleton->GetWorldMtxArray()[locator->m_BoneIndex];
            math::Mtx43 mtx;
            mtx._m = MatrixSetScaleRotateXyz(part->m_Scale, part->m_Rotate);
            mtx.set_axis_w(math::Vec3(part->m_Translate));
            mtx = mtx * math::Mtx43(boneMtx._m);
            SetModelMatrix(part->m_Obj, mtx);

            gfx::lct::Locator* boneLocator = entry.first;
            bool visible =
                static_cast<nn::g3d::ModelObj*>(boneLocator->m_Manager->m_Model->getG3dModel())
                    ->IsBoneVisible(boneLocator->m_BoneIndex) &
                (boneLocator->m_IsShownByScale != 0);
            if (visible) {
                entry.second->m_Obj->setHiddenByParams(false);
            } else {
                entry.second->m_Obj->setHiddenByParams(true);
            }
        }
    } else if (!m_Attachments.empty()) {
        gfx::models::DefaultObj* obj = m_Model->m_Obj;
        obj->calcAnim();
        obj->m_SkipsAnim = true;
    }

    // Whether this layer was built before the children's updates.
    const bool built = !m_Parts.empty();
    for (const std::unique_ptr<Attachment>& attachment : m_Attachments) {
        if (built && !attachment->m_Child->m_Parts.empty()) {
            gfx::lct::Locator* locator = findLocator(attachment->m_Locator.c_str());
            math::Mtx43 boneMtx(locator->m_Skeleton->GetWorldMtxArray()[locator->m_BoneIndex]._m);
            static math::Mtx43 s_AttachMtx = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
            math::Mtx43 mtx = s_AttachMtx;
            mtx.set_axis_w(attachment->m_Offset);
            // FAKE: a local for the child, taken before the product.
            Layer* child = attachment->m_Child;
            child->m_Matrix = mtx * boneMtx;
        }
        attachment->m_Child->update();
    }

    if (m_ScissorTop != nullptr && m_ScissorTopLocator != nullptr && m_ScissorBottomLocator != nullptr) {
        if (m_Model != nullptr && (m_Model->m_Obj->m_HideFlags & gfx::RenderObj::HIDE_MASK) == 0 &&
            m_ScissorTopLocator->m_IsVisible && m_ScissorBottomLocator->m_IsVisible) {
            m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
        } else {
            m_ScissorTop->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        }
        math::Vec3 topPos(m_ScissorTopLocator->m_WorldPos);
        math::Vec3 bottomPos(m_ScissorBottomLocator->m_WorldPos);
        // FAKE: declared before x and y, set after them.
        f32 w;
        f32 x = topPos.get_x() + 960.0f;
        f32 y = bottomPos.get_y() + 540.0f;
        w = bottomPos.get_x() - topPos.get_x();
        f32 h = topPos.get_y() - bottomPos.get_y();
        // With both locators at z = 0 the two scissors get fixed depths.
        if (topPos.get_z() == 0.0f && bottomPos.get_z() == 0.0f) {
            bottomPos.set_z(-1001.0f);
            topPos.set_z(-1000.0f);
        }
        if (x < 0.0f) {
            w += x;
            x = 0.0f;
        } else if (x + w >= 1920.0f) {
            w = 1920.0f - x;
        }
        if (y < 0.0f) {
            h += y;
            y = 0.0f;
        } else if (y + h >= 1080.0f) {
            h = 1080.0f - y;
        }
        // FAKE: each destination is taken before its value: clang computes an assignment's right side first,
        // main converts after reloading the object.
        s32& scissorX = m_ScissorTop->m_Scissor[0];
        scissorX = static_cast<s32>(x);
        s32& scissorW = m_ScissorTop->m_Scissor[2];
        scissorW = static_cast<s32>(w);
        s32& scissorY = m_ScissorTop->m_Scissor[1];
        scissorY = static_cast<s32>(y);
        s32& scissorH = m_ScissorTop->m_Scissor[3];
        scissorH = static_cast<s32>(h);
        auto calcDepth = [](gfx::Camera* cam, const math::Vec3& p) -> f32 {
            math::Mtx43 view(cam->m_ViewMtx);
            math::Mtx44 vp = view * math::Mtx44(cam->m_ProjMtx);
            return p.get_x() * vp.get_axis_x().get_z() + p.get_y() * vp.get_axis_y().get_z() +
                   p.get_z() * vp.get_axis_z().get_z() + vp.get_axis_w().get_z();
        };
        gfx::models::ScissorObj* top = m_ScissorTop;
        top->m_ElementDepth = calcDepth(top->m_Scene->m_Camera, bottomPos);
        gfx::models::ScissorObj* bottom = m_ScissorBottom;
        bottom->m_ElementDepth = calcDepth(bottom->m_Scene->m_Camera, topPos);
    }
}

/**
 * Prints `text` (or `label` then `text`) on node `node` ("part/node" for a part's) from `pos`, within width
 * and height.
 */
void Layer::printText(const std::string& node, const std::string& text, math::Vec3 pos,
                      s32 width, s32 height, const char* label) {
    UI* ui;
    if (node.find("/") == std::string::npos) {
        if (m_Model == nullptr || m_Root == nullptr) {
            return;
        }
        ui = findUI(m_Model, node.c_str());
    } else {
        size_t slash = node.find("/");
        std::string part = node.substr(0, slash);
        std::string name = node.substr(slash + 1);
        const char* p = part.c_str();
        const char* n = name.c_str();
        // findUI(part, name) written out, with findPartModel inlined.
        // FAKE: branch weights, here and in the tests below: with every null test and the end of the part
        // models unlikely,
        // the search loops are hot enough that `ui` stays in the returned register and the `part` string's
        // flag is spilled where it is computed, as in main.
        ui = [&]() -> UI* {
            BindModel* model = nullptr;
            if (p == nullptr) {
                if (__builtin_expect_with_probability(m_Model == nullptr, 0, 0.95) || m_Root == nullptr) {
                    return nullptr;
                }
                model = m_Model;
            } else {
                for (auto it = m_PartModels.begin();
                     // FAKE: branch weight: it decides the order of the blocks.
                     __builtin_expect_with_probability(it != m_PartModels.end(), 1, 0.95); ++it) {
                    if (strcmp(p, it->first->m_Name) == 0) {
                        model = it->second;
                        break;
                    }
                }
            }
            // FAKE: branch weight: it decides the order of the blocks.
            if (__builtin_expect_with_probability(model == nullptr, 0, 0.95) ||
                __builtin_expect_with_probability(m_Root == nullptr, 0, 0.95)) {
                return nullptr;
            }
            gfx::models::DefaultObj* obj = model->m_Obj;
            UI* found = m_Root->m_UIs;
            if (obj == nullptr) {
                // FAKE: branch weight: it decides the order of the blocks.
                if (__builtin_expect_with_probability(found == nullptr, 0, 0.95)) {
                    return nullptr;
                }
                for (; found != nullptr; found = found->m_Next) {
                    if (strcmp(found->m_Name, n) == 0) {
                        return found;
                    }
                }
            } else {
                // FAKE: branch weight: it decides the order of the blocks.
                if (__builtin_expect_with_probability(found == nullptr, 0, 0.95)) {
                    return nullptr;
                }
                for (; found != nullptr; found = found->m_Next) {
                    if (found->m_Owner == obj && strcmp(found->m_Name, n) == 0) {
                        return found;
                    }
                }
            }
            return nullptr;
        }();
    }
    // FAKE: FAKE_VALUE: both arms' results go through this one null test, as in main.
    FAKE_VALUE(ui);
    if (ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = GetWriter(ui);
    writer->StartPrint();
    writer->setOrigin(pos.get_x(), pos.get_y());
    if (label != nullptr) {
        msg::CalcLabelLinesWidth(writer, label, width, height, text.c_str(), "");
    } else {
        msg::CalcLabelLinesWidth(writer, text.c_str(), width, height, "", "");
    }
    writer->EndPrint();
}

/**
 * Prints message `msgLabel` on node `node` ("part/node" for a part's) from `origin`, with the two print
 * options and the style `style`.
 */
void Layer::setTextBox(const std::string& node, const std::string& msgLabel, math::Vec3 origin,
                       s32 option0, s32 option1, const std::string& style) {
    UI* ui;
    if (node.find("/") == std::string::npos) {
        if (m_Model == nullptr || m_Root == nullptr) {
            return;
        }
        ui = findUI(m_Model, node.c_str());
    } else {
        size_t slash = node.find("/");
        std::string part = node.substr(0, slash);
        std::string name = node.substr(slash + 1);
        const char* p = part.c_str();
        const char* n = name.c_str();
        // findUI(part, name) written out, with findPartModel inlined.
        // FAKE: branch weights, here and in the tests below: with every null test and the end of the part
        // models unlikely,
        // the search loops are hot enough that `ui` stays in the returned register and the `part` string's
        // flag is spilled where it is computed, as in main.
        ui = [&]() -> UI* {
            BindModel* model = nullptr;
            if (p == nullptr) {
                if (__builtin_expect_with_probability(m_Model == nullptr, 0, 0.95) || m_Root == nullptr) {
                    return nullptr;
                }
                model = m_Model;
            } else {
                for (auto it = m_PartModels.begin();
                     // FAKE: branch weight: it decides the order of the blocks.
                     __builtin_expect_with_probability(it != m_PartModels.end(), 1, 0.95); ++it) {
                    if (strcmp(p, it->first->m_Name) == 0) {
                        model = it->second;
                        break;
                    }
                }
            }
            // FAKE: branch weight: it decides the order of the blocks.
            if (__builtin_expect_with_probability(model == nullptr, 0, 0.95) ||
                __builtin_expect_with_probability(m_Root == nullptr, 0, 0.95)) {
                return nullptr;
            }
            gfx::models::DefaultObj* obj = model->m_Obj;
            UI* found = m_Root->m_UIs;
            if (obj == nullptr) {
                // FAKE: branch weight: it decides the order of the blocks.
                if (__builtin_expect_with_probability(found == nullptr, 0, 0.95)) {
                    return nullptr;
                }
                for (; found != nullptr; found = found->m_Next) {
                    if (strcmp(found->m_Name, n) == 0) {
                        return found;
                    }
                }
            } else {
                // FAKE: branch weight: it decides the order of the blocks.
                if (__builtin_expect_with_probability(found == nullptr, 0, 0.95)) {
                    return nullptr;
                }
                for (; found != nullptr; found = found->m_Next) {
                    if (found->m_Owner == obj && strcmp(found->m_Name, n) == 0) {
                        return found;
                    }
                }
            }
            return nullptr;
        }();
    }
    // FAKE: FAKE_VALUE: both arms' results go through this one null test, as in main.
    FAKE_VALUE(ui);
    if (ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = GetWriter(ui);
    msg::SetTextStyle(writer, style.c_str());
    writer->StartPrint();
    writer->setOrigin(origin.get_x(), origin.get_y());
    msg::pm2::InsertValues values;
    char16_t text[0x200];
    size_t length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel.c_str());
    // The width is measured for nothing: neither result is used.
    msg::CalcLinesWidth(writer, msg::AsU16(text), length, option0, option1);
    msg::CalcLabelWidth(writer, style.c_str());
    writer->EndPrint();
}

/** The same with one number inserted. */
void Layer::setText(const std::string& node, const std::string& msgLabel, s32 value) {
    UI* ui;
    if (node.find("/") == std::string::npos) {
        if (m_Model == nullptr || m_Root == nullptr) {
            return;
        }
        ui = findUI(m_Model, node.c_str());
    } else {
        size_t slash = node.find("/");
        std::string part = node.substr(0, slash);
        std::string name = node.substr(slash + 1);
        const char* p = part.c_str();
        const char* n = name.c_str();
        // findUI(part, name) written out.
        ui = [&]() -> UI* {
            BindModel* model;
            if (p == nullptr) {
                if (m_Model == nullptr || m_Root == nullptr) {
                    return nullptr;
                }
                model = m_Model;
            } else {
                model = findPartModel(p);
            }
            if (model == nullptr || m_Root == nullptr) {
                return nullptr;
            }
            gfx::models::DefaultObj* obj = model->m_Obj;
            UI* found = m_Root->m_UIs;
            if (obj == nullptr) {
                // FAKE: __builtin_expect_with_probability: main places this loop at the end of the function
                // and searches with `ui` in the returned register.
                if (__builtin_expect_with_probability(found == nullptr, 0, 0.95)) {
                    return nullptr;
                }
                for (; found != nullptr; found = found->m_Next) {
                    if (strcmp(found->m_Name, n) == 0) {
                        return found;
                    }
                }
            } else {
                for (; found != nullptr; found = found->m_Next) {
                    if (found->m_Owner == obj && strcmp(found->m_Name, n) == 0) {
                        return found;
                    }
                }
            }
            return nullptr;
        }();
    }
    // FAKE: FAKE_VALUE: both arms' results go through this one null test, as in main.
    FAKE_VALUE(ui);
    if (ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = GetWriter(ui);
    writer->StartPrint();
    writer->SetCursor(writer->m_OriginX, writer->m_OriginY);
    msg::pm2::InsertValues values;
    values.values[0] = value;
    char16_t text[0x100];
    size_t length = msg::pm2::ExpandText(values, text, 0x200, msgLabel.c_str());
    // Printed by a copy of the writer, whose cursor the writer takes after it.
    writer->Print(msg::AsU16(text), static_cast<s32>(length));
    writer->EndPrint();
}

/** Lets the layer, or the part at `node`, always face the camera. */
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) void Layer::setBillboard(const char* node) {
    BindModel* model;
    if (node == nullptr) {
        model = m_Model;
        if (model == nullptr) {
            return;
        }
    } else {
        model = findPartModel(node);
        if (model == nullptr) {
            return;
        }
    }
    model->m_Obj->m_Srt->setBillboardType(1);
    model->m_Obj->m_Srt->setBillboard(g_Wld->m_GfxObj->getCamera3d());
}

BindModel::~BindModel() {
    if (m_SoundSignal.isValid()) {
        snd::g_Manager->ReleaseSoundSignal(m_SoundSignal);
        delete m_SignalTarget;
        m_SoundSignal.clear();
        m_SignalTarget = nullptr;
    }
}

}  // namespace ui

namespace {

// FAKE: main keeps the queue's push_back out of line for queueAnim; libc++ marks push_back
// exclude_from_explicit_instantiation, so a used member pointer emits it here. Without it queueAnim inlines
// push_back (760 bytes vs 184).
__attribute__((used)) void (std::vector<ui::Layer::AnimRequest>::*const s_KeepAnimQueuePushBack)(
    ui::Layer::AnimRequest&&) = &std::vector<ui::Layer::AnimRequest>::push_back;

}  // namespace
