#include "wld/base/model.h"

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "snd/fnd/crc32.h"
#include "gfx/update_obj.h"
#include "wld/base/srt.h"

namespace gfx {

UpdateObj::~UpdateObj() {}

}  // namespace gfx

namespace wld {
namespace base {

const gfx::RuntimeTypeInfo* Model::getRuntimeTypeInfo() const { return getRuntimeTypeInfoStatic(); }

bool SoundSignalTarget::isAlive() { return true; }

bool SoundSignalTarget::isEnd() { return (m_Model->getObj()->m_HideFlags & 7) == 0; }

f32 SoundSignalTarget::getAnimeFrame(s32 index) {
    gfx::ModelAnim* anim = m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

f32 SoundSignalTarget::getAnimeSpeed(s32 index) {
    gfx::ModelAnim* anim = m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

f32 SoundSignalTarget::getAnimeStartFrame(s32 index) {
    gfx::LightAnimSet* set = m_Model->getObj()->m_LightAnim;
    if (set != nullptr && set->m_Anims[index].m_IsPlaying) {
        return set->m_Anims[index].m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

f32 SoundSignalTarget::getAnimeEndFrame(s32 index) {
    gfx::LightAnimSet* set = m_Model->getObj()->m_LightAnim;
    if (set != nullptr && set->m_Anims[index].m_IsPlaying) {
        return set->m_Anims[index].m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

bool SoundSignalTarget::isVisible() { return true; }

const char* SoundSignalTarget::getName() { return m_Model->getCurrentObj()->m_Name; }

snd::fnd::Vec3 SoundSignalTarget::getBonePosition(const char* bone) {
    if (bone[0] == '*') {
        u32 hash = snd::fnd::CalcCrc32(bone, 0);
        for (size_t i = 0; i < m_Points.size(); i++) {
            if (m_Points[i].m_Hash == hash) {
                const nn::util::Float3& pos = m_Points[i].m_Pos;
                return snd::fnd::Vec3(pos.x, pos.y, pos.z);
            }
        }
    } else {
        gfx::models::DefaultObj* obj = m_Model->getObj();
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
    return snd::fnd::Vec3();
}

void SoundSignalTarget::updateBones() {
    m_Model->getObj()->calcAnimOnce();
}

void SoundSignalTarget::update() {}

SoundSignalTarget::~SoundSignalTarget() {}

bool SoundSignalTarget::isEffect() { return false; }

Srt::~Srt() {}

}  // namespace base
}  // namespace wld
