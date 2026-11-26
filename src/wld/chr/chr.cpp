// wld::chr::Chr: members the chr natives call that the game inlined into them at link time; it
// has no out-of-line copies.

#include "wld/chr/chr.h"

#include "gfx/anim/anim_set.h"
#include "snd/manager.h"
#include "snd/voice.h"
#include "wld/cam/target.h"

namespace wld {
namespace chr {

void Chr::setImageFlip(bool flip) {
    m_ImageFlip = flip;
}

void* Chr::getDefaultParam() {
    return const_cast<ChrType*>(GetStaticType());
}

void Chr::onUpdateBegin() {}

void Chr::onUpdateEnd() {}

const char* Chr::getId() {
    return m_Name;
}

f32 Chr::getFaceAngle() {
    bool front;
    if (PeraCalculator* pera = m_Direction.m_Pera.get()) {
        switch (pera->m_TargetSide) {
        case 0:
        case 1:
        case 4:
            front = true;
            break;
        default:
            front = false;
            break;
        }
    } else {
        f32 sign = m_Direction.isTargetTurned() ? -1.0f : 1.0f;
        front = sign > 0.0f;
    }
    if (front) {
        return m_Direction.isTargetLeft() ? 270.0f : 90.0f;
    }
    return m_Direction.isTargetLeft() ? 315.0f : 45.0f;
}

void Chr::setHitActive(bool active) {
    // updateDispModel runs with the landing sound on and the landing effect off.
    bool landingSE = m_LandingSE;
    m_LandingSE = true;
    bool landingEffect = m_LandingEffect;
    m_LandingEffect = false;
    updateDispModel(active);
    if (!landingSE) {
        m_LandingSE = false;
    }
    if (landingEffect) {
        m_LandingEffect = true;
    }
}

bool Chr::isHidden() {
    return !m_Visible;
}

bool Chr::isVisible() {
    return m_Visible;
}

void Chr::show() {
    m_Visible = true;
}

void Chr::hide() {
    m_Visible = false;
}

bool Chr::isWalkSpeed() {
    return m_MoveSpeed <= m_RunSpeed;
}

Chr* Chr::getRideChr() {
    return nullptr;
}

void Chr::setSeparateHammerHit(bool enable) {
    m_SeparateHammerHit = enable;
}

math::Vec3 Chr::getHammerHitSize() {
    if (m_SeparateHammerHit) {
        return m_HammerHitSize;
    }
    return math::Vec3(m_HitWidth, m_HitHeight, m_HitDepth);
}

math::Vec3 Chr::getHammerHitOffsetPos() {
    return !m_SeparateHammerHit ? m_HitOffsetPos : m_HammerHitOffsetPos;
}

void Chr::setHammerHitSize(const math::Vec3& size) {
    if (m_SeparateHammerHit) {
        m_HammerHitSize = size;
        HitShape::Part* part = m_HitShape->findPart("hammerhit");
        m_HitObject->resizePart(part, m_HammerHitSize.get_x(), m_HammerHitSize.get_y(),
                                m_HammerHitSize.get_z(), m_HammerHitOffsetPos.get_x(),
                                m_HammerHitOffsetPos.get_y(), m_HammerHitOffsetPos.get_z());
    }
}

void Chr::setHammerHitOffsetPos(const math::Vec3& pos) {
    if (m_SeparateHammerHit) {
        m_HammerHitOffsetPos = pos;
        HitShape::Part* part = m_HitShape->findPart("hammerhit");
        m_HitObject->resizePart(part, m_HammerHitSize.get_x(), m_HammerHitSize.get_y(),
                                m_HammerHitSize.get_z(), m_HammerHitOffsetPos.get_x(),
                                m_HammerHitOffsetPos.get_y(), m_HammerHitOffsetPos.get_z());
    }
}

bool Chr::isSeparateHammerHit() {
    return m_SeparateHammerHit;
}

void Chr::setCheckToHitMap(bool enable) {
    m_StatusFlags = (m_StatusFlags & ~STATUS_NO_HIT_MAP) | (enable ? 0 : STATUS_NO_HIT_MAP);
}

void Chr::setCheckMapWaterSurface(bool enable) {
    m_CheckMapWaterSurface = enable;
}

bool Chr::isCheckMapWaterSurface() {
    return m_CheckMapWaterSurface;
}

void Chr::setCheckMapAdhere(bool enable) {
    m_CheckMapAdhere = enable;
}

bool Chr::isCheckMapAdhere() {
    return m_CheckMapAdhere;
}

f32 Chr::getPosX() {
    return m_Position.get_x();
}

f32 Chr::getPosY() {
    return m_Position.get_y();
}

f32 Chr::getPosZ() {
    return m_Position.get_z();
}

f32 Chr::getCenterX() {
    return m_Position.get_x();
}

f32 Chr::getCenterY() {
    return m_Position.get_y() + 1.0f;
}

f32 Chr::getCenterZ() {
    return m_Position.get_z();
}

void Chr::onPosSet() {}

f32 Chr::getHitOffsetY() {
    return 0.0f;
}

f32 Chr::getHitOffsetZ() {
    return 0.0f;
}

bool Chr::isParty() {
    return false;
}

void Chr::onEncount() {}

bool Chr::isBeginSlitMode() {
    return false;
}

bool Chr::isEndSlitMode() {
    return false;
}

bool Chr::isSlitMode() {
    return false;
}

bool Chr::isRollMode() {
    return false;
}

bool Chr::isModeDirLeft() {
    return false;
}

void Chr::onRemove() {}

void Chr::setHouseOut() {
    m_HouseOut = true;
}

void Chr::clearHouseOut() {
    m_HouseOut = false;
}

bool Chr::isHouseOut() {
    return m_HouseOut;
}

bool Chr::isDrawn() {
    return (m_DrawFlags >> 7) & 1;
}

void Chr::setCheckToHitMapUpper(bool enable) {
    m_StatusFlags = (m_StatusFlags & ~STATUS_NO_HIT_MAP) | (enable ? 0 : STATUS_NO_HIT_MAP);
}

void Chr::setCheckToHitMapLower(bool enable) {
    m_StatusFlags = (m_StatusFlags & ~STATUS_NO_HIT_MAP) | (enable ? 0 : STATUS_NO_HIT_MAP);
}

void Chr::setCheckToHitMapSide(bool enable) {
    m_StatusFlags = (m_StatusFlags & ~STATUS_NO_HIT_MAP) | (enable ? 0 : STATUS_NO_HIT_MAP);
}

void Chr::updateDisp() {
    if (m_Visible) {
        updateModelSrt();
        updateModelAnime();
    }
}

bool Chr::isActive() {
    if (m_ForceShowEffect) {
        return true;
    }
    if (gfx::models::DefaultObj* obj = m_Model->getCurrentObj()) {
        if (obj->isHidden()) {
            return false;
        }
    }
    if (!isVisible() || !isHouseOut()) {
        return false;
    }
    return m_Model->getObj()->m_DisplayType != 1;
}

f32 Chr::getAnimeFrame(s32 index) {
    gfx::ModelAnim* anim = m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

void Chr::setAnimeFrame(f32 frame, s32 index) {
    m_Model->setAnimeFrame(frame, index);
}

bool Chr::isAnimeEnd(s32 index) {
    gfx::ModelAnim* anim = m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr) {
        return anim->isEnd();
    }
    return true;
}

bool Chr::isAnimeLoopTiming(s32 index) {
    gfx::ModelAnim* anim = m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr) {
        return anim->m_IsLooped;
    }
    return true;
}

f32 Chr::getAnimeEndFrame(s32 index) {
    gfx::ModelAnim* anim = m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

bool Chr::isCheckToHitMap() {
    return checksHitMap();
}

bool Chr::isCheckToHitMapUpper() {
    return checksHitMap();
}

bool Chr::isCheckToHitMapLower() {
    return checksHitMap();
}

bool Chr::isCheckToHitMapSide() {
    return checksHitMap();
}

void Chr::startTalk(const char* name) {
    if (m_TalkAnim != nullptr) {
        m_TalkAnim->start(this, name);
        return;
    }
    changeAnime(name, 0.0f, 0, false, false);
}

void Chr::startTalkLoop(const char* name) {
    if (m_TalkAnim != nullptr) {
        m_TalkAnim->startLoop(this, name);
        return;
    }
    changeAnime(name, 0.0f, 0, false, true);
}

f32 Chr::getModelAlpha() {
    gfx::ModelAnim* anim = m_Model->getObj()->m_AnimSet->m_Anims[0];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

f32 Chr::getModelFrame() {
    gfx::ModelAnim* anim = m_Model->getObj()->m_AnimSet->m_Anims[0];
    if (anim == nullptr) {
        return 1.0f;
    }
    return static_cast<f32>(anim->m_IsLooped);
}

bool Chr::isPlayer() {
    return false;
}

bool Chr::isCulled() {
    return m_Culled;
}

math::Vec3 Chr::getPos() {
    return m_Position;
}

void* Chr::getKeyControl() {
    return nullptr;
}

Target::~Target() {}

nn::util::Vector3f Target::getPos() {
    nn::util::Vector3f pos;
    pos._v = nn::util::neon::VectorSet(m_Chr->getPosX(), m_Chr->getPosY(), m_Chr->getPosZ());
    return pos;
}

nn::util::Vector3f Target::getRaisedPos() {
    nn::util::Vector3f pos;
    pos._v = nn::util::neon::VectorSet(m_Chr->getCenterX(), m_Chr->getCenterY(),
                                       m_Chr->getCenterZ());
    return pos;
}

f32 Target::getOffsetY() {
    return m_Chr->getHitOffsetY() * 0.5f;
}

f32 Target::getOffsetZ() {
    return m_Chr->getHitOffsetZ() * 0.5f;
}

Chr* Target::getChr() {
    return m_Chr;
}

// Stops the voice `name` (the character's name when null) its sound actor plays.
void Chr::stopSE(const char* name) {
    if (name == nullptr) {
        name = m_Name;
    }
    snd::VoiceHandle voice = snd::g_Manager->GetVoiceHandle(name, m_SoundActor);
    if (voice.isValid()) {
        voice.Get<snd::Voice>()->Stop(snd::Fade(0.0f), false);
    }
}

}  // namespace chr
}  // namespace wld
