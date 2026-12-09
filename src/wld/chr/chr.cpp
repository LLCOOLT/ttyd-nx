// wld::chr::Chr: members the chr natives call that the game inlined into them at link time; it
// has no out-of-line copies.

#include "wld/chr/kind_cast.h"
#include "wld/chr/chr.h"

#include <cfloat>
#include <cmath>
#include <random>

#include "as/manager.h"
#include "collision/dbg/debug_flag.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/hit_info.h"
#include "collision/hit/shape_obj.h"
#include "collision/hit/shape_obj_manager.h"
#include "collision/mesh/mesh_data.h"
#include "collision/object/obj_root.h"
#include "dbg/draw_manager.h"
#include "eft/effect.h"
#include "eft/emitter.h"
#include "eft/manager.h"
#include "eft/srt.h"
#include "gfx/anim/anim_set.h"
#include "gfx/anim/skeletal_blend.h"
#include "gfx/cam/viewproj.h"
#include "gfx/lct/locator.h"
#include "gfx/models/pera_chara.h"
#include "global/c_b_shape_data.h"
#include "global/c_collision_scene.h"
#include "math/angle.h"
#include "math/math.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/actor.h"
#include "snd/effect_signal.h"
#include "snd/evt/evt.h"
#include "snd/evt/trigger.h"
#include "snd/gogo_s.h"
#include "snd/manager.h"
#include "snd/seq_voice.h"
#include "snd/sound_signal.h"
#include "snd/voice.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "wld/base/srt.h"
#include "wld/cam/manager.h"
#include "wld/cam/target.h"
#include "wld/chr/key_control.h"
#include "wld/chr/sync_bones.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/manager.h"
#include "wld/res/res.h"
#include "wld/system.h"

namespace wld {
namespace chr {

// Whether the std::string `str` holds the `len` characters at `text`.
// 0x7100419da0 (internal to wld::chr)
static __attribute__((noinline)) bool IsEqual(const std::string& str, const char* text, size_t len) {
    if (str.size() != len) {
        return false;
    }
    int result = 0;
    if (len != 0) {
        result = std::memcmp(str.data(), text, len);
    }
    return result == 0;
}

// Out of line in main (0x710041d700): three levels of the type tree are not inlined.
template <>
fld::mobj::Mobj* DynamicCast<fld::mobj::Mobj>(Chr* chr) {
    if (chr == nullptr) {
        return nullptr;
    }
    const ChrType* type = static_cast<const ChrType*>(chr->getDefaultParam());
    const ChrType* target = fld::mobj::Mobj::GetStaticType();
    if (type != target) {
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
        if (type == nullptr) {
            return nullptr;
        }
    }
    return static_cast<fld::mobj::Mobj*>(chr);
}

// Out of line in main (0x7100510550), as the Mobj one above.
template <>
fld::item::Item* DynamicCast<fld::item::Item>(Chr* chr) {
    if (chr == nullptr) {
        return nullptr;
    }
    const ChrType* type = static_cast<const ChrType*>(chr->getDefaultParam());
    const ChrType* target = fld::item::Item::GetStaticType();
    if (type != target) {
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
        if (type == nullptr) {
            return nullptr;
        }
    }
    return static_cast<fld::item::Item*>(chr);
}

void Chr::setImageFlip(bool flip) {
    m_ImageFlip = flip;
}

void* Chr::getDefaultParam() {
    return const_cast<ChrType*>(GetStaticType());
}

void Chr::onUpdateBegin() {}

void Chr::onEvent(const ChrEvent& event) {}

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
    gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

void Chr::setAnimeFrame(f32 frame, s32 index) {
    m_ModelLoads.m_Model->setAnimeFrame(frame, index);
}

bool Chr::isAnimeEnd(s32 index) {
    gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr) {
        return anim->isEnd();
    }
    return true;
}

bool Chr::isAnimeLoopTiming(s32 index) {
    gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr) {
        return anim->m_IsLooped;
    }
    return true;
}

f32 Chr::getAnimeEndFrame(s32 index) {
    gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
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
    gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

f32 Chr::getModelFrame() {
    gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim == nullptr) {
        return 1.0f;
    }
    return static_cast<f32>(anim->m_IsLooped);
}

bool Chr::isPlayer() {
    return false;
}

bool Chr::isCulled() {
    return m_Jump.falling;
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

// 0x7100419df8
void Chr::updateHitAfter() {
    updateHitShapeMtx();
}

// 0x7100410f6c
void Chr::attach() {
    m_Owner->attach(this);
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
void Chr::notifyEvent(const std::function<void(ModelCtrl&)>& func) {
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
    math::Vec3 s = size;
    m_HitHeight = s.get_y();
    m_HitWidth = s.get_x();
    m_HitDepth = s.get_z();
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
    if (event != 0) {
        return;
    }
    if (m_ModelLoads.m_ModelKind == 1 && m_ModelLoads.hasBackModel()) {
        m_Direction.setPeraType(PeraType_HaveBackModel);
    } else {
        m_Direction.setPeraType(PeraType_Normal);
    }
    m_Direction.m_CheckFront = m_ModelLoads.hasBackModel();
    m_Direction.m_FrontOnly = m_ModelLoads.hasNoBackModel();
    m_Direction.m_Flags = (m_Direction.m_Flags & ~DIRECTION_KEEP_SIDE) | DIRECTION_RESET_PERA;
}

// 0x71004182a8
bool Chr::isFootstepsTiming() {
    snd::Handle handle = m_ModelLoads.m_Model.get()->m_SoundSignal;
    if (handle.isValid()) {
        snd::SoundSignal* signal = static_cast<snd::SoundSignal*>(handle.GetPtr());
        if (signal->m_LastFrame == 1 && m_FootstepSESub) {
            return true;
        }
    }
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
    s32 style = m_ModelLoads.m_ModelStyle;
    const ModelCtrl::AnimeEntry* entry =
        m_ModelLoads.findAnime(m_ModelLoads.m_MotionName, style, std::string_view(name, std::strlen(name)), true);
    if (entry->name.empty()) {
        return nullptr;
    }
    return entry->name.c_str();
}

// Faces the side of the camera the character looks to: 270 (left) or 90 degrees from the
// camera's angle; `finish` ends the turn at once.
// 0x7100415aec
// FAKE: noinline (docs/FAKES.md): main calls it out of line from wld::fld player/party state callers.
__attribute__((noinline)) void Chr::setDirFromCamera(bool finish) {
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
__attribute__((noinline)) void Chr::updateModelAnime() {
    snd::Handle sig = m_ModelLoads.m_Model.get()->m_EffectSignal;
    if (sig.isValid()) {
        if (sig.Get<snd::EffectSignal>()->m_DebugState == 1) {
            // FAKE: main looks the signal up once more without using it.
            sig.Get<snd::EffectSignal>();
            entryFootstepEffect(sig.Get<snd::EffectSignal>()->m_DebugName);
        }
        snd::EffectSignal* signal = sig.Get<snd::EffectSignal>();
        signal->m_DebugState = 0;
        signal->m_DebugName[0] = '\0';
    }
}

// Pauses the animations of `sub` while one of the character's system flags is in effect.
// 0x71004110b4
void Chr::applySystemFlag(const ModelCtrl* sub) {
    if (m_SystemFlag == 0) {
        return;
    }
    bool paused = (sys::GetActiveSystemFlags() & m_SystemFlag) != 0;
    gfx::models::DefaultObj* obj;
    for (s32 i = 0; i < static_cast<s32>((obj = sub->m_Model->getObj())->m_AnimSet->m_Anims.size()); i++) {
        gfx::ModelAnim* anim = obj->m_AnimSet->m_Anims[i].get();
        if (anim != nullptr) {
            anim->m_IsPaused = paused;
        }
    }
    if (obj->m_LightAnim != nullptr && obj->m_LightAnim->m_Anims[0].m_IsPlaying) {
        obj->m_LightAnim->m_Anims[0].m_IsPaused = paused;
    }
    gfx::models::DefaultObj* obj2 = sub->m_Model->getObj();
    if (obj2->m_LightAnim != nullptr && obj2->m_LightAnim->m_Anims[1].m_IsPlaying) {
        obj2->m_LightAnim->m_Anims[1].m_IsPaused = paused;
    }
}

// The sound effects of the character when they are on; the voice follows the hiding sound
// (EnableHidingSE) when it is set.
static inline snd::VoiceHandle PlayChrSE(Chr* chr, const char* actorName, const char* flagName, f32 vol, f32 fade) {
    snd::VoiceHandle handle =
        snd::se::Play(actorName, flagName, chr->m_SoundActor, snd::Fade(fade), 0.0f, vol, 0, 0x10001, 0);
    if (chr->m_HidingSE) {
        static_cast<snd::GogoS*>(snd::Game::s_Instance)
            ->m_Work->Add(chr->m_HitWidth, chr->m_HitHeight, 1.0f, handle, chr->m_SoundActor, 3);
    }
    return handle;
}

// 0x7100416ebc
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) snd::VoiceHandle Chr::playSE(const char* flagName, f32 vol, f32 fade) {
    if (m_SE && flagName != nullptr) {
        return PlayChrSE(this, m_Name, flagName, vol, fade);
    }
    snd::VoiceHandle empty;
    return empty;
}

// 0x7100416fa0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) snd::VoiceHandle Chr::playSE(const char* name, const char* flagName, f32 vol, f32 fade) {
    if (m_SE && flagName != nullptr) {
        const char* actorName = (name != nullptr) ? name : m_Name;
        return PlayChrSE(this, actorName, flagName, vol, fade);
    }
    snd::VoiceHandle empty;
    return empty;
}

// Starts the effect `label` on the character (offset by `offset`) when the effect data has it.
// 0x7100417120
eft::Handle Chr::entryEffect(const char* label, const math::Vec3& offset) {
    if (label != nullptr && label[0] != '\0') {
        eft::Manager* manager = eft::g_Manager;
        if (manager->m_DataTable->find(label) != nullptr) {
            return manager->entry(label, ChrHandle(this), nullptr, offset, 1.0f);
        }
    }
    return eft::Handle();
}

// Starts the effect `label` at the character's position plus `offset`.
// 0x7100417270
eft::Handle Chr::entryEffectAtPos(const char* label, const math::Vec3& offset) {
    if (label == nullptr || label[0] == '\0') {
        return eft::Handle();
    }
    eft::Manager* manager = eft::g_Manager;
    if (manager->m_DataTable->find(label) == nullptr) {
        return eft::Handle();
    }
    math::Vec3 pos = m_Position + offset;
    return manager->entry(label, pos, nn::util::Vector3f::ConstantZero, 1.0f, false);
}

// The jump sound of the model's material.
// 0x7100417fa8
void Chr::updateHitShape() {
    if (!m_Visible) {
        return;
    }
    std::string modelName = FindModelName(std::string(m_ModelName));
    if (m_JumpSE) {
        playMaterialSE(m_JumpSELabel, modelName.c_str(),
                       m_SurfaceFound ? m_SurfaceMaterial : m_HitFootMaterials[0], false,
                       m_FootstepSEVolume, m_FootstepSELpf);
    }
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
            vol = std::fabs(m_MoveVec.get_y()) < 0.5f ? 0.0f : 0.3f;
        }
        playMaterialSE(m_InSELabel.c_str(), nullptr, material, true, vol, 0.0f);
    }
    if (m_InEffect) {
        const char* attr = fld::g_Manager->m_ColManager->findAttribute(math::Vec3(m_Position));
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
            vol = std::fabs(m_MoveVec.get_y()) < 0.5f ? 0.0f : 0.3f;
        }
        playMaterialSE(m_OutSELabel.c_str(), nullptr, material, true, vol, 0.0f);
    }
    if (m_OutEffect) {
        const char* attr = fld::g_Manager->m_ColManager->findAttribute(math::Vec3(m_Position));
        playMaterialEffect(m_OutEffectLabel.c_str(), nullptr, m_GroundHitIndex, nullptr, attr, nullptr, false);
    }
}

static __attribute__((always_inline)) Access* createAccessInline(Chr* chr) {
    if (chr->m_Access == nullptr) {
        chr->m_Access = new Access(chr);
        HitShape::Part* part = chr->m_HitShape->findPart("access");
        if (part->reactionActive) {
            part->enabled = true;
        }
    }
    return chr->m_Access;
}

// The access state, made on first use; its "access" part of the hit shape is switched on.
// 0x710041b5f4
Access* Chr::createAccess() {
    return createAccessInline(this);
}

// 0x710041b6f4
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::setAccessBalloonType(s32 type, s32 subType) {
    Access* access = createAccessInline(this);
    access->balloonType = type;
    if (subType == 0) {
        const ActionBalloonData* data = static_cast<const ActionBalloonData*>(
            g_Wld->m_ActionBalloonData.getAs<res::ResElf>()->m_File->getSymbol("wld::chr::s_actionballoonData"));
        const ActionBalloonData* entry = data != nullptr ? &data[static_cast<u32>(type)] : nullptr;
        subType = entry->subType;
    }
    access->balloonSubType = subType;
}

// 0x710041b84c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::setAccessLimit(f32 min, f32 max) {
    Access* access = createAccessInline(this);
    access->limitMin = min;
    access->limitMax = max;
}

// 0x710041b964
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::setAccessBalloonOffsRate(f32 rate) {
    createAccessInline(this)->balloonOffsRate = rate;
}

// 0x710041ba7c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::setAccessBalloonOffsHeight(f32 height) {
    createAccessInline(this)->offset.set_y(height);
}

// Places the hit shape: at the model's transform for the 3D and non-turning characters, else
// unrotated at the position.
// 0x7100412cd4
void Chr::updateHitShapeMtx() {
    static const nn::util::MatrixRowMajor4x3fType s_Identity = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    math::Vec3 pos = m_Position;
    s32 peraType = m_Direction.m_PeraType;
    const float32x4_t* row0 = &s_Identity._m.val[0];
    const float32x4_t* row2 = &s_Identity._m.val[2];
    const float32x4_t* row1 = &s_Identity._m.val[1];
    if (peraType == PeraType_3D || peraType == PeraType_Nothing) {
        const nn::util::MatrixRowMajor4x3fType& mtx = m_ModelLoads.m_Model.get()->getSrt().m_WorldMatrix;
        row0 = &mtx._m.val[0];
        row1 = &mtx._m.val[1];
        row2 = &mtx._m.val[2];
    }
    float32x4_t r2 = *row2;
    float32x4_t r1 = *row1;
    float32x4_t r0 = *row0;
    collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(m_HitShape);
    root->m_Matrix._m.val[0] = r0;
    root->m_Matrix._m.val[1] = r1;
    root->m_Matrix._m.val[2] = r2;
    root->m_Matrix._m.val[3] = pos._v;
    root->updateBounds();
}

// 0x710041a8d0
void Chr::updateRide() {
    bool applied = false;
    if (m_Ride != nullptr && m_Ride->chr.get() != nullptr && m_Ride->moveOnly) {
        applyRideMtx();
        applied = true;
    }
    updateShadow();
    if (m_Ride != nullptr && m_Ride->chr.get() != nullptr && !applied) {
        applyRideMtx();
    }
    if (m_Riders[0] != nullptr && RiderScope{nullptr, this}.hasRiders()) {
        if (m_Riders[0] != nullptr && RiderScope{nullptr, this}.hasRiders()) {
            RiderScope{this, this}.updateRiders();
        }
    }
}

static void PauseAnimeBySystemFlag(u32 flag, base::Model* model);
template <typename ModelPtr>
static void PauseAnimeBySystemFlagPtr(u32 flag, const ModelPtr& model) {
    if (flag == 0) {
        return;
    }
    bool paused = (sys::GetActiveSystemFlags() & flag) != 0;
    gfx::models::DefaultObj* obj;
    for (s32 i = 0; i < static_cast<s32>((obj = model.get()->getObj())->m_AnimSet->m_Anims.size()); i++) {
        if (gfx::ModelAnim* anim = obj->m_AnimSet->m_Anims[i].get()) {
            anim->m_IsPaused = paused;
        }
    }
    if (gfx::LightAnimSet* light = obj->m_LightAnim) {
        if (light->m_Anims[0].m_IsPlaying) {
            light->m_Anims[0].m_IsPaused = paused;
        }
    }
    if (gfx::LightAnimSet* light = model.get()->getObj()->m_LightAnim) {
        if (light->m_Anims[1].m_IsPlaying) {
            light->m_Anims[1].m_IsPaused = paused;
        }
    }
}
static inline void ChangeModelStyle(Chr* chr, s32 style);

// Takes the ground part `part` of the map collision as the one under the character.
// 0x710041a680
void Chr::setGroundPart(u32 part) {
    if (m_GroundInfo == nullptr) {
        return;
    }
    CCollisionSceneWiiU* scene =
        std::shared_ptr<collision::hit::CheckCTree>(g_CollisionScene->m_Scene->m_Tree)->m_MeshData->m_Scene.get();
    if (m_GroundInfo->partId != part) {
        const CMeshWiiU* mesh = part < scene->m_Model.m_MeshCount
                                    ? &scene->m_Model.m_Meshes[part]
                                    : scene->m_Model.m_ExtraMeshes[part - scene->m_Model.m_MeshCount];
        m_GroundInfo->origin._v = vsetq_lane_f32(0.0f, mesh->m_Origin._v, 3);
        if (mesh->m_IsTransformed) {
            float32x4x4_t& inv = m_GroundInfo->invMatrix._m;
            inv.val[0] = mesh->m_InvMatrix._m.val[0];
            inv.val[1] = mesh->m_InvMatrix._m.val[1];
            inv.val[2] = mesh->m_InvMatrix._m.val[2];
            inv.val[3] = mesh->m_InvMatrix._m.val[3];
            m_GroundInfo->hasTransform = true;
        }
    }
    m_GroundInfo->isResolved = true;
    m_GroundInfo->partId = part;
}

// Slot 3: the system flag's pause of the animations, the paper style, the action counts and the
// breath effect.
// 0x7100410f80
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers.
__attribute__((noinline)) void Chr::updateVisibility() {
    if (m_SystemFlag != 0) {
        PauseAnimeBySystemFlagPtr(m_SystemFlag, m_ModelLoads.m_Model);
    }
    if (m_Pera != nullptr && sys::GetActiveSystemFlags() == 0) {
        m_Pera->update();
    }
    updatePlayerActionCount();
    updateBomBreath();
    m_RideMoved = false;
}

// The model style of the back model set: 0 facing front, 1 facing back.
// 0x710041680c
void Chr::selectBackModel() {
    bool front = m_Direction.isFrontFace();
    s32 blendCh = m_BlendCh;
    if (!m_ModelLoads.m_AnimeNames[blendCh].empty()) {
        m_ModelLoads.m_AnimeNames[blendCh] = "";
        m_ModelLoads.m_Model.get()->destroyAnime(blendCh);
    }
    s32 style = front ? 0 : 1;
    m_BlendFrame = 0.0f;
    m_BlendDuration = 0.0f;
    if (m_ModelLoads.m_ModelStyle != style) {
        m_ModelLoads.m_ModelStyle = style;
        m_ModelLoads.reload();
    }
}

