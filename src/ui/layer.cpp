// ui::Layer, a HUD layout, and ui::BindModel, the model it shows (0x71002e8800-0x71002f0ae8).

#include "ui/layer.h"

#include <cstring>

#include "font/manager.h"
#include "gfx/camera.h"
#include "gfx/lct/locator.h"
#include "gfx/models/pera_chara.h"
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
#include "pouch/pouch.h"
#include "snd/manager.h"
#include "snd/sound_signal.h"
#include "ui/sound_signal_target.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace sys {
extern __attribute__((visibility("hidden"))) nn::settings::Language g_Language;
}  // namespace sys

namespace ui {

namespace {

// The sound signal of `model`, or null.
inline snd::SoundSignal* GetSoundSignal(BindModel* model) {
    return model->m_SoundSignal.Get<snd::SoundSignal>();
}

// The locator on the bone called `name` of `model`, made if there is none yet.
inline gfx::lct::Locator* GetLocator(BindModel* model, const char* name) {
    gfx::lct::Manager* locators = model->m_Obj->m_Locators;
    s32 index = gfx::lct::FindBoneIndex(locators->m_Skeleton, name);
    if (index == 0xffff || index < 0) {
        return nullptr;
    }
    gfx::lct::LocatorList::iterator it = locators->m_Locators.begin();
    for (; it != locators->m_Locators.end(); ++it) {
        if (it->m_BoneIndex == index) {
            break;
        }
    }
    if (it != locators->m_Locators.end()) {
        return &*it;
    }
    gfx::lct::Locator* locator = model->m_Obj->addLocator(index);
    gfx::models::DefaultObj* obj = model->m_Obj;
    if (!obj->m_SkipsAnim) {
        obj->calcAnim();
        obj->m_SkipsAnim = true;
    }
    return locator;
}

// The animation on channel `channel` of `model`.
inline gfx::ModelAnim* GetAnim(BindModel* model, s32 channel) {
    return model->m_Obj->m_AnimSet->m_Anims[channel];
}

}  // namespace

Layer::Layer() {}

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

void Layer::setOnLoaded(const std::function<void()>& onLoaded) {
    m_OnLoaded = onLoaded;
}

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

UI* Layer::findUI(const char* name) {
    return findUI(m_Model, name);
}

BindModel* Layer::findPartModel(const char* part) {
    for (const std::pair<gfx::lct::Locator* const, BindModel*>& entry : m_PartModels) {
        if (strcmp(part, entry.first->m_Name) == 0) {
            return entry.second;
        }
    }
    return nullptr;
}

bool Layer::isPartAnimEnd(const char* part, s32 channel) {
    BindModel* model = findPartModel(part);
    if (model == nullptr) {
        return true;
    }
    gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[channel];
    if (anim == nullptr) {
        return true;
    }
    return anim->isEnd();
}

void Layer::playAnim(const char* name, s32 channel, bool force, bool sync, bool stop) {
    if (m_Parts.empty()) {
        return;
    }
    BindModel* model = m_Model;
    if (!force) {
        gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[channel];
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
        std::vector<gfx::ModelAnim*>& anims = m_Model->m_Obj->m_AnimSet->m_Anims;
        f32 frame = 0.0f;
        if (anims[0] != nullptr && anims[0]->m_FrameCtrl != nullptr) {
            frame = anims[0]->m_FrameCtrl->m_EndFrame;
        }
        gfx::ModelAnim* anim = anims[channel];
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            anim->setFrame(frame);
        }
    }
}

void Layer::playPartAnim(const char* part, const char* name, s32 channel, bool force, bool sync, bool stop) {
    BindModel* model = findPartModel(part);
    if (model == nullptr) {
        return;
    }
    if (!force) {
        gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[channel];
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
        gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[channel];
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            anim->setFrame(static_cast<s32>(anim->m_FrameCtrl->m_EndFrame));
        }
    }
}

void Layer::hide() { refresh(); }

