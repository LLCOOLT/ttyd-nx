// The battle unit data file boss/black_peach (the Shadow Queen, first in Princess Peach's body): fixed data for the
// battle data module, and her swarm of small hands. Each hand is one pose of the large crowd (wld::fld::nannpc).
// The script functions that move the swarm work over several frames: each returns 1 at its end and 0 before, and
// keeps its state in QueenHandWork::state.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

#include "math/matrix.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_MathTypes.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/boss/boss.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/nannpc/constants.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

using fld::nannpc::EXTPOSE_FLAG_DispOn;
using fld::nannpc::EXTPOSE_FLAG_Pera;
using fld::nannpc::EXTPOSE_FLAG_ShadowOff;

/**
 * One animation of the swarm: a run of the crowd's entries with the same character and
 * animation (0x4c bytes).
 */
struct QueenHandAnim {
    char chr[0x20];    // 0x00
    char anime[0x20];  // 0x20
    f32 frame;         // 0x40
    s32 start;         // 0x44: the first entry
    s32 count;         // 0x48: how many entries it has
};

/** One hand of the swarm (0x38 bytes). */
struct QueenHand {
    u16 flip;  // 0x00: mirrors the hand
    u8 pad_2[0x4 - 0x2];
    s32 animIdx;      // 0x04: the animation shown (QueenHandWork::anims)
    s32 lastAnimIdx;  // 0x08: the animation the pose was given last
    u8 pad_c[0x10 - 0xc];
    s64 time;  // 0x10: pouch::PouchData::fieldTime when the animation started
    s16 ofs;   // 0x18: how far below the swarm's height it sits
    u8 pad_1a[0x1c - 0x1a];
    f32 phase;             // 0x1c: the sway of the thousand-hands sweep
    f32 speed;             // 0x20: how fast it follows the swarm's height
    nn::util::Float3 pos;  // 0x24
    f32 jumpSpeed;         // 0x30: the hop of QueenHandSmallRecoveryEvt
    f32 jumpY;             // 0x34
};

// QueenHandWork::state, while a script function runs. RiseStep, SinkStep and most others end after the first move.
const s32 QUEEN_HAND_STATE_START = 0;
const s32 QUEEN_HAND_STATE_MOVE = 1;
const s32 QUEEN_HAND_STATE_MOVED = 2;
const s32 QUEEN_HAND_STATE_SINK = 3;  // after a grasp: a wait, then down again
const s32 QUEEN_HAND_STATE_SUNK = 4;
const s32 QUEEN_HAND_STATE_ABORT = 99;  // nothing sets it

// QueenHand::animIdx: the entries that shadow_queen_1000 fills the crowd with.
const s32 QUEEN_HAND_ANIM_WAIT = 0;
const s32 QUEEN_HAND_ANIM_STUN = 1;

/** The swarm's work (0x9b8 bytes, allocated by QueenHandInit). */
struct QueenHandWork {
    QueenHand* hands;         // 0x000
    s32 num;                  // 0x008
    QueenHandAnim anims[32];  // 0x00c
    u8 pad_98c[0x9a0 - 0x98c];
    f32 y;  // 0x9a0: the swarm's height
    u8 pad_9a4[0x9a8 - 0x9a4];
    s32 animNum;  // 0x9a8
    f32 timer;    // 0x9ac
    s32 state;    // 0x9b0: QUEEN_HAND_STATE_*
    u8 pad_9b4[0x9b8 - 0x9b4];
};

/** The swarm. */
// Kept (possibly original): not static but hidden: the original reads it again after other stores, and script functions
// reach it directly.
__attribute__((visibility("hidden"))) QueenHandWork* s_QueenHand;

/** The crowd entries the swarm is set up from, filled by shadow_queen_1000. */
__attribute__((visibility("hidden"))) fld::nannpc::Entry g_QueenHandEntries[15];

/** The poses of the hands. */
static inline fld::nannpc::MassNpc* GetHandPoses() {
    return fld::nannpc::GetMassWork().table.get();
}

