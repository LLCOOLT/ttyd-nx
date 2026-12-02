// wld::chr::Chr: members the chr natives call that the game inlined into them at link time; it
// has no out-of-line copies.

#include "wld/chr/chr.h"

#include "collision/object/obj_root.h"
#include "eft/manager.h"
#include "gfx/anim/anim_set.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/manager.h"
#include "snd/voice.h"
#include "wld/cam/target.h"
#include "wld/chr/key_control.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/item/item.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "snd/sound_signal.h"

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

u64 Chr::getCollisionMask() {
    return 0;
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
    if (gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj()) {
        if (obj->isHidden()) {
            return false;
        }
    }
    if (!isVisible() || !isHouseOut()) {
        return false;
    }
    return m_ModelLoads.m_Model->getObj()->m_DisplayType != 1;
}

f32 Chr::getAnimeFrame(s32 index) {
    gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

void Chr::setAnimeFrame(f32 frame, s32 index) {
    m_ModelLoads.m_Model->setAnimeFrame(frame, index);
}

bool Chr::isAnimeEnd(s32 index) {
    gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr) {
        return anim->isEnd();
    }
    return true;
}

bool Chr::isAnimeLoopTiming(s32 index) {
    gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr) {
        return anim->m_IsLooped;
    }
    return true;
}

f32 Chr::getAnimeEndFrame(s32 index) {
    gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index];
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
    gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

f32 Chr::getModelFrame() {
    gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0];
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

// ---- Drafts of the character's out-of-line members (not built yet). ----

// The field runs its characters: no battle, no state change pending, no battle starting and the
// event system not skipping. Inlined by several updates.
static bool IsFieldActive() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'evt'; did you mean 'eft'?).
    return false;
}

// Whether the std::string `str` holds the `len` characters at `text`.
// 0x7100419da0
static bool IsEqual(const std::string& str, const char* text, size_t len) {
    if (str.size() != len) {
        return false;
    }
    return len == 0 || std::memcmp(str.data(), text, len) == 0;
}

// 0x7100419df8
void Chr::updateHitAfter() {
    updateHitShapeMtx();
}

// 0x7100410f6c
void Chr::attach() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'attach' in 'wld::chr::Owner').
}

// 0x710041c40c
bool Chr::hasTalkAnime(const char* name) {
    return m_ModelLoads.hasAnime(name, m_ModelLoads.m_ModelStyle, true);
}

// 0x7100415ac0
f32 Chr::getCameraAngle() {
    return m_ModelLoads.m_Model->getCameraAngle();
}

// 0x7100418344
void Chr::notifyEvent(const std::function<void(ModelLoads&)>& func) {
    func(m_ModelLoads);
}

// Forces the next frame's map check of the feet: sets bit 16 of the hit results once, with bit 17
// as bit 16 was (both clear here), and forgets the pushes of the collision object.
// 0x710041a4a0
void Chr::forceHitMapFoot(bool) {
    u32 flags = m_HitResultFlags;
    if (flags & 0x10000) {
        return;
    }
    m_HitResultFlags = ((flags & ~0x70000u) | (((flags >> 16) & 1u) << 17)) ^ 0x30000u;
    if (m_HitObj != nullptr) {
        m_HitObj->m_Airborne = false;
        m_HitObj->m_Rising = false;
    }
}

// 0x710041a04c
void Chr::setHitSize(const math::Vec3& size) {
    m_HitHeight = size.get_y();
    m_HitWidth = size.get_x();
    m_HitDepth = size.get_z();
    if (m_HitObject != nullptr) {
        m_HitObject->setupShape(m_HitShape, this);
        refreshHitShape();
    }
}

// 0x7100418b40
void Chr::changeLightAnime(const char* name, s32 index) {
    m_ModelLoads.m_LightAnimeNames[index].assign(name);
    m_ModelLoads.m_Model->changeLightAnime(name, index);
}

// 0x7100418370
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) bool Chr::changeMotion(const char* name) {
    if (m_ModelLoads.m_MotionSource == nullptr) {
        return false;
    }
    if (std::strcmp(m_ModelLoads.m_MotionName.c_str(), name) == 0) {
        return false;
    }
    m_ModelLoads.m_MotionName.assign(name);
    m_ModelLoads.reload();
    return true;
}

// Event 0 (the models were loaded): turns as the model set allows, with a back model when it has
// one, and makes the calculator jump to its side.
// 0x710041a7ac
void Chr::onAnimeEvent(s32 event) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'MODEL_KIND_PAPER').
}

// 0x71004182a8
bool Chr::isFootstepsTiming() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_FootstepEvent' in 'snd::SoundSignal').
    return false;
}

