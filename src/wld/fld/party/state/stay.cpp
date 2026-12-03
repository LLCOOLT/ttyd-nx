// A partner's Stay state (wld::fld::party::state::Stay).

#include <cmath>
#include <cstring>
#include <string_view>

#include "as/manager.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "sys/system.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"
#include "wld/fld/player/player.h"
#include "wld/system.h"
#include "wld/fld/party/manager.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Stay::Stay(const char* name, s32 id) : State(name, id) {}

void Stay::postCollision(Party* party) {
    party->postCollisionCommon();
}

// Mario rides Yoshi (his style "MarioYoshiRide"): the partner keeps its animation.
static inline bool IsYoshiRide(player::Player* mario) {
    return mario != nullptr && mario->isYoshiRide();
}

// The squash of the model from `loop`, the scales and the speed of g_MoveWork.
static inline void StartBounce(Party* party, bool loop, f32 scaleX, f32 scaleY, f32 speed, bool resetFrame) {
    party->m_Bouncing = true;
    if (resetFrame) {
        party->m_BounceFrame = 0.0f;
    }
    party->m_BounceLoop = loop;
    party->m_BounceScaleX = scaleX;
    party->m_BounceScaleY = scaleY;
    party->m_BounceTime = 0.0f;
    party->m_BounceSpeed = speed;
}

// 0x7100575260
void Stay::enter(Party* party) {
    bool keepAnime = IsYoshiRide(fld::g_Manager->m_PlayerManager->find("mario"));
    if (player::Player::isRunning(party->m_DamageEvent)) {
        keepAnime = true;
    }
    if (!keepAnime) {
        if (!(party->m_StyleFlags & chr::STYLE_SLIT_MODE)) {
            party->changeAnime(IsTired(party) ? "ヘロヘロ" : "静止", 4.0f, 0, false, false);
        } else {
            party->changeAnime("静止", 0.0f, 0, false, false);
            party->m_SlitModel->setAnime("静止", true);
        }
    }
    party->m_MoveSpeed = 0.0f;
    // FIXME: main copies the collision object here and drops the copy.
    chr::HitObj hitObj(*party->m_HitObj);
    ResetJump(party);
    party->m_Following = false;
    party->m_StepJump = false;
    party->m_StepJumpUp = false;
    party->m_AirTime = 0;
    party->m_StayTime = 0;
    u32 status = party->m_StatusFlags;
    party->m_StatusFlags = status | chr::STATUS_GROUND;
    if (party->m_FloatState != nullptr && party->m_FloatState->floating) {
        party->m_StatusFlags = (status & ~(chr::STATUS_JUMP | chr::STATUS_FALL)) | chr::STATUS_GROUND;
    }
    party->m_StayCount = 0;
    party->m_Tired = IsTired(party);
    // The squash of arriving: from a fall, a walk or a dash.
    base::State<Party>* prev = party->m_StateManager->m_Prev;
    if (prev != nullptr && party->m_BounceEnabled) {
        player::MoveWork& work = player::g_MoveWork;
        if (prev->m_Id == STATE_FALL || prev->m_Id == STATE_FALL_DIR) {
            StartBounce(party, work.landBounceLoop, work.landBounceScaleX, work.landBounceScaleY,
                        work.landBounceSpeed, true);
        } else if (prev->m_Id == STATE_WALK) {
            StartBounce(party, work.walkBounceLoop, work.walkBounceScaleX, work.walkBounceScaleY,
                        work.walkBounceSpeed, false);
        } else if (prev->m_Id == STATE_DASH) {
            StartBounce(party, work.dashBounceLoop, work.dashBounceScaleX, work.dashBounceScaleY,
                        work.dashBounceSpeed, true);
        }
    }
    party->startStayEvent();
    if (sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_MENU | sys::SYSTEM_FLAG_BERO)) {
        party->m_Tired = false;
    }
}

// Whether the segment from the partner to Mario, both moved by `offset`, hits the map.
static bool HitsToMario(Party* party, player::Player* mario, const math::Vec3& offset) {
    CollisionResult result;
    math::Vec3 from = party->m_Position + offset;
    math::Vec3 to = mario->m_Position + offset;
    return g_CollisionScene->checkSegment(&result, CollisionSegment(from, to), nullptr, FOLLOW_COLLISION_MASK);
}