// The model style of the set without a back model: 2 facing front, 3 facing back.
// 0x71004164c0
void Chr::selectNoBackModel() {
    bool front = m_Direction.isFrontFace();
    s32 blendCh = m_BlendCh;
    if (!m_ModelLoads.m_AnimeNames[blendCh].empty()) {
        m_ModelLoads.m_AnimeNames[blendCh] = "";
        m_ModelLoads.m_Model.get()->destroyAnime(blendCh);
    }
    s32 style = front ? 2 : 3;
    m_BlendFrame = 0.0f;
    m_BlendDuration = 0.0f;
    if (m_ModelLoads.m_ModelStyle != style) {
        m_ModelLoads.m_ModelStyle = style;
        m_ModelLoads.reload();
    }
}

// Ends the fade of every render object (user parameter 6), then makes the object that was
// current the current one again.
// 0x710041d350
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::setModelFadeToDefault() {
    u32 current = m_ModelLoads.m_Model.get()->m_CurrentObj;
    for (s32 i = 0; i < static_cast<s32>(m_ModelLoads.m_Model->m_Objs.size()); i++) {
        m_ModelLoads.m_Model.get()->m_CurrentObj = i;
        if (gfx::models::DefaultObj* model = m_ModelLoads.m_Model->getCurrentObj()) {
            if (gfx::ModelFadeComponent* fade = gfx::FindComponent<gfx::ModelFadeComponent>(model)) {
                if (fade->m_Model != nullptr) {
                    fade->m_Model->m_FadeType = 0;
                    fade->m_Model->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_DEFAULT;
                }
            }
        }
    }
    m_ModelLoads.m_Model.get()->m_CurrentObj = current;
}

// Slot 5 for the characters that move by themselves; the others only follow what they ride.
// 0x7100418bac
void Chr::updatePosition() {
    if (m_FollowsHit) {
        if (!isVisible()) {
            m_ForceDir = false;
            return;
        }
        if (m_HitObject != nullptr) {
            m_HitObject->updateShape(m_HitShape, this);
            refreshHitShape();
        }
        updateHitShapeMtx();
        bool ridden = m_Ridden;
        m_ForceDir = false;
        if (!ridden) {
            return;
        }
    } else if (m_MoveByOwner) {
        bool visible = isVisible();
        m_ForceDir = false;
        if (!visible || !m_Ridden) {
            return;
        }
    } else {
        if (!fld::g_Manager->m_InBattle && !pouch::g_PouchData->gameoverNoCheck) {
            updateMove();
        }
        return;
    }
    cam::Manager* cam = m_ModelLoads.m_Model.get()->m_CamManager;
    applyDir(cam != nullptr && cam->m_ForceUpdatePera, false);
    m_ForceDir = true;
    updateRide();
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
    for (HitShape::Contact* contact : m_HitShape->contacts) {
        if (contact->state == HitShape::Contact::STATE_END) {
            continue;
        }
        Chr* other = nullptr;
        if (contact->other != nullptr && contact->other->shape != nullptr) {
            other = contact->other->shape->owner;
        }
        m_DrawFlags |= 1u << (contact->place & 0x1f);
        if (m_HitChr.get() == nullptr) {
            m_HitChr.set(other);
        }
        addHitChr(other);
    }
    updateHit();
}

// Pushes the character out of the partner. With `checkMode`, unless Mario's action flags 0xa00 are
// set or the partner runs its command or cancel action, it only halves the sub offset's x and z.
// 0x710041ca80
void Chr::correctOverlapParty(bool a, f32 range, f32 push, bool b, bool c, bool checkMode) {
    fld::party::Party* party = fld::party::g_Manager->m_Following;
    if (party == nullptr) {
        return;
    }
    if (checkMode) {
        as::Context* command = party->m_Command.get();
        bool busy = command != nullptr && command->m_State == as::Context::STATE_RUNNING;
        as::Context* cancel = party->m_CancelAction.get();
        if (cancel != nullptr && cancel->m_State == as::Context::STATE_RUNNING) {
            busy = true;
        }
        fld::player::Player* mario = fld::player::g_Manager->find("mario");
        if ((mario->m_Flags->action & 0xa00) == 0 && !busy) {
            m_SubOffsetPos.set_x(m_SubOffsetPos.get_x() * 0.5f);
            m_SubOffsetPos.set_z(m_SubOffsetPos.get_z() * 0.5f);
            return;
        }
    }
    correctOverlap(party, range, push, a, b, c);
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
    reset();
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
    Chr* chr = KindCast<Chr>(h.get());
    set(chr);
    return *this;
}
template ChrHandle& ChrHandle::operator=(const Handle<fld::npc::Npc>& h);
template ChrHandle& ChrHandle::operator=(const Handle<fld::party::Party>& h);

// The names of the floor materials (Chr::m_SurfaceMaterial; "Plain" past the table).
extern const char* const g_MaterialNames[MATERIAL_NAME_COUNT];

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
    for (const std::string* place : {&pouch::g_PouchData->mapName, &pouch::g_PouchData->courseName, \
                                     &pouch::g_PouchData->stageName}) {                         \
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
    eft::Handle result;
    if (name == nullptr) {
        return result;
    }
    std::pair<const eft::EffectData*, const eft::EffectData*> range =
        eft::g_Manager->m_DataTable->findCached(name, false);
    if (range.first == nullptr) {
        return result;
    }
    static std::string s_Base;
    static std::string s_Try;
    static std::string s_Name;
    s_Base = name;
    auto play = [mtx, &result, range, follow](Chr* chr, const std::string& label) -> bool {
        const eft::EffectData* data = nullptr;
        eft::DataTable* table = eft::g_Manager->m_DataTable;
        if (table->m_Data != nullptr && !label.empty() && range.first != nullptr &&
            range.first != &eft::g_DefaultEffectData) {
            u32 lo = static_cast<u32>(range.first - table->m_Data);
            u32 hi = static_cast<u32>(range.second - table->m_Data);
            if (lo != hi) {
                for (;;) {
                    u32 mid = (lo + hi) >> 1;
                    s32 cmp = strcmp(table->m_Data[mid].m_Name, label.c_str());
                    if (cmp == 0) {
                        data = &table->m_Data[mid];
                        break;
                    }
                    hi = cmp < 0 ? hi : mid;
                    lo = cmp < 0 ? mid + 1 : lo;
                    if (lo == hi) {
                        break;
                    }
                }
            }
        }
        if (data == nullptr) {
            return false;
        }
        math::Vec3 offset = math::Vec3::Zero();
        if (chr->m_SurfaceFound || chr->m_OnSurface) {
            offset.set_y(chr->m_SurfaceHeight);
        }
        if (follow) {
            if (table->find(label.c_str()) != nullptr) {
                result = eft::g_Manager->entry(label.c_str(), chr->m_Position + offset,
                                               nn::util::Vector3f::ConstantZero, 1.0f, false);
            } else {
                result = eft::Handle();
            }
        } else {
            result = chr->entryEffect(label.c_str(), offset);
        }
        if (eft::Effect* effect = result.isValid() ? result.m_Effect : nullptr) {
            if ((effect->m_Data->m_BindFlags & 1) == 0) {
                math::Vec3 pos = chr->m_Position + offset;
                for (s32 i = 0; i < effect->m_EmitterCount; i++) {
                    if (eft::Emitter* emitter = effect->getEmitter(i)) {
                        eft::SetOrderX(emitter->m_Translate, pos.get_x());
                        eft::SetOrderY(emitter->m_Translate, pos.get_y());
                        eft::SetOrderZ(emitter->m_Translate, pos.get_z());
                    }
                }
            }
            if (mtx != nullptr) {
                for (s32 i = 0; i < effect->m_EmitterCount; i++) {
                    if (eft::Emitter* emitter = effect->getEmitter(i)) {
                        emitter->setWorldMatrix(*mtx);
                    }
                }
            }
        }
        return true;
    };
    auto tryNames = [this, attribute, style, play](const std::string& base, u32 material) -> bool {
        TRY_MATERIAL_NAMES(play, this, attribute, style, base, material, s_Name, s_Try)
    };
    if (suffix != nullptr && *suffix != '\0') {
        std::string label(s_Base);
        label += "_";
        label += suffix;
        if (tryNames(label.c_str(), material)) {
            return result;
        }
    }
    if (tryNames(s_Base, material)) {
        return result;
    }
    if (tryNames(s_Base, 0)) {
        return result;
    }
    std::string label(name);
    play(this, label);
    return result;
}

// 0x710041e890
snd::VoiceHandle Chr::playMaterialSE(const char* name, const char* suffix, u32 material, bool ray,
                                     f32 vol, f32 lpf) {
    snd::VoiceHandle result;
    if (name == nullptr || *name == '\0') {
        return result;
    }
    static std::string s_Base;
    static std::string s_Try;
    static std::string s_Name;
    s_Base = name;
    const char* attribute = nullptr;
    const char* style = nullptr;
    // Plays `label` when the sound data has it.
    // 0x710041f938
    auto play = [vol, lpf, ray, &result](Chr* chr, const std::string& label) -> bool {
        u32 id = snd::g_Manager->FindData(label.c_str());
        if (id != 0xffffffff) {
            result = chr->playSE(label.c_str(), vol, 0.0f);
            if (result.isValid()) {
                result.Get<snd::Voice>()->SetLpf(lpf, 0.0f);
                if (ray) {
                    if (snd::SeqVoice* voice = result.DynamicCast<snd::SeqVoice>()) {
                        voice->m_Prepared = true;
                    }
                }
            }
        }
        return id != 0xffffffff;
    };
    // 0x710041f53c
    auto tryNames = [this, attribute, style, play](const std::string& base, u32 material) -> bool {
        TRY_MATERIAL_NAMES(play, this, attribute, style, base, material, s_Name, s_Try)
    };
    if (suffix != nullptr && *suffix != '\0') {
        std::string label(s_Base);
        label += "_";
        label += suffix;
        if (tryNames(label.c_str(), material)) {
            return result;
        }
    }
    if (tryNames(s_Base, material)) {
        return result;
    }
    if (tryNames(s_Base, 0)) {
        return result;
    }
    std::string label(name);
    if (snd::g_Manager->FindData(label.c_str()) != 0xffffffff) {
        result = playSE(label.c_str(), vol, 0.0f);
        if (result.isValid()) {
            result.Get<snd::Voice>()->SetLpf(lpf, 0.0f);
            if (ray) {
                if (snd::SeqVoice* voice = result.DynamicCast<snd::SeqVoice>()) {
                    voice->m_Prepared = true;
                }
            }
        }
    }
    return result;
}
#undef TRY_MATERIAL_NAMES

// 0x710041fd18
// FAKE: the empty statement makes the body non-trivial, so clang keeps the vtable store the
// original has (as FxBase's destructor).
KeyControl::~KeyControl() { ; }

// 0x7102554d88: no function of this file reads it; the player makes it on first use.
KeyField** g_KeyFieldHolder;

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
    if (name.empty()) {
        return "";
    }
    for (Chr& chr : fld::mobj::g_Manager->m_ChrList) {
        if (strcmp(chr.m_Name, name.c_str()) == 0) {
            fld::mobj::Mobj* mobj = DynamicCast<fld::mobj::Mobj>(&chr);
            if (mobj != nullptr) {
                return mobj->m_Data->id;
            }
            break;
        }
    }
    for (Chr& chr : fld::item::g_Manager->m_ChrList) {
        if (strcmp(chr.m_Name, name.c_str()) == 0) {
            fld::item::Item* item = DynamicCast<fld::item::Item>(&chr);
            if (item != nullptr) {
                return item->m_Data->id;
            }
            return "";
        }
    }
    return "";
}

// Slot 69: sizes the collision object from the hit box and puts it at the position.
// 0x710041a4e4
void Chr::setupHitObj() {
    HitObj* obj = m_HitObj;
    if (obj != nullptr) {
        obj->offsetY = 1.2f;
        f32 halfW = m_HitWidth * 0.5f;
        f32 halfH = m_HitHeight * 0.5f;
        f32 halfD = m_HitDepth * 0.5f;
        obj->maxRadius = halfW < halfD ? halfD : halfW;
        obj->minRadius = halfD < halfW ? halfD : halfW;
        math::Vec3 halfSize(halfW, halfH, halfD);
        obj->baseSize = halfSize;
        obj->size = halfSize;
        static const math::Mtx43 s_Identity(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        obj->matrix = s_Identity;
        math::Vec3 pos = m_Position;
        obj->startPos = pos;
        obj->nextPos = pos;
        obj->pos = pos;
        obj->updateProbes();
        obj->m_Rising = false;
        obj->m_Airborne = false;
        obj->prevPos = obj->pos;
        obj->startPos = pos;
    } else if (m_GroundInfo != nullptr) {
        m_GroundInfo->moving = false;
        m_GroundInfo->isResolved = false;
        m_GroundInfo->part = -1;
        m_GroundInfo->origin = nn::util::Vector3f::ConstantZero;
    }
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
    if (m_Works != nullptr) {
        for (s32 i = 0; i < m_WorkCount; ++i) {
            as::Variable* var = m_Works[i];
            as::Manager* mgr = as::g_Manager;
            var->~Variable();
            mgr->m_VariableAlloc.m_List.free(var);
        }
        delete[] m_Works;
    }
    m_WorkCount = count;
    m_Works = new as::Variable*[count];
    for (s32 i = 0; i < m_WorkCount; ++i) {
        m_Works[i] = new (as::g_Manager->m_VariableAlloc.m_List.alloc()) as::Variable();
    }
}

// How many characters ride on top of each other from this one (up to 9 levels; 0 while the field
// is stopped), with bit 16 set when the character stands on a moving part.
// 0x710041b424
u32 Chr::getFollowDepth(u32 level) {
    if (level > 9 || fld::g_Manager->m_InBattle ||
        static_cast<s32>(fld::g_Manager->m_NpcManager->m_BattleEntries.size()) > 0 ||
        fld::g_Manager->m_BattleStarting || pouch::g_PouchData->gameoverNoCheck) {
        return 0;
    }
    u32 depth = 0;
    u32 nextLevel = level + 1;
    if (m_Ride != nullptr) {
        if (Chr* parent = m_Ride->chr.get()) {
            if (m_Ride->locatorMtx != nullptr) {
                depth = parent->getFollowDepth(nextLevel) + 1;
            }
        }
    }
    if (m_Riders[0] != nullptr) {
        RiderScope scope = {nullptr, this};
        if (scope.hasRiders()) {
            u32 maxChild = 0;
            for (s32 i = 0; i < 32; i++) {
                if (m_Riders[i] != nullptr) {
                    if (Chr* rider = m_Riders[i]->chr.get()) {
                        u32 d = rider->getFollowDepth(nextLevel);
                        if (maxChild < d) {
                            maxChild = d;
                        }
                    }
                }
            }
            if (depth < maxChild + 1) {
                depth = maxChild + 1;
            }
        }
    }
    if (m_GroundInfo != nullptr && m_GroundInfo->isResolved) {
        depth |= 0x10000;
    }
    return depth;
}

// Rebuilds the "access" part of the hit shape from m_AccessSize and m_AccessOffsetPos: a box
// (YAOBB) when its type is 5, else a cylinder for a round base or an ellipse.
// 0x7100412b00
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::refreshHitShape() {
    collision::hit::ShapeObj* shape =
        reinterpret_cast<collision::object::ObjRoot*>(m_HitShape)->FindShape("access");
    if (!shape->m_Active) {
        return;
    }
    if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        collision::shape::YAOBB& yaobb = shape->SetShape<collision::shape::YAOBB>();
        yaobb.extent = math::Vec3(m_AccessSize.get_x() * 0.5f, m_AccessSize.get_y() * 0.5f,
                                  m_AccessSize.get_z() * 0.5f);
        yaobb.matrix = math::Mtx43::MakeTranslation(
            m_AccessOffsetPos + math::Vec3(0.0f, m_AccessSize.get_y() * 0.5f, 0.0f));
    } else {
        math::Vec3 size = m_AccessSize;
        math::Vec3 offset = m_AccessOffsetPos;
        if (size.get_z() != size.get_x() && size.get_z() != 0.0f) {
            shape->MarkChanged();
            f32 height = size.get_y();
            f32 radiusX = size.get_x() * 0.5f;
            f32 radiusZ = size.get_z() * 0.5f;
            shape->ClearShape();
            collision::shape::Ellipse& ellipse = *new (shape->m_Shape) collision::shape::Ellipse{
                math::Mtx43::MakeTranslation(offset), radiusX, radiusZ, height};
            (void)ellipse;
            shape->m_ShapeKind = collision::hit::SHAPE_KIND_ELLIPSE;
            shape->m_ShapeFuncs =
                &util::type_traits::SpecialFunctionsTemplate<collision::shape::Ellipse>::s_Instance;
        } else {
            collision::shape::AACylinder cyl;
            cyl.center = offset;
            shape->MarkChanged();
            cyl.radius = size.get_x() * 0.5f;
            cyl.height = size.get_y();
            shape->ClearShape();
            *new (shape->m_Shape) collision::shape::AACylinder = cyl;
            shape->m_ShapeKind = collision::hit::SHAPE_KIND_AACYLINDER;
            shape->m_ShapeFuncs =
                &util::type_traits::SpecialFunctionsTemplate<collision::shape::AACylinder>::s_Instance;
        }
    }
}

// Recomputes the pose of the model now: shows the current object, steps its animations and the
// skeletal blend, then applies the transform to every render object and moves the locators.
// Inlined into updateAttached and updateFollowChain.
static __attribute__((always_inline)) void CalcModelPose(base::Model* model) {
    model->updateShow();
    gfx::ModelAnimSet* animSet = model->getObj()->m_AnimSet;
    for (size_t i = 0; i < animSet->m_Anims.size(); ++i) {
        if (animSet->m_Anims[i] != nullptr) {
            animSet->m_Anims[i]->calc();
        }
    }
    animSet->m_SkeletalBlend->calculate();
    animSet = model->getObj()->m_AnimSet;
    for (const std::unique_ptr<gfx::anim::Anim>& animSlot : animSet->m_Anims) {
        gfx::ModelAnim* anim = animSlot.get();
        if (anim != nullptr) {
            anim->applyModelAnims();
        }
    }
    animSet->m_SkeletalBlend->applyTo();
    // A call through the pointer stays virtual (the member's own call would be resolved at
    // compile time).
    gfx::Srt* srt = &model->getSrt();
    srt->update();
    for (base::ModelUnit* unit : model->m_Objs) {
        if (unit != nullptr) {
            unit->obj->setMatrix(model->getSrt().m_WorldMatrix);
        }
    }
    model->getObj()->calcLocators();
    model->getObj()->m_LocatorChanged = true;
}