/** The time of one frame. */
static inline f32 GetTimeStep() {
    return pouch::g_PouchData->fieldTimeStep;
}

/**
 * Shows the hands at random places of a grid of ten columns at the swarm's height (`x0` +
 * `dx` * column, `z0` + `dz` * row), each a little lower, faster, turned and smaller than the
 * others.
 */
// FAKE: always_inline, so that every script function has its own copy, as in the original.
__attribute__((always_inline)) static inline void ScatterHands(f32 dx, f32 x0, f32 dz, f32 z0) {
    if (s_QueenHand->num <= 0) {
        return;
    }
    QueenHand* hand = s_QueenHand->hands;
    fld::nannpc::MassNpc* pose = GetHandPoses();
    for (s32 i = 0; i < s_QueenHand->num; i++, hand++, pose++) {
        pose->flags = (pose->flags & ~(u32)(EXTPOSE_FLAG_DispOn | EXTPOSE_FLAG_Pera)) | EXTPOSE_FLAG_DispOn;
        pose->mtx = math::Mtx43::Identity();
        hand->ofs = math::Randi(19);
        hand->speed = math::Randi(199) / 100.0f + 1.0f;
        s32 row = i / 10;
        s32 col = i - row * 10;
        hand->pos.x = col * dx + x0 + math::Randi(14);
        hand->pos.y = s_QueenHand->y - hand->ofs;
        hand->pos.z = row * dz + z0 + math::Randi(14);
        pose->dir = math::Randi(19) - 10.0f;
        pose->scale.set_x(50.0f / (math::Randi(49) + 50.0f));
        pose->scale.set_y(50.0f / (math::Randi(49) + 50.0f));
        if (hand->flip) {
            pose->scale.set_x(-pose->scale.get_x());
        }
    }
}

/** Puts every hand at the swarm's height. */
static inline void FollowHeight(QueenHandWork* work) {
    QueenHand* hand = work->hands;
    for (s32 i = 0; i < work->num; i++, hand++) {
        hand->pos.y = work->y * hand->speed - hand->ofs;
    }
}

/** Hides every hand. */
static inline void HideHands(QueenHandWork* work) {
    if (work->num <= 0) {
        return;
    }
    fld::nannpc::MassNpc* pose = GetHandPoses();
    for (s32 i = 0; i < work->num; i++, pose++) {
        pose->flags &= ~(u32)EXTPOSE_FLAG_DispOn;
    }
}

/**
 * A step that raises the swarm out of the floor from `from` to `to`, scattered as ScatterHands
 * says.
 */
// FAKE: always_inline, so that every script function has its own copy, as in the original.
__attribute__((always_inline)) static inline s32 RiseStep(bool isFirstCall, f32 from, f32 to, f32 dx, f32 x0,
                                                          f32 dz, f32 z0) {
    QueenHandWork* work = s_QueenHand;
    if (isFirstCall) {
        work->state = QUEEN_HAND_STATE_START;
    }
    switch (work->state) {
    case QUEEN_HAND_STATE_START:
        work->y = from;
        ScatterHands(dx, x0, dz, z0);
        work = s_QueenHand;
        work->state++;
    case QUEEN_HAND_STATE_MOVE: {
        if (work->y >= to) {
            work->state++;
            break;
        }
        f32 y = work->y + GetTimeStep();
        work->y = y >= to ? to : y;
        FollowHeight(work);
        break;
    }
    case QUEEN_HAND_STATE_MOVED:
    case QUEEN_HAND_STATE_ABORT:
        return 1;
    }
    return 0;
}

