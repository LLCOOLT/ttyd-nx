// A partner's Stay state (wld::fld::party::state::Stay).

// FAKE: sinf and cosf declared const before <cmath> (docs/FAKES.md), so the calls are the llvm.sin/llvm.cos intrinsics
// (no errno) and Reassociate keeps `cos * 0 + sin * 0.5` in source order, as main has it.
extern "C" float sinf(float) __attribute__((const));
extern "C" float cosf(float) __attribute__((const));

#include <cmath>
#include <cstring>
#include <string_view>

#include "as/manager.h"
#include "fake.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_VectorZeroW.h"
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

// 0x7100575260
void Stay::enter(Party* party) {
    bool keepAnime = IsYoshiRide(fld::g_Manager->m_PlayerManager->find("mario"));
    if (player::Player::isRunning(party->m_DamageEvent)) {
        keepAnime = true;
    }
    if (!keepAnime) {
        if (!(party->m_StyleFlags & chr::STYLE_SLIT_MODE)) {
            party->changeAnime(IsTired(party) ? "ヘロヘロ" : "静止", 0, 4.0f, false, false);
        } else {
            party->changeAnime("静止", 0, 0.0f, false, false);
            party->m_SlitModel->setAnime("静止", true);
        }
    }
    party->m_MoveSpeed = 0.0f;
    StopJump(party);
    party->m_StayTime = 0;
    party->m_StatusFlags |= chr::STATUS_GROUND;
    if (party->m_FloatState != nullptr && party->m_FloatState->floating) {
        party->m_StatusFlags &= ~(chr::STATUS_JUMP | chr::STATUS_FALL);
    }
    party->m_StayCount = 0;
    party->m_Tired = IsTired(party);
    // The squash of arriving: from a fall, a walk or a dash. The frame is reset just before the
    // time (the walk arm has no frame store, so only the time and speed stores are shared).
    base::State<Party>* prev = party->m_StateManager->m_Prev;
    if (prev != nullptr) {
        player::MoveWork& work = player::g_MoveWork;
        if (prev->m_Id == STATE_FALL || prev->m_Id == STATE_FALL_DIR) {
            if (party->m_BounceEnabled) {
                party->m_Bouncing = true;
                party->m_BounceLoop = work.landBounceLoop;
                party->m_BounceScaleX = work.landBounceScaleX;
                party->m_BounceScaleY = work.landBounceScaleY;
                party->m_BounceFrame = 0.0f;
                party->m_BounceTime = 0.0f;
                party->m_BounceSpeed = work.landBounceSpeed;
            }
        } else if (prev->m_Id == STATE_WALK) {
            if (party->m_BounceEnabled) {
                party->m_Bouncing = true;
                party->m_BounceLoop = work.walkBounceLoop;
                party->m_BounceScaleX = work.walkBounceScaleX;
                party->m_BounceScaleY = work.walkBounceScaleY;
                party->m_BounceTime = 0.0f;
                party->m_BounceSpeed = work.walkBounceSpeed;
            }
        } else if (prev->m_Id == STATE_DASH) {
            if (party->m_BounceEnabled) {
                party->m_Bouncing = true;
                party->m_BounceLoop = work.dashBounceLoop;
                party->m_BounceScaleX = work.dashBounceScaleX;
                party->m_BounceScaleY = work.dashBounceScaleY;
                party->m_BounceFrame = 0.0f;
                party->m_BounceTime = 0.0f;
                party->m_BounceSpeed = work.dashBounceSpeed;
            }
        }
    }
    party->startStayEvent();
    if (sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_MENU | sys::SYSTEM_FLAG_BERO)) {
        party->m_Tired = false;
    }
}

// Whether the segment from the partner to Mario, both moved by `offset`, hits the map.
static bool HitsToMario(Party* party, player::Player* mario, const math::Vec3& offset) {
    CollisionSegment seg;
    seg.m_Start = party->m_Position + offset;
    seg.m_End = mario->m_Position + offset;
    CollisionResult result;
    return g_CollisionScene->checkSegment(&result, seg, nullptr, FOLLOW_COLLISION_MASK);
}