// 0x710041a830
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) bool Chr::getLocatorPos(math::Vec3* pos, const char* name) {
    gfx::lct::Manager* locators = m_ModelLoads.m_Model->getCurrentObj()->m_Locators;
    s32 index = gfx::lct::FindBoneIndex(locators->m_Skeleton, name);
    if (index < 0 || index >= locators->m_Skeleton->GetBoneCount() ||
        locators->m_Skeleton->GetWorldMtxArray() == nullptr) {
        return false;
    }
    *pos = math::Vec3(locators->m_Skeleton->GetWorldMtxArray()[index]._m.val[3]);
    return true;
}

// The name of the animation `name` of the motion for the current model style, or null.
// 0x7100418968
const char* Chr::getMotionAnimeName(const char* name) {
    const ModelLoads::AnimeEntry* entry =
        m_ModelLoads.findAnime(m_ModelLoads.m_MotionName, m_ModelLoads.m_ModelStyle, std::string_view(name, std::strlen(name)), true);
    if (entry->name.empty()) {
        return nullptr;
    }
    return entry->name.c_str();
}

// Faces the side of the camera the character looks to: 270 (left) or 90 degrees from the
// camera's angle; `finish` ends the turn at once.
// 0x7100415aec
void Chr::setDirFromCamera(bool finish) {
    bool left = m_Direction.isLeft();
    f32 angle = getCameraAngle();
    m_Dir = (left ? 270.0f : 90.0f) + angle;
    if (finish) {
        applyDir(true, true);
        m_Direction.finishTurn();
    }
}

// The unit vector of that direction on the ground (x = sin, z = cos).
// 0x71004169fc
math::Vec3 Chr::getCameraSideVec() {
    f32 dir = (m_Direction.isLeft() ? 270.0f : 90.0f) + m_ModelLoads.m_Model->getCameraAngle();
    f32 rad = nn::util::DegreeToRadian(dir);
    return math::Vec3(nn::util::SinEst(rad), 0.0f, -nn::util::CosEst(rad));
}

// Plays the effect that the model's sound signal asked for this frame, at its bone.
// 0x71004176fc
void Chr::updateModelAnime() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_EffectEvent' in 'snd::SoundSignal').
}

// Pauses the animations of `sub` while one of the character's system flags is in effect.
// 0x71004110b4
void Chr::applySystemFlag(const ModelLoads* sub) {
    if (m_SystemFlag == 0) {
        return;
    }
    bool paused = (sys::GetActiveSystemFlags() & m_SystemFlag) != 0;
    gfx::models::DefaultObj* obj = sub->m_Model->getCurrentObj();
    for (s32 i = 0; i < static_cast<s32>(obj->m_AnimSet->m_Anims.size()); i++) {
        gfx::ModelAnim* anim = obj->m_AnimSet->m_Anims[i];
        if (anim != nullptr) {
            anim->m_IsPaused = paused;
        }
    }
    if (obj->m_LightAnim != nullptr && obj->m_LightAnim->m_Anims[0].m_IsPlaying) {
        obj->m_LightAnim->m_Anims[0].m_IsPaused = paused;
    }
    gfx::models::DefaultObj* obj2 = sub->m_Model->getCurrentObj();
    if (obj2->m_LightAnim != nullptr && obj2->m_LightAnim->m_Anims[1].m_IsPlaying) {
        obj2->m_LightAnim->m_Anims[1].m_IsPaused = paused;
    }
}

// The sound effects of the character when they are on; the voice follows the hiding sound
// (EnableHidingSE) when it is set.
// 0x7100416ebc
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) snd::VoiceHandle Chr::playSE(const char* flagName, f32 vol, f32 fade) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'se' in namespace 'snd').
    return {};
}

// 0x7100416fa0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) snd::VoiceHandle Chr::playSE(const char* name, const char* flagName, f32 vol, f32 fade) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'se' in namespace 'snd').
    return {};
}

// Starts the effect `label` on the character (offset by `offset`) when the effect data has it.
// 0x7100417120
eft::Handle Chr::entryEffect(const char* label, const math::Vec3& offset) {
    if (label == nullptr || label[0] == '\0') {
        return eft::Handle();
    }
    eft::Manager* manager = eft::g_Manager;
    if (manager->m_DataTable->find(label) == nullptr) {
        return eft::Handle();
    }
    return manager->entry(label, ChrHandle(this), nullptr, offset, 1.0f);
}

// Starts the effect `label` at the character's position plus `offset`.
// 0x7100417270
eft::Handle Chr::entryEffectAtPos(const char* label, const math::Vec3& offset) {
    eft::Manager* manager = eft::g_Manager;
    if (manager->m_DataTable->find(label) == nullptr) {
        return eft::Handle();
    }
    math::Vec3 pos = m_Position + offset;
    return manager->entry(label, pos, math::Vec3::Zero(), 1.0f, false);
}