/** A step that sinks the swarm from `from` to `to` and then hides it. */
// FAKE: always_inline, so that every script function has its own copy, as in the original.
__attribute__((always_inline)) static inline s32 SinkStep(bool isFirstCall, f32 from, f32 to) {
    QueenHandWork* work = s_QueenHand;
    s32 state;
    if (isFirstCall) {
        // FAKE: hides the pointer from the optimiser, which would drop the next store because START sets the
        // state again.
        FAKE_VALUE(work);
        work->state = QUEEN_HAND_STATE_START;
        state = QUEEN_HAND_STATE_START;
    } else {
        state = work->state;
    }
    switch (state) {
    case QUEEN_HAND_STATE_START:
        work->y = from;
        work->state = state + 1;
    case QUEEN_HAND_STATE_MOVE: {
        if (work->y <= to) {
            work->state++;
            break;
        }
        f32 y = work->y - GetTimeStep();
        work->y = y <= to ? to : y;
        FollowHeight(work);
        break;
    }
    case QUEEN_HAND_STATE_MOVED:
    case QUEEN_HAND_STATE_ABORT:
        HideHands(work);
        return 1;
    }
    return 0;
}

void QueenHandInit() {
    s_QueenHand = static_cast<QueenHandWork*>(g_BattleAllocator.Allocate(sizeof(QueenHandWork), 0x20));
    memset(s_QueenHand, 0, sizeof(QueenHandWork));
    s_QueenHand->num = fld::nannpc::GetMassWork().num;
    QueenHand* hands = static_cast<QueenHand*>(g_BattleAllocator.Allocate(s_QueenHand->num * sizeof(QueenHand), 0x20));
    QueenHandWork* work = s_QueenHand;
    work->hands = hands;
    memset(work->hands, 0, work->num * sizeof(QueenHand));

    // The animations: one per run of entries with the same character and animation.
    {
        char chr[0x20];
        char anime[0x20];
        chr[0] = '\0';
        anime[0] = '\0';
        // Set by the first entry (its animation always differs from the empty one).
        s32 start;
        work->animNum = -1;
        s32 i = 1;
        const fld::nannpc::Entry* entry = g_QueenHandEntries;
        do {
            if (strcmp(entry->chr, chr) != 0) {
                strcpy(chr, entry->chr);
                anime[0] = '\0';
            }
            if (strcmp(entry->anime, anime) != 0) {
                start = i - 1;
                strcpy(anime, entry->anime);
                work->animNum++;
            }
            strcpy(work->anims[work->animNum].chr, chr);
            strcpy(work->anims[work->animNum].anime, anime);
            QueenHandAnim& anim = work->anims[work->animNum];
            anim.start = start;
            anim.count = i - start;
            anim.frame = entry->frame;
            i++;
            entry++;
        } while (entry->chr != nullptr);
        work->animNum++;
    }

    if (s_QueenHand->num <= 0) {
        return;
    }
    // Every hand shows the first animation, mirrored at random.
    fld::nannpc::MassNpc* pose = GetHandPoses();
    QueenHand* hand = s_QueenHand->hands;
    for (s32 j = 0; j < s_QueenHand->num; j++, hand++, pose++) {
        pose->flags |= EXTPOSE_FLAG_Pera | EXTPOSE_FLAG_ShadowOff;
        pose->mtx = math::Mtx43::Identity();
        hand->animIdx = QUEEN_HAND_ANIM_WAIT;
        hand->lastAnimIdx = -1;
        hand->time = pouch::g_PouchData->fieldTime;
        hand->flip = math::Randi(0);
    }
}

/**
 * Moves the swarm of small hands on the floor each frame. While GW10 names a unit, the swarm moves along with
 * it and stands still while it is stunned.
 */