void Layer::show() {
    for (const std::unique_ptr<BindModel>& part : m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (m_ScissorTop != nullptr) {
        m_ScissorTop->m_Flags &= ~OBJECT_DIRTY;
    }
    if (m_ScissorBottom != nullptr) {
        m_ScissorBottom->m_Flags &= ~OBJECT_DIRTY;
    }
}

// 0x71002ec818
const nn::util::Vector3f& Layer::getLocatorPos(const char* part, const char* lct) {
    gfx::lct::Locator* locator;
    if (lct == nullptr) {
        locator = findLocator(part);
    } else {
        BindModel* model = findPartModel(part);
        if (model == nullptr) {
            return nn::util::Vector3f::ConstantZero;
        }
        gfx::lct::Manager* locators = model->m_Obj->m_Locators;
        s32 index = gfx::lct::FindBoneIndex(locators->m_Skeleton, lct);
        gfx::lct::LocatorList::iterator it = locators->m_Locators.begin();
        for (; it != locators->m_Locators.end(); ++it) {
            if (it->m_BoneIndex == index) {
                break;
            }
        }
        if (it != locators->m_Locators.end()) {
            return reinterpret_cast<const nn::util::Vector3f&>(it->m_WorldPos);
        }
        locator = GetLocator(model, lct);
    }
    if (locator == nullptr) {
        return nn::util::Vector3f::ConstantZero;
    }
    return reinterpret_cast<const nn::util::Vector3f&>(locator->m_WorldPos);
}

// 0x71002ecf90
const char* Layer::getPartAnimName(const char* part, s32 channel) {
    const char* name = "";
    if (BindModel* model = findPartModel(part)) {
        if (gfx::ModelAnim* anim = GetAnim(model, channel)) {
            name = anim->m_Name;
        }
    }
    return name;
}

void Layer::setAnimFrame(s32 channel, f32 frame) {
    if (m_Parts.empty()) {
        return;
    }
    gfx::ModelAnim* anim = GetAnim(m_Model, channel);
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        anim->setFrame(frame);
    }
}

void Layer::setAnimSpeed(s32 channel, f32 speed) {
    if (m_Parts.empty()) {
        return;
    }
    gfx::ModelAnim* anim = GetAnim(m_Model, channel);
    if (anim != nullptr) {
        anim->m_Speed = speed;
    }
}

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

void Layer::setAnimEnd(s32 channel) {
    if (m_Parts.empty()) {
        return;
    }
    gfx::ModelAnim* anim = GetAnim(m_Model, channel);
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        anim->setFrame(anim->m_FrameCtrl->m_EndFrame);
    }
}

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

// The text locator called `node` of `model`; it must exist (the setText family does not test).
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

inline msg::TextWriter* GetWriter(UI* ui) { return ui->m_TextPane.operator->()->m_Writer; }

// The size of the buffer a message is expanded into.
const s32 TEXT_SIZE = 0x100;

// Prints `length` units of `text` from the writer's cursor, through a copy of its base writer.
inline void PrintText(msg::TextWriter* writer, const char16_t* text, s32 length) {
    nn::font::TextWriterBase<u16> printer(*writer);
    printer.PrintImpl(reinterpret_cast<const u16*>(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
}

// Expands `msgLabel` with `values` and prints it on the text locator `node` of `model`.
// FAKE: always_inline (docs/FAKES.md): main inlines SetExpandedText and SetExpandedTextAt into
// every setText/setPartText overload.
__attribute__((always_inline)) inline void SetExpandedText(BindModel* model, SceneNode* root, const char* node, const char* msgLabel,
                            const msg::pm2::InsertValues& values) {
    char16_t text[TEXT_SIZE];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    msg::TextWriter* writer = GetWriter(GetTextUI(model, root, node));
    writer->resetCursor();
    writer->StartPrint();
    PrintText(writer, text, length);
    writer->EndPrint();
}

// The same, printed from (x, y).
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

// The model on locator `part`, or the layout's own when `part` is null.
inline BindModel* GetPartOrModel(Layer* layer, const char* part) {
    return part != nullptr ? layer->getPartModel(part) : layer->m_Model;
}

}  // namespace

// 0x71002eac9c
UI* Layer::findUI(const char* part, const char* name) {
    BindModel* model = part == nullptr ? m_Model : findPartModel(part);
    return findUI(model, name);
}

// 0x71002ec14c
gfx::lct::Locator* Layer::findLocator(const char* name) {
    if (m_Model == nullptr) {
        return nullptr;
    }
    if (gfx::lct::Locator* locator = m_Model->findLocator(name)) {
        return locator;
    }
    return GetLocator(m_Model, name);
}

// 0x71002ec3a8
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
        locator->m_IsVisible = true;
    }
}