// The jump sound of the model's material.
// 0x7100417fa8
void Chr::updateHitShape() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_ModelName').
}

// The sound and effect of the character coming in; on water the sound is quieter, and silent
// while the character stands still.
// 0x71004180a8
void Chr::playInSE() {
    if (m_InSE) {
        s32 material = m_GroundHitIndex;
        f32 vol = 1.0f;
        if ((material == SURFACE_WATER_SORP || material == SURFACE_WATER) &&
            (m_StatusFlags & (STATUS_JUMP | STATUS_FALL)) == 0) {
            vol = std::fabs(m_MoveVec.get_y()) >= 0.5f ? 0.3f : 0.0f;
        }
        playMaterialSE(m_InSELabel.c_str(), nullptr, material, true, vol, 0.0f);
    }
    if (m_InEffect) {
        math::Vec3 pos = m_Position;
        const char* attr = fld::g_Manager->m_ColManager->findAttribute(pos);
        playMaterialEffect(m_InEffectLabel.c_str(), nullptr, m_GroundHitIndex, nullptr, attr, nullptr, false);
    }
}

// 0x71004181a8
void Chr::playOutSE() {
    if (m_OutSE) {
        s32 material = m_GroundHitIndex;
        f32 vol = 1.0f;
        if ((material == SURFACE_WATER_SORP || material == SURFACE_WATER) &&
            (m_StatusFlags & (STATUS_JUMP | STATUS_FALL)) == 0) {
            vol = std::fabs(m_MoveVec.get_y()) >= 0.5f ? 0.3f : 0.0f;
        }
        playMaterialSE(m_OutSELabel.c_str(), nullptr, material, true, vol, 0.0f);
    }
    if (m_OutEffect) {
        math::Vec3 pos = m_Position;
        const char* attr = fld::g_Manager->m_ColManager->findAttribute(pos);
        playMaterialEffect(m_OutEffectLabel.c_str(), nullptr, m_GroundHitIndex, nullptr, attr, nullptr, false);
    }
}

// The access state, made on first use; its "access" part of the hit shape is switched on.
// 0x710041b5f4
Access* Chr::createAccess() {
    if (m_Access == nullptr) {
        m_Access = new Access(this);
        HitShape::Part* part = m_HitShape->findPart("access");
        if (part->reactionActive) {
            part->enabled = true;
        }
    }
    return m_Access;
}

// 0x710041b6f4
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::setAccessBalloonType(s32 type, s32 subType) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_CommonElfHandle' in 'wld::fld::Manager').
}

// 0x710041b84c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::setAccessLimit(f32 min, f32 max) {
    Access* access = createAccess();
    access->limitMin = min;
    access->limitMax = max;
}

// 0x710041b964
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::setAccessBalloonOffsRate(f32 rate) {
    createAccess()->balloonOffsRate = rate;
}

// 0x710041ba7c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::setAccessBalloonOffsHeight(f32 height) {
    createAccess()->offset.set_y(height);
}

// Places the hit shape: at the model's transform for the 3D and non-turning characters, else
// unrotated at the position.
// 0x7100412cd4
void Chr::updateHitShapeMtx() {
    static const nn::util::MatrixRowMajor4x3fType s_Identity = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    math::Vec3 pos = m_Position;
    s32 peraType = m_Direction.m_PeraType;
    const nn::util::MatrixRowMajor4x3fType& rot =
        (peraType == PeraType_3D || peraType == PeraType_Nothing) ? m_ModelLoads.m_Model.get()->m_Srt.m_WorldMatrix : s_Identity;
    collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(m_HitShape);
    root->m_Matrix._m.val[0] = rot._m.val[0];
    root->m_Matrix._m.val[1] = rot._m.val[1];
    root->m_Matrix._m.val[2] = rot._m.val[2];
    root->m_Matrix._m.val[3] = pos._v;
    root->updateBounds();
}

// 0x710041a8d0
void Chr::updateRide() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'applyFirst' in 'wld::chr::Ride').
}

// Takes the ground part `part` of the map collision as the one under the character.
// 0x710041a680
void Chr::setGroundPart(u32 part) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'GetMapCollision' in namespace 'wld::fld').
}

// Slot 3: the system flag's pause of the animations, the paper style, the action counts and the
// breath effect.
// 0x7100410f80
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers.
__attribute__((noinline)) void Chr::updateVisibility() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_Paused' in 'gfx::anim::Anim'; did you mean 'm_IsPaused'?).
}

// The model style of the back model set: 0 facing front, 1 facing back.
// 0x710041680c
void Chr::selectBackModel() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_BlendFrame').
}

// The model style of the set without a back model: 2 facing front, 3 facing back.
// 0x71004164c0
void Chr::selectNoBackModel() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_BlendFrame').
}