void QueenHandMain() {
    if (s_QueenHand->num <= 0) {
        return;
    }
    fld::nannpc::MassNpc* pose = GetHandPoses();
    QueenHand* hand = s_QueenHand->hands;
    for (s32 i = 0; i < s_QueenHand->num; i++, hand++, pose++) {
        if (hand->animIdx != hand->lastAnimIdx) {
            hand->lastAnimIdx = hand->animIdx;
            pose->texId = s_QueenHand->anims[hand->animIdx].start;
        }
        // GW10: the unit the swarm moves with, or -1.
        s32 id = pouch::g_Switch->getGsw("GW10");
        if (id == -1) {
            pose->pos.set_x(hand->pos.x * ui::g_DispScale);
            pose->pos.set_y(ui::g_DispScale * hand->pos.y);
            pose->pos.set_z(hand->pos.z * ui::g_DispScale);
        } else {
            BTLUNIT* unit = g_BattleWork->m_Units[static_cast<u32>(id)];
            f32 x = unit->m_Position.get_x();
            f32 y = unit->m_Position.get_y();
            f32 z = unit->m_Position.get_z();
            f32 homeX = unit->m_HomePosition.get_x();
            f32 homeY = unit->m_HomePosition.get_y();
            f32 homeZ = unit->m_HomePosition.get_z();
            f32 dx = x + hand->pos.x - homeX;
            pose->pos.set_x(ui::g_DispScale * dx);
            pose->pos.set_y(ui::g_DispScale * (y + hand->pos.y - homeY));
            pose->pos.set_z(ui::g_DispScale * (z + hand->pos.z - homeZ));
        }
        // The hands stand still while that unit is stunned.
        id = pouch::g_Switch->getGsw("GW10");
        if (id != -1) {
            s32 turn;
            s32 power;
            g_BattleWork->m_Units[static_cast<u32>(id)]->getStatus(STATUS_STAN, &turn, &power);
            hand->animIdx = turn != 0;  // QUEEN_HAND_ANIM_STUN
        }
    }
}

/**
 * The swarm in the possessed Peach's grasp: the hands rise from the floor on Mario's side, wait 30 frames and
 * sink again.
 */
s32 PeachHand1000DarkDrag1Evt(bool isFirstCall) {
    QueenHandWork* work = s_QueenHand;
    if (isFirstCall) {
        work->state = QUEEN_HAND_STATE_START;
    }
    switch (work->state) {
    case QUEEN_HAND_STATE_START:
        work->y = -80.0f;
        ScatterHands(20.0f, -200.0f, -15.0f, 30.0f);
        work = s_QueenHand;
        work->state++;
    case QUEEN_HAND_STATE_MOVE:
        if (work->y >= 0.0f) {
            work->state++;
            break;
        }
        {
            f32 y = work->y + GetTimeStep();
            work->y = y >= 0.0f ? 0.0f : y;
        }
        FollowHeight(work);
        break;
    case QUEEN_HAND_STATE_MOVED:
        work->timer = 30.0f;
        work->state = QUEEN_HAND_STATE_SINK;
        break;
    case QUEEN_HAND_STATE_SINK:
        if (work->timer > 0.0f) {
            work->timer -= GetTimeStep();
            if (work->timer < 0.0f) {
                work->timer = 0.0f;
            }
            break;
        }
        if (work->y <= -80.0f) {
            work->state = QUEEN_HAND_STATE_SUNK;
            break;
        }
        work->y = std::max(work->y - GetTimeStep(), -80.0f);
        FollowHeight(work);
        break;
    case QUEEN_HAND_STATE_SUNK:
    case QUEEN_HAND_STATE_ABORT:
        return 1;
    }
    return 0;
}

/** Empties the audience, a member at a time (the Shadow Queen devours it). */
// FAKE: noinline: the original calls it.
__attribute__((noinline)) void QueenKankyakuDeleteEvt() {
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        AudienceWork* audience = g_BattleWork->m_Audience;
        if (audience->getFreeMember(i) != -1) {
            audience->removeMember(i);
            // One extra member less to come, the counts kept in their bounds.
            AudienceWork* now = g_BattleWork->m_Audience;
            now->m_TargetExtraNum += -1.0f;
            if (now->m_TargetNum < 0.0f) {
                now->m_TargetNum = 0.0f;
            }
            if (now->m_TargetNum > static_cast<f32>(now->m_Max)) {
                now->m_TargetNum = static_cast<f32>(now->m_Max);
            }
            if (now->m_TargetExtraNum < -1000.0f) {
                now->m_TargetExtraNum = -1000.0f;
            } else if (now->m_TargetExtraNum > 1000.0f) {
                now->m_TargetExtraNum = 1000.0f;
            }
        }
    }
}