// 0x71002ec5bc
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
        locator->m_IsVisible = false;
    }
}

// Stops and deletes the animation on channel `index` of `model`.
static void RemoveAnime(BindModel* model, s32 index) {
    if (model->m_SoundSignal.GetPtr() != nullptr) {
        snd::SoundSignal::StopAnime(GetSoundSignal(model), index, false, 0.0f);
    }
    std::vector<gfx::ModelAnim*>& anims = model->m_Obj->m_AnimSet->m_Anims;
    if (gfx::ModelAnim* anim = anims[index]) {
        anim->unbind();
        anims[index] = nullptr;
        // FAKE: main deletes it through its vtable's deleting destructor (slot 1); ModelAnim's
        // vtable is not declared yet.
        delete anim;
    }
}

// 0x71002ec9dc
void Layer::removeAnime(s32 index) {
    if (m_Parts.empty() || GetAnim(m_Model, index) == nullptr) {
        return;
    }
    RemoveAnime(m_Model, index);
}

// 0x71002ecaa8
void Layer::removeAnime(const char* lct, s32 index) {
    BindModel* model = findPartModel(lct);
    if (model == nullptr || GetAnim(model, index) == nullptr) {
        return;
    }
    RemoveAnime(model, index);
}

// 0x71002eced8
void Layer::queueAnim(const char* name, s32 channel) {
    AnimRequest request;
    request.m_Anim = name;
    request.m_Channel = channel;
    m_AnimQueue.push_back(std::move(request));
}

// 0x71002ed488
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Layer::setScissor(const char* top, const char* bottom) {
    if (m_ScissorTop == nullptr) {
        // TODO: makes two 0x640-byte "ScissorObj" objects (constructor 0x71009609cc, a 1920x1080
        // create argument) in the scene of the graphics manager and adds them (0x71003310f4).
    }
    m_ScissorTop->m_Flags &= ~OBJECT_DIRTY;
    m_ScissorBottom->m_Flags &= ~OBJECT_DIRTY;
    gfx::lct::Manager* locators = m_Model->m_Obj->m_Locators;
    if (locators->findBoneIndex(top) != -1 && locators->findBoneIndex(bottom) != -1) {
        m_ScissorTopLocator = findLocator(top);
        m_ScissorBottomLocator = findLocator(bottom);
    }
}

// 0x71002ed60c
void Layer::setText(const char* node, const char* msgLabel) {
    msg::TextWriter* writer = GetWriter(GetTextUI(m_Model, m_Root, node));
    writer->StartPrint();
    writer->resetCursor();
    writer->printLabel(msgLabel);
    writer->EndPrint();
}

// 0x71002ed6d4
void Layer::setText(const char* node, const char* msgLabel, const char* text0, const char* text1,
                    const char* text2, const char* text3) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(text0);
    values.values[1] = msg::Message::Value(text1);
    values.values[2] = msg::Message::Value(text2);
    values.values[3] = msg::Message::Value(text3);
    SetExpandedText(m_Model, m_Root, node, msgLabel, values);
}

// 0x71002edb3c
void Layer::setText(const char* node, const char* msgLabel, const char* text0, const char* text1,
                    const char* text2, const char* text3, const char* text4) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(text0);
    values.values[1] = msg::Message::Value(text1);
    values.values[2] = msg::Message::Value(text2);
    values.values[3] = msg::Message::Value(text3);
    values.values[4] = msg::Message::Value(text4);
    SetExpandedText(m_Model, m_Root, node, msgLabel, values);
}

// 0x71002ee00c
void Layer::setPartText(const char* part, const char* node, const char* msgLabel) {
    msg::TextWriter* writer = GetWriter(GetTextUI(GetPartOrModel(this, part), m_Root, node));
    writer->StartPrint();
    writer->resetCursor();
    writer->printLabel(msgLabel);
    writer->EndPrint();
}

