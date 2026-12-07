#pragma once

// What several of a partner's states do alike (inlined into each in main).

#include <cstring>
#include "gfx/anim/anim_set.h"
#include "gfx/models/default_obj.h"
#include "pouch/pouch.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

// Under the moon's gravity the partner's animation plays at the moon's speed scale.
inline void ApplyMoonAnimeSpeed(Party* party) {
    if (player::GetMario()->isMoonGravity()) {
        gfx::ModelAnim* anim = party->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr) {
            anim->m_Speed = player::g_MoveWork.moonSpeedScale;
        }
    }
}

// A partner of the party (not an extra one) with under 6 HP that may show it moves tired, unless
// Mario is stopped.
inline bool IsTired(Party* party) {
    bool stop = player::GetMario()->m_StopWait->isStop();
    bool tired;
    if (party->m_PartyMemberType < 9 && !(party->m_StatusFlags & chr::STATUS_NO_PINCH)) {
        tired = pouch::g_PouchData->party[party->m_PartyMemberType].hp < 6;
    } else {
        tired = false;
    }
    return tired && !stop;
}

// Mario is busy with something the partner does not follow him through: a damage reaction or
// its script, the script of a system-controlled fall, or an area partners do not follow into.
inline bool IsMarioBusy(player::Player* mario) {
    return mario->m_InDamageEvent || player::Player::isRunning(mario->m_DamageEvent) ||
           player::Player::isRunning(mario->m_SystemCtrlEvent) || mario->m_PartyNoFollowArea;
}

// How near the partner keeps to its target: half of both hit widths and 0.5, at least 2.5 (half
// its own width without a target).
inline f32 FollowRadius(Party* party) {
    f32 width = party->m_HitWidth;
    chr::Chr* target = party->m_Target.get();
    f32 radius = target != nullptr ? (width + target->m_HitWidth) * 0.5f + 0.5f : width * 0.5f;
    return radius <= 2.5f ? 2.5f : radius;
}

// The collision kinds of the follow states' segment tests.
const u64 FOLLOW_COLLISION_MASK = 0x0213b6e080318b0dULL;

// The jump and step state back to rest as a moving, resting or returning state starts, after a copy of the
// collision object that is dropped (party.cpp; inlined into the states at link time).
void StopJump(Party* party);

// The jump state of the character (Chr + 0x9a0) back to rest.
inline void ResetJump(Party* party) {
    party->m_Jump.step = 0;
    std::memset(party->m_Jump.params, 0, sizeof(party->m_Jump.params));
    party->m_Jump.falling = false;
    party->m_Jump.started = false;
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