// 0x710057562c
void Stay::update(Party* party) {
    player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
    u32 flags = sys::GetActiveSystemFlags();
    bool noMario;
    bool yoshiRide;
    if (!(flags & (sys::SYSTEM_FLAG_MENU | sys::SYSTEM_FLAG_BERO))) {
        noMario = mario == nullptr;
        yoshiRide = IsYoshiRide(mario);
    } else {
        // In the menu or through a map exit only while Mario's event flag 0x4 is set.
        if (!(flags & sys::SYSTEM_FLAG_BERO) || mario == nullptr || !(mario->m_Flags->event & 0x4)) {
            return;
        }
        noMario = false;
        yoshiRide = IsYoshiRide(mario);
    }

    // The tired look follows the partner's HP.
    if (party->m_Tired != IsTired(party)) {
        party->m_Tired = IsTired(party);
        if (!yoshiRide) {
            if (!(party->m_StyleFlags & chr::STYLE_SLIT_MODE)) {
                party->changeAnime(IsTired(party) ? "ヘロヘロ" : "静止", 4.0f, 0, false, false);
            } else {
                party->changeAnime("静止", 0.0f, 0, false, false);
                party->m_SlitModel->setAnime("静止", true);
            }
        }
    }

    // The lost distance fades while nothing lies between the partner and Mario.
    if (party->m_LostTime > 0.0f) {
        bool hit0 = HitsToMario(party, mario, math::Vec3(0.0f, 1.0f, 0.0f));
        f32 rad = GetCamDir() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        f32 sin = std::sin(rad);
        f32 cos = std::cos(rad);
        math::Vec3 offset(0.0f, 1.0f, 0.0f);
        offset.set_x(cos * 0.0f + sin * 0.5f);
        offset.set_z(sin * 0.0f - cos * 0.5f);
        bool hit1 = HitsToMario(party, mario, offset);
        rad = GetCamDir() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        sin = std::sin(rad);
        cos = std::cos(rad);
        offset.set_x(cos * 0.0f - sin * 0.5f);
        offset.set_z(sin * 0.0f + cos * 0.5f);
        bool hit2 = HitsToMario(party, mario, offset);
        if (!hit0 && !hit1 && !hit2) {
            party->m_LostTime *= 0.9f;
        }
    }

    // Follow again once the target has gone far enough.
    fld::Manager* manager = fld::g_Manager;
    bool canFollow;
    if (noMario) {
        canFollow = !manager->m_InBattle && manager->m_NpcManager->m_BattleEntries.size() <= 0 &&
                    !manager->m_BattleStarting && !pouch::g_PouchData->gameoverNoCheck;
    } else {
        canFollow = !manager->m_InBattle && manager->m_NpcManager->m_BattleEntries.size() <= 0 &&
                    !manager->m_BattleStarting && !pouch::g_PouchData->gameoverNoCheck && !IsMarioBusy(mario);
    }
    if (canFollow && party->m_FollowReset.get() && party->m_LostLevel != 2 &&
        party->m_LostTime < party->m_TargetDistance) {
        f32 distance = party->m_TargetDistance;
        f32 radius = FollowRadius(party);
        if (!party->m_NearFollow) {
            if (distance >= radius + 1.5f) {
                party->changeState(STATE_DASH, false);
            } else if (distance >= FollowRadius(party) + 1.0f) {
                party->changeState(STATE_WALK, false);
            }
        } else if (distance >= radius + 0.0f) {
            party->changeState(STATE_DASH, false);
        }
    }
    if (party->m_FollowJump) {
        party->changeState(STATE_JUMP);
    }
    party->m_StayCount++;
    party->checkSlitMode();
}

void Stay::exit(Party* party) {
    party->m_StayCount = 0;
    party->m_ReturnCount = 0;
    if (player::Player::isRunning(party->m_StayEvent)) {
        as::g_Manager->stopContext(party->m_StayEvent, true);
        party->m_StayEvent.reset();
    }
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