// 0x71002ee15c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Layer::setText(const char* node, const char* msgLabel, s32 value0, s32 value1, s32 value2, s32 value3,
                    s32 value4) {
    msg::pm2::InsertValues values;
    values.values[0].intValue = value0;
    values.values[1].intValue = value1;
    values.values[2].intValue = value2;
    values.values[3].intValue = value3;
    values.values[4].intValue = value4;
    SetExpandedText(m_Model, m_Root, node, msgLabel, values);
}

// 0x71002ee3b0
void Layer::setPartText(const char* part, const char* node, const char* msgLabel, s32 value0, s32 value1,
                        s32 value2, s32 value3) {
    msg::pm2::InsertValues values;
    values.values[0].intValue = value0;
    values.values[1].intValue = value1;
    values.values[2].intValue = value2;
    values.values[3].intValue = value3;
    SetExpandedText(GetPartOrModel(this, part), m_Root, node, msgLabel, values);
}

// 0x71002ee678
void Layer::setPartText(const char* part, const char* node, const char* msgLabel, s32 value) {
    msg::pm2::InsertValues values;
    values.values[0].intValue = value;
    // TODO: prints through 0x71002a5210 (a msg::TextWriter member) rather than PrintImpl.
    SetExpandedText(GetPartOrModel(this, part), m_Root, node, msgLabel, values);
}

// 0x71002ee8cc
void Layer::setText(const char* node, const char* msgLabel, const char* msgLabel2, f32 x, f32 y) {
    msg::TextWriter* writer = GetWriter(GetTextUI(m_Model, m_Root, node));
    writer->StartPrint();
    writer->setOrigin(x, y);
    writer->printLabel(msgLabel);
    if (msgLabel2 != nullptr) {
        // TODO: the next line is the cursor's y plus the font's line feed (Font vtable +0x58)
        // times the y scale (CharWriter + 0x10) plus the line space (TextWriterBase + 0x44).
        writer->setOrigin(x, writer->GetCursorY());
        writer->printLabel(msgLabel2);
    }
    writer->EndPrint();
}

// 0x71002eea08
void Layer::setText(const char* node, const char* msgLabel, const char* text0, const char* text1,
                    const char* text2, const char* text3, f32 x, f32 y) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(text0);
    values.values[1] = msg::Message::Value(text1);
    values.values[2] = msg::Message::Value(text2);
    values.values[3] = msg::Message::Value(text3);
    SetExpandedTextAt(m_Model, m_Root, node, msgLabel, values, x, y);
}

// 0x71002eee68
void Layer::setText(const char* node, const char* msgLabel, const char* text0, const char* text1,
                    const char* text2, const char* text3, const char* text4, f32 x, f32 y) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(text0);
    values.values[1] = msg::Message::Value(text1);
    values.values[2] = msg::Message::Value(text2);
    values.values[3] = msg::Message::Value(text3);
    values.values[4] = msg::Message::Value(text4);
    SetExpandedTextAt(m_Model, m_Root, node, msgLabel, values, x, y);
}

// 0x71002ef348
void Layer::setText(const std::string& node, const std::string& msgLabel) {
    // A "part/node" path names a node of the model on locator `part`.
    std::string::size_type slash = node.find('/');
    if (slash == std::string::npos) {
        setText(node.c_str(), msgLabel.c_str());
        return;
    }
    std::string part = node.substr(0, slash);
    std::string name = node.substr(slash + 1);
    setPartText(part.c_str(), name.c_str(), msgLabel.c_str());
}

