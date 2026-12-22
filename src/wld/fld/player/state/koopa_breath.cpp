// Bowser's fire breath (wld::fld::player::state::KoopaBreath): on the ground in the 3D field, or
// swimming in the water of his 2D stages.

#include "eft/effect.h"
#include "eft/emitter.h"
#include "eft/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "nn/os/os_Tick.h"
#include "script/game.h"
#include "snd/voice.h"
#include "sys/time/manager.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "collision/object/obj_root.h"
#include "wld/chr/chr.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

KoopaBreath::~KoopaBreath() {}

// 0x71008f0718
void KoopaBreath::exit(Player* player) {
    reset(player);
}

namespace {

// The first animation of the player's model is still playing.
bool IsAnimePlaying(Player* player) {
    gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim == nullptr) {
        return false;
    }
    gfx::AnimFrameCtrl* ctrl = anim->m_FrameCtrl;
    return ctrl != nullptr && !(ctrl->m_Frame >= ctrl->m_EndFrame);
}

// Scales every emitter of `effect` by `scale` (eft::Effect::setScale with the three values in one
// vector).
static inline void SetEffectScale(eft::Effect* effect, const math::Vec3& scale) {
    for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
        eft::Emitter* emitter = effect->getEmitter(i);
        if (emitter != nullptr) {
            emitter->m_Scale->set(scale);
        }
    }
}

// The hit shape part called `name`. FIXME: chr::HitShape is the collision::object::ObjRoot it
// wraps; its findPart is ObjRoot::FindShape (0x71008cb710).
static inline chr::HitShape::Part* FindPart(Player* player, std::string_view name) {
    return reinterpret_cast<chr::HitShape::Part*>(
        reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape)->FindShape(name));
}

// Turns the breath's two hit shapes on or off.
void EnableBreathHit(Player* player, bool enable) {
    chr::HitShape::Part* part = FindPart(player, "breath_hit");
    if (part->reactionActive) {
        part->enabled = enable;
    }
    part = FindPart(player, "breath_hit_nemoto");
    if (part->reactionActive) {
        part->enabled = enable;
    }
}

// Bowser stands in the 2D stages' water ("BB_Water"), looked for `scale` of his height above
// his feet. The height is taken before the point is built and the scale read inside it: the
// multiply then keeps the height as its first operand.
bool IsInWater(Player* player, f32 scale) {
    PlayerStyle* style = player->m_Style.get();
    f32 height = style->m_HitSize.get_y() * 2.0f + style->m_HitOffsetY;
    math::Vec3 pos = player->m_Position + math::Vec3(0.0f, height * scale, 0.0f);
    return !col::FindHitShape("BB_Water", pos, 0.0f).empty();
}

// The same check at the height MoveWork sets. The position is copied before the scale is read, so
// the scale ranks after the height and the multiply keeps the height first (reset).
bool IsInWater(Player* player) {
    PlayerStyle* style = player->m_Style.get();
    f32 height = style->m_HitSize.get_y() * 2.0f + style->m_HitOffsetY;
    math::Vec3 position = player->m_Position;
    math::Vec3 pos = position + math::Vec3(0.0f, height * g_MoveWork.koopaWaterCheckScale, 0.0f);
    return !col::FindHitShape("BB_Water", pos, 0.0f).empty();
}

}  // namespace

// 0x71008efb6c
void KoopaBreath::enter(Player* player) {
    player->m_Direction.m_CorrectAngle = 0.0f;
    player->m_MoveSpeed = 0.0f;
    player->m_SystemCtrl->moveVec = math::Vec3::Zero();
    m_Step = -1;
}

