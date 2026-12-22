// wld::chr::Chr: members the chr natives call that the game inlined into them at link time; it
// has no out-of-line copies.

#include "util/handle_construct.h"
#include "wld/chr/kind_cast.h"
#include "wld/chr/chr.h"

#include <cfloat>
#include <cmath>
#include <random>
#include <string_view>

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
#include "nn/util/util_VectorZeroW.h"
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
#include "wld/chr/parts.h"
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
#include "wld/fld/player/state.h"
#include "wld/manager.h"
#include "wld/res/res.h"
#include "wld/system.h"

namespace wld {
namespace chr {

// Whether the std::string `str` holds the characters of `text`.
// 0x7100419da0 (internal to wld::chr)
static __attribute__((noinline)) bool IsEqual(const std::string& str, std::string_view text) {
    return std::string_view(str) == text;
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
    changeAnime(name, 0, 0.0f, false, false);
}

void Chr::startTalkLoop(const char* name) {
    if (m_TalkAnim != nullptr) {
        m_TalkAnim->startLoop(this, name);
        return;
    }
    changeAnime(name, 0, 0.0f, false, true);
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
            ->m_Work->Add(handle, chr->m_SoundActor, chr->m_HitWidth, chr->m_HitHeight, 1.0f, 3);
    }
    return handle;
}

// 0x7100416ebc
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) snd::VoiceHandle Chr::playSE(const char* flagName, f32 vol, f32 fade) {
    if (m_SE && flagName != nullptr) {
        // FAKE: steers the register of `flagName` to main's; no code (docs/FAKES.md).
        FAKE_VALUE(flagName);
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
    if (label != nullptr && label[0] != '\0') {
        eft::Manager* manager = eft::g_Manager;
        if (manager->m_DataTable->find(label) != nullptr) {
            math::Vec3 pos = m_Position + offset;
            return manager->entry(label, pos, nn::util::Vector3f::ConstantZero, 1.0f, false);
        }
    }
    return eft::Handle();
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
static inline void PauseAnimeBySystemFlagPtr(u32 flag, const ModelPtr& model) {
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
        // A u8, not a bool: main stores 1 from the matrix arm and the loaded flag from the other.
        u8 transformed = mesh->m_IsTransformed;
        if (transformed) {
            float32x4x4_t& inv = m_GroundInfo->invMatrix._m;
            inv.val[0] = mesh->m_InvMatrix._m.val[0];
            inv.val[1] = mesh->m_InvMatrix._m.val[1];
            inv.val[2] = mesh->m_InvMatrix._m.val[2];
            inv.val[3] = mesh->m_InvMatrix._m.val[3];
            transformed = 1;
        }
        m_GroundInfo->hasTransform = transformed;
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
// FAKE: inline handle-lookup helper matching gfx::Handle<T>::get() control flow while reusing
// the already-loaded \slotSerial\: keeping \slotObj == nullptr\ as a branch until CVP lets
// CVP::processPHI simplify \(slotSerial == serial) ? slotObj : nullptr\ to \slotObj\ via
// \sizeModel->m_Objs.size()\ non-null dereference (docs/FAKES.md).
static inline base::Model* SelectHandleModel(::util::HandleSlot* slots, u32 idx, u64 slotSerial,
                                             const u64* serialPtr) {
    if (idx == ::util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    base::Model* slotObj = reinterpret_cast<base::Model*>(slots[idx].object);
    if (slotObj == nullptr) {
        return nullptr;
    }
    return (slotSerial == *serialPtr) ? slotObj : nullptr;
}

// Ends the fade of every render object (user parameter 6), then makes the object that was
// current the current one again.
// 0x710041d350
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::setModelFadeToDefault() {
    u32 current = m_ModelLoads.m_Model->m_CurrentObj;
    s32 count = static_cast<s32>(m_ModelLoads.m_Model->m_Objs.size());
    base::Model* m = m_ModelLoads.m_Model.get();
    if (count < 1) {
        m->m_CurrentObj = current;
        return;
    }
    s32 i = 0;
    do {
        m->m_CurrentObj = i;
        base::Model* cur = m_ModelLoads.m_Model.operator->();
        if (!cur->m_Objs.empty()) {
            base::ModelUnit* unit = cur->m_Objs[cur->m_CurrentObj];
            if (unit != nullptr) {
                gfx::models::DefaultObj* model = unit->obj;
                if (gfx::ModelFadeComponent* fade = gfx::FindComponent<gfx::ModelFadeComponent>(model)) {
                    if (fade->m_Model != nullptr) {
                        fade->m_Model->m_FadeType = 0;
                        fade->m_Model->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_DEFAULT;
                    }
                }
            }
        }
        u32 idx = m_ModelLoads.m_Model.m_Index;
        ::util::HandleSlot* slots = ::util::g_HandleSlots[m_ModelLoads.m_Model.m_Type];
        u64 slotSerial = slots[idx].serial;
        u64 serial = m_ModelLoads.m_Model.m_Serial;
        // FAKE: keeps slotSerial opaque until sizeModel is built and stops GVN::performScalarPRE
        // from hoisting \zext(idx)\ into a latch i64 phi before \slots[idx].object\ (docs/FAKES.md).
        FAKE_VALUE2(slotSerial, idx);
        base::Model* slotObj = reinterpret_cast<base::Model*>(slots[idx].object);
        base::Model* sizeModel = (slotSerial == serial) ? slotObj : nullptr;
        count = static_cast<s32>(sizeModel->m_Objs.size());
        m = SelectHandleModel(slots, idx, slotSerial, &m_ModelLoads.m_Model.m_Serial);
        i++;
    } while (i < count);
    m->m_CurrentObj = current;
}

// Slot 5 for the characters that move by themselves; the others only follow what they ride.
// 0x7100418bac
void Chr::updatePosition(collision::object::ObjRoot*) {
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
// 0x7100418cfc: the collision object in x1 is not read.
void Chr::updateHitChr(collision::object::ObjRoot*) {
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
            m_HitChr.assign(other);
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
        assign(object);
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
    assign(chr);
    return *this;
}
template ChrHandle& ChrHandle::operator=(const Handle<fld::npc::Npc>& h);
template ChrHandle& ChrHandle::operator=(const Handle<fld::party::Party>& h);



// The model of the map object or item called `name` (its own model name), or an empty string.
// 0x7100417570
std::string FindModelName(const std::string& name) {
    if (name.empty()) {
        return "";
    }
    const char* str = name.c_str();
    for (Chr& chr : fld::mobj::g_Manager->m_ChrList) {
        if (strcmp(chr.m_Name, str) == 0) {
            fld::mobj::Mobj* mobj = DynamicCast<fld::mobj::Mobj>(&chr);
            if (mobj != nullptr) {
                return mobj->m_Data->id;
            }
            break;
        }
    }
    fld::item::Manager* items = fld::item::g_Manager;
    const char* itemName = name.c_str();
    for (Chr& chr : items->m_ChrList) {
        if (strcmp(chr.m_Name, itemName) == 0) {
            fld::item::Item* item = DynamicCast<fld::item::Item>(&chr);
            if (item != nullptr) {
                return item->m_Data->id;
            }
            return "";
        }
    }
    return "";
}

// FAKE (docs/FAKES.md): keeps `halfSize` as `(halfW, halfH, 0)` until `halfD` is loaded and ties
// `halfSize._v` to `maxR` so PostGenericScheduler emits `fcsel s2, s1, s0, mi` before `mov v3.s[2], v1.s[0]`.
#if MATCHING
#define FAKE_VALUE_FP_DEP(x, dep) asm("" : "+w"(x) : "w"(dep))
#else
#define FAKE_VALUE_FP_DEP(x, dep) ((void)(x), (void)(dep))
#endif

// Slot 69: sizes the collision object from the hit box and puts it at the position.
// 0x710041a4e4
void Chr::setupHitObj() {
    HitObj* obj = m_HitObj;
    if (obj != nullptr) {
        obj->offsetY = 1.2f;
        f32 width = m_HitWidth;
        f32 height = m_HitHeight;
        f32 halfW = width * 0.5f;
        f32 halfH = height * 0.5f;
        f32 halfD = m_HitDepth * 0.5f;
        math::Vec3 halfSize(halfW, halfH, halfD);
        obj->baseSize = halfSize;
        obj->size = halfSize;
        obj->maxRadius = halfW < halfD ? halfD : halfW;
        obj->minRadius = halfD < halfW ? halfD : halfW;
        static const math::Mtx43 s_Identity(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        obj->matrix = s_Identity;
        // FAKE: FAKE_VALUE_FP on z0 and pos._v keeps main's split {x,y} / {z,0} spill across updateProbes().
        math::Vec3 pos2 = m_Position;
        float32x2_t xy = vget_low_f32(pos2._v);
        float32x2_t z0 = {pos2.get_z(), 0.0f};
        FAKE_VALUE_FP(z0);
        pos2._v = vsetq_lane_f32(vget_lane_f32(z0, 0), pos2._v, 2);
        math::Vec3 pos(vcombine_f32(xy, z0));
        pos2._v = vsetq_lane_f32(0.0f, pos2._v, 3);
        obj->startPos = pos2;
        obj->nextPos = pos2;
        obj->pos = pos2;
        obj->updateProbes();
        FAKE_VALUE_FP(pos._v);
        obj->m_Rising = false;
        obj->m_Airborne = false;
        pos.set_z(vget_lane_f32(z0, 0));
        obj->startPos = pos;
        obj->prevPos = obj->pos;
    } else if (m_GroundInfo != nullptr) {
        m_GroundInfo->moving = false;
        m_GroundInfo->isResolved = false;
        m_GroundInfo->part = -1;
        nn::util::VectorZero(&m_GroundInfo->origin);
    }
}

// Slot 22: moves the character (and its collision object) to the position at once.
// 0x7100416d08
void Chr::setPos(f32 x, f32 y, f32 z) {
    HitObj* obj = m_HitObj;
    math::Vec3 pos(x, y, z);
    m_Position = pos;
    m_SetPosPrev = m_SetPos;
    // A copy of the stored position, assigned with Vec3's operator= (keeps main's lane-3 clear).
    math::Vec3 cur = m_Position;
    m_SetPos = cur;
    if (obj != nullptr) {
        obj->pos = m_Position;
        obj->nextPos = m_Position;
        obj->startPos = m_Position;
        obj->pos = m_Position;
        obj->updateProbes();
        obj->isResolved = false;
        obj->pushCount = 0;
        obj->clearPushes();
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
            f32 height = size.get_y();
            f32 radiusX = size.get_x() * 0.5f;
            f32 radiusZ = size.get_z() * 0.5f;
            shape->MarkChanged();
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
            cyl.radius = size.get_x() * 0.5f;
            cyl.height = size.get_y();
            shape->MarkChanged();
            shape->ClearShape();
            new (shape->m_Shape) collision::shape::AACylinder(cyl);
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

// The camera angle of the character's model, read in its own function: the caller then has no
// plain &m_ModelLoads before its first use (main computes it after applyDir).
static inline f32 GetModelCameraAngle(Chr* chr) {
    return chr->m_ModelLoads.m_Model.get()->getCameraAngle();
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
    f32 camAngle = GetModelCameraAngle(this);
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
        } else {
            if (isVisible()) {
                hide();
            }
            m_ModelLoads.m_Model.get()->m_Visible = false;
        }
    } else if (m_Visible && m_HouseOut && !m_DistanceHidden) {
        m_ModelLoads.m_Model.get()->m_Visible = true;
    } else {
        m_ModelLoads.m_Model.get()->m_Visible = false;
    }
    if (m_FollowHidden) {
        m_ModelLoads.m_Model.get()->m_Visible = false;
    }
    if (m_HitMapDisabled) {
        return;
    }
    if (m_BlendFrame < m_BlendDuration) {
        m_BlendFrame += m_Owner->m_Clock->m_Frames;
        s32 ch = m_BlendCh;
        gfx::ModelAnimSet* animSet = m_ModelLoads.m_Model.get()->getObj()->m_AnimSet;
        if (animSet->m_Anims[ch] != nullptr) {
            f32 t = std::fmin(std::fmax(m_BlendFrame / m_BlendDuration, 0.0f), 1.0f);
            animSet->m_Alphas[ch] = 1.0f - t;
        }
        if (m_BlendDuration <= m_BlendFrame) {
            s32 blendCh = m_BlendCh;
            if (!m_ModelLoads.m_AnimeNames[blendCh].empty()) {
                m_ModelLoads.m_AnimeNames[blendCh] = "";
                m_ModelLoads.m_Model.get()->destroyAnime(blendCh);
            }
            m_BlendFrame = 0.0f;
            m_BlendDuration = 0.0f;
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
// 0x7100411938
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::updateBefore() {
    // The paper bounce when a character's paper turn ends: g_MoveWork's unk_194... for the
    // others, unk_1a8... for Mario on side 2 (use cos, speed, duration, power x, power z).
    PrBase& prBase = getPrBase();
    prBase.entry(this);
    if (m_WasPeraEnd && !m_Direction.isPeraEnd()) {
        fld::player::Player* mario = fld::player::g_Manager->find("mario");
        if (mario == this && pouch::g_PouchData->side == 2) {
            if (m_BounceEnabled) {
                m_Bouncing = false;
                m_BounceLoop = fld::player::g_MoveWork.unk_1a8;
                m_BounceScaleX = fld::player::g_MoveWork.unk_1ac;
                // FAKE (docs/FAKES.md): the assume gives the load a second use until isel, so the
                // pre-link SimplifyCFG does not sink this arm's tail into the other's; main's
                // pre-link left both arms whole (the back end then sinks from ScaleY's store on).
                f32 scaleY = fld::player::g_MoveWork.unk_1b0;
                __builtin_assume(scaleY == scaleY);
                m_BounceScaleY = scaleY;
                m_BounceTime = 0.0f;
                m_BounceFrame = fld::player::g_MoveWork.unk_1b4;
                m_BounceSpeed = fld::player::g_MoveWork.unk_1b8;
            }
        } else {
            if (m_BounceEnabled) {
                m_Bouncing = false;
                m_BounceLoop = fld::player::g_MoveWork.unk_194;
                m_BounceScaleX = fld::player::g_MoveWork.unk_198;
                m_BounceScaleY = fld::player::g_MoveWork.unk_19c;
                m_BounceTime = 0.0f;
                m_BounceFrame = fld::player::g_MoveWork.unk_1a0;
                m_BounceSpeed = fld::player::g_MoveWork.unk_1a4;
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
            ctx->m_FrameRunCtrl = mask;
        }
    }
    if (m_SystemFlag != 0) {
        PauseAnimeBySystemFlagPtr(m_SystemFlag, m_ModelLoads.m_Model);
    }
}

// The limits and timers sit in m_PlayerActionCounts[3..5] and [6..8] as floats. Each use takes
// the address afresh (not one local pointer): the direction arm's two `timer = 0` stores then sink
// into one store through a phi of two addresses (`add x8, x19, #0xacc; str wzr, [x8]`), as in main.
static inline f32* ActionLimits(Chr* chr) {
    return reinterpret_cast<f32*>(&chr->m_PlayerActionCounts[3]);
}
static inline f32* ActionTimers(Chr* chr) {
    return reinterpret_cast<f32*>(&chr->m_PlayerActionCounts[6]);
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
    // Both flags start true (Mario's path leaves `running` at true): main keeps them in w8/w9
    // with these polarities, and the hammer/jump tests read them as `usePad ? running && ... : ...`.
    bool usePad = true;
    bool running = true;
    if (fld::g_Manager != nullptr && fld::g_Manager->m_PlayerManager != nullptr &&
        fld::g_Manager->m_PlayerManager->find("mario") != nullptr &&
        !fld::g_Manager->m_PlayerManager->find("mario")->isLowPriorityStop()) {
        if (std::fabs(mario->m_Dir - m_PlayerActionLastDir) >= 30.0f) {
            m_PlayerActionCounts[PLAYER_ACTION_DIR]++;
            ActionTimers(this)[PLAYER_ACTION_DIR] = 0.0f;
        } else {
            f32 frames = m_Owner->m_Clock->m_Frames;
            ActionTimers(this)[PLAYER_ACTION_DIR] += frames;
            if (ActionLimits(this)[PLAYER_ACTION_DIR] < ActionTimers(this)[PLAYER_ACTION_DIR]) {
                m_PlayerActionCounts[PLAYER_ACTION_DIR] = 0;
                ActionTimers(this)[PLAYER_ACTION_DIR] = 0.0f;
            }
        }
        m_PlayerActionLastDir = mario->m_Dir;
        usePad = false;
    } else {
        fld::Manager* field = fld::g_Manager;
        running = !field->m_InBattle &&
                  static_cast<s32>(field->m_NpcManager->m_BattleEntries.size()) <= 0 &&
                  !field->m_BattleStarting && !pouch::g_PouchData->gameoverNoCheck &&
                  (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) == 0;
        if (running && (hid::g_Manager->m_PadTrigger & 0x780000) != 0) {
            if (!m_PlayerActionDirHeld) {
                ActionTimers(this)[PLAYER_ACTION_DIR] = 0.0f;
                m_PlayerActionCounts[PLAYER_ACTION_DIR]++;
                m_PlayerActionDirHeld = true;
            }
        } else {
            m_PlayerActionDirHeld = false;
            f32 frames = m_Owner->m_Clock->m_Frames;
            ActionTimers(this)[PLAYER_ACTION_DIR] += frames;
            if (ActionLimits(this)[PLAYER_ACTION_DIR] < ActionTimers(this)[PLAYER_ACTION_DIR]) {
                m_PlayerActionCounts[PLAYER_ACTION_DIR] = 0;
                ActionTimers(this)[PLAYER_ACTION_DIR] = 0.0f;
            }
        }
    }

    if (usePad ? running && (hid::g_Manager->m_PadTrigger & 2) != 0 : (mario->m_Flags->action & 2) != 0) {
        if (!m_PlayerActionHammerHeld) {
            ActionTimers(this)[PLAYER_ACTION_HAMMER] = 0.0f;
            m_PlayerActionCounts[PLAYER_ACTION_HAMMER]++;
            m_PlayerActionHammerHeld = true;
        }
    } else {
        m_PlayerActionHammerHeld = false;
        f32 frames = m_Owner->m_Clock->m_Frames;
        ActionTimers(this)[PLAYER_ACTION_HAMMER] += frames;
        if (ActionLimits(this)[PLAYER_ACTION_HAMMER] < ActionTimers(this)[PLAYER_ACTION_HAMMER]) {
            m_PlayerActionCounts[PLAYER_ACTION_HAMMER] = 0;
            ActionTimers(this)[PLAYER_ACTION_HAMMER] = 0.0f;
        }
    }

    if (usePad ? running && (hid::g_Manager->m_PadTrigger & 1) != 0 : (mario->m_Flags->action & 1) != 0) {
        if (!m_PlayerActionJumpHeld) {
            ActionTimers(this)[PLAYER_ACTION_JUMP] = 0.0f;
            m_PlayerActionCounts[PLAYER_ACTION_JUMP]++;
            m_PlayerActionJumpHeld = true;
        }
    } else {
        m_PlayerActionJumpHeld = false;
        f32 frames = m_Owner->m_Clock->m_Frames;
        ActionTimers(this)[PLAYER_ACTION_JUMP] += frames;
        if (ActionLimits(this)[PLAYER_ACTION_JUMP] < ActionTimers(this)[PLAYER_ACTION_JUMP]) {
            m_PlayerActionCounts[PLAYER_ACTION_JUMP] = 0;
            ActionTimers(this)[PLAYER_ACTION_JUMP] = 0.0f;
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
    f32 dist = (math::Vec3(otherPos.get_x(), 0.0f, otherPos.get_z()) -
                math::Vec3(pos.get_x(), 0.0f, pos.get_z()))
                   .Length();
    if (std::isnan(dist)) {
        dist = 0.0f;
    }
    if (dist > (other->m_HitWidth + m_HitWidth) * scale * 0.5f) {
        return;
    }
    if (otherPos.get_y() >= pos.get_y() + 5.0f || otherPos.get_y() + 5.0f < pos.get_y()) {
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
    // Moves the sideways part a third of the way to `target`. Each branch sets the vector (main's
    // final rotation multiplies in the order a merged vector gives, not a merged target).
    auto approach = [&localMove](f32 target) {
        localMove.set_z(localMove.get_z() + (target - localMove.get_z()) / 3.0f);
    };
    if (half) {
        if (side < range * 0.5f) {
            approach(-range);
        } else {
            approach(0.0f);
        }
    } else if (side >= 0.0f) {
        approach(range);
    } else {
        approach(-range);
    }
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
    math::Vec3 hi(0.0f, 0.0f, 0.0f);
    math::Vec3 lo(0.0f, 0.0f, 0.0f);
    for (u32 i = 0; i < count; i++) {
        const CMeshWiiU& part = scene->m_Model.m_Meshes[i];
        if ((part.m_Attribute & 0xb02800100018ULL) != 0) {
            continue;
        }
        math::Vec3 partMin = part.m_Min + part.m_Translate;
        math::Vec3 hiTmp = hi;
        if (first) {
            lo = partMin;
            hi.set_x(partMin.get_x());
            hi.set_y(partMin.get_y());
            hiTmp._v = partMin._v;
            first = false;
        } else {
            if (partMin.get_x() < lo.get_x()) lo.set_x(partMin.get_x());
            if (partMin.get_y() < lo.get_y()) lo.set_y(partMin.get_y());
            if (partMin.get_z() < lo.get_z()) lo.SetZ(partMin.get_z());
            lo.set_z(lo.get_z());
            if (partMin.get_x() > hi.get_x()) hi.set_x(partMin.get_x());
            if (partMin.get_y() > hi.get_y()) hi.set_y(partMin.get_y());
            hiTmp._v = (partMin.get_z() > hi.get_z()) ? partMin._v : hi._v;
        }
        math::Vec3 hiOld = hi;
        math::Vec3 partMax = part.m_Max;
        math::Vec3 move = part.m_Translate;
        // FAKE: FAKE_VALUE_FP (docs/FAKES.md): main adds the move as the later value (`fadd max, move`).
        FAKE_VALUE_FP(move._v);
        partMax += move;
        hi.set_z(hiTmp.get_z());
        // FAKE: FAKE_VALUE_FP (docs/FAKES.md): keep hi.xy from v1 in the sunk set_z result v4.
        FAKE_VALUE_FP(hi._v);
        if (partMax.get_x() < lo.get_x()) lo.set_x(partMax.get_x());
        if (partMax.get_y() < lo.get_y()) lo.set_y(partMax.get_y());
        if (partMax.get_z() < lo.get_z()) lo.SetZ(partMax.get_z());
        lo.set_z(lo.get_z());
        if (partMax.get_x() > hiOld.get_x()) hiOld.set_x(partMax.get_x());
        if (partMax.get_y() > hiOld.get_y()) hiOld.set_y(partMax.get_y());
        hiTmp._v = (partMax.get_z() > hiTmp.get_z()) ? partMax._v : hiTmp._v;
        hi.set_x(hiOld.get_x());
        hi.set_y(hiOld.get_y());
        // FAKE: FAKE_VALUE_FP (docs/FAKES.md): keep the intermediate hi.zw lanes alive across the xy merge.
        FAKE_VALUE_FP(hi._v);
        hi.set_z(hiTmp.get_z());
    }
    // FAKE: FAKE_VALUE_FP (docs/FAKES.md): puts hi's exit phi before lo's, main's operand order in hi + lo.
    FAKE_VALUE_FP(hi._v);
    // FAKE: the probability (docs/FAKES.md) keeps the block frequencies, so the spill slots, in main's order.
    if (__builtin_expect_with_probability(first, false, 0.6)) {
        return;
    }
    math::Vec3 center = (hi + lo) * 0.5f;
    math::Vec3 size = hi - lo;
    size.set_x(std::max(size.get_x(), 0.001f));
    size.set_y(std::max(size.get_y(), 0.001f));
    size.set_z(std::max(size.get_z(), 0.001f));
    math::Vec3 offset = center;
    offset.set_y(lo.get_y());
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
    math::Vec3 scale = m_Scale;
    setHitSize(math::Vec3(size.get_x() * scale.get_x(), size.get_y() * scale.get_y(),
                          size.get_z() * scale.get_z()));
    m_RenderDepth = size.get_z() * m_Scale.get_z();
    m_RenderWidth = size.get_x() * m_Scale.get_x();
    m_RenderHeight = size.get_y() * m_Scale.get_y();
    m_HitOffsetPos = offset;
}

static inline u32 CheckGroundMaterialUDM(CollisionWorld* scene, const CollisionSegment& seg) {
    u64 filter;
    CollisionResult result;
    u32 material = 0;
    // FAKE: FAKE_VALUE (docs/FAKES.md): main loads the scene pointer after the result's
    // initial stores; passed by value, clang loads it first.
    FAKE_VALUE(scene);
    if (CollisionWorld* world =
            reinterpret_cast<CollisionWorld*>(scene->m_Scene->m_Tree.get())) {
        filter = 0;
        world->checkSegmentScene(seg, &result, &filter, nullptr, 0, 0);
        if (result.m_Object != nullptr) {
            material = static_cast<u8>(result.m_Hit.m_Word28);
        }
    }
    return material;
}

static inline u32 GetGroundMaterialUDM(const math::Vec3& pos) {
    math::Vec3 start = pos + math::Vec3(0.0f, 0.5f, 0.0f);
    CollisionSegment seg(math::Vec3(nn::util::neon::VectorZeroW(start._v)),
                         math::Vec3(nn::util::neon::VectorZeroW((start + math::Vec3(0.0f, -1.0f, 0.0f))._v)));
    return CheckGroundMaterialUDM(g_CollisionScene, seg);
}

// Slot 36: the landing sound and effect on the material under the feet; `checkGround` looks the
// material up with a segment down through the map collision (from half a unit above the
// position to half a unit below).
// 0x7100417ddc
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
        material = GetGroundMaterialUDM(m_Position);
    } else {
        material = getFootMaterial();
    }
    if (m_LandingSE) {
        playMaterialSE(m_LandingSELabel, modelName.c_str(), material, false, m_FootstepSEVolume,
                       m_FootstepSELpf);
    }
    if (m_LandingEffect) {
        const char* attr = fld::g_Manager->m_ColManager->findAttribute(math::Vec3(m_Position));
        std::string label = m_LandingEffectLabel;
        fld::player::Player* mario = fld::player::g_Manager->find("mario");
        if (mario == this && mario->m_Pera->m_Type == PERA_BACKGROUND) {
            label += "_BG";
        }
        playMaterialEffect(label.c_str(), modelName.c_str(), material, nullptr, attr, nullptr,
                           false);
    }
}

// Shows the emotion balloon `kind` over `chr` and keeps its effect facing the camera, above the
// character's talk icon; once its time is up (and it is not deferred) the effect is killed.
// Written out in both bikkuri and hatena.
__attribute__((always_inline)) static inline bool IsSrtIdentity(const eft::Emitter* emitter) {
    float32x4_t r0 = vld1q_f32(reinterpret_cast<const float*>(&emitter->m_WorldMatrix._m.val[0]));
    float32x4_t r1 = vld1q_f32(reinterpret_cast<const float*>(&emitter->m_WorldMatrix._m.val[1]));
    float32x4_t r2 = vld1q_f32(reinterpret_cast<const float*>(&emitter->m_WorldMatrix._m.val[2]));
    float32x4_t r3 = vld1q_f32(reinterpret_cast<const float*>(&emitter->m_WorldMatrix._m.val[3]));
    __builtin_assume(r0[3] == 0.0f);
    bool ok2 = (r2[2] == 1.0f);
    bool ok1 = (r2[1] == 0.0f);
    return r0[0] == 1.0f && r0[1] == 0.0f && r0[2] == 0.0f &&
           r1[0] == 0.0f && r1[1] == 1.0f && r1[2] == 0.0f &&
           r2[0] == 0.0f && ok1 && ok2 &&
           r3[0] == 0.0f && r3[1] == 0.0f && r3[2] == 0.0f;
}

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
                // FAKE: FAKE_BARRIER() after IsSrtIdentity keeps LICM from hoisting mtx rows out of
                // the loop while preserving the direct stack object (avoiding an alias edge in
                // PostGenericScheduler that moved strh ahead of mov w11, wzr).
                const u64* src = reinterpret_cast<const u64*>(&mtx);
                u64* dst = reinterpret_cast<u64*>(&emitter->m_WorldMatrix);
                u64 r0b = src[1], r0a = src[0];
                dst[0] = r0a;
                dst[1] = r0b;
                emitter->m_IsDirty = true;
                emitter->m_IsMatrixSet = true;
                u64 r1a = src[2], r1b = src[3];
                dst[2] = r1a;
                dst[3] = r1b;
                u64 r2b = src[5], r2a = src[4];
                dst[4] = r2a;
                dst[5] = r2b;
                u64 r3a = src[6], r3b = src[7];
                dst[6] = r3a;
                dst[7] = r3b;
                emitter->m_IsIdentity = IsSrtIdentity(emitter);
                FAKE_BARRIER();
            }
        }
    }
    if (balloon.m_Effect.m_Effect != nullptr) {
        eft::Effect* effect = reinterpret_cast<eft::Effect*>(
            __builtin_annotation(reinterpret_cast<uintptr_t>(balloon.m_Effect.m_Effect), "fake"));
        Chr* chrFake = reinterpret_cast<Chr*>(
            __builtin_annotation(reinterpret_cast<uintptr_t>(chr), "fake"));
        if (effect->m_Id == chrFake->m_EmotionBalloon.m_Effect.m_Id) {
            f32 y = pos.get_y();
            FAKE_VALUE_FP(y);
            pos.set_y(height + y);
            math::Vec3 targetPos = offset + pos;
            for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
                if (eft::Emitter* emitter = effect->getEmitter(i)) {
                    auto* translate = emitter->m_Translate;
                    eft::SetOrderX(translate, targetPos.get_x());
                    eft::SetOrderY(translate, targetPos.get_y());
                    eft::SetOrderZ(translate, targetPos.get_z());
                }
            }
        }
    }
    if (balloon.m_Effect.isValid() && !balloon.m_Deferred) {
        balloon.m_Elapsed +=
            sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        if (balloon.m_Frame < balloon.m_Elapsed) {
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
    ShowEmotionBalloon(chr, EMOTION_BALLOON_HATENA,
                       static_cast<EmotionBalloonViewType>(view & 1), frame);
}

// Tells the fade's owner that a fade-out starts. A function of its own, as in DefaultObj::startFade:
// with `fade` a parameter the callback's pointer is read once, where written in place it is read
// again after the argument's temporary is stored, with a second null test.
static void NotifyFadeOutStart(gfx::ModelFadeComponent* fade) {
    if (fade->m_OnFadeOutStart) {
        fade->m_OnFadeOutStart(fade->m_Model);
    }
}

// The fade parameter of the unit's render object, made on first use (ModelObj::getComponent).
// FAKE: getComponent written out (docs/FAKES.md): main hands the new component the unit's object
// read again after the map insert (`ldr x8, [x20]` before `str x8, [x21, #8]`), where the member
// template attaches `this`, kept in a register. Always inlined: with startModelFadeIn as a second
// caller LLVM keeps it out of line, and main inlines it in both.
__attribute__((always_inline)) static inline void MakeFadeComponent(wld::base::ModelUnit* unit) {
    gfx::models::DefaultObj* obj = unit->obj;
    auto it = obj->m_Components.find(gfx::ModelFadeComponent::KIND);
    if (it != obj->m_Components.end() && it->second != nullptr) {
        return;
    }
    gfx::ModelFadeComponent* fade =
        new (::operator new(sizeof(gfx::ModelFadeComponent))) gfx::ModelFadeComponent;
    obj->m_Components.emplace(gfx::ModelFadeComponent::KIND, fade);
    fade->attach(unit->obj);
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
            NotifyFadeOutStart(fade);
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
    // The loop of startModelFadeOut. In the latch main reads the slot once (`ldp` serial, object)
    // and builds both the count's model and the next pass's model from that one serial, as
    // setModelFadeToDefault does: through operator-> and get() the object took another register.
    u32 current = m_ModelLoads.m_Model->m_CurrentObj;
    s32 count = static_cast<s32>(m_ModelLoads.m_Model->m_Objs.size());
    base::Model* model = m_ModelLoads.m_Model.get();
    if (count < 1) {
        model->m_CurrentObj = current;
        return;
    }
    s32 i = 0;
    do {
        model->m_CurrentObj = i;
        base::Model* cur = m_ModelLoads.m_Model.operator->();
        if (!cur->m_Objs.empty()) {
            if (wld::base::ModelUnit* unit = cur->m_Objs[cur->m_CurrentObj]) {
                MakeFadeComponent(unit);
                StartModelFade(unit->obj, 1);
            }
        }
        i++;
        u32 idx = m_ModelLoads.m_Model.m_Index;
        ::util::HandleSlot* slots = ::util::g_HandleSlots[m_ModelLoads.m_Model.m_Type];
        u64 slotSerial = slots[idx].serial;
        u64 serial = m_ModelLoads.m_Model.m_Serial;
        base::Model* slotObj = reinterpret_cast<base::Model*>(slots[idx].object);
        base::Model* sizeModel = (slotSerial == serial) ? slotObj : nullptr;
        count = static_cast<s32>(sizeModel->m_Objs.size());
        // FAKE: SelectHandleModel, as in setModelFadeToDefault (docs/FAKES.md).
        model = SelectHandleModel(slots, idx, slotSerial, &m_ModelLoads.m_Model.m_Serial);
    } while (i < count);
    model->m_CurrentObj = current;
}

// Fades every render object out the same way; an object that was not fading starts from its fade
// parameter's callback (or the speed) and is drawn with the fade from now on.
// 0x710041d190
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Chr::startModelFadeOut() {
    // The same loop as setModelFadeToDefault's and startModelFadeIn's: main reads the count and the
    // model again at the end of each pass from one read of the slot (serial, object), the model
    // through the handle's index and null tests (`ccmp` with 0x4000), and tests the count once
    // before the loop.
    u32 current = m_ModelLoads.m_Model->m_CurrentObj;
    s32 count = static_cast<s32>(m_ModelLoads.m_Model->m_Objs.size());
    base::Model* model = m_ModelLoads.m_Model.get();
    if (count < 1) {
        model->m_CurrentObj = current;
        return;
    }
    s32 i = 0;
    do {
        model->m_CurrentObj = i;
        base::Model* cur = m_ModelLoads.m_Model.operator->();
        if (!cur->m_Objs.empty()) {
            if (wld::base::ModelUnit* unit = cur->m_Objs[cur->m_CurrentObj]) {
                MakeFadeComponent(unit);
                StartModelFade(unit->obj, 2);
            }
        }
        // The pass count first: main adds one to it before it reads the handle again.
        i++;
        u32 idx = m_ModelLoads.m_Model.m_Index;
        ::util::HandleSlot* slots = ::util::g_HandleSlots[m_ModelLoads.m_Model.m_Type];
        u64 slotSerial = slots[idx].serial;
        u64 serial = m_ModelLoads.m_Model.m_Serial;
        base::Model* slotObj = reinterpret_cast<base::Model*>(slots[idx].object);
        base::Model* sizeModel = (slotSerial == serial) ? slotObj : nullptr;
        count = static_cast<s32>(sizeModel->m_Objs.size());
        // FAKE: SelectHandleModel, as in setModelFadeToDefault (docs/FAKES.md).
        model = SelectHandleModel(slots, idx, slotSerial, &m_ModelLoads.m_Model.m_Serial);
    } while (i < count);
    model->m_CurrentObj = current;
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
// Unit-local MatrixInverse4x3 for Chr::setFollow: uses __builtin_annotation instead of
// FAKE_VALUE_FP on r0/r2_yzxw to preserve both the fmul operand order and the zip1/zip2 schedule.
static inline float32x4x4_t MatrixInverse4x3SetFollow(float32x4x4_t m) {
    float32x4_t r1_yzxw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t r2_zxyw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t r1_zxyw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t r2_yzxw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t p0 = vmulq_f32(vmulq_f32(m.val[0], r1_yzxw), r2_zxyw);
    // FAKE: __builtin_annotation (docs/FAKES.md): keep `r1_zxyw * r0` and `... * r2_yzxw`
    // operand order in 0x0108 and 0x0110 without INLINEASM scheduling effects.
    uint64x2_t m0u = vreinterpretq_u64_f32(m.val[0]);
    uint64x2_t m0u_ann = {
        __builtin_annotation(vgetq_lane_u64(m0u, 0), "fake"),
        __builtin_annotation(vgetq_lane_u64(m0u, 1), "fake")
    };
    float32x4_t r0 = vreinterpretq_f32_u64(m0u_ann);
    uint64x2_t r2u = vreinterpretq_u64_f32(r2_yzxw);
    uint64x2_t r2u_ann = {
        __builtin_annotation(vgetq_lane_u64(r2u, 0), "fake"),
        __builtin_annotation(vgetq_lane_u64(r2u, 1), "fake")
    };
    float32x4_t r2_yzxw_ann = vreinterpretq_f32_u64(r2u_ann);
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), r2_yzxw_ann);
    float32x4_t detTerm = vsubq_f32(p0, p1);
    float32x2_t detPair = vpadd_f32(vget_low_f32(detTerm), vget_high_f32(detTerm));
    float32x2_t det2 = vadd_f32(detPair, vdup_lane_f32(detPair, 1));
    float32x4_t det4 = vdupq_lane_f32(det2, 0);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t rcpStep2 = vrecpsq_f32(rcp, det4);

    float32x4x4_t t;
    nn::util::neon::MatrixTranspose4x3(&t, m.val[0], m.val[1], m.val[2]);

    float32x4_t t1_yzxw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t2_zxyw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    rcp = vmulq_f32(rcp, rcpStep2);
    float32x4_t t2_yzxw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t1_zxyw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t t0_zxyw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t t0_yzxw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t c0 = vfmsq_f32(vmulq_f32(t1_yzxw, t2_zxyw), t2_yzxw, t1_zxyw);
    float32x4_t c1 = vfmsq_f32(vmulq_f32(t2_yzxw, t0_zxyw), t0_yzxw, t2_zxyw);
    float32x4_t c2 = vfmsq_f32(vmulq_f32(t1_zxyw, t0_yzxw), t1_yzxw, t0_zxyw);

    float32x4_t row0 = vmulq_f32(rcp, c0);
    float32x4_t row1 = vmulq_f32(rcp, c1);
    float32x4_t row2 = vmulq_f32(rcp, c2);
    float32x4_t tr = m.val[3];
    float32x4_t row3 = vmulq_laneq_f32(vnegq_f32(row0), tr, 0);
    row3 = vfmsq_laneq_f32(row3, row1, tr, 1);
    row3 = vfmsq_laneq_f32(row3, row2, tr, 2);

    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    float32x4x4_t inverse;
    inverse.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero));
    inverse.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero));
    inverse.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero));
    inverse.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
    return inverse;
}

// 0x710041b078
void Chr::setFollow(const ChrHandle& target, const FollowParam& param) {
    const math::Mtx43* relative = nullptr;
    math::Mtx43 placement;
    Ride* ride = m_Ride;
    if (ride != nullptr) {
        if (ride->chr.get() != nullptr && param.keepRelative) {
            // The model's transform, taken into the frame of the ridden character's locator.
            placement = math::Mtx43(m_ModelLoads.m_Model->getSrt().m_WorldMatrix._m);
            if (ride->field_7b) {
                math::Mtx43 inv(MatrixInverse4x3SetFollow(ride->localMtx._m));
                placement = placement * inv;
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
        Ride* old = m_Ride;
        m_Ride = created;
        delete old;
    }
    RideRequest request = {{nullptr, false, false, false, false}, math::Vec3Static::Zero()};
    request.param.locator = param.locator;
    request.param.keepRelative = param.keepRelative;
    request.param.ignoreVisible = param.ignoreVisible;
    request.param.ignoreHit = param.ignoreHit;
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
// The fade is only followed when it changes: the new state is stored inside that test.
// 0x710041ac04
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
                bool fadeOut = m_RideFadeOut;
                s32 rideDisplay =
                    m_Ride->chr.get()->m_ModelLoads.m_Model.get()->getObj()->m_DisplayType;
                bool faded = rideDisplay == 1;
                if (fadeOut != faded) {
                    s32 fade = faded ? 2 : 1;
                    obj->m_DisplayType = faded ? 1 : 0;
                    obj->startFade(fade);
                    m_RideFadeOut =
                        m_Ride->chr.get()->m_ModelLoads.m_Model.get()->getObj()->m_DisplayType == 1;
                }
            }
        }
    }
    if (m_Ride->moveOnly) {
        m_Position._v = m_Ride->getMtx()._m.val[3];
        m_Position.set_z(m_Position.get_z());
        return;
    }
    base::Srt& srt = m_ModelLoads.m_Model.get()->getSrt();
    if ((m_StatusFlags & 0x01000000u) == 0 || !m_Ride->field_7b) {
        srt.m_IsMatrixSet = false;
        srt.m_KeepMatrix = false;
        srt.m_Pos->set(math::Vec3(0.0f, 0.0f, 0.0f));
        srt.m_IsDirty = true;
        srt.update();
        Ride* ride = m_Ride;
        math::Mtx43 world = reinterpret_cast<const math::Mtx43&>(srt.m_WorldMatrix);
        ride->field_7b = true;
        if (!ride->field_7c) {
            ride->localMtx = world;
        }
    }
    math::Mtx43 mtx = m_Ride->getMtx();
    if (m_ModelLoads.m_ModelKind == 1) {
        if (m_Ride->isFlipped()) {
            // FAKE: barrier (docs/FAKES.md): main reads m_Ride again after the call; our link
            // imports Ride::isFlipped and sees it as read-only, so it would keep the pointer.
            FAKE_BARRIER();
            m_ModelLoads.setFlip(m_Ride->flipScale < 0.0f);
        }
    } else if (m_Ride->chr.get()->m_ModelLoads.m_ModelKind == 1) {
        mtx = m_Ride->flipMtx * mtx;
    }
    // Srt::setWorldMatrix, as main inlines it: the matrix stored whole, the identity test on it.
    srt.m_IsDirty = true;
    srt.m_IsMatrixSet = true;
    reinterpret_cast<math::Mtx43&>(srt.m_WorldMatrix) = mtx;
    srt.m_IsIdentity = srt.isIdentity();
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
__attribute__((noinline)) s32 Chr::changeAnime(const char* name, s32 index, f32 blend, bool force, bool keepFrame) {
    if (m_FixAnime) {
        if (!force) {
            return 2;
        }
        m_FixAnime = false;
    }

    if (m_ModelLoads.changesObj(name, index)) {
        goto clear;
    }
    if (blend > 0.0f) {
        if (!(m_BlendDuration > 0.0f) || m_BlendFrame != 0.0f) {
            gfx::ModelAnim* anim = m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[index].get();
            f32 speed = 1.0f;
            f32 frame = 0.0f;
            if (anim != nullptr) {
                if (anim->m_FrameCtrl != nullptr) {
                    frame = anim->m_FrameCtrl->m_Frame;
                }
                speed = anim->m_Speed;
            }
            m_ModelLoads.changeAnime(m_ModelLoads.m_AnimeNames[index].c_str(), m_BlendCh, true, 0x1e);
            m_ModelLoads.m_Model.get()->setAnimeFrame(frame, m_BlendCh);
            auto* blendModel = m_ModelLoads.m_Model.get();
            s32 blendCh = m_BlendCh;
            gfx::ModelAnim* blendAnim = blendModel->getObj()->m_AnimSet->m_Anims[blendCh].get();
            if (blendAnim != nullptr) {
                blendAnim->m_Speed = speed;
            }
            s32 alphaCh = m_BlendCh;
            if (m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[alphaCh].get() != nullptr) {
                m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Alphas[m_BlendCh] = 1.0f;
            }
            if (snd::SoundSignal* signal = snd::Handle(m_ModelLoads.m_Model.get()->m_SoundSignal).Get<snd::SoundSignal>()) {
                snd::SoundSignal::StopAnime(signal, m_BlendCh, true, 33.0f);
            }
            if (snd::EffectSignal* signal = snd::Handle(m_ModelLoads.m_Model.get()->m_EffectSignal).Get<snd::EffectSignal>()) {
                snd::EffectSignal::StopAnime(signal, m_BlendCh, true);
            }
        }
        m_BlendFrame = 0.0f;
        m_BlendDuration = blend;
    } else if (m_BlendFrame > 0.0f) {
    // Main clears the blend channel whenever the animation changes object, whatever the blend frame.
    clear:
        s32 ch = m_BlendCh;
        if (!m_ModelLoads.m_AnimeNames[ch].empty()) {
            m_ModelLoads.m_AnimeNames[ch] = "";
            m_ModelLoads.m_Model.get()->destroyAnime(ch);
        }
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
        bool left = m_Direction.isTargetLeft();
        f32 camera = m_ModelLoads.m_Model.get()->getCameraAngle();
        m_Dir = (left ? 270.0f : 90.0f) + camera;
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
            math::Vec3 pos = m_Position;
            m_Dir = math::CalcDir(m_LockLookPos - pos);
        }
    }
    if (m_Direction.m_PeraType == PERA_TYPE_NOTHING && m_Direction.m_Started) {
        return;
    }
    f32 dir = math::CorrectDeg(m_Dir);
    m_Dir = dir;
    m_ModelDir = dir;
    f32 rotY = m_Rot.get_y();
    // The handle's operator-> written out: main reads the handle's type before its index here.
    const gfx::Handle<base::Model>& handle = m_ModelLoads.m_Model;
    ::util::HandleSlot& slot = ::util::g_HandleSlots[handle.m_Type][handle.m_Index];
    base::Model* object = reinterpret_cast<base::Model*>(slot.object);
    base::Model* model = slot.serial == handle.m_Serial ? object : nullptr;
    math::Vec3 camPos(model->m_Scene->m_Camera->m_View->m_Eye);
    bool forceTurn = force || m_ForceDir;
    m_Direction.update(this, m_Position, dir, rotY, m_ModelLoads.m_Model->getCameraAngle(), camPos, direct,
                       forceTurn);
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
        m_2ndRot = math::Vec3(nn::util::neon::VectorSetLanes(nn::util::RadianToDegree(axisAngle.get_x()),
                                                             nn::util::RadianToDegree(axisAngle.get_y()),
                                                             nn::util::RadianToDegree(axisAngle.get_z())));
    }
    if (!m_ModelLoads.hasMotion()) {
        return;
    }
    if (m_Direction.m_Pera != nullptr) {
        // The test is written as `!=`: it is the likely side of a float compare, which decides the block layout.
        if (!(m_Direction.m_Pera->getTurnRate() != 0.0f)) {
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

// Makes `part` a copy of `value`, marking its owner changed first.
template <class T>
static inline void CopyAccessShape(collision::hit::ShapeObj* part, const T& value) {
    part->MarkChanged();
    part->ClearShape();
    new (part->m_Shape) T(value);
    part->m_ShapeKind = collision::hit::ShapeKindOf<T>::value;
    part->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<T>::s_Instance;
}

// Marks the owner of `part` for registering again, then sets its group.
static inline void SetAccessGroup(collision::hit::ShapeObj* part, u32 group) {
    if (part->m_Owner != nullptr) {
        part->m_Owner->m_Dirty = true;
    }
    part->m_Group = group;
}

// Marks the owner of `part` for registering again, then sets the groups it collides with.
static inline void SetCollideMask(collision::hit::ShapeObj* part, u32 mask) {
    if (part->m_Owner != nullptr) {
        part->m_Owner->m_Dirty = true;
    }
    part->m_CollideMask = mask;
}

template <class T>
static inline void PrepareAccessShape(collision::object::ObjRoot* const& hitRoot, const T& value) {
    if (!hitRoot->FindShape("access")->m_Active) {
        collision::object::ObjRoot* root = hitRoot;
        std::string name("access");
        collision::hit::ShapeObj* created = new collision::hit::ShapeObj;
        CopyAccessShape(created, value);
        std::unique_ptr<collision::hit::ShapeObj> obj(created);
        collision::hit::ShapeObj* added = root->m_Shapes.AddShape(std::move(obj));
        root->m_Changed = true;
        added->m_Name.assign(name.data(), name.size());
        added->m_Owner = root;
        root->m_Dirty = true;
        added->SetGroup(0);
        added->m_CollideMask = 0;
    } else {
        collision::hit::ShapeObj* part = hitRoot->FindShape("access");
        // FAKE: one more instruction for the store pair pass, which keeps the cylinder's radius and height apart.
        FAKE_BARRIER();
        CopyAccessShape(part, value);
    }
}

// Sets the access box from `shape` (m_AccessSize, m_AccessOffsetPos) and makes the "access" part:
// a box (YAOBB) when `box`, else a cylinder for a round base or an ellipse. The part is put in
// group 0x80, collides with group 1 and reacts to nothing; without an access state it stays off.
// 0x7100414b58
void Chr::setupAccessShape(const AccessShape& shape, bool box) {
    m_AccessSize.Set(shape.size[0], shape.size[1], shape.size[2]);
    m_AccessOffsetPos.Set(shape.offset[0], shape.offset[1], shape.offset[2]);
    collision::object::ObjRoot* const& root = reinterpret_cast<collision::object::ObjRoot* const&>(m_HitShape);
    if (box) {
        collision::shape::YAOBB yaobb;
        yaobb.extent = math::Vec3(m_AccessSize.get_x() * 0.5f, m_AccessSize.get_y() * 0.5f, m_AccessSize.get_z() * 0.5f);
        yaobb.matrix = math::Mtx43::MakeTranslation(m_AccessOffsetPos + math::Vec3(0.0f, m_AccessSize.get_y() * 0.5f, 0.0f));
        PrepareAccessShape(root, yaobb);
    } else if (!(m_AccessSize.get_z() != m_AccessSize.get_x() && m_AccessSize.get_z() != 0.0f)) {
        collision::shape::AACylinder cyl;
        cyl.radius = shape.size[0] * 0.5f;
        cyl.height = shape.size[1];
        cyl.center = m_AccessOffsetPos;
        PrepareAccessShape(root, cyl);
    } else {
        collision::shape::Ellipse ellipse;
        ellipse.radiusX = shape.size[0] * 0.5f;
        ellipse.height = shape.size[1];
        ellipse.radiusZ = shape.size[2] * 0.5f;
        ellipse.matrix = math::Mtx43::MakeTranslation(m_AccessOffsetPos);
        PrepareAccessShape(root, ellipse);
    }
    SetAccessGroup(root->FindShape("access"), 0x80);
    SetCollideMask(root->FindShape("access"), 1);
    root->FindShape("access")->m_HitIndices[3] = 0;
    if (m_Access == nullptr) {
        root->FindShape("access")->m_Enabled = false;
    }
    refreshHitShape();
}

// Moves what follows the character to its place (slot 12; the name chr.h gave it): the sound actor
// (and the model's sound signal, told its actor), the sound triggers and the model's transform
// nodes (translation, scale, rotation, order and pivot); a paper model's flip follows the sign of
// the direction's flip. The "!"/"?" balloon is turned to the camera and placed over the head, and dropped
// when its time is up; a trailing tail runs last.
// 0x7100415204
void Chr::updateShadow() {
    f32 flipScale = m_ImageFlip ? -m_Direction.m_FlipScale : m_Direction.m_FlipScale;
    f32 dirScale = m_Direction.m_FlipDir;
    math::Vec3 pos = m_Position + m_DispOffsetPos + m_SubOffsetPos;
    base::Model* model = m_ModelLoads.m_Model.get();
    math::Vec3 modelScale = m_ModelScale;
    math::Vec3 scale = m_Scale;
    math::Vec3 fallRot = *reinterpret_cast<const math::Vec3*>(&m_FallAngle);
    math::Vec3 rot = m_Rot;
    math::Vec3 rotCenter = -m_RotCenter;
    math::Vec3 rot2 = m_2ndRot;
    s32 rotOrder = m_RotOrder;
    snd::Actor* actor = m_SoundActor.Get<snd::Actor>();
    if (actor != nullptr) {
        actor->SetPos(pos.get_x(), pos.get_y(), pos.get_z());
        if (!model->m_Objs.empty() && model->m_Objs[model->m_CurrentObj] != nullptr) {
            snd::Handle signal = model->m_SoundSignal;
            if (snd::SoundSignal* sig = signal.Get<snd::SoundSignal>()) {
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
    f32 flip = flipScale * dirScale;
    f32 scaleX = dirScale * totalScale.get_x();
    math::Vec3 totalRot = fallRot + rot;
    if (m_Wind != nullptr) {
        totalRot._v = vaddq_f32(totalRot._v, m_Wind->m_Offset._v);
    }
    math::Vec3 finalScale(scaleX, totalScale.get_y(), dirScale * (flip * totalScale.get_z()));
    base::Srt& srt = model->getSrt();
    srt.m_Pos->set(pos);
    srt.m_Scale->set(finalScale);
    srt.m_Rotate1->set(totalRot);
    srt.m_Rotate2->set(rot2);
    srt.m_RotateOffset->set(rotCenter);
    if (gfx::SrtOrderRotateVec3* rotate = srt.m_Rotate1; rotate->m_AxisOrder != rotOrder) {
        rotate->m_AxisOrder = rotOrder;
        *rotate->m_OwnerDirty = true;
    }
    if (gfx::SrtOrderRotateVec3* rotate = srt.m_Rotate2; rotate->m_AxisOrder != rotOrder) {
        rotate->m_AxisOrder = rotOrder;
        *rotate->m_OwnerDirty = true;
    }
    m_ModelLoads.setFlip(flip < 0.0f);
    if (m_EmotionBalloon.m_Effect.isValid()) {
        f32 height = m_RenderHeight;
        math::Vec3 basePos = m_Position;
        math::Vec3 balloonOffset = m_TalkableIconOffset;
        f32 camAngle = m_ModelLoads.m_Model.get()->getCameraAngle();
        if (m_EmotionBalloon.m_Effect.isValid()) {
            math::Mtx43 mtx;
            mtx.SetRotate(math::Vec3(0.0f, nn::util::DegreeToRadian(360.0f - camAngle), 0.0f));
            eft::Effect* effect = m_EmotionBalloon.m_Effect.m_Effect;
            mtx._m.val[3] = effect->m_Emitters[0]->m_Translate->m_Vec;
            for (u32 i = 0; i < effect->m_EmitterCount; i++) {
                if (eft::Emitter* emitter = effect->getEmitter(i)) {
                    emitter->m_IsDirty = true;
                    emitter->m_IsMatrixSet = true;
                    emitter->m_WorldMatrix = mtx;
                    emitter->m_IsIdentity = emitter->isIdentity();
                }
            }
        }
        if (m_EmotionBalloon.m_Effect.isValid()) {
            eft::Effect* effect = m_EmotionBalloon.m_Effect.m_Effect;
            basePos.set_y(height + basePos.get_y());
            math::Vec3 balloonPos = balloonOffset + basePos;
            for (u32 i = 0; i < effect->m_EmitterCount; i++) {
                if (eft::Emitter* emitter = effect->getEmitter(i)) {
                    emitter->m_Translate->set(balloonPos);
                }
            }
        }
        UpdateEmotionBalloon(&m_EmotionBalloon);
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

// The constructors of the members of Chr that wld/chr/chr.h (694 units) declares without one, on structs of the
// same layout.
// FAKE: in-place stand-ins for those constructors (docs/FAKES.md): what Chr's constructor stores for them.

// Direction: a paper model that turns normally.
static inline Direction MakeDirection() {
    static const f32 s_DefaultAngles[6] = {150.0f, 210.0f, 330.0f, 30.0f, 180.0f, 0.0f};
    Direction d;
    d.m_PeraType = PeraType_Normal;
    d.m_PrevPeraType = PeraType_Normal;
    d.m_Side = 0;
    d.m_Flags = 0;
    d.m_TargetAngle = 0.0f;
    d.m_TargetOffset = 0.0f;
    std::memcpy(d.pad_18, s_DefaultAngles, sizeof(s_DefaultAngles));
    d.m_Angle = 0.0f;
    d.m_CorrectAngle = 45.0f;
    d.m_BaseAngle = 0.0f;
    d.m_FlipScale = 1.0f;
    d.m_FlipDir = 1.0f;
    d.m_Dir = 0.0f;
    d.m_CheckFront = false;
    d.m_FrontOnly = false;
    d.m_StopTurn = false;
    d.m_FixFrontAngle = 0.0f;
    d.m_ViewSide = 1.0f;
    d.m_CorrectAngleMax = 180.0f;
    d.m_Calc = &Direction::calcNormal;
    d.m_Started = false;
    d.m_FrameCount = 0.0f;
    d.m_FrameStep = 0.0f;
    d.m_BaseFlipDir = 1.0f;
    d.m_BaseFlipScale = 1.0f;
    d.m_SideChanged = false;
    d.m_Pera.reset();
    return d;
}

// PrBase (Chr + 0x928).
struct PrBaseInit {
    PrBaseInit() {
        m_Curve = 0;
        m_OnlyX = false;
        m_UseCos = false;
        m_Ended = false;
    }

    std::vector<gfx::models::DefaultObj*> m_Models;
    std::vector<PrBase::Bone> m_Bones;
    f32 m_Time = 0.0f;
    f32 m_Speed = 23.0f;
    f32 m_Duration = 30.0f;
    s32 m_Curve;
    f32 m_PowerX = 8.0f;
    f32 m_PowerZ = 4.0f;
    bool m_OnlyX;
    bool m_UseCos;
    bool m_Ended;
};
static_assert(sizeof(PrBaseInit) == sizeof(PrBase), "PrBaseInit layout");

// The flags (Chr + 0x978, up to m_FollowFlags; the struct they are in is not mapped).
struct FlagsInit {
    bool m_WasPeraEnd = false;  // 0x00
    s32 m_Unk4 = 0;             // 0x04
    bool m_Unk8 = false;        // 0x08
    u32 m_Flags[6] = {};        // 0x0c: m_StatusFlags to m_ReactionFlags
    u32 m_FollowFlags = 1;      // 0x24
};
static_assert(sizeof(FlagsInit) == 0x28, "FlagsInit layout");

// Bound (Chr + 0xa10).
struct BoundInit {
    explicit BoundInit(Chr* chr) : m_Chr(chr) {}

    Chr* m_Chr;
    math::Vec3 m_Vecs[4];                // 0x10
    f32 m_Unk50[7] = {};                 // 0x50: speedY, speed, dir and time among them
    f32 m_Rates[2] = {0.07f, 0.07f};     // 0x6c
    f32 m_Unk74[7] = {};                 // 0x74
    f32 m_Scales[3] = {1.0f, 1.0f, 1.0f};  // 0x90: gravity, damping, bounce
};
static_assert(sizeof(BoundInit) == sizeof(Bound), "BoundInit layout");

// The counts of the player's actions (Chr + 0xab0).
struct PlayerActionInit {
    bool m_Enabled = false;
    s32 m_Counts[3] = {};
    f32 m_Limits[3] = {10.0f, 20.0f, 10.0f};
    f32 m_Timers[3] = {};
    f32 m_LastDir = 0.0f;
    bool m_Held[3] = {false, false, false};
};
static_assert(sizeof(PlayerActionInit) == 0x30, "PlayerActionInit layout");

// Constructs the swing and the flags; the value of m_FollowFlags.
static inline u32 InitFlags(Chr* chr) {
    new (&chr->m_PrBaseLists) PrBaseInit;
    new (&chr->m_WasPeraEnd) FlagsInit;
    return 1;
}

// Clears the damage event, then constructs the bound and the action counts; the value of m_CamTarget.
static inline std::nullptr_t InitActions(Chr* chr) {
    chr->m_DamageEventStarted = false;
    chr->m_DamageEventCount = 0;
    chr->m_DamageEvent.reset();
    chr->m_DamageHitChr.reset();
    new (chr->m_BoundBuffer) BoundInit(chr);
    new (&chr->m_GetPlayerAction) PlayerActionInit;
    return nullptr;
}

// Builds a character for `owner` (its update and draw hooks) with the model data `data`: the
// parameters, the model loads, the model (made on the scene object when there is one), the hit
// shape object named "unnamed", the camera target, the tail and the sync bones. The idle timer starts
// at a random frame in [0, 60).
// 0x710040f238
Chr::Chr(Owner* owner, void* data)
    // FAKE: Object(HANDLE_TYPE_WORLD) in main (docs/FAKES.md): the handle part is made first, then copied onto
    // itself, because wld/handle.h's Object has only the default constructor.
    : Object((::util::ConstructHandlePtr(static_cast<Object*>(this), HANDLE_TYPE_WORLD), static_cast<Object&>(*this))),
      m_Owner(owner),
      m_UpdateEnabled(false),
      m_MapMesh(),
      m_SyncBones(nullptr),
      m_Name{},
      m_ExistState(3),
      m_ModelLoads(static_cast<gfx::SceneObj*>(data)),
      m_Direction(MakeDirection()),
      m_FollowFlags(InitFlags(this)),
      m_Jump{false, false, {}, 0.0f, nullptr, 1.0f},
      m_CamTarget(InitActions(this)),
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
      m_HidingSE(true),
      m_ForceDir(false),
      m_HitMapDisabled(false),
      m_StateReady(false),
      m_Visible(true),
      m_HouseOut(true),
      m_ForceShowEffect(false),
      m_DisableDistanceHide(false),
      m_DistanceHidden(false),
      pad_c81(0),
      m_DistErased(false),
      m_FollowHidden(false),
      m_Wind(),
      m_Pera(nullptr),
      m_Footprints(),
      pad_ca0{},
      m_UnkCAC(false),
      m_SoundTrigger(),
      m_SoundAction(),
      m_UseWorkCount(false),
      pad_cd1{},
      m_LockLook(false),
      m_LockLookPos(),
      m_LockLookTarget(),
      m_WasWalkSpeed(false),
      m_WasFlowAttr(false),
      m_EffectMtx(),
      m_LoopEffectAttr(""),
      m_EffectLctName(""),
      m_BlendFrame(0.0f),
      m_BlendDuration(0.0f),
      m_BlendCh(7),
      m_CheckGroundShadow(false),
      m_OverrideMaterialSet(false),
      m_Ride(nullptr),
      pad_de8(0),
      m_Ridden(false),
      m_FollowUpdated(false),
      m_RideFadeOut(false),
      m_Riders{},
      m_TalkAnim(nullptr),
      m_HitMoveReaction(0),
      m_BomBreath(false),
      m_BomBreathTimer(0.0f),
      m_BomBreathEffect() {
    gfx::SceneObj* scene = m_ModelLoads.m_Scene;
    if (scene != nullptr) {
        base::Model* model = new base::Model(scene);
        scene->addUpdateObj(model);
        static_cast<::util::HandleBase&>(m_ModelLoads.m_Model) = ::util::Handle<base::Model>(model, ::util::Handle<base::Model>::SetTag());
    }

    if (m_HitShape == nullptr) {
        m_HitShape = reinterpret_cast<HitShape*>(g_Wld->m_ShapeObjManager->createObj());
    }
    m_FollowsHit = false;
    m_MoveByOwner = false;
    reinterpret_cast<collision::object::ObjRoot*>(m_HitShape)->m_User = this;
    std::string_view name("unnamed");
    m_HitShape->name.assign(name.data(), name.size());

    // FAKE: `new Target` in main, whose constructor registers it (docs/FAKES.md).
    void* targetStorage = operator new(sizeof(Target));
    ::util::ConstructHandlePtr(targetStorage, HANDLE_TYPE_WORLD);
    Target* target = new (targetStorage) Target;
    target->m_Chr = this;
    m_CamTarget.reset(target);

    Tail* tail = CreateTail(this);
    Tail* oldTail = m_Tail;
    m_Tail = tail;
    delete oldTail;

    m_Footprints.reset(CreateFootprints(this));

    std::uniform_real_distribution<f32> dist(0.0f, 60.0f);
    m_BomBreathTimer = dist(math::g_RandomEngine);
}

// Tears the character down: stops its animation-script context, fades its effects out, releases
// its sound actor and triggers, takes its hit shape and collision meshes out of their managers,
// then destroys the members in reverse order and the parameters.
// 0x710040ffa0
inline EmotionBalloon::~EmotionBalloon() {
    if (m_Effect.isValid()) {
        eft::g_Manager->fadeEffect(m_Effect.m_Effect);
        m_Effect.m_Effect = nullptr;
    }
}

inline DamageEventContext::~DamageEventContext() {
    if (get() != nullptr) {
        as::g_Manager->stopContext(*this, true);
    }
}

Chr::~Chr() {
    if (m_HitObj != nullptr) {
        operator delete(m_HitObj);
        m_HitObj = nullptr;
    }
    if (m_GroundInfo != nullptr) {
        operator delete(m_GroundInfo);
        m_GroundInfo = nullptr;
    }
    m_CamTarget.reset();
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
        delete[] m_Works;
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
    TalkAnim* talk = m_TalkAnim;
    m_TalkAnim = nullptr;
    delete talk;
#pragma clang loop unroll(full)
    for (s32 i = 31; i >= 0; --i) {
        Ride* rider = m_Riders[i];
        m_Riders[i] = nullptr;
        delete rider;
    }
    Ride* ride = m_Ride;
    m_Ride = nullptr;
    delete ride;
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

// Picks the reaction of the hit `data` (slot; the name chr.h gave it): the hammer
// and the spin hammer, the access part (talk or check in front of Mario), the shell, the hammer
// shake, Bobbery's blasts, the breaths and the wind, the hip attack shake and impact, then the
// player's jumps and the party's touches by the character's flags. The reaction goes to
// info->m_Group (HitInfo + 0x14). With `react` (EntryHit's argument) only an enemy may keep it.
// 0x710041910c
void Chr::checkHit(void* data, bool react) {
    collision::hit::HitInfo* info = static_cast<collision::hit::HitInfo*>(data);
    collision::hit::ShapeObj* other = info->m_Other;
    Chr* otherChr = (other != nullptr && other->m_Owner != nullptr)
                        ? static_cast<Chr*>(other->m_Owner->m_User)
                        : nullptr;
    collision::hit::ShapeObj* self = info->m_Self;
    fld::player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
    fld::npc::Npc* npc = DynamicCast<fld::npc::Npc>(this);
    fld::mobj::Mobj* mobj = DynamicCast<fld::mobj::Mobj>(this);
    bool otherIsPlayer = otherChr != nullptr && DynamicCast<fld::player::Player>(otherChr) != nullptr;
    bool otherIsNotParty = otherChr == nullptr || DynamicCast<fld::party::Party>(otherChr) == nullptr;

    bool canCheckPlayerJump = true;
    if (mario->m_YoshiFlyEndValue > 0.0f) {
        canCheckPlayerJump = false;
    } else if (mario->m_StateManager->m_Current != nullptr) {
        canCheckPlayerJump = mario->m_StateManager->m_Current->m_Id != fld::player::STATE_YOSHI_FLYING;
    }

    if (otherChr == mario &&
        fld::player::g_Manager->m_Param->isAccessHit(static_cast<fld::player::Player*>(otherChr), this)) {
        collision::hit::ShapeObj* shape = info->m_Self;
        if (shape != nullptr && shape->m_Owner != nullptr &&
            fld::player::g_Manager->m_Param->isActionBalloon(shape->m_Owner->m_Name.c_str())) {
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
        if (!fld::player::g_Manager->m_Param->isAccessHit(mario, this)) {
            return false;
        }
        // FAKE: the same pointer again (docs/FAKES.md): main keeps the balloon type's test, whose
        // two arms do the same.
        fld::player::Player* player = mario;
        if (m_Access != nullptr && (m_Access->balloonSubType == 1 || m_Access->balloonSubType == 2)) {
            player = reinterpret_cast<fld::player::Player*>(
                __builtin_annotation(reinterpret_cast<uintptr_t>(mario), "fake"));
        }
        f32 faceAngle = player->getFaceAngle();
        f32 camAngle = mario->m_ModelLoads.m_Model->getCameraAngle();
        f32 worldAngle = faceAngle + camAngle;
        f32 rad = nn::util::DegreeToRadian(worldAngle);
        f32 s = std::sin(rad);
        f32 c = std::cos(rad);
        math::Vec3 marioFront(nn::util::neon::VectorSetLanes(c * 0.0f - s, 0.0f, s * 0.0f + c));
        math::Vec3 marioPos = mario->m_Position + marioFront;
        f32 angleTo = math::AngleABf(marioPos, math::Vec3(m_Position));
        f32 diff = std::fabs(math::CompareAngle(worldAngle, angleTo));
        f32 limit = m_AccessAngle > 0.0f ? m_AccessAngle : mario->m_AccessAngle;
        return diff < limit;
    };

    std::string_view selfName = self->m_Name;
    std::string_view otherName;
    // FAKE: the name's length again (docs/FAKES.md): main passes the size, not the constant 9, to
    // the "koura_hit" compare, which stays a call.
    size_t otherLen = 0;
    if (selfName == "access" && other != nullptr && std::string_view(other->m_Name) == "." && accessFront) {
        if (fld::player::g_Manager->m_Param->isAccessHit(mario, this)) {
            info->m_Group = 12;
        }
    } else if (selfName == "hammer_kaiten") {
        info->m_Group = 2;
    } else if (selfName == "access" && other != nullptr && std::string_view(other->m_Name) == "." && !accessFront) {
        if (checkAccess()) {
            info->m_Group = 12;
        }
    } else if (selfName == "hammer") {
        info->m_Group = 2;
    } else if (other != nullptr && (otherName = std::string_view(other->m_Name),
                                    otherLen = __builtin_annotation(otherName.size(), "fake"), otherName == "hammer")) {
        info->m_Group = 15;
    } else if (other != nullptr && otherName == "hammer_shake") {
        if (m_ReactionFlags & 0x20000) {
            info->m_Group = 17;
        }
    } else if (other != nullptr && otherName.size() == 9 &&
               std::memcmp(otherName.data(), "koura_hit", otherLen) == 0) {
        u32 selfGroup = self->m_Group;
        if ((m_ReactionFlags & 0x4000000) || selfGroup == 0x200) {
            info->m_Group = 26;
            if (otherIsPlayer) {
                if (fld::party::Party* party = DynamicCast<fld::party::Party>(otherChr)) {
                    if (selfGroup != 0x200) {
                        party->m_KouraHitChr.reset();
                        party->m_KouraHitChr.set(this);
                    }
                }
            }
        }
    } else if (other != nullptr && otherName == "hammer_kaiten") {
        const wld::col::hammerHitResult* res = info->GetResult<wld::col::hammerHitResult>();
        if (res != nullptr && res->isDamage && !res->isShake && (m_ReactionFlags & 0x40000)) {
            info->m_Group = 18;
        } else {
            info->m_Group = 15;
        }
    } else if (other != nullptr && otherName == "hammer_damage") {
        info->m_Group = 15;
    } else if (other != nullptr && otherName == "hammer_impact") {
        if (m_ReactionFlags & 0x10000) {
            info->m_Group = 16;
        }
    } else if (other != nullptr && IsEqual(other->m_Name, "wind_hit")) {
        if ((m_ReactionFlags & 0x10000000) || self->m_Group == 0x200) {
            info->m_Group = 28;
        }
    } else if (other != nullptr && IsEqual(other->m_Name, "blast_hit")) {
        if ((m_ReactionFlags & 0x20000000) || self->m_Group == 0x200) {
            info->m_Group = 29;
        }
    } else if (other != nullptr &&
               (IsEqual(other->m_Name, "breath_hit") || IsEqual(other->m_Name, "breath_hit_nemoto"))) {
        if ((m_ReactionFlags & 0x2000000) || self->m_Group == 0x200) {
            info->m_Group = 25;
        }
    } else if (other != nullptr && IsEqual(other->m_Name, "hipattack_shake")) {
        if (m_ReactionFlags & 0x800000) {
            info->m_Group = 23;
        }
    } else if (other != nullptr && IsEqual(other->m_Name, "hipattack_impact")) {
        if (m_ReactionFlags & 0x400000) {
            info->m_Group = 22;
        }
    } else if (self->m_Group == 0x200) {
        if (!isVisible() || !isHouseOut()) {
            return;
        }
        if (otherChr == mario && fld::player::g_Manager->m_Param->isActionBalloon(self->m_Name.c_str())) {
            info->m_Group = 13;
        }
    } else {
        u32 group = self->m_Group;
        if ((m_ReactionFlags & 0x200000) && group != 8 && group != 0x800 && otherChr == mario) {
            bool koopa = mario->m_Koopa2D;
            fld::player::PlayerStateManager* states = mario->getStateManager();
            if (koopa) {
                auto* st = states->m_Current;
                if (st != nullptr && st->m_Id == fld::player::STATE_HIP_ATTACK) {
                    const fld::player::state::HipAttack* hip = static_cast<const fld::player::state::HipAttack*>(
                        states->m_States[fld::player::STATE_HIP_ATTACK].get());
                    s32 step = hip->m_Step;
                    if (step == 1 || step == 2 || (step == 3 && hip->m_Time <= 50)) {
                        info->m_Group = 21;
                        goto post_reaction;
                    }
                }
            } else {
                auto* st = states->m_Current;
                if (st != nullptr && st->m_Id == fld::player::STATE_HIP_ATTACK && (mario->m_StatusFlags & STATUS_FALL)) {
                    info->m_Group = 21;
                    goto post_reaction;
                }
            }
        }
        if ((m_ReactionFlags & 0x400) && otherChr != nullptr && (otherChr->m_StatusFlags & STATUS_FALL)) {
            if (npc != nullptr && otherIsPlayer) {
                goto post_reaction;
            }
            bool notNpcJump = npc == nullptr || otherIsNotParty;
            if (!notNpcJump && !canCheckPlayerJump) {
                goto post_reaction;
            }
            if (!notNpcJump) {
                info->m_Group = (otherChr->m_Position.get_y() > m_Position.get_y()) ? 10 : 2;
                if (mario->m_Flags->action & 0x10000) {
                    info->m_Group = 2;
                } else if (mario->isPlaneModeAll()) {
                    info->m_Group = 2;
                }
            } else {
                if (mobj == nullptr || otherIsNotParty ||
                    !(mario->m_Flags->action & fld::player::ACTION_PARTY_NO_CALL)) {
                    info->m_Group = 10;
                } else {
                    info->m_Group = 2;
                }
            }
            goto post_reaction;
        }
        if ((m_ReactionFlags & 0x800) && otherChr != nullptr && (otherChr->m_StatusFlags & STATUS_JUMP)) {
            const collision::result::ResultMeshHit* mesh = info->GetResult<collision::result::ResultMeshHit>();
            math::Vec3 normal = mesh != nullptr ? mesh->normal : math::Vec3(0.0f, 0.0f, 0.0f);
            f32 ny = normal.get_y();
            if (collision::dbg::g_DebugFlag.m_08c > ny) {
                info->m_Group = 11;
                goto post_reaction;
            }
        }
        if (info->m_Group == static_cast<u32>(-1)) {
            info->m_Group = 2;
        }
    }

post_reaction:
    if (react) {
        fld::npc::Npc* hitNpc = dynamic_cast<fld::npc::Npc*>(this);
        if (hitNpc == nullptr) {
            info->m_Group = static_cast<u32>(-1);
        } else if (!hitNpc->m_IsEnemy || !fld::player::g_MoveWork.unk_10f) {
            info->m_Group = static_cast<u32>(-1);
        }
    } else if (mario->m_SystemCtrl->onDownDokan) {
        fld::npc::Npc* selfNpc = dynamic_cast<fld::npc::Npc*>(this);
        if (selfNpc != nullptr && otherChr == mario && selfNpc->m_IsEnemy &&
            mario->m_Position.get_y() > selfNpc->m_Position.get_y()) {
            info->m_Group = static_cast<u32>(-1);
        }
        if (otherChr != nullptr) {
            fld::npc::Npc* otherNpc = dynamic_cast<fld::npc::Npc*>(otherChr);
            if (otherNpc != nullptr && mario == this && otherNpc->m_IsEnemy &&
                mario->m_Position.get_y() > otherNpc->m_Position.get_y()) {
                info->m_Group = static_cast<u32>(-1);
            }
        }
    }
}

// MatrixInverse4x3 in the statement order main has here (the copy in gfx/lct/locator.cpp).
static inline float32x4x4_t MatrixInverse4x3Mesh(float32x4x4_t m) {
    float32x4_t r1_yzxw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t r0_r1 = vmulq_f32(m.val[0], r1_yzxw);
    float32x4_t r2_zxyw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t p0 = vmulq_f32(r0_r1, r2_zxyw);
    float32x4_t r1_zxyw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t r2_yzxw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    // FAKE: FAKE_VALUE_FP (docs/FAKES.md): rank r0 after r1_zxyw so Reassociate keeps r1_zxyw * r0.
    float32x4_t r0 = m.val[0];
    FAKE_VALUE_FP(r0);
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), r2_yzxw);
    float32x4_t detTerm = vsubq_f32(p0, p1);
    float32x2_t detPair = vpadd_f32(vget_low_f32(detTerm), vget_high_f32(detTerm));
    float32x2_t det2 = vadd_f32(detPair, vdup_lane_f32(detPair, 1));
    float32x4_t det4 = vdupq_lane_f32(det2, 0);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t rcpStep2 = vrecpsq_f32(rcp, det4);
    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    rcp = vmulq_f32(rcp, rcpStep2);

    float32x4x4_t t;
    nn::util::neon::MatrixTranspose4x3(&t, r0, m.val[1], m.val[2]);
    float32x4_t t1_yzxw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t2_zxyw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0_mul = vmulq_f32(t1_yzxw, t2_zxyw);
    float32x4_t t2_yzxw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t1_zxyw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0 = vfmsq_f32(c0_mul, t2_yzxw, t1_zxyw);
    float32x4_t row0 = vmulq_f32(rcp, c0);

    float32x4_t t0_zxyw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c1_mul = vmulq_f32(t2_yzxw, t0_zxyw);
    float32x4_t t0_yzxw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t c1 = vfmsq_f32(c1_mul, t0_yzxw, t2_zxyw);
    float32x4_t row1 = vmulq_f32(rcp, c1);

    float32x4_t c2_mul = vmulq_f32(t1_zxyw, t0_yzxw);
    float32x4_t c2 = vfmsq_f32(c2_mul, t1_yzxw, t0_zxyw);
    float32x4_t row2 = vmulq_f32(rcp, c2);
    float32x4_t tr = m.val[3];
    float32x4_t row3 = vmulq_laneq_f32(vnegq_f32(row0), tr, 0);
    row3 = vfmsq_laneq_f32(row3, row1, tr, 1);
    row3 = vfmsq_laneq_f32(row3, row2, tr, 2);

    float32x4x4_t inverse;
    inverse.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero));
    inverse.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero));
    inverse.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero));
    inverse.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
    return inverse;
}

// A copy of a shape of the data.
// FAKE: stands for CBShapeData::Shape's copy constructor, as in wld/fld/col/manager.cpp (docs/FAKES.md): main copies
// every member but the index, which the implicit copy does not do.
struct ShapeCopy {
    ShapeCopy(const CBShapeData::Shape& o)
        : m_Aabb(o.m_Aabb), m_Obb(o.m_Obb), m_Hull(o.m_Hull), m_Mark(o.m_Mark), m_Attribute(o.m_Attribute),
          m_Group(o.m_Group), m_Name(o.m_Name) {}
    CBShapeData::Aabb* m_Aabb;
    CBShapeData::Obb* m_Obb;
    ConvexHull* m_Hull;
    u32 m_Index;
    u8* m_Mark;
    u64* m_Attribute;
    u16* m_Group;
    std::string m_Name;
};
static inline ShapeCopy GetObb(const CBShapeData& shapes, u64 i) {
    const CBShapeData::Shape& s = shapes.GetObb(i);
    return s;
}
static inline ShapeCopy GetAabb(const CBShapeData& shapes, u64 i) {
    const CBShapeData::Shape& s = shapes.GetAabb(i);
    return s;
}

// A debug draw of the map mesh that compiles to nothing; only the copy of the pointer is left.
static inline void DrawMesh(std::shared_ptr<collision::mesh::MeshData>) {}

// Draws the map mesh in a colour of its own, made from the character's address (debug build only).
static inline void DrawMapMesh(Chr* chr) {
    dbg::DrawManager* draw = dbg::g_DrawManager;
    std::minstd_rand rng(static_cast<u32>(reinterpret_cast<uintptr_t>(chr)));
    std::uniform_real_distribution<f32> dist(0.0f, 1.0f);
    f32 r = dist(rng);
    f32 g = dist(rng);
    f32 b = dist(rng);
    draw->m_Style->m_Color = math::Vec4(r, g, b, 1.0f);
    draw->m_Style->m_Segments = 1;
    DrawMesh(chr->m_MapMesh);
    dbg::g_DrawManager->m_Style->m_Segments = 3;
}

// Whether the shape takes part: its owner (if any) and the shape itself are switched on.
static inline bool IsShapeActive(const collision::hit::ShapeObj* shape) {
    return (shape->m_Owner == nullptr || reinterpret_cast<const HitShape*>(shape->m_Owner)->isEnabled()) &&
           shape->m_Enabled && shape->m_Active;
}

// Places the collision data's boxes (the AABBs and OBBs without a mark) by the character's matrix.
static inline void UpdateShapes(const nn::util::MatrixRowMajor4x3fType& mtx,
                                const nn::util::MatrixRowMajor4x3fType& world, CBShapeData& shapes) {
    math::Vec3 axisX(world._m.val[0]);
    math::Vec3 axisY(world._m.val[1]);
    math::Vec3 axisZ(world._m.val[2]);
    for (u32 i = 0; i < shapes.CountAabbs(); i++) {
        ShapeCopy shape = GetAabb(shapes, i);
        if (*shape.m_Mark == 0xff) {
            CBShapeData::Aabb* aabb = shape.m_Aabb;
            // FAKE: m_Center is a Float3 in c_b_shape_data.h (wide); main stores the whole vector.
            *reinterpret_cast<math::Vec3*>(&aabb->m_Center) = reinterpret_cast<const math::Mtx43&>(mtx).Transform(math::Vec3(*reinterpret_cast<const nn::util::Vector3f*>(&aabb->m_Extent)));
        }
    }
    for (u32 i = 0; i < shapes.CountObbs(); i++) {
        ShapeCopy shape = GetObb(shapes, i);
        if (*shape.m_Mark == 0xff) {
            CBShapeData::Obb* obb = shape.m_Obb;
            obb->m_Translate = math::Vec3(0.0f, 0.0f, 0.0f);
            float32x4_t row0 = mtx._m.val[0];
            float32x4_t row1 = mtx._m.val[1];
            float32x4_t extent = obb->m_Extent._v;
            float32x4_t sum = vfmaq_laneq_f32(vmulq_laneq_f32(row0, extent, 0), row1, extent, 1);
            sum = vfmaq_laneq_f32(sum, mtx._m.val[2], extent, 2);
            math::Vec3 center(vaddq_f32(mtx._m.val[3], sum));
            obb->m_Axes[0] = axisX;
            obb->m_Axes[1] = axisY;
            obb->m_Axes[2] = axisZ;
            // FAKE: as the AABB centre above.
            *reinterpret_cast<math::Vec3*>(&obb->m_Center) = center;
        }
    }
}

// Carries the character along with the mesh it stands on: by the mesh's move, or by its matrix when it turned.
static inline void MoveWithGround(Chr* chr, GroundInfoEx* ground, bool prevResolved) {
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
        math::Vec3 origin(mesh->m_Origin.get_x(), mesh->m_Origin.get_y(), mesh->m_Origin.get_z());
        float32x4x4_t invMatrix = mesh->m_InvMatrix._m;
        bool transformed = mesh->m_IsTransformed;
        auto vecNeq = [](float32x4_t a, float32x4_t b) {
            return a[0] != b[0] || a[1] != b[1] || a[2] != b[2];
        };
        bool hasMatrix = ground->hasMatrix;
        bool originChanged = ground->pos.get_x() != origin.get_x() || ground->pos.get_y() != origin.get_y() ||
                             ground->pos.get_z() != origin.get_z();
        bool mtxChanged = vecNeq(ground->matrix._m.val[0], invMatrix.val[0]) ||
                          vecNeq(ground->matrix._m.val[1], invMatrix.val[1]) ||
                          vecNeq(ground->matrix._m.val[2], invMatrix.val[2]) ||
                          vecNeq(ground->matrix._m.val[3], invMatrix.val[3]);
        bool moves = originChanged ? !prevResolved : false;
        bool turned = (hasMatrix | transformed) ? mtxChanged : false;
    if (turned) {
            float32x4x4_t relMtx = invMatrix;
            if (hasMatrix) {
                nn::util::neon::MatrixTranspose4x3(&relMtx, ground->matrix._m.val[0], ground->matrix._m.val[1],
                                                   ground->matrix._m.val[2]);
                if (transformed) {
                    relMtx = nn::util::neon::MatrixMultiply4x3(relMtx, invMatrix);
                }
            }
            if (!prevResolved) {
                math::Vec3 pos = chr->m_Position - ground->pos;
                pos = math::Vec3(nn::util::neon::VectorTransform(pos._v, relMtx));
                math::Vec3 moved = origin + pos;
                math::Vec3 delta = moved - chr->m_Position;
                chr->m_Position = moved;
                ground->delta = delta;
            }
            if (transformed) {
                ground->hasMatrix = true;
                ground->matrix._m = invMatrix;
            } else {
                ground->hasMatrix = false;
            }
        } else if (moves) {
            math::Vec3 delta = origin - ground->pos;
            chr->m_Position = delta + chr->m_Position;
            ground->delta = delta;
        }
        if (originChanged) {
            ground->pos = origin;
        }
        ground->moving = ground->isResolved;
    } else {
        ground->part = -1;
        ground->moving = ground->isResolved;
    }
}