static inline void ChangeModelStyle(Chr* chr, s32 style);

static inline void ChangeNoBackModelStyle(Chr* chr, bool front) {
    s32 blendCh = chr->m_BlendCh;
    if (!chr->m_ModelLoads.m_AnimeNames[blendCh].empty()) {
        chr->m_ModelLoads.m_AnimeNames[blendCh] = "";
        chr->m_ModelLoads.m_Model.get()->destroyAnime(blendCh);
    }
    chr->m_BlendFrame = 0.0f;
    chr->m_BlendDuration = 0.0f;
    s32 style = front ? 2 : 3;
    if (chr->m_ModelLoads.m_ModelStyle != style) {
        chr->m_ModelLoads.m_ModelStyle = style;
        chr->m_ModelLoads.reload();
    }
}

// Turns the back face off: faces the camera's side, turns by flipping only and takes the model
// without a back when the character faces right.
// 0x71004162c0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::disableBackFace() {
    if (m_Direction.m_PeraType != PeraType_HaveBackModel) {
        return;
    }
    bool left = m_Direction.isLeft();
    f32 camAngle = m_ModelLoads.m_Model.get()->getCameraAngle();
    m_Dir = (left ? 270.0f : 90.0f) + camAngle;
    applyDir(true, true);
    m_Direction.finishTurn();
    m_Direction.setPeraType(PeraType_Normal);
    if (m_ModelLoads.hasNoBackModel() && !m_Direction.isLeft()) {
        ChangeNoBackModelStyle(this, m_Direction.isFrontFace());
    }
    m_Direction.m_CheckFront = false;
    m_Direction.m_FrontOnly = m_ModelLoads.hasBackModel();
}

// Turns the back face on again when the model set has a back model.
// 0x71004165fc
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::enableBackFace() {
    if (!m_ModelLoads.hasBackModel()) {
        return;
    }
    if (m_Direction.m_PeraType != PeraType_Normal) {
        return;
    }
    bool left = m_Direction.isLeft();
    f32 camAngle = m_ModelLoads.m_Model.get()->getCameraAngle();
    m_Dir = (left ? 270.0f : 90.0f) + camAngle;
    applyDir(true, true);
    m_Direction.finishTurn();
    m_Direction.setPeraType(PeraType_HaveBackModel);
    if (m_ModelLoads.hasNoBackModel() && !m_Direction.isLeft()) {
        ChangeNoBackModelStyle(this, m_Direction.isFrontFace());
    }
    m_Direction.m_CheckFront = true;
    m_Direction.m_FrontOnly = m_ModelLoads.hasBackModel();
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
    if (m_FollowUpdated) {
        return;
    }
    if (m_Ride != nullptr) {
        if (Chr* below = m_Ride->chr.get()) {
            below->updateFollowChain();
        }
    }
    updateChildren();
    updateRide();
    if (base::Model* model = m_ModelLoads.m_Model.get()) {
        CalcModelPose(model);
    }
    m_FollowUpdated = true;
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
    if (!m_BomBreath) {
        return;
    }
    bool fade = false;
    if (!isActive()) {
        fade = true;
    } else if (m_ModelLoads.m_MotionSource == nullptr) {
        m_BomBreath = false;
        return;
    } else if (m_HitMapDisabled || fld::g_Manager->m_HouseIsOut || fld::g_Manager->m_InBattle ||
               static_cast<s32>(fld::g_Manager->m_NpcManager->m_BattleEntries.size()) > 0 ||
               fld::g_Manager->m_BattleStarting || pouch::g_PouchData->gameoverNoCheck) {
        fade = true;
    }
    if (!fade) {
        m_BomBreathTimer -= m_Owner->m_Clock->m_Frames;
        if (m_BomBreathTimer >= 0.0f) {
            return;
        }
        gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
        if (obj == nullptr) {
            return;
        }
        if (obj->m_Locators->findBoneIndex("Lct_Breath") == -1) {
            fade = true;
        } else {
            if (m_BomBreathEffect.isValid()) {
                eft::g_Manager->fadeEffect(m_BomBreathEffect.m_Effect);
            }
            m_BomBreathTimer = 180.0f;
            m_BomBreathEffect = eft::g_Manager->entry(
                "Eff_chBOMH_FLD_Breath", gfx::Handle<gfx::models::DefaultObj>(obj), "Lct_Breath",
                nn::util::Vector3f::ConstantZero, 1.0f);
            return;
        }
    }
    if (fade && m_BomBreathEffect.isValid()) {
        eft::g_Manager->fadeEffect(m_BomBreathEffect.m_Effect);
    }
}

// Slot 10: the model's visibility (following the character ridden), the blend of the animation in
// m_BlendCh, and the turn when nothing carries the character.
// 0x7100411a2c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::updateChildren() {
    if (m_Ride != nullptr && m_Ride->chr.get() != nullptr && !m_Ride->ignoreVisible) {
        if (m_Ride->keepFollowFlag) {
            if (!isVisible()) {
                show();
            }
            m_ModelLoads.m_Model.get()->m_Visible = true;
        } else if (isVisible()) {
            hide();
        }
    }
    if (m_Visible && m_HouseOut) {
        m_ModelLoads.m_Model.get()->m_Visible = !m_DistanceHidden;
    }
    if (m_FollowHidden) {
        m_ModelLoads.m_Model.get()->m_Visible = false;
    }
    if (!m_HitMapDisabled) {
        if (m_BlendFrame < m_BlendDuration) {
            m_BlendFrame += m_Owner->m_Clock->m_Frames;
            gfx::ModelAnimSet* animSet = m_ModelLoads.m_Model.get()->getObj()->m_AnimSet;
            if (animSet->m_Anims[m_BlendCh] != nullptr) {
                f32 t = std::fmin(std::fmax(m_BlendFrame / m_BlendDuration, 0.0f), 1.0f);
                animSet->m_Alphas[m_BlendCh] = 1.0f - t;
            }
            if (m_BlendFrame >= m_BlendDuration) {
                s32 blendCh = m_BlendCh;
                if (!m_ModelLoads.m_AnimeNames[blendCh].empty()) {
                    m_ModelLoads.m_AnimeNames[blendCh] = "";
                    m_ModelLoads.m_Model.get()->destroyAnime(blendCh);
                }
                m_BlendFrame = 0.0f;
                m_BlendDuration = 0.0f;
            }
        }
    }
    if (!m_Ridden) {
        cam::Manager* camMgr = m_ModelLoads.m_Model.get()->m_CamManager;
        applyDir(camMgr != nullptr && camMgr->m_ForceUpdatePera, false);
        m_ForceDir = true;
        updateRide();
    }
}

// The footstep sound the model's sound signal asked for this frame, on the material under the
// feet.
// 0x71004173ac
void Chr::updateModelSrt() {
    snd::Handle sigHandle = m_ModelLoads.m_Model.get()->m_SoundSignal;
    if (!sigHandle.isValid()) {
        return;
    }
    if (sigHandle.Get<snd::SoundSignal>()->m_LastFrame == 1) {
        u32 material = getFootMaterial();
        std::string modelName = FindModelName(std::string(m_ModelName));
        if (m_FootstepSESub) {
            playMaterialSE(sigHandle.Get<snd::SoundSignal>()->m_LastLabel, modelName.c_str(),
                           material, false, m_FootstepSEVolume, m_FootstepSELpf);
        }
    }
    snd::SoundSignal* sig = sigHandle.Get<snd::SoundSignal>();
    sig->m_LastFrame = 0;
    sig->m_LastLabel[0] = '\0';
    sig->m_LastName[0] = '\0';
}

// Pauses the animations of `model` while one of the system flags in `flag` is in effect (inlined
// by updateVisibility, updateBefore and applySystemFlag).
static void PauseAnimeBySystemFlag(u32 flag, base::Model* model) {
    if (flag == 0) {
        return;
    }
    bool paused = (sys::GetActiveSystemFlags() & flag) != 0;
    gfx::models::DefaultObj* obj = model->getObj();
    gfx::ModelAnimSet* anims = obj->m_AnimSet;
    for (s32 i = 0; i < static_cast<s32>(anims->m_Anims.size()); i++) {
        if (gfx::ModelAnim* anim = anims->m_Anims[i].get()) {
            anim->m_IsPaused = paused;
        }
    }
    if (gfx::LightAnimSet* light = obj->m_LightAnim) {
        if (light->m_Anims[0].m_IsPlaying) {
            light->m_Anims[0].m_IsPaused = paused;
        }
    }
    if (gfx::LightAnimSet* light = model->getObj()->m_LightAnim) {
        if (light->m_Anims[1].m_IsPlaying) {
            light->m_Anims[1].m_IsPaused = paused;
        }
    }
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
    struct PrBaseParam {
        bool useCos;
        f32 speed;
        f32 duration;
        f32 powerX;
        f32 powerZ;
    };
    static const PrBaseParam s_OtherParam = {true, 23.0f, 30.0f, 12.0f, 8.0f};
    static const PrBaseParam s_PlayerParam = {true, 23.0f, 30.0f, 12.0f, 2.5f};

    PrBase& prBase = getPrBase();
    prBase.entry(this);
    if (m_WasPeraEnd && !m_Direction.isPeraEnd()) {
        fld::player::Player* mario = fld::player::g_Manager->find("mario");
        if (mario == this && pouch::g_PouchData->side == 2) {
            if (prBase.m_Ended) {
                prBase.m_OnlyX = false;
                prBase.m_UseCos = s_PlayerParam.useCos;
                prBase.m_Speed = s_PlayerParam.speed;
                prBase.m_Duration = s_PlayerParam.duration;
                prBase.m_Time = 0.0f;
                prBase.m_PowerX = s_PlayerParam.powerX;
                prBase.m_PowerZ = s_PlayerParam.powerZ;
            }
        } else {
            if (prBase.m_Ended) {
                prBase.m_OnlyX = false;
                prBase.m_UseCos = s_OtherParam.useCos;
                prBase.m_Speed = s_OtherParam.speed;
                prBase.m_Duration = s_OtherParam.duration;
                prBase.m_Time = 0.0f;
                prBase.m_PowerX = s_OtherParam.powerX;
                prBase.m_PowerZ = s_OtherParam.powerZ;
            }
        }
    }
    m_WasPeraEnd = m_Direction.isPeraEnd();
    prBase.calc(this);
    updateChildren();
    if (m_HitMapDisabled) {
        return;
    }
    if (m_Wind != nullptr) {
        m_Wind->update();
    }
    if (m_Footprints != nullptr) {
        m_Footprints->update();
    }
    if (as::Context* ctx = m_ActionScripts.m_Current.get()) {
        if (ctx->m_HandleIndex != as::HandlePtr::INVALID_INDEX &&
            as::g_HandleTable[ctx->m_HandleIndex].ptr == ctx &&
            ctx->m_State == as::Context::STATE_RUNNING) {
            u32 flags = sys::GetActiveSystemFlags();
            u32 mask = (flags & sys::SYSTEM_FLAG_STOP) ? 7 : 0;
            if (flags & (sys::SYSTEM_FLAG_BERO | sys::SYSTEM_FLAG_EVENT)) {
                mask = 0xf;
            }
            if (flags & sys::SYSTEM_FLAG_ITEMGET) {
                mask = 0x1f;
            }
            if (flags & sys::SYSTEM_FLAG_MENU) {
                mask = 0x3f;
            }
            if (flags & sys::SYSTEM_FLAG_PAUSE) {
                mask = 0x3ff;
            }
            if (flags & sys::SYSTEM_FLAG_DEBUG_PAUSE) {
                mask = 0x7fff;
            }
            if (flags & sys::SYSTEM_FLAG_BTL) {
                mask |= 0x7f;
            }
            if (flags & sys::SYSTEM_FLAG_BTL_UNIT) {
                mask |= 0x17f;
            }
            ctx->m_RunCtrl = mask;
        }
    }
    PauseAnimeBySystemFlag(m_SystemFlag, m_ModelLoads.m_Model.get());
}

// Counts the player's direction changes, hammer swings and jumps while m_GetPlayerAction is set
// (chr::GetPlayerDirCount, ...). A count is dropped once its timer passes its limit without a new
// action; held buttons count once.
// 0x7100411198
void Chr::updatePlayerActionCount() {
    if (!m_GetPlayerAction) {
        return;
    }
    fld::player::Player* mario = fld::player::g_Manager->find("mario");
    f32* limits = reinterpret_cast<f32*>(&m_PlayerActionCounts[3]);
    f32* timers = reinterpret_cast<f32*>(&m_PlayerActionCounts[6]);
    bool hammerPressed = false;
    bool jumpPressed = false;
    if (fld::g_Manager != nullptr && fld::g_Manager->m_PlayerManager != nullptr &&
        fld::g_Manager->m_PlayerManager->find("mario") != nullptr &&
        !fld::g_Manager->m_PlayerManager->find("mario")->isLowPriorityStop()) {
        if (std::fabs(mario->m_Dir - m_PlayerActionLastDir) >= 30.0f) {
            m_PlayerActionCounts[PLAYER_ACTION_DIR]++;
            timers[PLAYER_ACTION_DIR] = 0.0f;
        } else {
            f32 frames = m_Owner->m_Clock->m_Frames;
            timers[PLAYER_ACTION_DIR] += frames;
            if (limits[PLAYER_ACTION_DIR] < timers[PLAYER_ACTION_DIR]) {
                m_PlayerActionCounts[PLAYER_ACTION_DIR] = 0;
                timers[PLAYER_ACTION_DIR] = 0.0f;
            }
        }
        m_PlayerActionLastDir = mario->m_Dir;
        hammerPressed = (mario->m_Flags->action & 2) != 0;
        jumpPressed = (mario->m_Flags->action & 1) != 0;
    } else {
        fld::Manager* field = fld::g_Manager;
        bool running = !field->m_InBattle &&
                       static_cast<s32>(field->m_NpcManager->m_BattleEntries.size()) <= 0 &&
                       !field->m_BattleStarting &&
                       !pouch::g_PouchData->gameoverNoCheck &&
                       (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) == 0;
        if (running && (hid::g_Manager->m_PadTrigger & 0x780000) != 0) {
            if (!m_PlayerActionDirHeld) {
                timers[PLAYER_ACTION_DIR] = 0.0f;
                m_PlayerActionCounts[PLAYER_ACTION_DIR]++;
                m_PlayerActionDirHeld = true;
            }
        } else {
            m_PlayerActionDirHeld = false;
            f32 frames = m_Owner->m_Clock->m_Frames;
            timers[PLAYER_ACTION_DIR] += frames;
            if (limits[PLAYER_ACTION_DIR] < timers[PLAYER_ACTION_DIR]) {
                m_PlayerActionCounts[PLAYER_ACTION_DIR] = 0;
                timers[PLAYER_ACTION_DIR] = 0.0f;
            }
        }
        if (running) {
            hammerPressed = (hid::g_Manager->m_PadTrigger & 2) != 0;
            jumpPressed = (hid::g_Manager->m_PadTrigger & 1) != 0;
        }
    }

    if (hammerPressed) {
        if (!m_PlayerActionHammerHeld) {
            timers[PLAYER_ACTION_HAMMER] = 0.0f;
            m_PlayerActionHammerHeld = true;
            m_PlayerActionCounts[PLAYER_ACTION_HAMMER]++;
        }
    } else {
        m_PlayerActionHammerHeld = false;
        f32 frames = m_Owner->m_Clock->m_Frames;
        timers[PLAYER_ACTION_HAMMER] += frames;
        if (limits[PLAYER_ACTION_HAMMER] < timers[PLAYER_ACTION_HAMMER]) {
            m_PlayerActionCounts[PLAYER_ACTION_HAMMER] = 0;
            timers[PLAYER_ACTION_HAMMER] = 0.0f;
        }
    }

    if (jumpPressed) {
        if (!m_PlayerActionJumpHeld) {
            timers[PLAYER_ACTION_JUMP] = 0.0f;
            m_PlayerActionJumpHeld = true;
            m_PlayerActionCounts[PLAYER_ACTION_JUMP]++;
        }
    } else {
        m_PlayerActionJumpHeld = false;
        f32 frames = m_Owner->m_Clock->m_Frames;
        timers[PLAYER_ACTION_JUMP] += frames;
        if (limits[PLAYER_ACTION_JUMP] < timers[PLAYER_ACTION_JUMP]) {
            m_PlayerActionCounts[PLAYER_ACTION_JUMP] = 0;
            timers[PLAYER_ACTION_JUMP] = 0.0f;
        }
    }
}

// Keeps the character from walking into `other`: when the two overlap within `range` across the
// camera's view, the sideways part of the character's move is pushed out by a third of the
// overlap. The move is halved first. Without `force` the character must collide, not ride, and
// with `onlyInEvent` the event flag must be on.
// 0x710041c7a0
void Chr::correctOverlap(Chr* other, f32 range, f32 scale, bool onlyInEvent, bool half, bool force) {
    if (other == nullptr || other == this) {
        return;
    }
    math::Vec3 prevOffset = m_SubOffsetPos;
    m_SubOffsetPos.set_x(prevOffset.get_x() * 0.5f);
    m_SubOffsetPos.set_z(prevOffset.get_z() * 0.5f);
    if (!force) {
        if (!m_HitShape->isEnabled()) {
            return;
        }
        if (onlyInEvent && (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_ITEMGET) == 0) {
            return;
        }
        if (m_Ride != nullptr && m_Ride->chr.get() != nullptr) {
            return;
        }
    }
    f32 camDir = GetCamDir();
    math::Vec3 otherPos = other->m_Position;
    math::Vec3 pos = m_Position;
    f32 dx = otherPos.get_x() - pos.get_x();
    f32 dz = otherPos.get_z() - pos.get_z();
    f32 dist = math::Vec3(dx, 0.0f, dz).Length();
    if (std::isnan(dist)) {
        dist = 0.0f;
    }
    if (dist > (other->m_HitWidth + m_HitWidth) * scale * 0.5f) {
        return;
    }
    if (otherPos.get_y() + 5.0f < pos.get_y() || !(otherPos.get_y() < pos.get_y() + 5.0f)) {
        return;
    }
    math::Vec3 relOther = otherPos - otherPos;
    math::Vec3 relPos = pos - otherPos;
    math::RotateDir(relOther, -camDir);
    math::RotateDir(relPos, -camDir);
    if (std::fabs(relPos.get_z() - relOther.get_z()) > range) {
        return;
    }
    f32 side = relPos.get_z() - relOther.get_z();
    math::Vec3 localMove = prevOffset;
    math::RotateDir(localMove, -camDir);
    f32 target = 0.0f;
    if (half) {
        if (side < range * 0.5f) {
            target = -range;
        }
    } else {
        if (side < 0.0f) {
            target = -range;
        } else {
            target = range;
        }
    }
    localMove.set_z(localMove.get_z() + (target - localMove.get_z()) / 3.0f);
    math::RotateDir(localMove, camDir);
    m_SubOffsetPos.set_x(localMove.get_x());
    m_SubOffsetPos.set_z(localMove.get_z());
}