// The breath's steps: -1 and 0 the stance, 1 its start, 2 the fire while B is held, 3 its end;
// then the stay (or the water's fall).
// Each level's two sounds are played in its case: the late SimplifyCFG sinks the second call into
// one block after the lookup-table pass, so the volume 1.0f stays in d8 across the voice's call.
// The scale switch becomes a lookup table indexed with sxtw. The breath is stopped written out
// (the fade keeps its own slot, frame 0x110).
// 0x71008efc04
void KoopaBreath::update(Player* player) {
    if (player->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) {
        player->getStateManager()->updateHeight();
        if ((player->m_StatusFlags & (chr::STATUS_GROUND | chr::STATUS_JUMP)) == chr::STATUS_JUMP &&
            player->m_SystemCtrl->riseSpeed <= 0.0f) {
            player->m_StatusFlags =
                (player->m_StatusFlags & ~(chr::STATUS_JUMP | chr::STATUS_FALL)) | chr::STATUS_FALL;
            player->m_HitObj->m_Rising = false;
            chr::HitObj* hit = player->m_HitObj;
            hit->m_Airborne = true;
            hit->isResolved = false;
            for (math::Vec3& push : hit->pushes) {
                push = math::Vec3();
            }
            hit->pushCount = 0;
        }
    }
    switch (m_Step) {
    case -1:
        player->changeAnime((player->m_StatusFlags & chr::STATUS_GROUND) ? "炎を吐く構え" : "泳ぎブレス1(構え)", 0, 0.0f,
                            false, false);
        m_Step = 0;
        // fall through
    case 0:
        if (!(hid::g_Manager->m_PadHold & hid::PAD_B)) {
            break;
        }
        if (IsAnimePlaying(player)) {
            return;
        }
        m_Step = 1;
        if ((player->m_StatusFlags & chr::STATUS_GROUND)) {
            player->changeAnime("炎を吐く開始", 0, 0.0f, false, false);
        } else {
            player->changeAnime("泳ぎブレス1(発射)", 0, 0.0f, false, false);
        }
        return;
    case 1: {
        if (!(hid::g_Manager->m_PadHold & hid::PAD_B)) {
            break;
        }
        if (IsAnimePlaying(player)) {
            return;
        }
        m_Time = 0.0f;
        m_Step = 2;
        EnableBreathHit(player, true);
        math::Vec3 pos = math::Vec3::Zero();
        gfx::models::DefaultObj* obj = player->m_ModelLoads.m_Model->m_Objs.empty() ? nullptr : player->m_ModelLoads.m_Model->m_Objs[player->m_ModelLoads.m_Model->m_CurrentObj]->obj;
        gfx::lct::Locator* locator = FindLocator(player, "Lct_Ef_Fire");
        if (locator != nullptr) {
            obj->calcLocators();
            pos = math::Vec3(locator->m_LocalPos._v);
        }
        m_Effect = player->entryEffect("Eff_chKPA_FLD_Breath_Fire", pos);
        f32 scale = 1.0f;
        if (player->m_Koopa2D) {
            switch (player->getKoopa2DLevel()) {
            case 0:
                scale = 0.3f;
                break;
            case 1:
                scale = 1.0f;
                break;
            case 2:
                scale = 1.4f;
                break;
            case 3:
                scale = 3.1f;
                break;
            default:
                break;
            }
        }
        eft::Effect* effect = m_Effect.m_Effect;
        SetEffectScale(effect, math::Vec3(scale, scale, 1.0f));
        effect = m_Effect.m_Effect;
        effect->m_PauseFlags = 0;
        for (s32 i = 0; i < eft::Effect::EMITTER_MAX; i++) {
            if (eft::Emitter* emitter = effect->m_Emitters[i]) {
                emitter->m_PauseFlags = effect->m_PauseFlags;
            }
        }
        switch (player->m_Koopa2D ? player->getKoopa2DLevel() : 1) {
        case 0:
            player->playSE("V_KPA_Fire_Small", 1.0f, 0.0f);
            m_Se = player->playSE("SE_KPA_Fire_Small_lp", 1.0f, 0.0f);
            break;
        case 1:
            player->playSE("V_KPA_Fire", 1.0f, 0.0f);
            m_Se = player->playSE("SE_KPA_Fire_lp", 1.0f, 0.0f);
            break;
        case 2:
            player->playSE("V_KPA_Fire_Large1", 1.0f, 0.0f);
            m_Se = player->playSE("SE_KPA_Fire_Large1_lp", 1.0f, 0.0f);
            break;
        case 3:
            player->playSE("V_KPA_Fire_Large2", 1.0f, 0.0f);
            m_Se = player->playSE("SE_KPA_Fire_Large2_lp", 1.0f, 0.0f);
            break;
        default:
            break;
        }
        return;
        return;
    }
    case 2:
        m_Time += (f32)(nn::os::ConvertToTimeSpan(sys::time::g_TimeManager->m_Timers[1].m_DeltaTicks)
                            .m_NanoSeconds /
                        1000000);
        player->changeAnime((player->m_StatusFlags & chr::STATUS_GROUND) ? "炎を吐く静止" : "泳ぎブレス1(ループ)", 0, 0.0f,
                            false, false);
        if (hid::g_Manager->m_PadHold & hid::PAD_B) {
            return;
        }
        m_Step = 3;
        if ((player->m_StatusFlags & chr::STATUS_GROUND)) {
            player->changeAnime("炎を吐く終了", 0, 0.0f, false, false);
        } else {
            player->changeAnime("泳ぎブレス1(終了)", 0, 0.0f, false, false);
        }
        EnableBreathHit(player, false);
        if (m_Effect.isValid()) {
            eft::g_Manager->fadeEffect(m_Effect.m_Effect);
        }
        m_Effect = eft::Handle();
        if (m_Se.isValid()) {
            m_Se.Get<snd::Voice>()->Stop(snd::Fade(0), false);
        }
        m_Se = snd::Handle();
        return;
    case 3:
        if (IsAnimePlaying(player)) {
            return;
        }
        break;
    default:
        return;
    }
    // In the air (swimming) the breath ends in the water's fall, else in the stay.
    PlayerStateManager* manager = player->getStateManager();
    if (player->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) {
        manager->change(STATE_WATER_DOWN);
    } else {
        manager->change(STATE_STAY);
    }
}