// Whether the difference of the radii covers the distance of the centres: one sphere lies inside the other.
static inline bool IsSphereInside(const math::Vec3& center, f32 radius, const math::Vec3& other, f32 otherRadius) {
    math::Vec3 diff = other - center;
    f32 inner = (radius - otherRadius) * (radius - otherRadius);
    return diff.LengthSquared() < inner;
}

// Sets the bounding sphere of the "mesh" shape from the map mesh's parts, in the space of `mtx`.
static inline void UpdateMeshSphere(Chr* chr, const nn::util::MatrixRowMajor4x3fType& mtx, bool hidden) {
    collision::hit::ShapeObj* meshShape2 = reinterpret_cast<collision::object::ObjRoot*>(chr->m_HitShape)->FindShape("mesh");
    if (meshShape2->m_Active && meshShape2->m_ShapeKind == 0) {
        meshShape2->MarkChanged();
        if (!hidden && collision::dbg::g_DebugFlag.m_1bc) {
            math::Vec3 center(0.0f, 0.0f, 0.0f);
            f32 radius = 0.0f;
            {
                std::shared_ptr<collision::mesh::MeshData> mapMesh = chr->m_MapMesh;
                if (mapMesh != nullptr) {
                    CCollisionSceneWiiU* scene = mapMesh->m_Scene.get();
                    radius = (scene->m_Mesh.m_Max - scene->m_Mesh.m_Min).Length() * 0.5f;
                    center = scene->m_Mesh.m_Origin + scene->m_Mesh.m_WorldCenter;
                    for (u32 i = 0; i < scene->m_Model.m_MeshCount; i++) {
                        const CMeshWiiU& sub = scene->m_Model.m_Meshes[i];
                        f32 subRadius = (sub.m_Max - sub.m_Min).Length() * 0.5f;
                        math::Vec3 subCenter = sub.m_Origin + sub.m_WorldCenter;
                        if (radius == 0.0f || subRadius == 0.0f || IsSphereInside(center, radius, subCenter, subRadius)) {
                            if (!(radius < subRadius)) {
                                continue;
                            }
                        } else {
                            math::Vec3 diff = subCenter - center;
                            f32 distSq = diff.LengthSquared();
                            subRadius = (radius + subRadius + diff.Length()) * 0.5f;
                            diff.Normalize();
                            if (distSq == 0.0f) {
                                diff = math::Vec3(0.0f, 0.0f, 0.0f);
                            }
                            subCenter._v = (center + diff * (subRadius - radius))._v;
                        }
                        center = subCenter;
                        radius = subRadius;
                    }
                }
            }
            collision::SMesh& smesh2 = meshShape2->GetShape<collision::SMesh>();
            math::Mtx43 inverse(MatrixInverse4x3Mesh(mtx._m));
            math::Vec3 localCenter = inverse.Transform(center);
            smesh2.m_Center.set_x(localCenter.get_x());
            smesh2.m_Center.set_y(localCenter.get_y());
            smesh2.m_Center.set_z(localCenter.get_z());
            smesh2.m_Radius = radius;

            if (reinterpret_cast<const u8*>(&collision::dbg::g_DebugFlag)[0x1b7] != 0) {
                DrawMapMesh(chr);
            }
        }
    }
}