/** Moves every hand of the swarm by (x, y, z). */
void QueenHandSmallSetOffset(f32 x, f32 y, f32 z) {
    QueenHand* hand = s_QueenHand->hands;
    for (s32 i = 0; i < s_QueenHand->num; i++, hand++) {
        hand->pos.x += x;
        hand->pos.y += y;
        hand->pos.z += z;
    }
}

/** The start of the HP drain: the hands sink into the floor. */
s32 QueenHpDrain1Evt(bool isFirstCall) {
    return SinkStep(isFirstCall, 0.0f, -80.0f);
}

/**
 * During the HP drain: the hands rise on the right, up to a little below the floor. `count`, the script function's
 * own counter, is cleared on the first call and raised when they start.
 */
s32 QueenHpDrain2Evt(bool isFirstCall, s32* count) {
    if (isFirstCall) {
        s_QueenHand->state = QUEEN_HAND_STATE_START;
        *count = 0;
    }
    QueenHandWork* work = s_QueenHand;
    switch (work->state) {
    case QUEEN_HAND_STATE_START:
        (*count)++;
        work->y = -110.0f;
        ScatterHands(40.0f, -200.0f, -15.0f, 270.0f);
        work = s_QueenHand;
        work->state++;
    case QUEEN_HAND_STATE_MOVE:
        if (work->y >= -30.0f) {
            work->state++;
            break;
        }
        work->y = std::min(work->y + GetTimeStep(), -30.0f);
        FollowHeight(work);
        break;
    case QUEEN_HAND_STATE_MOVED:
    case QUEEN_HAND_STATE_ABORT:
        return 1;
    }
    return 0;
}

/** During the HP drain: the hands sink out of sight from a little below the floor. */
s32 QueenHpDrain3Evt(bool isFirstCall) {
    return SinkStep(isFirstCall, -30.0f, -110.0f);
}

/** The end of the HP drain: the hands rise out of the floor again. */
s32 QueenHpDrain5Evt(bool isFirstCall) {
    return RiseStep(isFirstCall, -80.0f, 0.0f, 20.0f, 0.0f, -13.0f, 30.0f);
}

/** The hands' entrance: they rise out of the floor. */
s32 QueenHandSmallEntryEvt(bool isFirstCall) {
    return RiseStep(isFirstCall, -80.0f, 0.0f, 20.0f, 0.0f, -13.0f, 30.0f);
}

/** The hands' defeat: they sink into the floor. */
s32 QueenHandSmallDeadEvt(bool isFirstCall) {
    return SinkStep(isFirstCall, 0.0f, -80.0f);
}

/** The hands wake from being stunned: all of them hop once on the spot. */
s32 QueenHandSmallRecoveryEvt(bool isFirstCall) {
    QueenHandWork* work = s_QueenHand;
    if (isFirstCall) {
        work->state = QUEEN_HAND_STATE_START;
    }
    switch (work->state) {
    case QUEEN_HAND_STATE_START: {
        if (work->num > 0) {
            fld::nannpc::MassNpc* pose = GetHandPoses();
            QueenHand* hand = work->hands;
            s32 i = 0;
            do {
                pose->flags = (pose->flags & ~(u32)(EXTPOSE_FLAG_DispOn | EXTPOSE_FLAG_Pera)) | EXTPOSE_FLAG_DispOn;
                hand->jumpSpeed = 2.0f;
                hand->jumpY = 0.0f;
                hand->animIdx = QUEEN_HAND_ANIM_STUN;
                i++;
                pose++;
                hand++;
            } while (i < work->num);
        }
        work->state++;
        work = s_QueenHand;
    }
    case QUEEN_HAND_STATE_MOVE: {
        // The hop, at most a frame at a time, until every hand is down again.
        f32 rest = GetTimeStep();
        if (rest > 0.0f) {
            bool landed = true;
            s32 num = work->num;
            do {
                f32 step = std::fmin(rest, 1.0f);
                if (num > 0) {
                    f32 dSpeed = step * 0.25f;
                    QueenHand* hand = work->hands;
                    s32 i = 0;
                    do {
                        hand->jumpSpeed -= dSpeed;
                        f32 jumpY = hand->jumpY + step * hand->jumpSpeed;
                        if (jumpY <= 0.0f) {
                            jumpY = 0.0f;
                        } else {
                            landed = false;
                        }
                        hand->jumpY = jumpY;
                        hand->pos.y = jumpY + (work->y * hand->speed - hand->ofs);
                        i++;
                        hand++;
                        num = work->num;
                    } while (i < num);
                }
                rest -= step;
            } while (rest > 0.0f);
            if (!landed) {
                return 0;
            }
        }
        work->state++;
        return 0;
    }
    case QUEEN_HAND_STATE_MOVED: {
        QueenHand* hand = work->hands;
        for (s32 i = 0; i < work->num; i++, hand++) {
            hand->animIdx = QUEEN_HAND_ANIM_WAIT;
        }
        return 1;
    }
    }
    return 0;
}