// Sizes the hit box to the bounds of the visible parts of the character's collision mesh (scaled
// by m_Scale), when no size was given (all three are 0 or less), and centres it there.
// 0x710041c4e4
void Chr::fitHitSizeToModel(const collision::mesh::MeshData* mesh) {
    if (m_HitWidth > 0.0f || m_HitHeight > 0.0f || m_HitDepth > 0.0f) {
        return;
    }
    const CCollisionSceneWiiU* scene = mesh->m_Scene.get();
    u32 count = scene->m_Model.m_MeshCount;
    if (count == 0) {
        return;
    }
    bool first = true;
    math::Vec3 lo(0.0f, 0.0f, 0.0f);
    math::Vec3 hi(0.0f, 0.0f, 0.0f);
    for (u32 i = 0; i < count; i++) {
        const CMeshWiiU& part = scene->m_Model.m_Meshes[i];
        if ((part.m_Attribute & 0xb02800100018ULL) != 0) {
            continue;
        }
        math::Vec3 partMin = part.m_Min + part.m_Translate;
        if (first) {
            lo = partMin;
            hi = partMin;
            first = false;
        } else {
            if (partMin.get_x() < lo.get_x()) lo.set_x(partMin.get_x());
            if (partMin.get_y() < lo.get_y()) lo.set_y(partMin.get_y());
            if (partMin.get_z() < lo.get_z()) lo.set_z(partMin.get_z());
            if (partMin.get_x() > hi.get_x()) hi.set_x(partMin.get_x());
            if (partMin.get_y() > hi.get_y()) hi.set_y(partMin.get_y());
            if (partMin.get_z() > hi.get_z()) hi.set_z(partMin.get_z());
        }
        math::Vec3 partMax = part.m_Max + part.m_Translate;
        if (partMax.get_x() < lo.get_x()) lo.set_x(partMax.get_x());
        if (partMax.get_y() < lo.get_y()) lo.set_y(partMax.get_y());
        if (partMax.get_z() < lo.get_z()) lo.set_z(partMax.get_z());
        if (partMax.get_x() > hi.get_x()) hi.set_x(partMax.get_x());
        if (partMax.get_y() > hi.get_y()) hi.set_y(partMax.get_y());
        if (partMax.get_z() > hi.get_z()) hi.set_z(partMax.get_z());
    }
    if (first) {
        return;
    }
    math::Vec3 center = (hi + lo) * 0.5f;
    math::Vec3 size = hi - lo;
    size.set_x(std::max(size.get_x(), 0.001f));
    size.set_y(std::max(size.get_y(), 0.001f));
    size.set_z(std::max(size.get_z(), 0.001f));
    math::Vec3 offset(center.get_x(), lo.get_y(), center.get_z());
    if (std::fabs(offset.get_x()) < size.get_x() * 0.01f) {
        size.set_x(size.get_x() + std::fabs(offset.get_x()) * 2.0f);
        offset.set_x(0.0f);
    }
    if (std::fabs(offset.get_z()) < size.get_z() * 0.01f) {
        size.set_z(size.get_z() + std::fabs(offset.get_z()) * 2.0f);
        offset.set_z(0.0f);
    }
    if (std::fabs(offset.get_y()) < size.get_y() * 0.01f) {
        size.set_y(size.get_y() + offset.get_y());
        offset.set_y(0.0f);
    }
    setHitSize(math::Vec3(size.get_x() * m_Scale.get_x(), size.get_y() * m_Scale.get_y(),
                          size.get_z() * m_Scale.get_z()));
    m_RenderHeight = size.get_y() * m_Scale.get_y();
    m_RenderWidth = size.get_x() * m_Scale.get_x();
    m_RenderDepth = size.get_z() * m_Scale.get_z();
    m_HitOffsetPos = offset;
}

// Slot 36: the landing sound and effect on the material under the feet; `checkGround` looks the
// material up with a segment down through the map collision (from half a unit above the
// position to half a unit below).
// 0x7100417bcc
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::updateDispModel(bool checkGround) {
    if (!m_Visible) {
        return;
    }
    std::string modelName = FindModelName(std::string(m_ModelName));
    u32 material;
    if (m_SurfaceFound) {
        material = m_SurfaceMaterial;
    } else if (checkGround) {
        math::Vec3 start = m_Position + math::Vec3(0.0f, 0.5f, 0.0f);
        CollisionSegment seg(start, start + math::Vec3(0.0f, -1.0f, 0.0f));
        CollisionResult result;
        material = 0;
        if (CollisionWorld* world =
                reinterpret_cast<CollisionWorld*>(g_CollisionScene->m_Scene->m_Tree.get())) {
            u64 filter = 0;
            world->checkSegmentScene(seg, &result, &filter, nullptr, 0, 0);
            if (result.m_Object != nullptr) {
                material = static_cast<u8>(result.m_Hit.m_Word28);
            }
        }
    } else if (isCheckToHitMapLower()) {
        material = m_HitFootMaterials[1];
    } else if ((m_StatusFlags & 0x206) == 0) {
        material = m_HitFootMaterials[0];
    } else {
        material = 0;
    }
    if (m_LandingSE) {
        playMaterialSE(m_LandingSELabel, modelName.c_str(), material, false, m_FootstepSEVolume,
                       m_FootstepSELpf);
    }
    if (m_LandingEffect) {
        const char* attr = fld::g_Manager->m_ColManager->findAttribute(m_Position);
        std::string label = m_LandingEffectLabel;
        if (fld::player::g_Manager->find("mario") == this && m_Pera->m_Type == PERA_BACKGROUND) {
            label += "_BG";
        }
        playMaterialEffect(label.c_str(), modelName.c_str(), material, nullptr, attr, nullptr,
                           false);
    }
}

// Shows the emotion balloon `kind` over `chr` and keeps its effect facing the camera, above the
// character's talk icon; once its time is up (and it is not deferred) the effect is killed.
// Written out in both bikkuri and hatena.
__attribute__((always_inline)) static inline void ShowEmotionBalloon(Chr* chr, s32 kind,
                                                                    EmotionBalloonViewType view,
                                                                    f32 frame) {
    EmotionBalloon& balloon = chr->m_EmotionBalloon;
    balloon.start(frame, kind, view, false);
    math::Vec3 pos = chr->m_Position;
    math::Vec3 offset = chr->m_TalkableIconOffset;
    f32 height = chr->m_RenderHeight;
    f32 camAngle = chr->m_ModelLoads.m_Model.get()->getCameraAngle();
    if (balloon.m_Effect.isValid()) {
        math::Mtx43 mtx;
        mtx.SetRotate(math::Vec3(0.0f, nn::util::DegreeToRadian(360.0f - camAngle), 0.0f));
        eft::Effect* effect = balloon.m_Effect.m_Effect;
        mtx._m.val[3] = effect->m_Emitters[0]->m_Translate->m_Vec;
        for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
            if (eft::Emitter* emitter = effect->getEmitter(i)) {
                emitter->setWorldMatrix(mtx);
            }
        }
    }
    if (balloon.m_Effect.isValid()) {
        eft::Effect* effect = balloon.m_Effect.m_Effect;
        offset.set_y(height + offset.get_y());
        math::Vec3 targetPos = offset + pos;
        for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
            if (eft::Emitter* emitter = effect->getEmitter(i)) {
                eft::SetOrderX(emitter->m_Translate, targetPos.get_x());
                eft::SetOrderY(emitter->m_Translate, targetPos.get_y());
                eft::SetOrderZ(emitter->m_Translate, targetPos.get_z());
            }
        }
    }
    if (balloon.m_Effect.isValid() && !balloon.m_Deferred) {
        balloon.m_Elapsed +=
            sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        if (balloon.m_Elapsed > balloon.m_Frame) {
            if (balloon.m_Effect.isValid()) {
                eft::g_Manager->killEffect(balloon.m_Effect.m_Effect);
                balloon.m_Effect.m_Effect = nullptr;
            }
        }
    }
}

// 0x710041bb94
void Chr::bikkuri(Chr* chr, EmotionBalloonViewType view, f32 frame) {
    ShowEmotionBalloon(chr, EMOTION_BALLOON_BIKKURI, view, frame);
}

// 0x710041bed0
void Chr::hatena(Chr* chr, EmotionBalloonViewType view, f32 frame) {
    ShowEmotionBalloon(chr, EMOTION_BALLOON_HATENA, view, frame);
}

static inline void StartModelFade(gfx::models::DefaultObj* obj, s32 type) {
    if (obj->m_FadeType == 3) {
        return;
    }
    gfx::ModelFadeComponent* fade = gfx::FindComponent<gfx::ModelFadeComponent>(obj);
    if (fade == nullptr) {
        return;
    }
    s32 prev = obj->m_FadeType;
    obj->m_PrevFadeType = prev;
    obj->m_FadeType = type;
    if (type == 2) {
        fade->m_Step = 0.12f;
        if (prev == 0) {
            if (fade->m_OnFadeOutStart) {
                fade->m_OnFadeOutStart(fade->m_Model);
            }
            fade->m_Rate = fade->m_Step;
            fade->m_Model->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_NEAR_HIDE;
        }
    } else if (type == 1) {
        fade->m_Step = 0.12f;
        if (prev == 0) {
            fade->m_Rate = 0.0f;
        }
    }
}

// Fades every render object of the model in: makes each object's fade parameter (user parameter
// 6) on first use, then starts the fade unless the object is held hidden (state 3).
// 0x710041cbe8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::startModelFadeIn() {
    u32 savedObj = m_ModelLoads.m_Model->m_CurrentObj;
    base::Model* model = m_ModelLoads.m_Model.get();
    for (s32 i = 0; i < static_cast<s32>(m_ModelLoads.m_Model->m_Objs.size()); ++i) {
        model->m_CurrentObj = i;
        if (m_ModelLoads.m_Model->m_Objs.empty()) {
            continue;
        }
        wld::base::ModelUnit* unit = m_ModelLoads.m_Model->m_Objs[m_ModelLoads.m_Model->m_CurrentObj];
        if (unit == nullptr) {
            continue;
        }
        unit->obj->getComponent<gfx::ModelFadeComponent>();
        StartModelFade(unit->obj, 1);
    }
    model->m_CurrentObj = savedObj;
}

// Fades every render object out the same way; an object that was not fading starts from its fade
// parameter's callback (or the speed) and is drawn with the fade from now on.
// 0x710041cf80
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::startModelFadeOut() {
    u32 savedObj = m_ModelLoads.m_Model->m_CurrentObj;
    for (s32 i = 0; i < static_cast<s32>(m_ModelLoads.m_Model->m_Objs.size()); ++i) {
        m_ModelLoads.m_Model.get()->m_CurrentObj = i;
        if (m_ModelLoads.m_Model->m_Objs.empty()) {
            continue;
        }
        wld::base::ModelUnit* unit = m_ModelLoads.m_Model->m_Objs[m_ModelLoads.m_Model->m_CurrentObj];
        if (unit == nullptr) {
            continue;
        }
        unit->obj->getComponent<gfx::ModelFadeComponent>();
        StartModelFade(unit->obj, 2);
    }
    m_ModelLoads.m_Model.get()->m_CurrentObj = savedObj;
}

// Starts the footstep effect `label` (with "_BG" for Mario in the background) on the material under
// the feet, at the model's effect locator (m_EffectLctName) or its transform: on a water surface
// lowered to the surface, and turned half round while the character faces left in its slit or
// roll mode ("Paper", "Roll"). The placement is kept in m_EffectMtx.
// 0x71004177dc
eft::Handle Chr::entryFootstepEffect(std::string_view label) {
    u32 material = getFootMaterial();
    std::string modelName = FindModelName(std::string(m_ModelName));
    if (!m_FootstepEffect) {
        return eft::Handle();
    }
    // The copy is written out in each branch: main has the four rows' addresses chosen apart.
    if (!m_EffectLctName.empty()) {
        gfx::lct::Manager* locators = m_ModelLoads.m_Model->getCurrentObj()->m_Locators;
        s32 index = gfx::lct::FindBoneIndex(locators->m_Skeleton, m_EffectLctName.c_str());
        if (index >= 0) {
            m_EffectMtx = math::Mtx43(locators->m_Skeleton->GetWorldMtxArray()[index]._m);
        } else {
            m_EffectMtx = math::Mtx43(m_ModelLoads.m_Model->getSrt().m_WorldMatrix._m);
        }
    } else {
        m_EffectMtx = math::Mtx43(m_ModelLoads.m_Model->getSrt().m_WorldMatrix._m);
    }
    if (m_SurfaceFound) {
        m_EffectMtx._m.val[3] = vaddq_f32(
            m_EffectMtx._m.val[3],
            math::Vec3(0.0f, m_SurfaceHeight - m_DispOffsetPos.get_y(), 0.0f)._v);
    }
    const char* attribute = fld::g_Manager->m_ColManager->findAttribute(math::Vec3(m_Position));
    const char* style = isSlitMode() ? "Paper" : nullptr;
    if (isRollMode()) {
        style = "Roll";
    }
    if (isModeDirLeft()) {
        m_EffectMtx = math::Mtx43::MakeRotation(
                          math::Vec3(0.0f, math::PI, 0.0f)) *
                      m_EffectMtx;
    }
    std::string name;
    if (!label.empty()) {
        name.assign(label.data(), label.size());
        fld::player::Player* mario = fld::player::g_Manager->find("mario");
        if (mario == this && mario->m_Pera->m_Type == PERA_BACKGROUND) {
            name += "_BG";
        }
    }
    return playMaterialEffect(name.c_str(), modelName.c_str(), material, &m_EffectMtx, attribute,
                              style, false);
}

// Makes the character ride `target` (chr::SetFollow): lets go of what it rode first, keeping its
// placement relative to that ride's locator when `param.keepRelative`; then attaches a new Ride
// (made on first use) at the character's position. Once attached, the ground and the collision
// object forget their contacts.
// 0x710041b078
void Chr::setFollow(const ChrHandle& target, const FollowParam& param) {
    const math::Mtx43* relative = nullptr;
    math::Mtx43 placement;
    Ride* ride = m_Ride;
    if (ride != nullptr) {
        if (ride->chr.get() != nullptr && param.keepRelative) {
            // The model's transform, taken into the frame of the ridden character's locator.
            placement._m = m_ModelLoads.m_Model->getSrt().m_WorldMatrix._m;
            if (ride->field_7b) {
                math::Mtx43 inv = ride->relativeMtx;
                inv.Inverse();
                placement = inv * placement;
            }
            relative = &placement;
        }
        ride->detach();
        m_FollowFlags &= ~0x04000000u;
        base::Model* model = m_ModelLoads.m_Model.get();
        model->getSrt().m_IsMatrixSet = false;
        model->getSrt().m_KeepMatrix = false;
        updateRide();
        m_HitResultFlags &= ~0x01000000u;
    }
    if (m_Ride == nullptr) {
        Ride* created = new Ride();
        delete m_Ride;
        m_Ride = created;
    }
    static const math::Vec3 s_Zero = math::Vec3Static::Zero();
    RideRequest request;
    request.param = param;
    request.pos = m_Position;
    request.relative = relative;
    if (m_Ride->attach(target, request)) {
        if (m_GroundInfo != nullptr) {
            m_GroundInfo->isResolved = false;
        }
        if (m_HitObj != nullptr) {
            m_HitObj->isResolved = false;
        }
        m_GroundHitIndex = -1;
        m_StyleFlags &= ~0xcu;
    }
}

// Makes `chr` follow `target`'s locator `locator` (ignoreVisible off), for the natives chr::SetFollow
// (src/script/chr_8.cpp, which declares it because wld/chr/chr.h is wide). The natives get it
// inlined only after the link, so the parameter block escaping into setFollow does not untail
// their closing done().
void FollowChr(Chr* chr, const ChrHandle& target, const char* locator, bool keepRelative, bool ignoreHit) {
    // Cleared up to ignoreHit first (boneLocal is left as is), then filled in.
    FollowParam param;
    param.locator = nullptr;
    param.keepRelative = false;
    param.ignoreVisible = false;
    param.ignoreHit = false;
    param.locator = locator;
    param.keepRelative = keepRelative;
    param.ignoreHit = ignoreHit;
    chr->setFollow(target, param);
}

// Places the character on what it rides: updates the ride, follows the ridden model's fade (unless
// ignored), then sets the model's parent matrix from the ride's locator, and the position from its
// translation. A ride that only moves the character (Ride::moveOnly) sets the position alone.
// 0x710041a9f4
void Chr::applyRideMtx() {
    if (m_Ride == nullptr || m_Ride->chr.get() == nullptr) {
        return;
    }
    m_Ride->update();
    if (!m_Ride->keepFollowFlag) {
        m_FollowFlags |= 0x04000000u;
    } else {
        m_FollowFlags &= ~0x04000000u;
    }
    base::Model* model = m_ModelLoads.m_Model.get();
    if (!model->m_Objs.empty()) {
        if (gfx::models::DefaultObj* obj = model->getObj()) {
            obj->m_LocatorChanged = true;
            if (!m_Ride->ignoreVisible) {
                s32 rideDisplay =
                    m_Ride->chr.get()->m_ModelLoads.m_Model.get()->getObj()->m_DisplayType;
                bool faded = rideDisplay == 1;
                if (m_RideFadeOut != faded) {
                    obj->m_DisplayType = faded ? 1 : 0;
                    obj->startFade(faded ? 2 : 1);
                }
                m_RideFadeOut =
                    m_Ride->chr.get()->m_ModelLoads.m_Model.get()->getObj()->m_DisplayType == 1;
            }
        }
    }
    if (m_Ride->moveOnly) {
        m_Position._v = m_Ride->getMtx()._m.val[3];
        m_Position.set_z(m_Position.get_z());
        return;
    }
    base::Srt& srt = model->getSrt();
    if ((m_StatusFlags & 0x01000000u) == 0 || !m_Ride->field_7b) {
        srt.m_IsMatrixSet = false;
        srt.m_KeepMatrix = false;
        srt.m_Pos->set(math::Vec3(0.0f, 0.0f, 0.0f));
        srt.m_IsDirty = true;
        srt.update();
        m_Ride->field_7b = true;
        if (!m_Ride->field_7c) {
            m_Ride->localMtx = reinterpret_cast<const math::Mtx43&>(srt.m_WorldMatrix);
        }
    }
    math::Mtx43 mtx = m_Ride->getMtx();
    if (m_ModelLoads.m_ModelKind == 1) {
        if (m_Ride->isFlipped()) {
            m_ModelLoads.setFlip(m_Ride->flipScale < 0.0f);
        }
    } else if (m_Ride->chr.get()->m_ModelLoads.m_ModelKind == 1) {
        mtx = m_Ride->flipMtx * mtx;
    }
    srt.setWorldMatrix(mtx);
    srt.m_KeepMatrix = true;
    m_Position._v = mtx._m.val[3];
    m_Position.set_z(m_Position.get_z());
}