// Moves the character for the frame (slot; the name chr.h gave it): turns it (applyDir), moves the
// ride and the attached models, places the hit shape (and the bounding boxes of its collision
// shape data, CBShapeData's AABBs and OBBs) and runs the sync bones.
// 0x7100411ee8
void Chr::updateMove() {
    if (m_HitMapDisabled) {
        if (m_SyncBones != nullptr && collision::dbg::g_DebugFlag.m_1e1 != 0) {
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
        MoveWithGround(this, ground, prevResolved);
        bool prevHasMatrix = ground->prevHasMatrix;
        u64 unk88 = ground->unk88;
        ground->isResolved = false;
        ground->prevHasMatrix = false;
        ground->unk98 = 0;
        ground->wasHasMatrix = prevHasMatrix;
        ground->unk88 = 0;
        ground->unk90 = unk88;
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
    *reinterpret_cast<u32*>(reinterpret_cast<u8*>(this) + 0x21c) = 0;
    m_GroundFlags = m_DrawFlags;
    m_DrawFlags = 0;
    m_HitChr.assign(nullptr);
    m_HitChrs.clear();

    collision::hit::ShapeObj* meshShape = reinterpret_cast<collision::object::ObjRoot*>(m_HitShape)->FindShape("mesh");
    bool hidden = false;
    if (meshShape->m_Active && meshShape->m_ShapeKind == 0) {
        meshShape->MarkChanged();
        collision::SMesh& smesh = meshShape->GetShape<collision::SMesh>();
        smesh.m_Offset = math::Vec3(-m_Position.get_x(), -m_Position.get_y(), -m_Position.get_z());
        hidden = !IsShapeActive(meshShape);
    }

    m_ForceDir = false;
    const u8 debugHide = collision::dbg::g_DebugFlag.m_1e2;
    if (m_Ridden) {
        cam::Manager* camera = m_ModelLoads.m_Model->m_CamManager;
        applyDir(camera != nullptr && camera->m_ForceUpdatePera, false);
        m_ForceDir = true;
        updateRide();
    }

    // The model's rotation with the character's position.
    nn::util::MatrixRowMajor4x3fType mtx = m_ModelLoads.m_Model.get()->getSrt().m_WorldMatrix;
    mtx._m.val[3] = m_Position._v;

    if (m_SyncBones != nullptr) {
        hidden = hidden || (debugHide & 1) != 0;
        if (!hidden && m_Ride != nullptr && m_Ride->chr.get() != nullptr) {
            updateAttached();
        }
        m_SyncBones->updateVisible(reinterpret_cast<const u8*>(this) + 0x97c, hidden);
        m_SyncBones->update(&mtx, (m_AttributeFlags >> 29) & 1, false);

        UpdateMeshSphere(this, mtx, hidden);
    }

    {
        std::shared_ptr<collision::mesh::MeshData> mapMesh = m_MapMesh;
        if (mapMesh != nullptr) {
            CBShapeData& data = mapMesh->m_Scene->m_ShapeData;
            bool hasShapes = data.m_Aabbs.m_Count + data.m_Obbs.m_Count + data.m_Hulls.m_Count != 0;
            bool isGmap = reinterpret_cast<Chr*>(fld::g_Manager->m_GmapManager->getGmap()) == this;
            bool update = isGmap ? false : hasShapes;
            if (update) {
                UpdateShapes(mtx, m_ModelLoads.m_Model->getSrt().m_WorldMatrix, mapMesh->m_Scene->m_ShapeData);
            }
        }
    }

    m_HitFootMaterials[1] = 0;
    m_ModelName.assign("");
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

    if (chr->m_MoveVec.LengthSquared() > FLT_EPSILON && modeGroup != 2) {
        chr->m_StyleFlags |= 0x20u;
        if (chr->m_WasWalkSpeed != chr->isWalkSpeed()) {
            chr->m_WasWalkSpeed = chr->isWalkSpeed();
            if (chr->m_LoopSEHandle.isValid()) {
                chr->m_LoopSEHandle.Get<snd::Voice>()->Stop(snd::Fade(0.0f), false);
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
            chr->m_LoopSEHandle.Get<snd::Voice>()->Stop(snd::Fade(0.0f), false);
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

// ForEachModel's model and current object (pera_calculator_no_flip_for_pera_dir_check.cpp).
// Out of line here so that unit's loop has opaque calls when its own passes run: inline, the
// per-unit -O3 passes split off an empty-list loop (partial unswitching) and fold the model
// handle's null paths into a select, which main has neither of. The link (-O2) inlines both.
// See docs/FAKES.md.
base::Model* ForEachModelGetModel(Chr* chr) {
    return chr->m_ModelLoads.m_Model.get();
}

gfx::models::DefaultObj* ForEachModelGetObj(base::Model* model) {
    return model->getCurrentObj();
}

// SetupAfterReflection's texture name (pera_calculator_no_flip_for_pera_dir_check.cpp). Out of
// line so the name's address is formed only at the link, after that unit's loop is rotated: its
// LICM then puts it in the loop preheader as in main, not with the early-hoisted InitArg fields
// (a register differs). See docs/FAKES.md.
const char* SetupAfterReflectionGetName(Chr* chr) {
    return chr->m_Name;
}

// pera_model::ForEachPeraChara's current paper character: the current render object when it is a
// gfx::models::PeraChara, or null. Out of line here for the same reason as ForEachModelGetObj
// (inlined at link time; see docs/FAKES.md).
gfx::models::PeraChara* ForEachPeraCharaGetObj(base::Model* model) {
    if (model->m_Objs.empty()) {
        return nullptr;
    }
    base::ModelUnit* unit = model->m_Objs[model->m_CurrentObj];
    bool pera = *reinterpret_cast<const std::type_info*>(unit->m_TypeInfo) == typeid(gfx::models::PeraChara);
    gfx::models::DefaultObj* obj = unit->obj;
    return pera ? static_cast<gfx::models::PeraChara*>(obj) : nullptr;
}

}  // namespace chr
}  // namespace wld