/** The end of the hands' grasp: they rise in their own place again. */
s32 QueenHandSmallDrag3Evt(bool isFirstCall) {
    return RiseStep(isFirstCall, -80.0f, 0.0f, 20.0f, 0.0f, -13.0f, 30.0f);
}

/**
 * The start of the hands' grasp, before QueenHandSmallDrag1Evt: they sink into the floor.
 */
s32 QueenHandSmallDrag2Evt(bool isFirstCall) {
    return SinkStep(isFirstCall, 0.0f, -80.0f);
}

/**
 * The hands' grasp: they rise from the floor on Mario's side, wait 60 frames and sink again.
 */
s32 QueenHandSmallDrag1Evt(bool isFirstCall) {
    QueenHandWork* work = s_QueenHand;
    if (isFirstCall) {
        work->state = QUEEN_HAND_STATE_START;
    }
    switch (work->state) {
    case QUEEN_HAND_STATE_START:
        work->y = -80.0f;
        ScatterHands(20.0f, -200.0f, -13.0f, 30.0f);
        work = s_QueenHand;
        work->state++;
    case QUEEN_HAND_STATE_MOVE:
        if (work->y >= 0.0f) {
            work->state++;
            break;
        }
        {
            f32 y = work->y + GetTimeStep();
            work->y = y >= 0.0f ? 0.0f : y;
        }
        FollowHeight(work);
        break;
    case QUEEN_HAND_STATE_MOVED:
        work->timer = 60.0f;
        work->state = QUEEN_HAND_STATE_SINK;
        break;
    case QUEEN_HAND_STATE_SINK:
        if (work->timer > 0.0f) {
            work->timer = std::max(work->timer - GetTimeStep(), 0.0f);
            break;
        }
        if (work->y <= -80.0f) {
            work->state = QUEEN_HAND_STATE_SUNK;
            break;
        }
        work->y = std::max(work->y - GetTimeStep(), -80.0f);
        FollowHeight(work);
        break;
    case QUEEN_HAND_STATE_SUNK:
    case QUEEN_HAND_STATE_ABORT:
        return 1;
    }
    return 0;
}

/** A hand seen from its phase on (QueenHand::phase, speed, pos.x, pos.y), as the rush below steps through them. */
struct HandPhaseView {
    f32 phase;
    f32 pad;
    f32 x;
    f32 y;
    f32 rest[10];
};

/**
 * The thousand hands' rush: for 200 frames the swarm sweeps to the left, one column after another.
 */