// The landing and the leaving of the ground meanwhile: on landing Bowser's landing sound by his
// level (from level 2 the screen shakes); off an edge in the water, the swim's fall.
// 0x71008f0488
void KoopaBreath::postCollision(Player* player) {
    if ((player->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) == 0) {
        if (!(player->m_StatusFlags & chr::STATUS_GROUND) || player->isOnGround()) {
            return;
        }
        player->m_Flags->action |= ACTION_MOVE;
        player->m_StatusFlags = (player->m_StatusFlags & ~0x87u) | chr::STATUS_FALL;
        if (!player->m_Koopa2D) {
            return;
        }
        if (!IsInWater(player)) {
            if (!player->m_Koopa2D || !IsInWater(player, 0.7f)) {
                return;
            }
        }
        player->getStateManager()->setSwimJumpData(true);
        const chr::JumpData* jump = player->m_Jump.data;
        memcpy(player->m_Jump.params, jump->fallParams, sizeof(player->m_Jump.params));
        player->m_Jump.falling = true;
        player->m_Jump.step = 0;
        return;
    }
    if (!player->isOnGround()) {
        return;
    }
    player->m_Flags->action &= ~ACTION_MOVE;
    player->m_StatusFlags = (player->m_StatusFlags & ~0x87u) | chr::STATUS_GROUND;
    player->updateDispModel(false);
    switch (player->getKoopa2DLevel()) {
    case 0:
        player->playSE("SE_KPA_Landing_Small_Water", 1.0f, 0.0f);
        break;
    case 1:
        player->playSE("SE_KPA_Landing_Water", 1.0f, 0.0f);
        break;
    case 2: {
        player->playSE("SE_KPA_Landing_Large1_Water", 1.0f, 0.0f);
        gfx::cam::Shake::Channel& shake = cam::GetCamera()->m_Shake->m_Channels[0];
        shake.m_Type = gfx::cam::Shake::TYPE_DEFAULT;
        shake.m_Width = 0.1f;
        shake.m_Height = 0.1f;
        shake.m_Count = 6.0f;
        shake.m_Frames = 6.0f;
        break;
    }
    case 3: {
        player->playSE("SE_KPA_Landing_Large2_Water", 1.0f, 0.0f);
        gfx::cam::Shake::Channel& shake = cam::GetCamera()->m_Shake->m_Channels[0];
        shake.m_Type = gfx::cam::Shake::TYPE_DEFAULT;
        shake.m_Width = 0.1f;
        shake.m_Height = 0.1f;
        shake.m_Count = 6.0f;
        shake.m_Frames = 6.0f;
        break;
    }
    default:
        break;
    }
}

// Ends the breath: its hit shapes, effect and sound, then the stay's animation (the water's when
// Bowser swims in a 2D stage).
// 0x71008f071c
void KoopaBreath::reset(Player* player) {
    m_Step = -1;
    EnableBreathHit(player, false);
    // StopBreath written out: the fade temporary stays the function's own (no lifetime markers),
    // so it keeps its slot apart from the water checks' (main's frame 0x100).
    if (m_Effect.isValid()) {
        eft::g_Manager->fadeEffect(m_Effect.m_Effect);
    }
    m_Effect = eft::Handle();
    if (m_Se.isValid()) {
        m_Se.Get<snd::Voice>()->Stop(snd::Fade(0), false);
    }
    m_Se = snd::Handle();
    const char* anime;
    if (!(player->m_StatusFlags & chr::STATUS_GROUND) && player->m_Koopa2D &&
        IsInWater(player)) {
        anime = "水中下降";
    } else if (!(player->m_StatusFlags & chr::STATUS_GROUND) && player->m_Koopa2D &&
               IsInWater(player)) {
        anime = "ジャンプ下り";
    } else {
        anime = "静止";
    }
    player->changeAnime(anime, 0, 0.0f, false, false);
}

KoopaBreath::KoopaBreath(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
