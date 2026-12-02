#include "fade/sound_signal_target.h"

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "wld/base/srt.h"

namespace fade {

SoundSignalTarget::~SoundSignalTarget() {}

// 0x7100868e10
bool SoundSignalTarget::isAlive() { return true; }

// 0x7100868e18
bool SoundSignalTarget::isEnd() { return (m_Model->m_HideFlags & 7) == 0; }

bool SoundSignalTarget::isEffect() { return false; }

// 0x7100868e2c
f32 SoundSignalTarget::getAnimeFrame(s32 index) {
    gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[index];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

// 0x7100868e54
f32 SoundSignalTarget::getAnimeSpeed(s32 index) {
    gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[index];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

// 0x7100868e7c
f32 SoundSignalTarget::getAnimeStartFrame(s32 index) { return 0.0f; }

// 0x7100868e84
f32 SoundSignalTarget::getAnimeEndFrame(s32 index) { return 0.0f; }

// 0x7100868e8c
bool SoundSignalTarget::isVisible(s32 index) { return true; }

// 0x7100868e94
const char* SoundSignalTarget::getName() { return m_Model->m_Name; }

// 0x7100868ea0
const char* SoundSignalTarget::getAnimeName() {
    // TODO: as wld::base::SoundSignalTarget::getAnimeName: main reads DefaultObj + 0x5f0 (not
    // mapped; a resource whose +0x30 points to an object with a length-prefixed name at +0x20)
    // and returns the name past its two-byte length, or null when the +0x30 pointer is null.
    return nullptr;
}

// 0x7100868ec4
snd::fnd::Vec3 SoundSignalTarget::getPosition() {
    const float32x4_t& pos = m_Model->m_Translate->m_Vec;
    return snd::fnd::Vec3(pos[0], pos[1], pos[2]);
}

// 0x7100868eec
snd::fnd::Vec3 SoundSignalTarget::getBonePosition(const char* bone) {
    if (bone[0] != '*') {
        gfx::models::DefaultObj* obj = m_Model;
        if (gfx::lct::FindBoneIndex(obj->m_Locators->m_Skeleton, bone) != -1) {
            gfx::lct::Locator* locator = obj->m_Locators->findLocator(bone);
            if (locator == nullptr) {
                locator = obj->m_Locators->find(bone);
                obj->calcAnimOnce();
            }
            if (locator != nullptr) {
                const nn::util::Float3& pos = locator->m_WorldPos;
                return snd::fnd::Vec3(pos.x, pos.y, pos.z);
            }
        }
    }
    return snd::fnd::Vec3(0.0f, 0.0f, 0.0f);
}

// 0x7100868ffc
void SoundSignalTarget::updateBones() { m_Model->calcAnimOnce(); }

// 0x7100869030
void SoundSignalTarget::update() {}

}  // namespace fade
