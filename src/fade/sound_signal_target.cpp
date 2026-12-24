#include "fade/sound_signal_target.h"

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "wld/base/srt.h"

namespace fade {

/** The model belongs to the fade, so there is nothing to free. */
SoundSignalTarget::~SoundSignalTarget() {}

/** A fade's model lives as long as its target. */
bool SoundSignalTarget::isAlive() {
    return true;
}

/** Whether the model is shown. */
bool SoundSignalTarget::isDisp() {
    return (m_Model->m_HideFlags & gfx::RenderObj::HIDE_MASK) == 0;
}

/** A fade is not an effect. */
bool SoundSignalTarget::isEffect() {
    return false;
}

/** The current frame of the animation on channel `index`, 0 without one. */
f32 SoundSignalTarget::getAnimeFrame(s32 index) {
    gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

/** The end frame of the animation on channel `index`, 0 without one. */
f32 SoundSignalTarget::getAnimeEndFrame(s32 index) {
    gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

/** A fade's model has no light animation. */
f32 SoundSignalTarget::getLightAnimeFrame(s32 index) {
    return 0.0f;
}

/** A fade's model has no light animation. */
f32 SoundSignalTarget::getLightAnimeEndFrame(s32 index) {
    return 0.0f;
}

/** Whether the animation loops; always true, whatever it does. */
bool SoundSignalTarget::isAnimeLooped(s32 index) {
    return true;
}

/** The model's name. */
const char* SoundSignalTarget::getName() {
    return m_Model->m_Name;
}

/** The name of the first model of the model's file. */
const char* SoundSignalTarget::getAnimeName() {
    const nn::g3d::ResDic* dic = m_Model->m_G3dFile->GetModelDic();
    return dic != nullptr ? dic->GetKeyString(0) : nullptr;
}

/** Where the model is. */
snd::fnd::Vec3 SoundSignalTarget::getPosition() {
    const float32x4_t& pos = m_Model->m_Translate->m_Vec;
    return snd::fnd::Vec3(pos[0], pos[1], pos[2]);
}

/** Where the bone `bone` is, or the model for a name that is not a bone's or starts with '*'. */
snd::fnd::Vec3 SoundSignalTarget::getBonePosition(const char* bone) {
    if (bone[0] != '*') {
        if (gfx::lct::FindBoneIndex(m_Model->m_Locators->m_Skeleton, bone) != -1) {
            gfx::lct::Locator* locator = m_Model->m_Locators->findLocator(bone);
            if (locator == nullptr) {
                locator = m_Model->m_Locators->find(bone);
                m_Model->calcAnimOnce();
            }
            if (locator != nullptr) {
                const math::Vec3& pos = locator->m_WorldPos;
                return snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
            }
        }
    }
    return snd::fnd::Vec3();
}

/** Runs the model's animation now, so that its bones are up to date. */
void SoundSignalTarget::updateBones() {
    m_Model->calcAnimOnce();
}

/** Nothing to update. */
void SoundSignalTarget::update() {}

}  // namespace fade