// Plays the animation `name` on channel `index` (chr::ChangeAnime). A fixed animation is kept (2)
// unless `force`. With a blend time the old animation moves to the blend channel (m_BlendCh) at
// its frame and fades out over `blend` frames; else the blend channel is cleared. `keepFrame`
// starts the new animation at the old one's frame. A paper model turned to the back that changes
// to the front style turns to the camera at once. Returns the loads' result.
// 0x71004183e4
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) s32 Chr::changeAnime(const char* name, f32 blend, s32 index, bool force, bool keepFrame) {
    if (m_FixAnime) {
        if (!force) {
            return 2;
        }
        m_FixAnime = false;
    }

    if (!m_ModelLoads.changesObj(name, index) && blend > 0.0f) {
        if (m_BlendDuration <= 0.0f || m_BlendFrame != 0.0f) {
            gfx::ModelAnim* anim = m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[index].get();
            f32 frame = 0.0f;
            f32 speed = 1.0f;
            if (anim != nullptr) {
                if (anim->m_FrameCtrl != nullptr) {
                    frame = anim->m_FrameCtrl->m_Frame;
                } else {
                    speed = anim->m_Speed;
                }
            }
            if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
                speed = 1.0f;
            }
            m_ModelLoads.changeAnime(m_ModelLoads.m_AnimeNames[index].c_str(), m_BlendCh, true, 0x1e);
            m_ModelLoads.m_Model.get()->setAnimeFrame(frame, m_BlendCh);
            gfx::ModelAnim* blendAnim = m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[m_BlendCh].get();
            if (blendAnim != nullptr) {
                blendAnim->m_Speed = speed;
                m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Alphas[m_BlendCh] = 1.0f;
            }
            if (snd::SoundSignal* signal = m_ModelLoads.m_Model.get()->m_SoundSignal.Get<snd::SoundSignal>()) {
                snd::SoundSignal::StopAnime(signal, m_BlendCh, true, 33.0f);
            }
            if (snd::EffectSignal* signal = m_ModelLoads.m_Model.get()->m_EffectSignal.Get<snd::EffectSignal>()) {
                snd::EffectSignal::StopAnime(signal, m_BlendCh, true);
            }
        }
        m_BlendFrame = 0.0f;
        m_BlendDuration = blend;
    } else if (m_BlendFrame > 0.0f) {
        if (!m_ModelLoads.m_AnimeNames[m_BlendCh].empty()) {
            m_ModelLoads.m_AnimeNames[m_BlendCh] = "";
        }
        m_ModelLoads.m_Model.get()->destroyAnime(m_BlendCh);
        m_BlendFrame = 0.0f;
        m_BlendDuration = 0.0f;
    }

    s32 prevStyle = m_ModelLoads.m_ModelStyle;
    s32 result;
    if (keepFrame) {
        f32 frame = 0.0f;
        gfx::ModelAnim* anim = m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[index].get();
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            frame = anim->m_FrameCtrl->m_Frame;
        }
        result = m_ModelLoads.changeAnime(name, index, force, 0);
        m_ModelLoads.m_Model.get()->setAnimeFrame(frame, index);
    } else {
        result = m_ModelLoads.changeAnime(name, index, force, 0);
    }

    if ((prevStyle & ~2) == 1 && m_ModelLoads.m_ModelStyle == 0) {
        f32 angle = m_Direction.isTargetLeft() ? 270.0f : 90.0f;
        m_Dir = angle + m_ModelLoads.m_Model.get()->getCameraAngle();
        applyDir(true, true);
        if (m_Direction.m_Pera != nullptr) {
            m_Direction.m_Pera->finish();
        }
        m_Direction.m_Angle = m_Direction.m_TargetAngle;
    }

    if (!(m_StyleFlags & STYLE_LOCATOR_VISIBILITY)) {
        gfx::ModelAnim* anim = m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[index].get();
        if (anim != nullptr && anim->m_BoneVisibilityAnim.HasResource()) {
            m_StyleFlags |= STYLE_LOCATOR_VISIBILITY;
        }
    }

    return result;
}

// Sets the model style (m_ModelLoads.m_ModelStyle) and reloads the animations when it changed, clearing the
// blend channel first. Inlined by applyDir, selectBackModel and selectNoBackModel.
static inline void ChangeModelStyle(Chr* chr, s32 style) {
    s32 blendCh = chr->m_BlendCh;
    if (!chr->m_ModelLoads.m_AnimeNames[blendCh].empty()) {
        chr->m_ModelLoads.m_AnimeNames[blendCh] = "";
        chr->m_ModelLoads.m_Model.get()->destroyAnime(blendCh);
    }
    chr->m_BlendFrame = 0.0f;
    chr->m_BlendDuration = 0.0f;
    if (chr->m_ModelLoads.m_ModelStyle != style) {
        chr->m_ModelLoads.m_ModelStyle = style;
        chr->m_ModelLoads.reload();
    }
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
    if (m_LockLook) {
        if (Chr* target = m_LockLookTarget.get()) {
            m_Dir = math::CalcDir(target->m_Position - m_Position);
        } else {
            m_Dir = math::CalcDir(m_LockLookPos - m_Position);
        }
    }
    if (m_Direction.m_PeraType == PERA_TYPE_NOTHING && m_Direction.m_Started) {
        return;
    }
    f32 dir = math::CorrectDeg(m_Dir);
    m_Dir = dir;
    m_ModelDir = dir;
    f32 rotY = m_Rot.get_y();
    math::Vec3 camPos(m_ModelLoads.m_Model.get()->m_Scene->m_Camera->m_View->m_Eye);
    bool forceTurn = force || m_ForceDir;
    f32 camAngle = m_ModelLoads.m_Model.get()->getCameraAngle();
    m_Direction.update(dir, rotY, camAngle, this, m_Position, camPos, direct, forceTurn);
    if (m_Direction.m_Dir != m_Rot.get_y()) {
        m_Rot.set_y(m_Direction.m_Dir);
    }
    if (m_UseFootNormal) {
        // The frame with the ground normal as its y axis, x across it and +z, z completing it.
        math::Vec3 axisX = m_FootNormal.Cross(math::Vec3(0.0f, 0.0f, 1.0f));
        math::Vec3 axisZ = axisX.Cross(m_FootNormal);
        math::Quat targetQuat = math::Quat::FromRotationMatrix(
            math::Mtx43(axisX, m_FootNormal, axisZ, math::Vec3(0.0f, 0.0f, 0.0f)));
        m_FootNormalQuat = math::Quat::Slerp(m_FootNormalQuat, targetQuat, 0.6f);
        math::Vec3 axisAngle = m_FootNormalQuat.ToAxisAngle();
        f32 degPerRad = nn::util::detail::FloatDegree180 / nn::util::detail::FloatPi;
        m_2ndRot = axisAngle * degPerRad;
    }
    if (!m_ModelLoads.hasMotion()) {
        return;
    }
    if (m_Direction.m_Pera != nullptr) {
        if (m_Direction.m_Pera->getTurnRate() == 0.0f) {
            return;
        }
    } else if ((m_Direction.m_Flags & 0x40) == 0) {
        return;
    }
    s32 oldStyle = m_ModelLoads.m_ModelStyle;
    bool front = m_Direction.isFrontFace();
    bool left = m_Direction.isLeft();
    s32 newStyle;
    if (front) {
        newStyle = (!left && m_ModelLoads.hasNoBackModel()) ? 2 : 0;
        if (PeraCalculator* pera = m_Direction.m_Pera.get()) {
            if ((pera->getSide() == 4 || pera->getSide() == 5) && m_ModelLoads.hasAltBackModels()) {
                newStyle = 4;
            }
        }
    } else {
        if (!left && m_ModelLoads.hasAltModel()) {
            newStyle = 3;
        } else {
            newStyle = m_ModelLoads.hasBackModel() ? 1 : oldStyle;
        }
        if (PeraCalculator* pera = m_Direction.m_Pera.get()) {
            if ((pera->getSide() == 4 || pera->getSide() == 5) && m_ModelLoads.hasAltBackModels()) {
                newStyle = 5;
            }
        }
    }
    if (oldStyle != newStyle) {
        ChangeModelStyle(this, newStyle);
    }
}

template <class T>
static inline void PrepareAccessShape(collision::object::ObjRoot* root, const T& value) {
    if (!root->FindShape("access")->m_Active) {
        std::string name("access");
        std::unique_ptr<collision::hit::ShapeObj> obj(new collision::hit::ShapeObj);
        obj->SetShape<T>() = value;
        collision::hit::ShapeObj* added = root->m_Shapes.AddShape(std::move(obj));
        root->m_Changed = true;
        added->m_Name = name;
        added->m_Owner = root;
        root->m_Dirty = true;
        added->SetGroup(0);
        added->m_CollideMask = 0;
    } else {
        root->FindShape("access")->SetShape<T>() = value;
    }
}

// Sets the access box from `shape` (m_AccessSize, m_AccessOffsetPos) and makes the "access" part:
// a box (YAOBB) when `box`, else a cylinder for a round base or an ellipse. The part is put in
// group 0x80, collides with group 1 and reacts to nothing; without an access state it stays off.
// 0x7100414b58
void Chr::setupAccessShape(const AccessShape& shape, bool box) {
    m_AccessSize = math::Vec3(shape.size[0], shape.size[1], shape.size[2]);
    m_AccessOffsetPos = math::Vec3(shape.offset[0], shape.offset[1], shape.offset[2]);
    math::Vec3 offsetPos(shape.offset[0], shape.offset[1], shape.offset[2]);
    collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(m_HitShape);
    if (box) {
        collision::shape::YAOBB yaobb;
        yaobb.extent = math::Vec3(shape.size[0] * 0.5f, shape.size[1] * 0.5f, shape.size[2] * 0.5f);
        yaobb.matrix = math::Mtx43::MakeTranslation(offsetPos + math::Vec3(0.0f, shape.size[1] * 0.5f, 0.0f));
        PrepareAccessShape(root, yaobb);
    } else if (shape.size[2] != shape.size[0] && shape.size[2] != 0.0f) {
        collision::shape::Ellipse ellipse;
        ellipse.matrix = math::Mtx43::MakeTranslation(offsetPos);
        ellipse.radiusX = shape.size[0] * 0.5f;
        ellipse.radiusZ = shape.size[2] * 0.5f;
        ellipse.height = shape.size[1];
        PrepareAccessShape(root, ellipse);
    } else {
        collision::shape::AACylinder cyl;
        cyl.center = offsetPos;
        cyl.radius = shape.size[0] * 0.5f;
        cyl.height = shape.size[1];
        PrepareAccessShape(root, cyl);
    }
    root->FindShape("access")->SetGroup(0x80);
    root->FindShape("access")->m_CollideMask = 1;
    root->FindShape("access")->m_HitIndices[3] = 0;
    if (m_Access == nullptr) {
        root->FindShape("access")->m_Enabled = false;
    }
    refreshHitShape();
}

// Moves what follows the character to its place (slot 12; the name chr.h gave it): the sound actor
// (and the model's sound signal, told its actor), the sound triggers and the model's transform
// nodes (translation, scale, rotation, order and pivot); a paper model's flip follows the sign of
// its scale. The "!"/"?" balloon is turned to the camera and placed over the head, and dropped
// when its time is up; a trailing tail runs last.
// 0x7100415204
void Chr::updateShadow() {
    math::Vec3 pos = m_Position + m_DispOffsetPos + m_SubOffsetPos;
    f32 flipScale = m_ImageFlip ? -m_Direction.m_FlipScale : m_Direction.m_FlipScale;
    base::Model* model = m_ModelLoads.m_Model.get();
    math::Vec3 modelScale = m_ModelScale;
    math::Vec3 scale = m_Scale;
    math::Vec3 fallRot = *reinterpret_cast<const math::Vec3*>(&m_FallAngle);
    math::Vec3 rot = m_Rot;
    math::Vec3 rot2 = m_2ndRot;
    math::Vec3 rotCenter = m_RotCenter;
    s32 rotOrder = m_RotOrder;
    f32 dirScale = m_Direction.m_FlipDir;
    snd::Actor* actor = m_SoundActor.Get<snd::Actor>();
    if (actor != nullptr) {
        actor->SetPos(pos.get_x(), pos.get_y(), pos.get_z());
        if (model->hasCurrentObj()) {
            if (snd::SoundSignal* sig = model->m_SoundSignal.Get<snd::SoundSignal>()) {
                sig->SetActor(m_SoundActor);
            }
        }
    }
    if (snd::evt::TriggerSet* trigger = m_SoundTrigger.Get<snd::evt::TriggerSet>()) {
        trigger->SetPos(pos.get_x(), pos.get_y(), pos.get_z());
    }
    math::Vec3 totalScale(vmulq_f32(modelScale._v, scale._v));
    if (snd::evt::ActionSet* action = m_SoundAction.Get<snd::evt::ActionSet>()) {
        action->SetPos(pos.get_x(), pos.get_y(), pos.get_z());
        if (actor != nullptr) {
            snd::Handle h;
            h.Set(actor);
            action->SetActor(h);
        }
    }
    math::Vec3 totalRot = fallRot + rot;
    if (m_Wind != nullptr) {
        totalRot._v = vaddq_f32(totalRot._v, m_Wind->m_Offset._v);
    }
    base::Srt& srt = model->getSrt();
    f32 scaleX = dirScale * totalScale.get_x();
    f32 scaleZ = (flipScale * dirScale) * (dirScale * totalScale.get_z());
    srt.m_Pos->set(pos);
    srt.m_Scale->set(math::Vec3(scaleX, totalScale.get_y(), scaleZ));
    srt.m_Rotate1->set(totalRot);
    srt.m_Rotate2->set(rot2);
    srt.m_RotateOffset->set(-rotCenter);
    if (srt.m_Rotate1->m_AxisOrder != rotOrder) {
        srt.m_Rotate1->m_AxisOrder = rotOrder;
        *srt.m_Rotate1->m_OwnerDirty = true;
    }
    if (srt.m_Rotate2->m_AxisOrder != rotOrder) {
        srt.m_Rotate2->m_AxisOrder = rotOrder;
        *srt.m_Rotate2->m_OwnerDirty = true;
    }
    if (m_ModelLoads.m_ModelKind == 1) {
        base::ModelUnit* unit = model->m_Objs[model->m_CurrentObj];
        const std::type_info* type = reinterpret_cast<const std::type_info*>(unit->m_TypeInfo);
        gfx::models::PeraChara* pera =
            *type == typeid(gfx::models::PeraChara)
                ? static_cast<gfx::models::PeraChara*>(unit->obj)
                : nullptr;
        bool flip = scaleX < 0.0f;
        if (pera->m_Flag != flip) {
            pera->m_FirstCalcFlags[0] = true;
            pera->m_Flag = flip;
        }
    }
    if (m_EmotionBalloon.m_Effect.isValid()) {
        math::Vec3 balloonOffset = m_TalkableIconOffset;
        math::Vec3 basePos = m_Position;
        f32 height = m_RenderHeight;
        f32 camAngle = m_ModelLoads.m_Model.get()->getCameraAngle();
        if (eft::Effect* effect = m_EmotionBalloon.m_Effect.isValid()
                                      ? m_EmotionBalloon.m_Effect.m_Effect
                                      : nullptr) {
            math::Mtx43 rotMtx;
            f32 rad = (360.0f - camAngle) * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
            rotMtx.SetRotate(math::Vec3(0.0f, rad, 0.0f));
            rotMtx._m.val[3] = m_EmotionBalloon.m_Effect.m_Effect->m_Emitters[0]->m_Translate->m_Vec;
            for (s32 i = 0; i < effect->m_EmitterCount; i++) {
                if (eft::Emitter* emitter = effect->getEmitter(i)) {
                    emitter->setWorldMatrix(rotMtx);
                }
            }
        }
        if (eft::Effect* effect = m_EmotionBalloon.m_Effect.isValid()
                                      ? m_EmotionBalloon.m_Effect.m_Effect
                                      : nullptr) {
            math::Vec3 balloonPos = balloonOffset + math::Vec3(basePos.get_x(), height + basePos.get_y(), basePos.get_z());
            for (s32 i = 0; i < effect->m_EmitterCount; i++) {
                if (eft::Emitter* emitter = effect->getEmitter(i)) {
                    emitter->m_Translate->set(balloonPos);
                }
            }
        }
        if (m_EmotionBalloon.m_Effect.isValid() && !m_EmotionBalloon.m_Deferred) {
            m_EmotionBalloon.m_Elapsed +=
                sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
            if (m_EmotionBalloon.m_Elapsed > m_EmotionBalloon.m_Frame) {
                if (m_EmotionBalloon.m_Effect.isValid()) {
                    eft::g_Manager->killEffect(m_EmotionBalloon.m_Effect.m_Effect);
                    m_EmotionBalloon.m_Effect.m_Effect = nullptr;
                }
            }
        }
    }
    if (m_Tail != nullptr) {
        m_Tail->update();
    }
}