namespace {

// The record of layout `name` in "wld::fld::data::s_uiModelData" (the field data's ELF), or
// null.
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

// 0x71002e8a9c
void Layer::finalize() {
    // TODO (2360 bytes): detaches this layer from the layers it is attached to and its children
    // from it (std::list<unique_ptr<Attachment>>::remove, 0x71002f06c4), releases the part
    // models (m_PartModels' tree, 0x71002f097c) and m_Parts (shrink_to_fit, 0x71002e93d4), gives
    // m_Files back to fs::Manager (0x7100303a00), and deletes the scissor objects.
    m_Attachments.clear();
    m_PartModels.clear();
    m_Parts.clear();
    m_Parts.shrink_to_fit();
    m_Files.clear();
    m_AnimQueue.clear();
    m_Model = nullptr;
    m_State = 0;
}

// 0x71002e94d8
void Layer::load() {
    // Opens "contents:/<m_Name>.bfres" and the file of every part's model the layout's
    // s_uiModelData record names.
    // TODO (1164 bytes): the directory between "contents:/" and the name, and the state values.
    std::string path = std::string("contents:/") + m_Name + ".bfres";
    m_Files.push_back(fs::g_Manager->open<fs::ResFile>(path.c_str(), nullptr));
    if (const UIModelData* data = FindUIModelData(m_Name)) {
        for (s32 i = 0; i < data->m_PartCount; i++) {
            const UIModelData::Part& part = data->m_Parts[i];
            if (part.m_Locator != nullptr && part.m_Model != nullptr) {
                std::string partPath = std::string("contents:/") + part.m_Model + ".bfres";
                m_Files.push_back(fs::g_Manager->open<fs::ResFile>(partPath.c_str(), nullptr));
            }
        }
    }
    m_State = 1;
}

// 0x71002e9a04
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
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
                    std::string path = std::string("contents:/") + sub->m_Dir + "/" + sub->m_File + ".bfres";
                    m_Files.push_back(fs::g_Manager->open<fs::ResFile>(path.c_str(), &fs::g_Memory));
                }
            }
        }
        if (m_Files.size() == 1) {
            m_State = 2;
            return true;
        }
        m_State++;
        return false;
    }
    if (m_State == 1) {
        for (fs::File* file : m_Files) {
            if (!file->isFlag(fs::File::FLAG_READY)) {
                return false;
            }
        }
        m_State++;
        return true;
    }
    return true;
}

// 0x71002e9fec
void SetupTextUI(UI* ui, const UIModelData::Part* part) {
    if (std::strncmp(part->m_Locator, "Txt_", 4) != 0 || ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = GetWriter(ui);
    u32 fontId = 2;
    if (part->m_Font != nullptr &&
        (std::strcmp(part->m_Font, "FontMario") == 0 || std::strcmp(part->m_Font, "FontMarioOutline") == 0)) {
        fontId = 4;
    }
    writer->SetFont(font::g_Manager->getFont(fontId));
    writer->SetDrawFlag(part->m_DrawFlag);
    writer->m_BaseScaleX = part->m_Scale;
    writer->m_BaseScaleY = -part->m_Scale;
    f32 fontSize = writer->GetFontSize();
    writer->SetScale(fontSize * (writer->m_WidthRatio * part->m_Scale), fontSize * -part->m_Scale);
    writer->setOrigin(part->m_X, part->m_Y);
    f32 baseline = -80.0f;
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
        break;
    }
    f32 lineHeight = writer->GetFont() != nullptr ? writer->GetFont()->GetLineFeed() * writer->GetScaleY() : 0.0f;
    writer->SetLineSpace(baseline - lineHeight);
    writer->GetDispStringBuffer()->m_Visible = !part->m_Hide;
    writer->m_Pane->m_NarrowStyle = part->m_NarrowStyle;
    if (part->m_FontName == nullptr) {
        return;
    }
    writer->StartPrint();
    writer->SetTextColor(msg::g_Manager->getTextColor(part->m_FontName));
    if (part->m_Color != nullptr) {
        LMS_Color color;
        LMS_GetColorByLabel(msg::g_Manager->m_Project->m_Binary, part->m_Color, &color);
        writer->SetTextColor(*reinterpret_cast<const nn::util::Color4u8*>(&color));
    }
    writer->printLabel(part->m_FontName);
    writer->EndPrint();
}