// Ends the fade of every render object (user parameter 6), then makes the object that was
// current the current one again.
// 0x710041d350
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::setModelFadeToDefault() {
    // TODO: write the body (the draft in da205d98 did not compile: no type named 'FadeParam' in namespace 'gfx::models').
}

// Slot 5 for the characters that move by themselves; the others only follow what they ride.
// 0x7100418bac
void Chr::updatePosition() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'evt').
}

// The collision step's per-character pass: the characters the hit shape touches this frame
// become m_HitChr (the last one) and m_HitChrs, and their hit places set bits of m_DrawFlags.
// Nothing happens in a battle or while the character follows its shape or its owner.
// FIXME: PouchData + 0x49a5 is named gameoverNoCheck, which does not fit here.
// 0x7100418cfc
void Chr::updateHitChr() {
    if (m_FollowsHit || m_MoveByOwner || fld::g_Manager->m_InBattle || pouch::g_PouchData->gameoverNoCheck) {
        return;
    }
    m_HitChr.reset();
    m_HitChrs.clear();
    std::vector<HitShape::Contact*>& contacts = m_HitShape->contacts;
    for (std::vector<HitShape::Contact*>::iterator it = contacts.begin(); it != contacts.end(); ++it) {
        HitShape::Contact* contact = *it;
        if (contact->state == HitShape::Contact::STATE_END) {
            continue;
        }
        Chr* other = nullptr;
        if (contact->other != nullptr && contact->other->shape != nullptr) {
            other = contact->other->shape->owner;
        }
        m_DrawFlags |= 1u << (contact->place & 0x1f);
        m_HitChr.set(other);
        addHitChr(other);
    }
    updateHit();
}

// Halves the character's speed against the partner, unless Mario is in one of his ride modes or
// the partner is in its ground mode.
// 0x710041ca80
void Chr::correctOverlapParty(f32 range, f32 push, bool a, bool b, bool c, bool checkMode) {
    // TODO: write the body (the draft in da205d98 did not compile: no type named 'Party' in namespace 'party').
}

// The handle of a player's or an NPC's character; empty when the object is gone or not a
// character.
// 0x710041d93c (players)
// 0x710041daac (NPCs)
template <class T>
ChrHandle::ChrHandle(const Handle<T>& h) {
    T* object = h.get();
    if (object != nullptr && DynamicCast<Chr>(object) != nullptr) {
        set(object);
        return;
    }
    set(nullptr);
}
template ChrHandle::ChrHandle(const Handle<fld::player::Player>& h);
template ChrHandle::ChrHandle(const Handle<fld::npc::Npc>& h);
template ChrHandle::ChrHandle(const Handle<fld::party::Party>& h);
template ChrHandle::ChrHandle(const Handle<fld::mobj::Mobj>& h);
template ChrHandle::ChrHandle(const Handle<fld::item::Item>& h);
template ChrHandle::ChrHandle(const Handle<fld::gmap::Gmap>& h);

// The same as an assignment.
template <class T>
ChrHandle& ChrHandle::operator=(const Handle<T>& h) {
    T* object = h.get();
    if (object != nullptr && DynamicCast<Chr>(object) != nullptr) {
        set(object);
    } else {
        set(nullptr);
    }
    return *this;
}
template ChrHandle& ChrHandle::operator=(const Handle<fld::npc::Npc>& h);
template ChrHandle& ChrHandle::operator=(const Handle<fld::party::Party>& h);

// The names of the floor materials (Chr::m_SurfaceMaterial; "Plain" past the table).
extern __attribute__((visibility("hidden"))) const char* const g_MaterialNames[MATERIAL_NAME_COUNT];

static const char* GetMaterialName(u32 material) {
    return material < MATERIAL_NAME_COUNT ? g_MaterialNames[material] : "Plain";
}

