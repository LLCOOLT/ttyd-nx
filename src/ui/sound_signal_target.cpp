#include "ui/sound_signal_target.h"

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "ui/layer.h"

namespace ui {

SoundSignalTarget::~SoundSignalTarget() {}

/** A layout's model counts as present as long as this object exists. */
bool SoundSignalTarget::isAlive() {
    return true;
}

/** Whether the model is shown. */
bool SoundSignalTarget::isDisp() {
    return m_Model->m_Visible;
}

/** The frame that the model's animation `index` has reached, 0 when none plays. */
f32 SoundSignalTarget::getAnimeFrame(s32 index) {
    gfx::ModelAnim* anim = m_Model->m_Obj->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

/** The last frame of the model's animation `index`, 0 when none plays. */
f32 SoundSignalTarget::getAnimeEndFrame(s32 index) {
    gfx::ModelAnim* anim = m_Model->m_Obj->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

/** Always true for a layout's model. */
bool SoundSignalTarget::isAnimeLooped(s32 index) {
    return true;
}

/** The name of the model. */
const char* SoundSignalTarget::getName() {
    return m_Model->m_Obj->m_Name;
}

/** The name of the model's resource, under which its sound signals are kept. */
const char* SoundSignalTarget::getAnimeName() {
    const nn::g3d::ResDic* dic = m_Model->m_Obj->m_G3dFile->GetModelDic();
    return dic != nullptr ? dic->GetKeyString(0) : nullptr;
}

/** The model's position. */
snd::fnd::Vec3 SoundSignalTarget::getPosition() {
    float32x4_t pos = m_Model->m_Translate;
    return snd::fnd::Vec3(pos[0], pos[1], pos[2]);
}

/** The position of the model's bone `bone`, the origin when it has none of that name. */
snd::fnd::Vec3 SoundSignalTarget::getBonePosition(const char* bone) {
    gfx::models::DefaultObj* obj = m_Model->m_Obj;
    if (gfx::lct::FindBoneIndex(obj->m_Locators->m_Skeleton, bone) != -1) {
        gfx::lct::Locator* locator = m_Model->findLocator(bone);
        if (locator == nullptr) {
            locator = m_Model->m_Obj->m_Locators->find(bone);
            m_Model->m_Obj->calcAnimOnce();
        }
        if (locator != nullptr) {
            const math::Vec3& pos = locator->m_WorldPos;
            return snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
        }
    }
    return snd::fnd::Vec3();
}

/** Works out the model's pose, so that the positions of its bones are right. */
void SoundSignalTarget::updateBones() {
    m_Model->m_Obj->calcAnimOnce();
}

/** Has nothing to update. */
void SoundSignalTarget::update() {}

/** This is a model, not an effect. */
bool SoundSignalTarget::isEffect() {
    return false;
}

}  // namespace ui