s32 QueenHandSmall1000hand1Evt(bool isFirstCall) {
    QueenHandWork* work = s_QueenHand;
    s32* statePtr;
    if (isFirstCall) {
        work->state = QUEEN_HAND_STATE_START;
        // FAKE: hides the offset of the state from the optimiser, here and below: the original reads and writes the
        // state through its address.
        u64 ofs = __builtin_annotation(static_cast<unsigned long long>(offsetof(QueenHandWork, state)), "fake1");
        statePtr = reinterpret_cast<s32*>(reinterpret_cast<u8*>(work) + ofs);
    } else {
        u64 ofs = __builtin_annotation(static_cast<unsigned long long>(offsetof(QueenHandWork, state)), "fake2");
        statePtr = reinterpret_cast<s32*>(reinterpret_cast<u8*>(work) + ofs);
    }
    s32 nextState = QUEEN_HAND_STATE_MOVED;
    switch (work->state) {
    case QUEEN_HAND_STATE_START: {
        work->y = 0.0f;
        work->timer = 0.0f;
        s32 st = QUEEN_HAND_STATE_START;
        if (work->num > 0) {
            QueenHand* hand = work->hands;
            for (s32 i = 0; i < work->num; i++, hand++) {
                hand->phase = 0.0f;
            }
            st = *statePtr;
        }
        *statePtr = st + 1;
        nextState = st + 2;
    }
    case QUEEN_HAND_STATE_MOVE: {
        // For 200 frames the hands sweep left, swaying; the columns start one after another.
        if (work->timer > 200.0f) {
            *statePtr = nextState;
            break;
        }
        work->timer += GetTimeStep();
        if (work->num > 0) {
            f32* timeStepPtr = &pouch::g_PouchData->fieldTimeStep;
            HandPhaseView* p = reinterpret_cast<HandPhaseView*>(&work->hands->phase);
            for (s32 i = 0; i < work->num;) {
                if (!(work->timer / 3.0f < i % 10)) {
                    p->x += (*timeStepPtr) * -3.0f;
                    p->y += nn::util::CosEst(p->phase / 6.0f) * -0.3f;
                    p->phase += *timeStepPtr;
                    if (p->phase >= 2160.0f) {
                        p->phase -= 2160.0f;
                    }
                }
                // FAKE: hides the next pointer from the optimiser, which would count with it instead of `i`.
                p = reinterpret_cast<HandPhaseView*>(__builtin_annotation(reinterpret_cast<u64>(p + 1), "fake"));
                i++;
            }
        }
        break;
    }
    case QUEEN_HAND_STATE_MOVED:
    case QUEEN_HAND_STATE_ABORT:
        return 1;
    }
    return 0;
}

/** The end of the thousand hands' rush: the swarm rises in its old place. */
s32 QueenHandSmall1000hand2Evt(bool isFirstCall) {
    return RiseStep(isFirstCall, -80.0f, 0.0f, 20.0f, 0.0f, -13.0f, 30.0f);
}

data::ENTRYUNIT entry_shadow_queen = {"影の女王", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                      math::Vec3(75.0f, 0.0f, 0.0f)};

data::ENTRYUNIT entry_shadow_hand_1 = {"大きい手１", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                       math::Vec3(15.0f, 0.0f, -50.0f)};

data::ENTRYUNIT entry_shadow_hand_2 = {"大きい手２", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                       math::Vec3(160.0f, 0.0f, 50.0f)};

data::ENTRYUNIT entry_shadow_hand_small = {"小さい手", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                           math::Vec3(95.0f, 0.0f, 0.0f)};

data::ENTRYUNIT entry_shadow_hand_1_muteki = {"大きい手１無敵", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                              math::Vec3(15.0f, 0.0f, -50.0f)};

data::ENTRYUNIT entry_shadow_hand_2_muteki = {"大きい手２無敵", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                              math::Vec3(160.0f, 0.0f, 50.0f)};

data::ENTRYUNIT entry_shadow_hand_small_muteki = {"小さい手無敵", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                                  math::Vec3(95.0f, 0.0f, 0.0f)};