// The names a material sound or effect is looked up by, best first: `base`, the material and the
// style, then each of the player's variant, the floor attribute and the map, course and stage
// names after it; then `base` with the walk or run of `chr` and the material; then without the
// variants. `play` tries one name.
// FAKE: the two functions spell the lookup out each in their own lambda.
#define TRY_MATERIAL_NAMES(play, chr, attribute, style, base, material, s_Name, s_Try)          \
    s_Name = base;                                                                             \
    s_Name += "_";                                                                             \
    s_Name += GetMaterialName(material);                                                       \
    if (style != nullptr) {                                                                    \
        s_Name += "_";                                                                         \
        s_Name += style;                                                                       \
    }                                                                                          \
    {                                                                                          \
        const std::string& variant = fld::player::g_Manager->m_Param->m_SEVariant;             \
        if (!variant.empty()) {                                                                \
            s_Try = s_Name;                                                                    \
            s_Try += "_";                                                                      \
            s_Try += variant.c_str();                                                          \
            if (play(chr, s_Try)) {                                                            \
                return true;                                                                   \
            }                                                                                  \
        }                                                                                      \
    }                                                                                          \
    if (attribute != nullptr && *attribute != '\0') {                                          \
        s_Try = s_Name;                                                                        \
        s_Try += "_";                                                                          \
        s_Try += attribute;                                                                    \
        if (play(chr, s_Try)) {                                                                \
            return true;                                                                       \
        }                                                                                      \
    }                                                                                          \
    for (const std::string* place : {&g_PouchData->mapName, &g_PouchData->courseName,           \
                                     &g_PouchData->stageName}) {                               \
        if (!place->empty()) {                                                                 \
            s_Try = s_Name;                                                                    \
            s_Try += "_";                                                                      \
            s_Try += place->c_str();                                                           \
            if (play(chr, s_Try)) {                                                            \
                return true;                                                                   \
            }                                                                                  \
        }                                                                                      \
    }                                                                                          \
    s_Try = base;                                                                              \
    s_Try += chr->isWalkSpeed() ? "_Walk_" : "_Run_";                                          \
    s_Try += GetMaterialName(material);                                                        \
    if (play(chr, s_Try)) {                                                                    \
        return true;                                                                           \
    }                                                                                          \
    return play(chr, s_Name);

// 0x710041e480
eft::Handle Chr::playMaterialEffect(const char* name, const char* suffix, u32 material,
                                    const math::Mtx43* mtx, const char* attribute, const char* style,
                                    bool follow) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_ResourceSet' in 'eft::Manager').
    return {};
}

// 0x710041e890
snd::VoiceHandle Chr::playMaterialSE(const char* name, const char* suffix, u32 material, bool ray,
                                     f32 vol, f32 lpf) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'DATA_NONE' in namespace 'snd').
    return {};
}
#undef TRY_MATERIAL_NAMES

// 0x710041fd18
KeyControl::~KeyControl() {}

// 0x710041fb74
void KeyField::update(KeyState* state) {
    u32 pad = hid::g_Manager->m_PadHold;
    f32 stickX = hid::g_Manager->m_Sticks[0];
    f32 stickY = hid::g_Manager->m_Sticks[1];
    // The pad's buttons as the character's keys.
    u32 keys = stickX * stickX + stickY * stickY > 0.01f ? KEY_STICK : 0;
    if (pad & hid::PAD_A) {
        keys |= 0x1 | 0x2 | 0x8 | 0x40000;
    }
    if (pad & hid::PAD_B) {
        keys |= 0x4 | 0x80000 | 0x100000;
    }
    if (pad & hid::PAD_X) {
        keys |= 0x80 | 0x20000;
    }
    if (pad & hid::PAD_Y) {
        keys |= 0x200 | 0x800;
    }
    if (pad & (hid::PAD_MINUS | hid::PAD_PLUS | hid::PAD_SELECT)) {
        keys |= 0x40;
    }
    if (pad & hid::PAD_ZL) {
        keys |= 0x20;
    }
    if (pad & hid::PAD_ZR) {
        keys |= 0x400;
    }
    if (pad & hid::PAD_L) {
        keys |= 0x100;
    }
    if (pad & hid::PAD_R) {
        keys |= 0x10000;
    }
    if (pad & hid::PAD_UP) {
        keys |= 0x2000;
    }
    if (pad & hid::PAD_DOWN) {
        keys |= 0x8000;
    }
    if (pad & hid::PAD_LEFT) {
        keys |= 0x1000;
    }
    if (pad & hid::PAD_RIGHT) {
        keys |= 0x4000;
    }
    u32 mask = state->mask;
    u32 hold = (~state->keep & ~mask & keys) | (state->hold & state->keep);
    u32 prev = (state->prevMask & ~mask & state->raw) | state->hold;
    u32 changed = hold ^ prev;
    state->release = changed & prev;
    state->raw = keys;
    state->hold = hold;
    state->trigger = changed & (~state->keep & ~mask & keys);
    if (state->stickLocked) {
        if (stickX * state->lockDirX + stickY * state->lockDirY <= 0.0f) {
            state->stickLocked = false;
        } else {
            stickX = 0.0f;
            stickY = 0.0f;
        }
    }
    state->prevMask = mask;
    if (mask & KEY_STICK) {
        stickX = 0.0f;
        stickY = 0.0f;
    }
    state->stickX = stickX;
    state->stickY = stickY;
}

// The model of the map object or item called `name` (its own model name), or an empty string.
// 0x7100417570
std::string FindModelName(const std::string& name) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'g_Manager' in namespace 'wld::fld::mobj').
    return {};
}