// Sets the parameters to their defaults: the names (model, animations, sounds, effects) empty,
// the scales 1, the hit and access sizes 0 and the flags clear.
// 0x710040fb44
Param::Param()
    : m_FirstPos(),
      m_Position(),
      m_DispOffsetPos(),
      m_SubOffsetPos(),
      m_SetPos(),
      m_SetPosPrev(),
      m_MoveVec(),
      m_HitOffsetPos(),
      m_ModelScale(1.0f, 1.0f, 1.0f),
      m_Scale(1.0f, 1.0f, 1.0f),
      m_FallAngle(0.0f),
      pad_d4{},
      m_Rot(),
      m_2ndRot(),
      m_RotCenter(),
      m_FootNormalQuat(0.0f, 0.0f, 0.0f, 1.0f),
      m_AccessRangePlus(2.0f),
      m_HitHeight(2.0f),
      m_HitWidth(1.5f),
      m_HitDepth(1.5f),
      m_Weight(1.0f),
      m_ModelDir(0.0f),
      m_Dir(0.0f),
      m_FirstDir(0.0f),
      m_MoveSpeed(0.0f),
      m_RunSpeed(0.2f),
      m_AccelSpeed(0.0f),
      m_Velocity(math::Vec3::Zero()),
      m_RotOrder(0),
      m_RenderHeight(2.0f),
      m_RenderWidth(1.5f),
      m_RenderDepth(1.5f),
      m_ImageFlip(false),
      m_SetDirDisabled(false),
      m_SeparateHammerHit(false),
      m_HammerHitSize(),
      m_HammerHitOffsetPos(),
      m_AccessSize(),
      m_AccessOffsetPos(),
      m_AccessAngle(0.0f),
      m_AccessExpanded(false),
      m_AccessBaseSize(),
      m_TalkableIconOffset(0.0f, 0.5f, 0.0f),
      m_PosChangeFrame(0),
      m_PosChangeCount(0),
      m_PosChangeHistory(),
      m_HitShapeKind(-1),
      m_HitCorrect(0),
      m_DrawFlags(0),
      m_GroundFlags(0),
      pad_21c{},
      m_HitMapFlag(0),
      m_HitMapSideMaterial(0),
      m_HitMapSidePos(),
      m_HitMapSideNormal(),
      pad_250{},
      m_HitChr(),
      m_HitChrs(),
      m_StandMobj(),
      m_TalkNpc(),
      pad_2d0{},
      m_HitFootFlag(0),
      m_HitFootMaterials{0, 0},
      m_ModelName(),
      m_RiseHeight(0.0f),
      m_UseFootNormal(false),
      m_FootNormal(0.0f, 1.0f, 0.0f),
      m_CheckMapWaterSurface(false),
      m_SurfaceFound(false),
      m_OnSurface(false),
      m_SurfaceHeight(0.0f),
      m_SurfaceMaterial(0),
      m_SurfaceMove(),
      m_CheckMapAdhere(true),
      m_HitObjMode(4),
      m_HitObj(nullptr),
      m_GroundInfo(nullptr),
      pad_358{},
      m_FixAnime(false),
      m_Unk360(15.0f),
      m_SE(true),
      m_FootstepSE(true),
      m_FootstepSESub(true),
      m_FootstepSEVolume(1.0f),
      m_FootstepSELpf(0.0f),
      m_LandingSELabel{},
      m_LandingSE(true),
      m_JumpSELabel{},
      m_JumpSE(true),
      m_HammerSELabel{},
      m_HammerSE(true),
      m_HammerHitEffectLabel{},
      m_HammerHitEffectLabel2{},
      m_HammerEffect(true),
      m_HammerEffectScale(1.0f),
      m_Unk4b8(false),
      m_HammerEffectLabel{},
      m_Unk4fc(1.0f),
      m_Unk500(0.0f),
      m_Unk510(math::Vec3::Zero()),
      m_LandingEffectLabel{},
      m_Unk560(1.0f),
      m_FootstepEffect(true),
      m_Unk565(false),
      m_LandingEffect(true),
      m_JumpEffect(true),
      m_MainLoopEffect(false),
      m_InSE(true),
      m_OutSE(true),
      m_LoopSE(true),
      m_InSELabel(),
      m_OutSELabel(),
      m_LoopSELabel(),
      m_InEffect(true),
      m_OutEffect(true),
      m_LoopEffect(true),
      m_LoopEffectSub(true),
      m_InEffectLabel(),
      m_OutEffectLabel(),
      m_LoopEffectLabel(),
      m_LoopStopEffectLabel(),
      m_GroundHitIndex(-1),
      m_PaperEffectMode(0),
      m_CameraFadeNear(0.0f),
      pad_62c{},
      m_SystemFlag(0),
      m_DistanceHideLength(0.0f),
      m_LOD1Dist(0.0f),
      m_LOD2Dist(0.0f),
      m_HouseDoorRefCnt(0),
      m_HouseId(),
      m_HelpLabel(),
      m_DisableUseDistErase(false),
      m_DistEraseParent(""),
      m_CorrectOverlapPlayer(false),
      m_CorrectOverlapParty(true),
      m_Unk69c(0),
      m_SlitFrame(0) {}

// Builds a character for `owner` (its update and draw hooks) with the model data `data`: the
// parameters, the model loads, the model (made on the scene object when there is one), the hit
// shape object named "chr", the camera target, the tail and the sync bones. The idle timer starts
// at a random frame in [0, 60).
// 0x710040f238
Chr::Chr(Owner* owner, void* data)
    : m_Owner(owner),
      m_UpdateEnabled(false),
      m_EmotionBalloon(),
      m_MapMesh(),
      m_SyncBones(nullptr),
      m_ExistState(3),
      m_ModelLoads(static_cast<gfx::SceneObj*>(data)),
      m_BounceTime(0.0f),
      m_BounceScaleX(1.0f),
      m_BounceScaleY(1.0f),
      m_BounceFrame(0.0f),
      m_BounceSpeed(0.0f),
      m_Bouncing(false),
      m_BounceLoop(false),
      m_BounceEnabled(false),
      m_WasPeraEnd(false),
      m_StatusFlags(0),
      m_StyleFlags(0),
      m_AttributeFlags(0),
      m_HitResultFlags(0),
      m_HitCheckFlags(0),
      m_ReactionFlags(0),
      m_FollowFlags(1),
      m_Jump{false, false, {}, 0.0f, nullptr, 1.0f},
      m_DamageEventStarted(false),
      m_DamageEventCount(0),
      m_DamageEvent(),
      m_DamageHitChr(),
      m_GetPlayerAction(false),
      m_PlayerActionCounts{},
      m_PlayerActionLastDir(0.0f),
      m_PlayerActionHammerHeld(false),
      m_PlayerActionJumpHeld(false),
      m_PlayerActionDirHeld(false),
      m_CamTarget(nullptr),
      m_Tail(nullptr),
      m_HitShape(nullptr),
      m_HitObject(nullptr),
      m_FollowsHit(false),
      m_MoveByOwner(false),
      m_Access(nullptr),
      m_AccessDirType(1),
      m_ActionScripts(),
      m_Works(nullptr),
      m_WorkCount(0),
      m_SoundActor(),
      m_HidingSE(false),
      m_ForceDir(false),
      m_HitMapDisabled(false),
      m_StateReady(false),
      m_Visible(true),
      m_HouseOut(true),
      m_ForceShowEffect(false),
      m_DisableDistanceHide(false),
      m_DistanceHidden(false),
      m_DistErased(false),
      m_FollowHidden(false),
      m_Wind(),
      m_Pera(nullptr),
      m_Footprints(),
      m_UnkCAC(false),
      m_SoundTrigger(),
      m_SoundAction(),
      m_UseWorkCount(false),
      m_LockLook(false),
      m_LockLookPos(),
      m_LockLookTarget(),
      m_EffectMtx(),
      m_EffectLctName(),
      m_BlendFrame(0.0f),
      m_BlendDuration(0.0f),
      m_BlendCh(7),
      m_OverrideMaterialSet(false),
      m_Ride(nullptr),
      m_Ridden(false),
      m_FollowUpdated(false),
      m_RideFadeOut(false),
      m_Riders{},
      m_TalkAnim(),
      m_HitMoveReaction(0),
      m_BomBreath(false),
      m_BomBreathTimer(0.0f),
      m_BomBreathEffect() {
    memset(m_Name, 0, sizeof(m_Name));
    getBound().chr = this;
    getBound().gravity = 0.07f;
    getBound().damping = 0.07f;

    if (m_ModelLoads.m_Scene != nullptr) {
        base::Model* model = new base::Model(m_ModelLoads.m_Scene);
        m_ModelLoads.m_Scene->addUpdateObj(model);
        m_ModelLoads.m_Model.set(model);
    }

    if (m_HitShape == nullptr) {
        m_HitShape = reinterpret_cast<HitShape*>(g_Wld->m_ShapeObjManager->createObj());
    }
    m_FollowsHit = false;
    m_MoveByOwner = false;
    reinterpret_cast<collision::object::ObjRoot*>(m_HitShape)->m_User = this;
    m_HitShape->name = "chr";

    Target* target = new Target();
    target->m_Chr = this;
    m_CamTarget = target;

    Tail* tail = new Tail();
    tail->hasPosY = false;
    tail->hasFixPos = false;
    tail->posY = 0.0f;
    tail->fixPos = math::Vec3(0.0f, 0.0f, 0.0f);
    tail->enabled = true;
    m_Tail = tail;

    Footprints* footprints = new Footprints();
    footprints->m_Files[0] = nullptr;
    footprints->m_Files[1] = nullptr;
    memset(footprints->m_Prints, 0, sizeof(footprints->m_Prints));
    footprints->m_NextIsLeft = false;
    footprints->m_LastStepTicks = 0;
    footprints->m_Initialized = false;
    m_Footprints.reset(footprints);

    std::uniform_real_distribution<f32> dist(0.0f, 60.0f);
    m_BomBreathTimer = dist(math::g_RandomEngine);
}

// Tears the character down: stops its animation-script context, fades its effects out, releases
// its sound actor and triggers, takes its hit shape and collision meshes out of their managers,
// then destroys the members in reverse order and the parameters.
// 0x710040ffa0
Chr::~Chr() {
    if (m_HitObj != nullptr) {
        operator delete(m_HitObj);
        m_HitObj = nullptr;
    }
    if (m_GroundInfo != nullptr) {
        operator delete(m_GroundInfo);
        m_GroundInfo = nullptr;
    }
    Target* camTarget = m_CamTarget;
    m_CamTarget = nullptr;
    delete camTarget;
    if (m_HitShape != nullptr) {
        g_Wld->m_ShapeObjManager->removeObj(
            reinterpret_cast<collision::object::ObjRoot*>(m_HitShape));
    }
    if (m_Access != nullptr) {
        operator delete(m_Access);
        m_Access = nullptr;
    }
    if (m_MapMesh != nullptr &&
        std::shared_ptr<collision::hit::CheckCTree>(g_CollisionScene->m_Scene->m_Tree) != nullptr) {
        g_CollisionScene->m_Scene->removeMesh(m_MapMesh);
    }
    if (m_Works != nullptr) {
        for (s32 i = 0; i < m_WorkCount; ++i) {
            as::Variable* var = m_Works[i];
            auto* manager = as::g_Manager;
            var->~Variable();
            manager->m_VariableAlloc.m_List.free(var);
        }
        operator delete[](m_Works);
        m_Works = nullptr;
    }
    if (m_SoundActor.isValid()) {
        snd::g_Manager->ReleaseActor(m_SoundActor, false);
        m_SoundActor.Invalidate();
    }
    if (m_SoundTrigger.isValid()) {
        snd::g_Manager->m_TriggerManager->DestroyTriggerSet(m_SoundTrigger);
        m_SoundTrigger.Invalidate();
    }
    if (m_SoundAction.isValid()) {
        snd::g_Manager->m_ActionManager->DestroyActionSet(m_SoundAction);
        m_SoundAction.Invalidate();
    }
    m_Wind.reset();
    m_TalkAnim.reset();
#pragma clang loop unroll(full)
    for (s32 i = 31; i >= 0; --i) {
        Ride* rider = m_Riders[i];
        m_Riders[i] = nullptr;
        delete rider;
    }
    Ride* ride = m_Ride;
    m_Ride = nullptr;
    delete ride;
    m_Footprints.reset();
    if (m_Pera != nullptr) {
        operator delete(m_Pera);
        m_Pera = nullptr;
    }
    if (m_Tail != nullptr) {
        delete m_Tail;
        m_Tail = nullptr;
    }
    if (m_DamageEvent.get() != nullptr) {
        as::g_Manager->stopContext(m_DamageEvent, true);
    }
    getPrBase().~PrBase();
    if (m_SyncBones != nullptr) {
        delete m_SyncBones;
        m_SyncBones = nullptr;
    }
}

namespace {
struct GroundInfoEx {
    bool isResolved;
    bool moving;
    u8 pad_2[2];
    s32 part;
    u8 pad_8[0x10 - 0x8];
    math::Vec3 pos;
    math::Vec3 delta;
    bool hasMatrix;
    u8 pad_31[0x40 - 0x31];
    math::Mtx43 matrix;
    bool prevResolved;
    bool prevHasMatrix;
    bool wasHasMatrix;
    u8 pad_83[0x88 - 0x83];
    u64 unk88;
    u64 unk90;
    u32 unk98;
    u8 pad_9c[0xa0 - 0x9c];
};
}  // namespace

// Picks the reaction of the hit `info` with `kind` (slot; the name chr.h gave it): the hammer
// and the spin hammer, the access part (talk or check in front of Mario), the shell, the hammer
// shake, Bobbery's blasts, the breaths and the wind, the hip attack shake and impact, then the
// player's jumps and the party's touches by the character's flags. The reaction goes to
// info->reaction (HitInfo + 0x14).
// 0x710041910c
void Chr::checkHit(void* data, s32 kind) {
    collision::hit::HitInfo* info = static_cast<collision::hit::HitInfo*>(data);
    collision::hit::ShapeObj* self = info->m_Self;
    collision::hit::ShapeObj* other = info->m_Other;
    Chr* otherChr = (other != nullptr && other->m_Owner != nullptr)
                        ? static_cast<Chr*>(other->m_Owner->m_User)
                        : nullptr;
    fld::player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
    bool isNpc = DynamicCast<fld::npc::Npc>(this) != nullptr;
    fld::mobj::Mobj* mobj = DynamicCast<fld::mobj::Mobj>(this);
    bool otherIsPlayer = otherChr != nullptr && DynamicCast<fld::player::Player>(otherChr) != nullptr;
    bool otherIsNotParty = otherChr == nullptr || DynamicCast<fld::party::Party>(otherChr) == nullptr;

    bool canCheckPlayerJump = true;
    if (*reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(mario) + 0x1480) > 0.0f) {
        canCheckPlayerJump = false;
    } else if (mario->m_StateManager->m_Current != nullptr) {
        canCheckPlayerJump = mario->m_StateManager->m_Current->m_Id != 0x13;
    }

    if (otherChr == mario && fld::g_Manager->m_PlayerManager->m_Param->isAccessHit(mario, this)) {
        if (self != nullptr && fld::g_Manager->m_PlayerManager->m_Param->isActionBalloon(self->m_Name)) {
            info->m_Group = 13;
            return;
        }
    }

    bool accessFront = false;
    if (self->m_ShapeKind == 5) {
        self->MarkChanged();
        accessFront = (m_AccessDirType != 12);
    }

    auto checkAccess = [&]() -> bool {
        if (!fld::g_Manager->m_PlayerManager->m_Param->isAccessHit(mario, this)) {
            return false;
        }
        if (m_Access != nullptr) {
            u32 dirType = *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(m_Access) + 0x18);
            (void)dirType;
        }
        f32 faceAngle = mario->getFaceAngle();
        f32 camAngle = mario->m_ModelLoads.m_Model->getCameraAngle();
        f32 worldAngle = faceAngle + camAngle;
        f32 rad = nn::util::DegreeToRadian(worldAngle);
        f32 s = std::sin(rad);
        f32 c = std::cos(rad);
        math::Vec3 marioFront(c * 0.0f - s, 0.0f, s * 0.0f + c);
        math::Vec3 marioPos = mario->m_Position + marioFront;
        f32 angleTo = math::AngleABf(marioPos, m_Position);
        f32 diff = std::fabs(math::CompareAngle(worldAngle, angleTo));
        f32 limit = m_AccessAngle > 0.0f ? m_AccessAngle : mario->m_AccessAngle;
        return diff < limit;
    };

    if (IsEqual(self->m_Name, "hammer_kenri", 12)) {
        info->m_Group = 2;
        return;
    }

    if (other != nullptr && IsEqual(other->m_Name, ".", 1) &&
        (!accessFront || IsEqual(self->m_Name, "access", 6))) {
        if (checkAccess()) {
            info->m_Group = 12;
        }
        return;
    }

    if (IsEqual(self->m_Name, "hammer", 6)) {
        info->m_Group = 2;
        return;
    }

    if (other != nullptr) {
        const std::string& otherName = other->m_Name;
        if (IsEqual(otherName, "hammer", 6)) {
            info->m_Group = 15;
            return;
        }
        if (IsEqual(otherName, "hammer_shake", 12)) {
            if (m_ReactionFlags & 0x20000) {
                info->m_Group = 17;
            }
            return;
        }
        if (IsEqual(otherName, "koura_hit", 9)) {
            u32 selfGroup = self->m_Group;
            if ((m_ReactionFlags & 0x4000000) || selfGroup == 0x200) {
                info->m_Group = 26;
                if (otherIsPlayer) {
                    if (fld::party::Party* party = DynamicCast<fld::party::Party>(otherChr)) {
                        if (selfGroup != 0x200) {
                            party->m_KouraHitChr.set(this);
                        }
                    }
                }
            }
            return;
        }
        if (otherName == "hammer_kenri") {
            const wld::col::hammerHitResult* res = info->GetResult<wld::col::hammerHitResult>();
            if (res != nullptr && res->isDamage && !res->isShake) {
                if (m_ReactionFlags & 0x40000) {
                    info->m_Group = 18;
                    return;
                }
            }
            info->m_Group = 15;
            return;
        }
        if (otherName == "hammer_damage") {
            info->m_Group = 15;
            return;
        }
        if (otherName == "hammer_impact") {
            if (m_ReactionFlags & 0x10000) {
                info->m_Group = 16;
            }
            return;
        }
        if (IsEqual(otherName, "wind_hit", 8)) {
            if ((m_ReactionFlags & 0x10000000) || self->m_Group == 0x200) {
                info->m_Group = 28;
            }
            return;
        }
        if (IsEqual(otherName, "blast_hit", 9)) {
            if ((m_ReactionFlags & 0x20000000) || self->m_Group == 0x200) {
                info->m_Group = 29;
            }
            return;
        }
        if (IsEqual(otherName, "breath_hit", 10) || IsEqual(otherName, "breath_hit_nemoto", 17)) {
            if ((m_ReactionFlags & 0x2000000) || self->m_Group == 0x200) {
                info->m_Group = 25;
            }
            return;
        }
        if (IsEqual(otherName, "hipattack_shake", 15)) {
            if (m_ReactionFlags & 0x800000) {
                info->m_Group = 23;
            }
            return;
        }
        if (IsEqual(otherName, "hipattack_impact", 16)) {
            if (m_ReactionFlags & 0x400000) {
                info->m_Group = 22;
            }
            return;
        }
    }

    if (self->m_Group == 0x200) {
        if (isVisible() && isHouseOut() && otherChr == mario &&
            fld::g_Manager->m_PlayerManager->m_Param->isActionBalloon(self->m_Name)) {
            info->m_Group = 13;
        }
    } else {
        if ((m_ReactionFlags & 0x200000) && self->m_Group != 8 && self->m_Group != 0x800 && otherChr == mario) {
            if (mario->m_Koopa2D) {
                auto* st = mario->m_StateManager->m_Current;
                if (st != nullptr && st->m_Id == 0x10) {
                    s32 mode = *reinterpret_cast<const s32*>(
                        reinterpret_cast<const u8*>(mario->getStateManager()->m_Player) + 0x58);
                    s64 val = *reinterpret_cast<const s64*>(
                        reinterpret_cast<const u8*>(mario->getStateManager()->m_Player) + 0x50);
                    if (mode == 1 || mode == 2 || (mode == 3 && val <= 50)) {
                        info->m_Group = 21;
                        goto post_reaction;
                    }
                }
            } else {
                auto* st = mario->m_StateManager->m_Current;
                if (st != nullptr && st->m_Id == 0x10 && (mario->m_StatusFlags & STATUS_FALL)) {
                    info->m_Group = 21;
                    goto post_reaction;
                }
            }
        }
        if ((m_ReactionFlags & 0x400) && otherChr != nullptr && (otherChr->m_StatusFlags & STATUS_FALL)) {
            if (!isNpc || !otherIsNotParty) {
                bool noNpc = !isNpc || otherIsNotParty || !canCheckPlayerJump;
                if (!noNpc) {
                    goto check_mesh_up;
                }
                if (!isNpc) {
                    if (mobj != nullptr && !otherIsNotParty) {
                        goto check_mesh_up;
                    }
                    if (!(*reinterpret_cast<const u8*>(reinterpret_cast<const u8*>(mario->m_Flags.get()) + 1) & 8)) {
                        info->m_Group = 10;
                        goto post_reaction;
                    }
                    info->m_Group = 2;
                    goto post_reaction;
                } else {
                    info->m_Group = (otherChr->m_Position.get_y() > m_Position.get_y()) ? 10 : 2;
                    if ((*reinterpret_cast<const u8*>(reinterpret_cast<const u8*>(mario->m_Flags.get()) + 2) & 1) ||
                        mario->isPlaneModeAll()) {
                        goto post_reaction;
                    }
                }
            }
        }
    check_mesh_up:
        if ((m_ReactionFlags & 0x800) && otherChr != nullptr && (otherChr->m_StatusFlags & STATUS_JUMP)) {
            const collision::result::ResultMeshHit* mesh = info->GetResult<collision::result::ResultMeshHit>();
            f32 ny = mesh != nullptr ? mesh->normal.get_y() : 0.0f;
            if (ny < 0.0f) {
                info->m_Group = 11;
                goto post_reaction;
            }
        }
        if (info->m_Group == static_cast<u32>(-1)) {
            info->m_Group = 2;
        }
    }