/** The events of unit_shadow_hand_small and unit_shadow_hand_small_muteki by index. */
data::BATTLEDATA shadow_hand_small_muteki_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "queen_hand_small_dead_event"},
    {BATTLEDATAINDEX_RECOVERY_EVENT, "queen_hand_small_recovery_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_shadow_hand_big2 and unit_shadow_hand_big2_muteki by index. */
data::BATTLEDATA shadow_hand_big2_muteki_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "queen_hand_2_dead_event"},
    {BATTLEDATAINDEX_RECOVERY_EVENT, "queen_hand_2_recovery_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_shadow_hand_big1 and unit_shadow_hand_big1_muteki by index. */
data::BATTLEDATA shadow_hand_big1_muteki_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "queen_hand_1_dead_event"},
    {BATTLEDATAINDEX_RECOVERY_EVENT, "queen_hand_1_recovery_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_shadow_queen by index. */
data::BATTLEDATA shadow_queen_data_table[] = {
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "queen_predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "queen_dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_black_peach by index. */
data::BATTLEDATA black_peach_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "peach_dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_shadow_hand_small("ENEMY_SHADOW_HAND_SMALL_BASIC_PARAM", UNITATTR_NoDekaSpin,
                                         "ENEMY_SHADOW_HAND_SMALL_REGIST_STATUS", 1, "bossQueenHandSmall_parts",
                                         "bossQueenHandSmall_init_event", shadow_hand_small_muteki_data_table);

data::UNITFIXDATA unit_shadow_hand_big2("ENEMY_SHADOW_HAND_BIG2_BASIC_PARAM",
                                        UNITATTR_NoDekaSpin | UNITATTR_HPGaugeOff,
                                        "ENEMY_SHADOW_HAND_BIG2_REGIST_STATUS", 1, "bossQueenHand2_parts",
                                        "bossQueenHand2_init_event", shadow_hand_big2_muteki_data_table);

data::UNITFIXDATA unit_shadow_hand_big1("ENEMY_SHADOW_HAND_BIG1_BASIC_PARAM",
                                        UNITATTR_NoDekaSpin | UNITATTR_HPGaugeOff,
                                        "ENEMY_SHADOW_HAND_BIG1_REGIST_STATUS", 1, "bossQueenHand1_parts",
                                        "bossQueenHand1_init_event", shadow_hand_big1_muteki_data_table);

data::UNITFIXDATA unit_shadow_queen("ENEMY_SHADOW_QUEEN_BASIC_PARAM", UNITATTR_NoDekaSpin,
                                    "ENEMY_SHADOW_QUEEN_REGIST_STATUS", 5, "bossShadowQueen_parts",
                                    "bossShadowQueen_init_event", shadow_queen_data_table);

data::UNITFIXDATA unit_shadow_hand_small_muteki("ENEMY_SHADOW_HAND_SMALL_MUTEKI_BASIC_PARAM", UNITATTR_NoDekaSpin,
                                                "ENEMY_SHADOW_HAND_SMALL_REGIST_STATUS", 1,
                                                "bossQueenHandSmall_parts", "bossQueenHandSmall_init_event",
                                                shadow_hand_small_muteki_data_table);

data::UNITFIXDATA unit_shadow_hand_big2_muteki("ENEMY_SHADOW_HAND_BIG2_MUTEKI_BASIC_PARAM",
                                               UNITATTR_NoDekaSpin | UNITATTR_HPGaugeOff,
                                               "ENEMY_SHADOW_HAND_BIG2_REGIST_STATUS", 1, "bossQueenHand2_parts",
                                               "bossQueenHand2_init_event", shadow_hand_big2_muteki_data_table);

data::UNITFIXDATA unit_shadow_hand_big1_muteki("ENEMY_SHADOW_HAND_BIG1_MUTEKI_BASIC_PARAM",
                                               UNITATTR_NoDekaSpin | UNITATTR_HPGaugeOff,
                                               "ENEMY_SHADOW_HAND_BIG1_REGIST_STATUS", 1, "bossQueenHand1_parts",
                                               "bossQueenHand1_init_event", shadow_hand_big1_muteki_data_table);

data::UNITFIXDATA unit_black_peach("ENEMY_BLACK_PEACH_BASIC_PARAM", UNITATTR_NULL, "ENEMY_BLACK_PEACH_REGIST_STATUS",
                                   7, "bossBlackPeach_parts", "bossBlackPeach_init_event", black_peach_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