// Slot 69: sizes the collision object from the hit box and puts it at the position.
// 0x710041a4e4
void Chr::setupHitObj() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'moving' in 'wld::chr::GroundInfo').
}

// Slot 22: moves the character (and its collision object) to the position at once.
// 0x7100416d08
void Chr::setPos(f32 x, f32 y, f32 z) {
    HitObj* obj = m_HitObj;
    math::Vec3 pos(x, y, z);
    m_Position = pos;
    m_SetPosPrev = m_SetPos;
    m_SetPos = pos;
    if (obj != nullptr) {
        obj->pos = m_Position;
        obj->nextPos = m_Position;
        obj->startPos = m_Position;
        obj->pos = m_Position;
        obj->updateProbes();
        obj->isResolved = false;
        obj->pushCount = 0;
        for (s32 i = 0; i < 5; i++) {
            obj->pushes[i] = math::Vec3();
        }
        obj->prevPos = obj->pos;
        for (s32 i = 0; i < obj->contactCount; i++) {
            obj->contacts[i].reset();
        }
        obj->groundContact.reset();
    }
    if (m_GroundInfo != nullptr) {
        m_GroundInfo->isResolved = false;
    }
    m_FirstPos = pos;
    onPosSet();
}

// Makes `count` script work variables (as::Variable from the script manager's pool), freeing the
// old ones.
// 0x710041c20c
void Chr::setWorkCount(s32 count) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_WorkCount').
}

// How many characters ride on top of each other from this one (up to 9 levels; 0 while the field
// is stopped), with bit 16 set when the character stands on a moving part.
// 0x710041b424
u32 Chr::getFollowDepth(u32 level) {
    // TODO: write the body (the draft in da205d98 did not compile: unknown type name 'RiderIterator').
    return {};
}

// Rebuilds the "access" part of the hit shape from m_AccessSize and m_AccessOffsetPos: a box
// (YAOBB) when its type is 5, else a cylinder for a round base or an ellipse.
// 0x7100412b00
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::refreshHitShape() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'shapeType' in 'wld::chr::HitShape::Part').
}

// Recomputes the pose of the model now: shows the current object, steps its animations and the
// skeletal blend, then applies the transform to every render object and moves the locators.
// Inlined into updateAttached and updateFollowChain.
static void CalcModelPose(base::Model* model) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_Blend' in 'gfx::ModelAnimSet').
}

// Turns the back face off: faces the camera's side, turns by flipping only and takes the model
// without a back when the character faces right.
// 0x71004162c0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::disableBackFace() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_HasNoBackModel' in 'wld::chr::Direction').
}

// Turns the back face on again when the model set has a back model.
// 0x71004165fc
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::enableBackFace() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_HasNoBackModel' in 'wld::chr::Direction').
}

// Records a character the character hit this frame.
// 0x7100418edc
void Param::addHitChr(Chr* chr) {
    if (chr == nullptr) {
        return;
    }
    m_HitChrs.push_back(ChrHandle(chr));
}

// Brings what the character rides on and the character up to date, once a frame, then its pose.
// 0x710041ae3c
void Chr::updateFollowChain() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_FollowUpdated').
}

// 0x7100419dfc
void Chr::updateAttached() {
    onRemove();
    if (m_Ride != nullptr) {
        if (Chr* below = m_Ride->chr.get()) {
            below->updateAttached();
        }
    }
    updateChildren();
    updateRide();
    if (base::Model* model = m_ModelLoads.m_Model.get()) {
        CalcModelPose(model);
    }
    if (m_Tail != nullptr) {
        m_Tail->points.clear();
    }
}

// The Bob-omb breath: every 180 frames while the field runs, the breath effect starts again at the
// model's "Lct_Breath" locator; it fades out when the breath is off.
// 0x71004114d8
void Chr::updateBomBreath() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_BomBreathTimer').
}

// Slot 10: the model's visibility (following the character ridden), the blend of the animation in
// m_BlendCh, and the turn when nothing carries the character.
// 0x7100411a2c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::updateChildren() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'followVisible' in 'wld::chr::Ride').
}

// The footstep sound the model's sound signal asked for this frame, on the material under the
// feet.
// 0x71004173ac
void Chr::updateModelSrt() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_FootstepEvent' in 'snd::SoundSignal').
}

// Pauses the animations of `model` while one of the system flags in `flag` is in effect (inlined
// by updateVisibility, updateBefore and applySystemFlag).
static void PauseAnimeBySystemFlag(u32 flag, base::Model* model) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_Paused' in 'gfx::anim::Anim').
}

// The strings, handles and the hit list of the parameters (compiler-written member destructors).
// 0x7100410c94
Param::~Param() {}

