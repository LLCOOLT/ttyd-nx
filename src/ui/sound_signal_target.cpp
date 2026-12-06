#include "ui/sound_signal_target.h"

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "ui/layer.h"

namespace ui {

// 0x71003bb488 (also fade::SoundSignalTarget's)
SoundSignalTarget::~SoundSignalTarget() {}

// 0x71003bb898
bool SoundSignalTarget::isAlive() { return true; }

// 0x71003bb8a0
bool SoundSignalTarget::isEnd() { return m_Model->m_Visible; }

// 0x71003bb8ac
f32 SoundSignalTarget::getAnimeFrame(s32 index) {
    gfx::ModelAnim* anim = m_Model->m_Obj->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

// 0x71003bb8d8
f32 SoundSignalTarget::getAnimeSpeed(s32 index) {
    gfx::ModelAnim* anim = m_Model->m_Obj->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

// 0x71003bb904
bool SoundSignalTarget::isVisible(s32 index) { return true; }

// 0x71003bb90c
const char* SoundSignalTarget::getName() { return m_Model->m_Obj->m_Name; }

// 0x71003bb91c
const char* SoundSignalTarget::getAnimeName() {
    const nn::g3d::ResDic* dic = m_Model->m_Obj->m_G3dFile->GetModelDic();
    return dic != nullptr ? dic->GetKeyString(0) : nullptr;
}

// 0x71003bb944
snd::fnd::Vec3 SoundSignalTarget::getPosition() {
    float32x4_t pos = m_Model->m_Translate;
    return snd::fnd::Vec3(pos[0], pos[1], pos[2]);
}

// 0x71003bb968
snd::fnd::Vec3 SoundSignalTarget::getBonePosition(const char* bone) {
    snd::fnd::Vec3 result;
    gfx::models::DefaultObj* obj = m_Model->m_Obj;
    if (gfx::lct::FindBoneIndex(obj->m_Locators->m_Skeleton, bone) != -1) {
        gfx::lct::Locator* locator = m_Model->findLocator(bone);
        if (locator == nullptr) {
            locator = m_Model->m_Obj->m_Locators->find(bone);
            m_Model->m_Obj->calcAnimOnce();
        }
        if (locator != nullptr) {
            const math::Vec3& pos = locator->m_WorldPos;
            result = snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
        }
    }
    return result;
}

// 0x71003bba7c
void SoundSignalTarget::updateBones() { m_Model->m_Obj->calcAnimOnce(); }

// 0x71003bbab4
void SoundSignalTarget::update() {}

// 0x71003bbae0
bool SoundSignalTarget::isEffect() { return false; }

}  // namespace ui