post_reaction:
    if (kind != 0) {
        fld::npc::Npc* npc = DynamicCast<fld::npc::Npc>(this);
        if (npc != nullptr && (!npc->m_IsEnemy || *reinterpret_cast<const bool*>(
                                                reinterpret_cast<const u8*>(&fld::player::g_ActionParam) + 0x10f))) {
            info->m_Group = static_cast<u32>(-1);
        }
    } else if (*reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(mario->m_Flags.get()) + 0x228)) {
        fld::npc::Npc* selfNpc = DynamicCast<fld::npc::Npc>(this);
        if (selfNpc != nullptr && otherChr == mario && selfNpc->m_IsEnemy &&
            mario->m_Position.get_y() > selfNpc->m_Position.get_y()) {
            info->m_Group = static_cast<u32>(-1);
        }
        if (otherChr != nullptr) {
            fld::npc::Npc* otherNpc = DynamicCast<fld::npc::Npc>(otherChr);
            if (otherNpc != nullptr && mario == this && otherNpc->m_IsEnemy &&
                mario->m_Position.get_y() > otherNpc->m_Position.get_y()) {
                info->m_Group = static_cast<u32>(-1);
            }
        }
    }
}

// Moves the character for the frame (slot; the name chr.h gave it): turns it (applyDir), moves the
// ride and the attached models, places the hit shape (and the bounding boxes of its collision
// shape data, CBShapeData's AABBs and OBBs) and runs the sync bones.
// 0x7100411cd8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::updateMove() {
    if (m_HitMapDisabled) {
        if (m_SyncBones != nullptr && collision::dbg::g_DebugFlag.pad_1e1[0] != 0) {
            std::vector<SyncBones::Bone*>& bones = m_SyncBones->m_Bones;
            for (size_t i = 0; i < bones.size(); i++) {
                if (bones[i]->m_Body != nullptr) {
                    bones[i]->m_Body->m_Flags |= 2;
                }
            }
        }
        return;
    }

    GroundInfoEx* ground = reinterpret_cast<GroundInfoEx*>(m_GroundInfo);
    if (ground != nullptr) {
        bool prevResolved = ground->prevResolved;
        ground->delta = math::Vec3(0.0f, 0.0f, 0.0f);
        if (ground->isResolved) {
            CCollisionSceneWiiU* scene;
            {
                std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
                scene = tree->m_MeshData->m_Scene.get();
            }
            u32 part = static_cast<u32>(ground->part);
            CMeshWiiU* mesh = (part < scene->m_Model.m_MeshCount)
                                  ? &scene->m_Model.m_Meshes[part]
                                  : scene->m_Model.m_ExtraMeshes[part - scene->m_Model.m_MeshCount];
            math::Vec3 origin = mesh->m_Origin;
            bool originChanged = (ground->pos.get_x() != origin.get_x() || ground->pos.get_y() != origin.get_y() ||
                                  ground->pos.get_z() != origin.get_z());
            auto vecNeq = [](const math::Vec3& a, const math::Vec3& b) {
                return a.get_x() != b.get_x() || a.get_y() != b.get_y() || a.get_z() != b.get_z();
            };
            bool mtxChanged = (vecNeq(ground->matrix.get_axis_x(), mesh->m_InvMatrix.get_axis_x()) ||
                               vecNeq(ground->matrix.get_axis_y(), mesh->m_InvMatrix.get_axis_y()) ||
                               vecNeq(ground->matrix.get_axis_z(), mesh->m_InvMatrix.get_axis_z()) ||
                               vecNeq(ground->matrix.get_axis_w(), mesh->m_InvMatrix.get_axis_w()));
            if ((ground->hasMatrix || mesh->m_IsTransformed) && (originChanged || mtxChanged)) {
                math::Mtx43 relMtx = mesh->m_InvMatrix;
                if (ground->hasMatrix) {
                    math::Mtx43 prev = ground->matrix;
                    prev.Transpose();
                    relMtx = mesh->m_IsTransformed ? prev * mesh->m_InvMatrix : prev;
                }
                if (!prevResolved) {
                    math::Vec3 local = m_Position - ground->pos;
                    math::Vec3 newPos = origin + relMtx.Transform(local);
                    ground->delta = newPos - m_Position;
                    m_Position = newPos;
                }
                if (mesh->m_IsTransformed) {
                    ground->hasMatrix = true;
                    ground->matrix = mesh->m_InvMatrix;
                } else {
                    ground->hasMatrix = false;
                }
            } else if (!prevResolved && originChanged) {
                math::Vec3 delta = origin - ground->pos;
                ground->delta = delta;
                m_Position += delta;
            }
            if (originChanged) {
                ground->pos = origin;
            }
        } else {
            ground->part = -1;
        }
        ground->moving = ground->isResolved;
        ground->wasHasMatrix = ground->prevHasMatrix;
        ground->isResolved = false;
        ground->prevHasMatrix = false;
        ground->unk98 = 0;
        ground->unk90 = ground->unk88;
        ground->unk88 = 0;
    }

    if (m_HitObject != nullptr) {
        using UpdateFn = void (*)(HitObject*, HitShape*, Chr*);
        (*reinterpret_cast<UpdateFn* const*>(m_HitObject))[6](m_HitObject, m_HitShape, this);
        refreshHitShape();
    }
    if (m_HitShape->enabled && m_HitShape->active) {
        updateHitShapeMtx();
    }

    m_HitResultFlags &= ~0x18001du;
    m_GroundFlags = m_DrawFlags;
    m_DrawFlags = 0;
    *reinterpret_cast<u32*>(reinterpret_cast<u8*>(this) + 0x21c) = 0;
    m_HitChr.set(nullptr);
    m_HitChrs.clear();

    collision::object::ObjRoot* hitRoot = reinterpret_cast<collision::object::ObjRoot*>(m_HitShape);
    collision::hit::ShapeObj* meshShape = hitRoot->FindShape("mesh");
    bool hidden = false;
    if (meshShape->m_Active && meshShape->m_ShapeKind == 0) {
        meshShape->MarkChanged();
        collision::SMesh& smesh = meshShape->GetShape<collision::SMesh>();
        smesh.m_Offset = -m_Position;
        bool active = meshShape->m_Owner != nullptr && meshShape->m_Owner->m_Enabled && meshShape->m_Owner->m_Active &&
                      meshShape->m_Enabled && meshShape->m_Active;
        hidden = !active;
    }

    m_ForceDir = false;
    const bool debugHide = collision::dbg::g_DebugFlag.pad_1e1[1] != 0;
    if (m_Ridden) {
        cam::Manager* camera = m_ModelLoads.m_Model->m_CamManager;
        applyDir(camera != nullptr && camera->m_ForceUpdatePera, false);
        m_ForceDir = true;
        updateRide();
    }

    // The model's rotation with the character's position.
    math::Mtx43 mtx(m_ModelLoads.m_Model.get()->getSrt().m_WorldMatrix._m);
    mtx.SetTranslate(m_Position);

    if (m_SyncBones != nullptr) {
        hidden = hidden || debugHide;
        if (!hidden && m_Ride != nullptr && m_Ride->chr.get() != nullptr) {
            updateAttached();
        }
        m_SyncBones->updateVisible(reinterpret_cast<const u8*>(this) + 0x97c, hidden);
        m_SyncBones->update(&mtx, (m_AttributeFlags >> 29) & 1, false);

        collision::hit::ShapeObj* meshShape2 = hitRoot->FindShape("mesh");
        if (meshShape2->m_Active && meshShape2->m_ShapeKind == 0) {
            meshShape2->MarkChanged();
            if (!hidden && collision::dbg::g_DebugFlag.m_1bc) {
                math::Vec3 center(0.0f, 0.0f, 0.0f);
                f32 radius = 0.0f;
                {
                    std::shared_ptr<collision::mesh::MeshData> mapMesh = m_MapMesh;
                    if (mapMesh != nullptr) {
                        CCollisionSceneWiiU* scene = mapMesh->m_Scene.get();
                        radius = (scene->m_Mesh.m_Max - scene->m_Mesh.m_Min).Length() * 0.5f;
                        center = scene->m_Mesh.m_WorldCenter + scene->m_Mesh.m_Origin;
                        for (u32 i = 0; i < scene->m_Model.m_MeshCount; i++) {
                            const CMeshWiiU& sub = scene->m_Model.m_Meshes[i];
                            f32 subRadius = (sub.m_Max - sub.m_Min).Length() * 0.5f;
                            math::Vec3 subCenter = sub.m_WorldCenter + sub.m_Origin;
                            if (radius == 0.0f) {
                                radius = subRadius;
                                center = subCenter;
                            } else if (subRadius != 0.0f) {
                                math::Vec3 diff = subCenter - center;
                                f32 dist = diff.Length();
                                if (dist + subRadius > radius) {
                                    if (dist + radius <= subRadius) {
                                        radius = subRadius;
                                        center = subCenter;
                                    } else {
                                        f32 newRadius = (radius + dist + subRadius) * 0.5f;
                                        center += diff * ((newRadius - radius) / dist);
                                        radius = newRadius;
                                    }
                                }
                            }
                        }
                    }
                }
                collision::SMesh& smesh2 = meshShape2->GetShape<collision::SMesh>();
                smesh2.m_Radius = radius;
                math::Mtx43 inverse = mtx;
                inverse.Inverse();
                math::Vec3 localCenter = inverse.Transform(center);
                smesh2.m_Center.set_x(localCenter.get_x());
                smesh2.m_Center.set_y(localCenter.get_y());
                smesh2.m_Center.set_z(localCenter.get_z());

                if (reinterpret_cast<const u8*>(&collision::dbg::g_DebugFlag)[0x1b7] != 0) {
                    std::minstd_rand rng(std::abs(static_cast<s32>(reinterpret_cast<uintptr_t>(this))));
                    std::uniform_real_distribution<f32> dist(0.0f, 1.0f);
                    f32 r = dist(rng);
                    f32 g = dist(rng);
                    f32 b = dist(rng);
                    dbg::g_DrawManager->m_Style->m_Color = math::Vec4(r, g, b, 1.0f);
                    dbg::g_DrawManager->m_Style->m_Segments = 1;
                    {
                        // A debug draw of the map mesh that compiles to nothing; only its copy is left.
                        std::shared_ptr<collision::mesh::MeshData> drawn = m_MapMesh;
                    }
                    dbg::g_DrawManager->m_Style->m_Segments = 3;
                }
            }
        }
    }

    {
        std::shared_ptr<collision::mesh::MeshData> mapMesh = m_MapMesh;
        if (mapMesh != nullptr) {
            CBShapeData& shapes = mapMesh->m_Scene->m_ShapeData;
            u32 shapeCount = shapes.m_Aabbs.m_Count + shapes.m_Obbs.m_Count + shapes.m_Hulls.m_Count;
            if (!(reinterpret_cast<Chr*>(fld::g_Manager->m_GmapManager->getGmap()) == this || shapeCount == 0)) {
                const nn::util::MatrixRowMajor4x3fType& world = m_ModelLoads.m_Model->getSrt().m_WorldMatrix;
                math::Vec3 axisX(world._m.val[0]);
                math::Vec3 axisY(world._m.val[1]);
                math::Vec3 axisZ(world._m.val[2]);
                for (u32 i = 0; i < shapes.CountAabbs(); i++) {
                    CBShapeData::Shape shape = static_cast<const CBShapeData::Shape&>(shapes.GetAabb(i));
                    if (*shape.m_Mark == 0xff) {
                        CBShapeData::Aabb* aabb = shape.m_Aabb;
                        // FAKE: m_Center is a Float3 in c_b_shape_data.h (wide); main stores the whole vector.
                        *reinterpret_cast<math::Vec3*>(&aabb->m_Center) = mtx.Transform(math::Vec3(*reinterpret_cast<const nn::util::Vector3f*>(&aabb->m_Extent)));
                    }
                }
                for (u32 i = 0; i < shapes.CountObbs(); i++) {
                    CBShapeData::Shape shape = static_cast<const CBShapeData::Shape&>(shapes.GetObb(i));
                    if (*shape.m_Mark == 0xff) {
                        CBShapeData::Obb* obb = shape.m_Obb;
                        obb->m_Translate = math::Vec3(0.0f, 0.0f, 0.0f);
                        math::Vec3 c = mtx.Transform(math::Vec3(*reinterpret_cast<const nn::util::Vector3f*>(&obb->m_Extent)));
                        obb->m_Axes[0] = axisX;
                        obb->m_Axes[1] = axisY;
                        obb->m_Axes[2] = axisZ;
                        obb->m_Center = c;
                    }
                }
            }
        }

    }

    m_HitFootMaterials[1] = 0;
    m_ModelName.assign("");
}

// The fade is passed by value so its slot keeps the caller helper's lifetime instead of merging across Stop/Move.
static inline void StopVoice(snd::Voice* voice, snd::Fade fade) {
    voice->Stop(fade, false);
}

static inline void StopLoopEffects(Chr* chr) {
    if (chr->m_LoopSEHandle.isValid()) {
        chr->m_LoopSEHandle.Get<snd::Voice>()->Stop(snd::Fade(0.0f), false);
        chr->m_LoopSEHandle.clear();
    }
    if (chr->m_LoopEffectHandle.isValid()) {
        eft::g_Manager->fadeEffect(chr->m_LoopEffectHandle.m_Effect);
    }
    if (chr->m_LoopStopEffectHandle.isValid()) {
        eft::g_Manager->fadeEffect(chr->m_LoopStopEffectHandle.m_Effect);
    }
}

static inline void SetSurfaceEffectY(Chr* chr, eft::Effect* effect) {
    f32 y = chr->m_SurfaceHeight - chr->m_DispOffsetPos.get_y();
    math::Vec3 pos(0.0f, y, 0.0f);
    for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
        eft::Emitter* emitter = effect->getEmitter(i);
        if (emitter != nullptr) {
            emitter->m_Translate->set(pos);
        }
    }
}

// FAKE: explicit ChrType::isKindOf check without null guard instead of DynamicCast (docs/FAKES.md).
static inline fld::player::Player* CastPlayer(Chr* chr) {
    const ChrType* type = static_cast<const ChrType*>(chr->getDefaultParam());
    if (!type->isKindOf(fld::player::Player::GetStaticType())) {
        return nullptr;
    }
    return static_cast<fld::player::Player*>(chr);
}

// FAKE: always_inline (docs/FAKES.md).
static __attribute__((always_inline)) inline void UpdatePaperLoopEffect(Chr* chr, eft::Handle& handle, bool isStop) {
    if (!handle.isValid()) {
        return;
    }
    if (CastPlayer(chr) != nullptr) {
        if (chr->m_Pera->m_Type == PERA_ROLL && chr->m_GroundHitIndex == SURFACE_WATER) {
            if (chr->m_SurfaceHeight > 1.2f) {
                if (handle.isValid()) {
                    eft::g_Manager->fadeEffect(handle.m_Effect);
                }
            } else {
                f32 scale = (chr->m_SurfaceHeight - 1.0f) / (1.0f - 1.2f) + 1.0f;
                if (scale > 1.0f) {
                    scale = 1.0f;
                }
                handle.m_Effect->setScale(scale, scale, scale);
            }
        }
        if (chr->m_Pera->m_Type == PERA_ROLL) {
            gfx::lct::Locator* loc = fld::player::FindLocator(chr, "Export");
            f32 rotateY = loc->m_Rotate->m_Vec[1] + 90.0f;
            handle.m_Effect->setRotateY(rotateY);
        }
    }
    if (isStop) {
        if (chr->isBeginSlitMode() || chr->isEndSlitMode()) {
            f32 scaleX = chr->isModeDirLeft() ? 1.0f : -1.0f;
            handle.m_Effect->setScaleX(scaleX);
        }
    } else {
        if (chr->isSlitMode()) {
            f32 rotateY = chr->isModeDirLeft() ? 0.0f : 180.0f;
            handle.m_Effect->setRotateY(rotateY);
        }
    }
}