// Slot 4: the paper turn's squash (the object at 0x928) around the turn, the children, then the
// wind, the sound trigger's pause mask and the system flag's pause of the animations.
// 0x7100411728
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::updateBefore() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_TurnSquash').
}

// Counts the player's direction changes, hammer swings and jumps while m_GetPlayerAction is set
// (chr::GetPlayerDirCount, ...). A count is dropped once its timer passes its limit without a new
// action; held buttons count once.
// 0x7100411198
void Chr::updatePlayerActionCount() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'isPlayerControlled' in 'wld::fld::player::Player').
}

// Keeps the character from walking into `other`: when the two overlap within `range` across the
// camera's view, the sideways part of the character's move is pushed out by a third of the
// overlap. The move is halved first. Without `force` the character must collide, not ride, and
// with `onlyInEvent` the event flag must be on.
// 0x710041c7a0
void Chr::correctOverlap(Chr* other, f32 range, f32 scale, bool onlyInEvent, bool half, bool force) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_MoveStep').
}

// Sizes the hit box to the bounds of the visible parts of the character's collision mesh (scaled
// by m_Scale), when no size was given (all three are 0 or less), and centres it there.
// 0x710041c4e4
void Chr::fitHitSizeToModel(const collision::mesh::MeshData* mesh) {
    // TODO: write the body (the draft in da205d98 did not compile: member access into incomplete type 'const collision::mesh::MeshData').
}

// Slot 36: the landing sound and effect on the material under the feet; `checkGround` looks the
// material up with a segment down through the map collision (from half a unit above the
// position to half a unit below).
// 0x7100417bcc
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::updateDispModel(bool checkGround) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_ModelName').
}

// Shows the emotion balloon `kind` over `chr` and keeps its effect facing the camera, above the
// character's talk icon; once its time is up (and it is not deferred) the effect is killed.
// Written out in both bikkuri and hatena.
static inline void ShowEmotionBalloon(Chr* chr, s32 kind, EmotionBalloonViewType view, f32 frame) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'effect' in 'wld::chr::EmotionBalloon').
}

// 0x710041bb94
void Chr::bikkuri(Chr* chr, EmotionBalloonViewType view, f32 frame) {
    ShowEmotionBalloon(chr, EMOTION_BALLOON_BIKKURI, view, frame);
}

// 0x710041bed0
void Chr::hatena(Chr* chr, EmotionBalloonViewType view, f32 frame) {
    ShowEmotionBalloon(chr, EMOTION_BALLOON_HATENA, view, frame);
}

// Fades every render object of the model in: makes each object's fade parameter (user parameter
// 6) on first use, then starts the fade unless the object is held hidden (state 3).
// 0x710041cbe8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::startModelFadeIn() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'getOrCreateUserParam' in 'gfx::models::DefaultObj').
}

// Fades every render object out the same way; an object that was not fading starts from its fade
// parameter's callback (or the speed) and is drawn with the fade from now on.
// 0x710041cf80
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::startModelFadeOut() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'getOrCreateUserParam' in 'gfx::models::DefaultObj').
}

// Starts the footstep effect `label` (with "_P" for Mario in his paper style) on the material under
// the feet, at the model's effect locator (m_EffectLctName) or its transform: on a water surface
// lowered to the surface, and turned half round while the character faces left in its slit or
// roll mode ("Paper", "Roll"). The placement is kept in m_EffectMtx.
// 0x71004177dc
eft::Handle Chr::entryFootstepEffect(std::string_view label) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_ModelName').
    return {};
}

// Makes the character ride `target` (chr::SetFollow): lets go of what it rode first, keeping its
// placement relative to that ride's locator when `param.keepRelative`; then attaches a new Ride
// (made on first use) at the character's position. Once attached, the ground and the collision
// object forget their contacts.
// 0x710041b078
void Chr::setFollow(const ChrHandle& target, const FollowParam& param) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_Mtx' in 'gfx::Srt').
}

// Places the character on what it rides: updates the ride, follows the ridden model's fade (unless
// ignored), then sets the model's parent matrix from the ride's locator, and the position from its
// translation. A ride that only moves the character (Ride::moveOnly) sets the position alone.
// 0x710041a9f4
void Chr::applyRideMtx() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'FOLLOW_FLAG_RIDING').
}

// Plays the animation `name` on channel `index` (chr::ChangeAnime). A fixed animation is kept (2)
// unless `force`. With a blend time the old animation moves to the blend channel (m_BlendCh) at
// its frame and fades out over `blend` frames; else the blend channel is cleared. `keepFrame`
// starts the new animation at the old one's frame. A paper model turned to the back that changes
// to the front style turns to the camera at once. Returns the loads' result.
// 0x71004183e4
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
// optnone also keeps link-time optimisation from inferring that the cut body does nothing and deleting its calls.
__attribute__((noinline, optnone)) s32 Chr::changeAnime(const char* name, f32 blend, s32 index, bool force, bool keepFrame) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'CHANGE_ANIME_FIXED').
    return {};
}