// The same test for the two sideways offsets. main clears w of both sums twice there (once in the
// first test), which the integer-view zero before operator='s own zero gives.
static bool HitsToMarioSide(Party* party, player::Player* mario, const math::Vec3& offset) {
    CollisionSegment seg;
    seg.m_Start = math::Vec3(nn::util::neon::VectorZeroW((party->m_Position + offset)._v));
    seg.m_End = math::Vec3(nn::util::neon::VectorZeroW((mario->m_Position + offset)._v));
    CollisionResult result;
    return g_CollisionScene->checkSegment(&result, seg, nullptr, FOLLOW_COLLISION_MASK);
}

// Follows again once the target has gone far enough (inline in Stay::update; the party comes by
// reference, which sets main's frame).
static inline void FollowWhenFar(Party*& party, bool canFollow) {
    if (canFollow && party->m_FollowReset.get() && party->m_LostLevel != 2 &&
        party->m_TargetDistance > party->m_LostTime) {
        f32 distance = party->m_TargetDistance;
        bool nearFollow = party->m_NearFollow;
        f32 radius = FollowRadius(party);
        if (!nearFollow) {
            if (distance >= radius + 1.5f) {
                party->changeState(STATE_DASH, false);
            } else if (distance >= FollowRadius(party) + 1.0f) {
                // FAKE: FAKE_BARRIER (docs/FAKES.md): keeps this arm a block of its own, which sets the scale of
                // the block frequencies MachineCSE compares above ("静止" shared by the tired look's arms).
                FAKE_BARRIER();
                party->changeState(STATE_WALK, false);
            }
        } else if (distance >= radius + 0.0f) {
            party->changeState(STATE_DASH, false);
        }
    }
}

// 0x710057562c
void Stay::update(Party* party) {
    player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
    u32 flags = sys::GetActiveSystemFlags();
    // Declared in this order, main's join sets noMario's register before yoshiRide's.
    bool yoshiRide;
    bool noMario;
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
                party->changeAnime(IsTired(party) ? "ヘロヘロ" : "静止", 0, 4.0f, false, false);
            } else {
                party->changeAnime("静止", 0, 0.0f, false, false);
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
        bool hit1 = HitsToMarioSide(party, mario, offset);
        rad = GetCamDir() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        sin = std::sin(rad);
        cos = std::cos(rad);
        math::Vec3 offset2(0.0f, 1.0f, 0.0f);
        offset2.set_x(cos * 0.0f - sin * 0.5f);
        offset2.set_z(sin * 0.0f + cos * 0.5f);
        bool hit2 = HitsToMarioSide(party, mario, offset2);
        if (!hit0 && !hit1 && !hit2) {
            party->m_LostTime *= 0.9f;
        }
    }

    // Follow again once the target has gone far enough.
    bool canFollow;
    if (!noMario) {
        // FAKE: an always true assume (docs/FAKES.md): its load keeps SimplifyCFG from hoisting the arms'
        // common first loads, as in main, and is gone before instruction selection.
        __builtin_assume(mario->m_StatusFlags != 0xffffffff);
        fld::Manager* manager = fld::g_Manager;
        canFollow = !manager->m_InBattle &&
            static_cast<s32>(manager->m_NpcManager->m_BattleEntries.size()) <= 0 &&
            !manager->m_BattleStarting && !(mario->m_InDamageEvent | pouch::g_PouchData->gameoverNoCheck) &&
            !player::Player::isRunning(mario->m_DamageEvent) &&
            !player::Player::isRunning(mario->m_SystemCtrlEvent) && !mario->m_PartyNoFollowArea;
    } else {
        fld::Manager* manager = fld::g_Manager;
        canFollow = !manager->m_InBattle &&
            static_cast<s32>(manager->m_NpcManager->m_BattleEntries.size()) <= 0 &&
            !manager->m_BattleStarting && !pouch::g_PouchData->gameoverNoCheck;
    }
    FollowWhenFar(party, canFollow);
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