// The move and stop states are written out here, not in helpers: their Fade temporaries are this
// function's own (after the changed-stop one), which is main's stack slot order.
static inline void UpdateLoopGroundAndMove(Chr* chr, u32 material, s32 mode, s32 prevMode, const char* modeName) {
    u32 modeGroup = mode & 6;
    bool changed = false;
    if (chr->m_GroundHitIndex != static_cast<s32>(material)) {
        if (chr->m_GroundHitIndex != -1) {
            chr->playOutSE();
            chr->m_GroundHitIndex = material;
            chr->playInSE();
        } else {
            chr->m_GroundHitIndex = material;
        }
        changed = true;
    } else if (prevMode != mode) {
        changed = true;
    }
    if (changed) {
        chr->m_StyleFlags &= ~0x20u;
        if (chr->m_LoopSEHandle.isValid()) {
            StopVoice(chr->m_LoopSEHandle.Get<snd::Voice>(), snd::Fade(0.0f));
            chr->m_LoopSEHandle.clear();
        }
        if (chr->m_LoopEffectHandle.isValid()) {
            eft::g_Manager->fadeEffect(chr->m_LoopEffectHandle.m_Effect);
        }
        if (chr->m_LoopStopEffectHandle.isValid()) {
            eft::g_Manager->fadeEffect(chr->m_LoopStopEffectHandle.m_Effect);
        }
    }

    if (chr->m_MoveVec.LengthSquared() > FLT_EPSILON && modeGroup != 2) {
        chr->m_StyleFlags |= 0x20u;
        if (chr->m_WasWalkSpeed != chr->isWalkSpeed()) {
            chr->m_WasWalkSpeed = chr->isWalkSpeed();
            if (chr->m_LoopSEHandle.isValid()) {
                StopVoice(chr->m_LoopSEHandle.Get<snd::Voice>(), snd::Fade(0.0f));
                chr->m_LoopSEHandle.clear();
            }
            if (chr->m_LoopEffectHandle.isValid()) {
                eft::g_Manager->fadeEffect(chr->m_LoopEffectHandle.m_Effect);
            }
        }
        if (!chr->m_LoopEffectAttr.empty()) {
            const char* attr = fld::g_Manager->m_ColManager->findAttribute(math::Vec3(chr->m_Position));
            if (attr == nullptr || chr->m_LoopEffectAttr != attr) {
                chr->m_LoopEffectAttr = "";
                if (chr->m_LoopEffectHandle.isValid()) {
                    eft::g_Manager->fadeEffect(chr->m_LoopEffectHandle.m_Effect);
                }
            }
        }
        if (chr->m_LoopSE && !chr->m_LoopSEHandle.isValid()) {
            chr->m_LoopSEHandle =
                chr->playMaterialSE(chr->m_LoopSELabel.c_str(), nullptr, chr->m_GroundHitIndex, false, 1.0f, 0.0f);
        }
        if (chr->m_LoopStopEffectHandle.isValid()) {
            eft::g_Manager->fadeEffect(chr->m_LoopStopEffectHandle.m_Effect);
        }
        if (chr->m_LoopEffect) {
            if (!chr->m_LoopEffectHandle.isValid() && (chr->m_SurfaceFound || chr->m_OnSurface)) {
                if (!(CastPlayer(chr) != nullptr && chr->m_Pera->m_Type == PERA_ROLL &&
                      chr->m_GroundHitIndex == SURFACE_WATER && chr->m_SurfaceHeight > 1.2f)) {
                    const char* attr = fld::g_Manager->m_ColManager->findAttribute(math::Vec3(chr->m_Position));
                    chr->m_LoopEffectHandle = chr->playMaterialEffect(
                        chr->m_LoopEffectLabel.c_str(), nullptr, chr->m_GroundHitIndex, nullptr, attr, modeName, false);
                    chr->m_LoopEffectAttr = attr != nullptr ? attr : "";
                    if (attr != nullptr) {
                        chr->m_WasFlowAttr = (std::strcmp(attr, "Flow") == 0);
                    } else {
                        chr->m_WasFlowAttr = false;
                    }
                }
            }
            UpdatePaperLoopEffect(chr, chr->m_LoopEffectHandle, false);
        }
        if (chr->m_LoopEffectHandle.isValid() && (chr->m_SurfaceFound || chr->m_OnSurface)) {
            SetSurfaceEffectY(chr, chr->m_LoopEffectHandle.m_Effect);
            if (chr->m_WasFlowAttr) {
                eft::Effect* effect = chr->m_LoopEffectHandle.m_Effect;
                f32 dir;
                // FAKE: nomerge (docs/FAKES.md): keeps the two CalcDir calls out of the common tail.
                [[clang::nomerge]] dir = math::CalcDir(chr->m_SurfaceMove);
                effect->setRotateY(360.0f - dir);
            }
        }
    } else {
        chr->m_StyleFlags &= ~0x20u;
        if (chr->m_LoopSEHandle.isValid()) {
            StopVoice(chr->m_LoopSEHandle.Get<snd::Voice>(), snd::Fade(0.0f));
        }
        if (chr->m_LoopEffectHandle.isValid()) {
            eft::g_Manager->fadeEffect(chr->m_LoopEffectHandle.m_Effect);
        }
        if (chr->m_LoopEffectSub) {
            if (!chr->m_LoopStopEffectHandle.isValid()) {
                if (!(CastPlayer(chr) != nullptr && chr->m_Pera->m_Type == PERA_ROLL &&
                      chr->m_GroundHitIndex == SURFACE_WATER && chr->m_SurfaceHeight > 1.2f)) {
                    const char* attr = fld::g_Manager->m_ColManager->findAttribute(math::Vec3(chr->m_Position));
                    chr->m_LoopStopEffectHandle = chr->playMaterialEffect(
                        chr->m_LoopStopEffectLabel.c_str(), nullptr, chr->m_GroundHitIndex, nullptr, attr, modeName, false);
                    if (attr != nullptr) {
                        chr->m_WasFlowAttr = (std::strcmp(attr, "Flow") == 0);
                    } else {
                        chr->m_WasFlowAttr = false;
                    }
                }
            }
            UpdatePaperLoopEffect(chr, chr->m_LoopStopEffectHandle, true);
        }
        if (chr->m_LoopStopEffectHandle.isValid() && (chr->m_SurfaceFound || chr->m_OnSurface)) {
            SetSurfaceEffectY(chr, chr->m_LoopStopEffectHandle.m_Effect);
            if (chr->m_WasFlowAttr) {
                eft::Effect* effect = chr->m_LoopStopEffectHandle.m_Effect;
                f32 dir;
                // FAKE: nomerge (docs/FAKES.md): keeps the two CalcDir calls out of the common tail.
                [[clang::nomerge]] dir = math::CalcDir(chr->m_SurfaceMove);
                effect->setRotateY(180.0f - dir);
            }
        }
    }
}

// FAKE: non-static/non-inline so --lto-O2 inlines math::CalcDir(f32, f32) into UpdateLoopEffects before inlining into Chr::updateHit (docs/FAKES.md).
void UpdateLoopEffects(Chr* chr) {
    if (chr->m_MainLoopEffect) {
        if (chr->m_Visible) {
            if ((sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) != 0) {
                if (chr->m_LoopEffectHandle.isValid() && (chr->m_SurfaceFound || chr->m_OnSurface)) {
                    eft::Effect* effect = chr->m_LoopEffectHandle.m_Effect;
                    SetSurfaceEffectY(chr, effect);
                    if (chr->m_WasFlowAttr) {
                        eft::Effect* flowEffect = chr->m_LoopEffectHandle.m_Effect;
                        f32 y = 360.0f - math::CalcDir(chr->m_SurfaceMove.get_x(), chr->m_SurfaceMove.get_z());
                        for (u32 i = 0; i < static_cast<u32>(flowEffect->m_EmitterCount); i++) {
                            eft::Emitter* emitter = flowEffect->getEmitter(i);
                            if (emitter != nullptr) {
                                eft::SetOrderY(emitter->m_Rotate, y);
                            }
                        }
                    }
                }
                if (chr->m_LoopStopEffectHandle.isValid() && (chr->m_SurfaceFound || chr->m_OnSurface)) {
                    eft::Effect* effect = chr->m_LoopStopEffectHandle.m_Effect;
                    SetSurfaceEffectY(chr, effect);
                    if (chr->m_WasFlowAttr) {
                        eft::Effect* flowEffect = chr->m_LoopStopEffectHandle.m_Effect;
                        f32 y = 180.0f - math::CalcDir(chr->m_SurfaceMove.get_x(), chr->m_SurfaceMove.get_z());
                        for (u32 i = 0; i < static_cast<u32>(flowEffect->m_EmitterCount); i++) {
                            eft::Emitter* emitter = flowEffect->getEmitter(i);
                            if (emitter != nullptr) {
                                eft::SetOrderY(emitter->m_Rotate, y);
                            }
                        }
                    }
                }
            } else {
                chr->updateDisp();
                s32 mode = 0;
                const char* modeName = nullptr;
                if (chr->isSlitMode()) {
                    modeName = "Paper";
                    mode = 1;
                }
                if (chr->isBeginSlitMode()) {
                    modeName = "Rotate";
                    mode = 2;
                }
                if (chr->isEndSlitMode()) {
                    modeName = "Invert";
                    mode = 3;
                }
                if (chr->isRollMode()) {
                    modeName = "Roll";
                    mode = 4;
                }
                s32 prevMode = chr->m_PaperEffectMode;
                if (prevMode != mode) {
                    chr->m_PaperEffectMode = mode;
                }

                u32 material = chr->getFootMaterial();
                if (fld::player::Player* player = CastPlayer(chr)) {
                    if (player->m_Koopa2D) {
                        fld::player::PlayerStyle* style = player->m_Style.get();
                        f32 offset = style->m_HitOffsetY;
                        math::Vec3 size = style->m_HitSize;
                        math::Vec3 pos = chr->m_Position;
                        if ((chr->m_StatusFlags & STATUS_GROUND) != 0) {
                            pos.set_y(pos.get_y() + 1.5f);
                        } else {
                            f32 height = (offset + size.get_y() * 2.0f) * 0.5f;
                            pos.set_y(pos.get_y() + height);
                        }
                        if (!fld::col::FindHitShape("BB_Water", pos, 0.0f).empty()) {
                            material = SURFACE_WATER;
                        }
                    }
                }

                UpdateLoopGroundAndMove(chr, material, mode, prevMode, modeName);
            }
        } else {
            if (chr->m_LoopSEHandle.isValid()) {
                chr->m_LoopSEHandle.Get<snd::Voice>()->Stop(snd::Fade(0.0f), false);
            }
            if (chr->m_LoopEffectHandle.isValid()) {
                eft::g_Manager->fadeEffect(chr->m_LoopEffectHandle.m_Effect);
            }
            if (chr->m_LoopStopEffectHandle.isValid()) {
                eft::g_Manager->fadeEffect(chr->m_LoopStopEffectHandle.m_Effect);
            }
        }
    } else {
        StopLoopEffects(chr);
    }
}

// Runs the character's collision for the frame (slot; the name chr.h gave it): the segment checks
// against the map (CollisionWorld::checkSegment, checkSegmentScene) for the ground and walls, the
// map attributes under it, the access shape, the material sound and effect of the ground, and
// the paper effects (Flow, Export, Rotate, Roll, Paper, Invert) that fade when left.
// 0x7100412df8
void Chr::updateHit() {
    if (!m_HitMapDisabled) {
        if (m_CheckGroundShadow && (fld::g_Manager == nullptr || fld::g_Manager->m_MapLoaded)) {
            m_CheckGroundShadow = false;
            CollisionResult result;
            CollisionSegment seg;
            seg.m_Start = math::Vec3(m_Position) + math::Vec3Static::UnitY() * 0.5f;
            seg.m_End = math::Vec3(m_Position) + math::Vec3Static::UnitY() * -1.5f;
            bool castShadow = g_CollisionScene->checkSegment(&result, seg, nullptr, 0x025096c000010b01ULL) &&
                              result.m_Distance < 1.5f;
            base::Model* model = m_ModelLoads.m_Model.get();
            if (castShadow) {
                if (model != nullptr && !model->m_Objs.empty()) {
                    if (gfx::models::DefaultObj* obj = model->m_Objs[model->m_CurrentObj]->obj) {
                        if (obj->m_StencilShadows.size() > 0) {
                            obj->m_CastShadow = true;
                            obj->m_CastStencilShadow = false;
                        }
                    }
                }
            } else {
                if (model != nullptr && !model->m_Objs.empty()) {
                    if (gfx::models::DefaultObj* obj = model->m_Objs[model->m_CurrentObj]->obj) {
                        if (obj->m_StencilShadows.size() > 0) {
                            obj->m_CastShadow = false;
                            obj->m_CastStencilShadow = true;
                        }
                    }
                }
            }
        }

        if (m_OverrideMaterialSet) {
            m_OverrideMaterialSet = false;
            if (m_MapMesh != nullptr) {
                CollisionResult result;
                CollisionSegment seg;
                seg.m_Start = m_Position + math::Vec3(0.0f, 0.01f, 0.0f);
                seg.m_End = m_Position + math::Vec3(0.0f, -10.0f, 0.0f);
                {
                    std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
                    std::unique_ptr<FaceHitList, FaceHitListDeleter> filter;
                    reinterpret_cast<CollisionWorld*>(tree.get())->checkSegmentScene(
                        seg, &result, reinterpret_cast<const u64*>(&filter), nullptr,
                        0x1000000000000000ULL, 0);
                }
                CCollisionSceneWiiU* scene = m_MapMesh->m_Scene.get();
                u8 mat = static_cast<u8>(result.m_Hit.m_Word28);
                for (u32 i = 0; i < scene->m_Model.m_MeshCount; i++) {
                    CMeshWiiU& mesh = scene->m_Model.m_Meshes[i];
                    if ((mesh.m_Flags & 0xff) == 0x47) {
                        mesh.m_Flags = (mesh.m_Flags & ~0xffu) | mat;
                    }
                }
            }
        }

        updateHitShapeMtx();
        m_RiseHeight = 0.0f;
        math::Vec3 prev = m_SetPos;
        m_SetPosPrev2 = m_SetPosPrev;
        m_SetPosPrev = prev;
        m_SetPos = m_Position;
        m_MoveVec = m_Position - prev;

        m_PosChangeHistory[2] = m_PosChangeHistory[1];
        m_PosChangeHistory[1] = m_PosChangeHistory[0];
        m_PosChangeHistory[0] = static_cast<u8>(m_PosChangeCount);

        fld::player::Player* mario = fld::player::g_Manager->find("mario");
        if (m_Access != nullptr) {
            m_Access->update(mario);
            if (m_Access != nullptr && m_Access->field_8 == 2) {
                m_Access->field_8 = 0;
            }
        }

        m_ModelName = "";
        for (HitShape::Contact* contact : m_HitShape->contacts) {
            if (contact->state != HitShape::Contact::STATE_END && contact->place == 0 &&
                contact->other != nullptr && contact->other->group == 8 &&
                contact->other->shape != nullptr) {
                m_ModelName = reinterpret_cast<HitShape*>(contact->other->shape)->name;
            }
        }

        UpdateLoopEffects(this);

        for (HitShape::Contact* contact : m_HitShape->contacts) {
            collision::hit::HitInfo* info = reinterpret_cast<collision::hit::HitInfo*>(contact);
            u32 group = info->m_Group;
            const collision::result::ResultMeshHit* mesh = info->GetResult<collision::result::ResultMeshHit>();
            u64 flags = (mesh != nullptr) ? mesh->flags : 0;
            bool flag6 = ((flags >> 6) & 1);
            if (info->m_State != collision::hit::HIT_STATE_LEAVE && group == 2 && flag6) {
                break;
            }
        }

        if (!(m_DrawFlags & DRAW_FLAG_ACCESS)) {
            if (m_AccessExpanded) {
                collision::hit::ShapeObj* part =
                    reinterpret_cast<collision::object::ObjRoot*>(m_HitShape)->FindShape("access");
                bool box = part->m_Active && part->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB;
                if (box) {
                    part->MarkChanged();
                }
                m_AccessExpanded = false;
                AccessShape shape;
                m_AccessOffsetPos = m_AccessBaseOffsetPos;
                m_AccessSize = m_AccessBaseSize;
                shape.size[0] = m_AccessBaseSize.get_x();
                shape.size[1] = m_AccessBaseSize.get_y();
                shape.size[2] = m_AccessBaseSize.get_z();
                shape.offset[0] = m_AccessBaseOffsetPos.get_x();
                shape.offset[1] = m_AccessBaseOffsetPos.get_y();
                shape.offset[2] = m_AccessBaseOffsetPos.get_z();
                setupAccessShape(shape, box);
            }
        } else if (!m_AccessExpanded) {
            collision::hit::ShapeObj* part =
                reinterpret_cast<collision::object::ObjRoot*>(m_HitShape)->FindShape("access");
            bool box = part->m_Active && part->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB;
            if (box) {
                part->MarkChanged();
            }
            m_AccessExpanded = true;
            m_AccessBaseOffsetPos = m_AccessOffsetPos;
            m_AccessBaseSize = m_AccessSize;
            AccessShape shape;
            shape.size[0] = m_AccessSize.get_x() + m_AccessRangePlus;
            shape.size[1] = m_AccessSize.get_y();
            shape.size[2] = m_AccessSize.get_z() + m_AccessRangePlus;
            shape.offset[0] = m_AccessOffsetPos.get_x();
            shape.offset[1] = m_AccessOffsetPos.get_y();
            shape.offset[2] = m_AccessOffsetPos.get_z();
            setupAccessShape(shape, box);
        }
    }

    if (m_UnkCAC) {
        if (m_ModelLoads.m_Model.get() != nullptr) {
            bool hide = m_DistanceHidden;
            if (!hide) {
                math::Vec3 world = m_Position + math::Vec3(0.0f, m_HitHeight * 0.5f, 0.0f);
                math::Vec3 screen(0.0f, 0.0f, 0.0f);
                if (m_ModelLoads.m_Model->m_Scene->m_Camera->calcScreenPos(&screen, world)) {
                    if (screen.get_x() < -1.2f || screen.get_x() > 1.2f || screen.get_y() < -1.2f ||
                        screen.get_y() > 1.2f) {
                        hide = true;
                    }
                }
            }
            if (hide) {
                if (!m_HitMapDisabled) {
                    for (u32 i = 0; i < m_ActionScripts.m_Num; i++) {
                        if (as::Context* ctx = m_ActionScripts.m_Funcs[i].m_Context.get()) {
                            if (ctx->m_State == as::Context::STATE_RUNNING) {
                                ctx->m_PauseCount++;
                            }
                        }
                    }
                }
                m_HitMapDisabled = true;
            } else {
                if (m_HitMapDisabled) {
                    for (u32 i = 0; i < m_ActionScripts.m_Num; i++) {
                        if (as::Context* ctx = m_ActionScripts.m_Funcs[i].m_Context.get()) {
                            if (ctx->m_State == as::Context::STATE_RUNNING && ctx->m_PauseCount != 0) {
                                ctx->m_PauseCount--;
                            }
                        }
                    }
                }
                m_HitMapDisabled = false;
            }
        }
    }
}

}  // namespace chr
}  // namespace wld