// Sets the model style (m_ModelLoads.m_ModelStyle) and reloads the animations when it changed, clearing the
// blend channel first. Inlined by applyDir, selectBackModel and selectNoBackModel.
static inline void ChangeModelStyle(Chr* chr, s32 style) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_BlendFrame' in 'wld::chr::Chr').
}

// Turns the character to m_Dir (chr::SetDir, Look): a locked look faces m_LockLookTarget or
// m_LockLookPos first. The angle is wrapped into [0, 360) and kept as the turn's base; the
// direction runs one step with the camera's view (at once when `direct`), the model's rotation
// follows its angle, and a tilting character leans toward its ground normal. Then the model style
// follows the side shown: 0/1 front/back, 2/3 without a back model, 4/5 for the side views.
// 0x7100415b9c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::applyDir(bool direct, bool force) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'Atan2Deg' in namespace 'math').
}

// Sets the access box from `shape` (m_AccessSize, m_AccessOffsetPos) and makes the "access" part:
// a box (YAOBB) when `box`, else a cylinder for a round base or an ellipse. The part is put in
// group 0x80, collides with group 1 and reacts to nothing; without an access state it stays off.
// 0x7100414b58
void Chr::setupAccessShape(const AccessShape& shape, bool box) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'PART_GROUP_ACCESS').
}

// Moves what follows the character to its place (slot 12; the name chr.h gave it): the sound actor
// (and the model's sound signal, told its actor), the sound triggers and the model's transform
// nodes (translation, scale, rotation, order and pivot); a paper model's flip follows the sign of
// its scale. The "!"/"?" balloon is turned to the camera and placed over the head, and dropped
// when its time is up; a trailing tail runs last.
// 0x7100415204
void Chr::updateShadow() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_ParamScaleX').
}

// Sets the parameters to their defaults: the names (model, animations, sounds, effects) empty,
// the scales 1, the hit and access sizes 0 and the flags clear.
// 0x710040fb44
Param::Param() {
    // TODO: main stores the defaults of each member (about 0x45c bytes of stores: the strings
    // cleared, the Vec3s zeroed, the scales set to 1.0); the members of main's Param up to
    // Chr + 0x680 are not all mapped (they are FAKE members of Chr in chr.h).
}

// Builds a character for `owner` (its update and draw hooks) with the model data `data`: the
// parameters, the model loads, the model (made on the scene object when there is one), the hit
// shape object named "chr", the camera target, the tail and the sync bones. The idle timer starts
// at a random frame in [0, 60).
// 0x710040f238
Chr::Chr(Owner* owner, void* data) : m_Owner(owner), m_ModelLoads(nullptr) {
    // TODO: the model loads made on the scene from `data`; write the body (the draft in da205d98 did not compile: no matching constructor for initialization of 'wld::chr::ModelLoads').
}

// Tears the character down: stops its animation-script context, fades its effects out, releases
// its sound actor and triggers, takes its hit shape and collision meshes out of their managers,
// then destroys the members in reverse order and the parameters.
// 0x710040ffa0
Chr::~Chr() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_AnimeContext').
}

// Picks the reaction of the hit `info` with `kind` (slot; the name chr.h gave it): the hammer
// and the spin hammer, the access part (talk or check in front of Mario), the shell, the hammer
// shake, Bobbery's blasts, the breaths and the wind, the hip attack shake and impact, then the
// player's jumps and the party's touches by the character's flags. The reaction goes to
// info->reaction (HitInfo + 0x14).
// 0x710041910c
void Chr::checkHit(void* data, s32 kind) {
    // TODO: write the body (the draft in da205d98 did not compile: unknown type name 'HitInfo').
}

// Moves the character for the frame (slot; the name chr.h gave it): turns it (applyDir), moves the
// ride and the attached models, places the hit shape (and the bounding boxes of its collision
// shape data, CBShapeData's AABBs and OBBs) and runs the sync bones.
// 0x7100411cd8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::updateMove() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_SyncBones').
}

// Runs the character's collision for the frame (slot; the name chr.h gave it): the segment checks
// against the map (CollisionWorld::checkSegment, checkSegmentScene) for the ground and walls, the
// map attributes under it, the access shape, the material sound and effect of the ground, and
// the paper effects (Flow, Export, Rotate, Roll, Paper, Invert) that fade when left.
// 0x7100412df8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::updateHit() {
    // TODO: 0x1d60 bytes; a giant, only the frame is written.
    updateHitShapeMtx();
}

}  // namespace chr
}  // namespace wld
