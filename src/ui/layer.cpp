// ui::Layer, a HUD layout, and ui::BindModel, the model it shows (0x71002e8800-0x71002f0ae8).

#include "ui/layer.h"

#include <cstring>

#include "gfx/lct/locator.h"
#include "snd/manager.h"
#include "snd/sound_signal.h"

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

const char* Layer::getPartAnimName(const char* part, s32 channel) {
    if (BindModel* model = findPartModel(part)) {
        gfx::ModelAnim* anim = GetAnim(model, channel);
        return anim != nullptr ? anim->m_Name : "";
    }
    return "";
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

BindModel::~BindModel() {
    if (m_SoundSignal.isValid()) {
        snd::g_Manager->ReleaseSoundSignal(m_SoundSignal);
        delete m_SignalTarget;
        m_SoundSignal.clear();
        m_SignalTarget = nullptr;
    }
}

}  // namespace ui