// 0x71002ea1fc
void Layer::build() {
    std::vector<fs::File*>::iterator file = m_Files.begin();
    std::unique_ptr<BindModel> model = createModel(*file++);
    m_Model = model.get();
    const UIModelData* data = FindUIModelData(m_Name);
    if (m_Root != nullptr) {
        m_Root->addUIs(m_Model->m_Obj, data);
    }
    m_Parts.push_back(std::move(model));
    for (s32 i = 0; data != nullptr && i < data->m_PartCount; i++) {
        const UIModelData::Part& part = data->m_Parts[i];
        if (part.m_Locator == nullptr) {
            continue;
        }
        UI* ui = (m_Model != nullptr && m_Root != nullptr) ? findUI(m_Model, part.m_Locator) : nullptr;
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
    }
    // TODO: the second pass over the model when m_ExtraSetup is set (DefaultObj + 0x5c0).
    if (m_OnLoaded) {
        std::function<void()> onLoaded = std::move(m_OnLoaded);
        m_OnLoaded = nullptr;
        onLoaded();
    }
}

// 0x71002ea6f0
std::unique_ptr<BindModel> Layer::createModel(fs::File* file) {
    const char* name = file->getName();
    gfx::models::DefaultObj::CreateArg arg = {};
    arg.m_File = static_cast<fs::GfxFile*>(file);
    arg.m_MemoryPoolSet = m_Visible ? m_Scene->m_MemoryPoolSet : nullptr;

    gfx::models::DefaultObj* obj;
    if (std::strstr(name, "/pera/") != nullptr) {
        gfx::models::PeraChara* pera = new gfx::models::PeraChara(*m_Scene->m_Manager, m_Scene, arg);
        m_Scene->addModel(pera);
        bool keepYFlip = pera->m_KeepsYFlipBits;
        if (!keepYFlip) {
            pera->m_YFlipBits[7] = true;
        }
        if (pouch::g_PouchData->kagemarioMode) {
            bool isMario = std::strstr(name, "/pera/MAR") != nullptr;
            if (!keepYFlip) {
                if (pera->m_UsesWhiteBackValue != isMario) {
                    pera->m_FirstCalcFlags[2] = true;
                }
                pera->m_UsesWhiteBackValue = isMario;
                pera->m_WhiteBackValue = 0.0f;
            }
        }
        obj = pera;
    } else {
        obj = new gfx::models::DefaultObj(*m_Scene->m_Manager, m_Scene, arg);
        m_Scene->addModel(obj);
    }

    std::unique_ptr<BindModel> model(new BindModel());
    model->m_Obj = obj;
    model->m_Translate = float32x4_t{0.0f, 0.0f, 0.0f, 0.0f};
    model->m_Rotate = float32x4_t{0.0f, 0.0f, 0.0f, 0.0f};
    model->m_Scale = float32x4_t{1.0f, 1.0f, 1.0f, 1.0f};
    model->m_Visible = true;
    model->m_Unused44 = 0;
    obj->m_VisibilityAnimToScale = true;
    model->m_SignalTarget = new SoundSignalTarget(model.get());
    model->m_SoundSignal = snd::g_Manager->CreateSoundSignal(obj->m_Name, 8, 1);

    if (m_ExtraSetup) {
        auto it = model->m_Obj->m_Components.find(gfx::VirtualRenderComponent::KIND);
        if (it == model->m_Obj->m_Components.end() || it->second == nullptr) {
            gfx::VirtualRenderComponent* comp =
                new (::operator new(sizeof(gfx::VirtualRenderComponent))) gfx::VirtualRenderComponent();
            model->m_Obj->m_Components.emplace(gfx::VirtualRenderComponent::KIND, comp);
            comp->m_Model = model->m_Obj;
            comp->m_Name = "";
        }
    }

    return model;
}

// 0x71002eadd8
void Layer::update() {
    // TODO (4012 bytes): loads and builds the layout (isLoaded, build), then plays the queued
    // animations (playAnim, or playPartAnim for a request with a part), places the attached
    // layers on their locators (findLocator, DefaultObj::calcAnim) and updates them, and keeps
    // the scissor objects between their locators.
    if (m_Model == nullptr) {
        if (!isLoaded()) {
            return;
        }
        build();
    }
    for (AnimRequest& request : m_AnimQueue) {
        if (request.m_Part.empty()) {
            playAnim(request.m_Anim.c_str(), request.m_Channel, true, false, false);
        } else {
            playPartAnim(request.m_Part.c_str(), request.m_Anim.c_str(), request.m_Channel, true, false, false);
        }
    }
    m_AnimQueue.clear();
    for (std::unique_ptr<Attachment>& attachment : m_Attachments) {
        if (gfx::lct::Locator* locator = findLocator(attachment->m_Locator.c_str())) {
            m_Model->m_Obj->calcAnim();
            (void)locator;
            attachment->m_IsAttached = true;
        }
        attachment->m_Child->update();
    }
}

// 0x71002ef6d8
void Layer::printText(const std::string& node, const std::string& text, const nn::util::Float2& pos,
                      s32 width, s32 height, const char* label) {
    if (m_Model == nullptr || m_Root == nullptr) {
        return;
    }
    UI* ui;
    std::string::size_type slash = node.find('/');
    if (slash == std::string::npos) {
        ui = findUI(m_Model, node.c_str());
    } else {
        std::string part = node.substr(0, slash);
        std::string name = node.substr(slash + 1);
        ui = findUI(findPartModel(part.c_str()), name.c_str());
    }
    if (ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = GetWriter(ui);
    writer->StartPrint();
    writer->setOrigin(pos.x, pos.y);
    // 0x71002a4ee4 (a msg::TextWriter member): the label, if any, then the text.
    writer->printText(label != nullptr ? label : text.c_str(), width, height,
                      label != nullptr ? text.c_str() : "", "");
    writer->EndPrint();
}

// The text writer of the node `path`: "part/node" for a node of the model on locator `part`, a
// path without '/' for a node of the layout's own model. Null when there is none.
inline msg::TextWriter* Layer::findTextWriter(const std::string& path) {
    UI* ui;
    size_t slash = path.find('/');
    if (slash == std::string::npos) {
        if (m_Model == nullptr || m_Root == nullptr) {
            return nullptr;
        }
        ui = findUI(m_Model, path.c_str());
    } else {
        std::string part(path, 0, slash);
        std::string node(path, slash + 1);
        BindModel* model = findPartModel(part.c_str());
        ui = model != nullptr ? findUI(model, node.c_str()) : nullptr;
    }
    if (ui == nullptr) {
        return nullptr;
    }
    return ui->m_TextPane.get()->m_Writer;
}

// 0x71002efaac
void Layer::setTextBox(const std::string& node, const std::string& msgLabel, const math::Vec2& origin,
                       s32 option0, s32 option1, const std::string& style) {
    msg::TextWriter* writer = findTextWriter(node);
    if (writer == nullptr) {
        return;
    }
    writer->beginStyle(style.c_str());
    writer->StartPrint();
    writer->SetCursor(origin.x, origin.y);
    writer->m_OriginX = origin.x;
    writer->m_OriginY = origin.y;
    msg::pm2::InsertValues values;
    char16_t text[0x400];
    size_t length = msg::pm2::ExpandText(values, text, 0x400, msgLabel.c_str());
    writer->printText(text, length, option0, option1);
    writer->endStyle(style.c_str());
    writer->EndPrint();
}

// 0x71002eff70
void Layer::setText(const std::string& node, const std::string& msgLabel, s32 value) {
    msg::TextWriter* writer = findTextWriter(node);
    if (writer == nullptr) {
        return;
    }
    writer->StartPrint();
    writer->SetCursor(writer->m_OriginX, writer->m_OriginY);
    msg::pm2::InsertValues values;
    values.values[0] = value;
    char16_t text[0x200];
    size_t length = msg::pm2::ExpandText(values, text, 0x200, msgLabel.c_str());
    // Printed by a copy of the writer, whose cursor the writer takes after it.
    nn::font::TextWriterBase<u16> printer = *writer;
    printer.PrintImpl(reinterpret_cast<const u16*>(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
    writer->EndPrint();
}

// 0x71002f044c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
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
    gfx::Srt* srt = model->m_Obj->m_Srt;
    srt->setBillboardType(1);
    srt->setBillboard(g_Wld->m_GfxObj->getCamera3d());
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
