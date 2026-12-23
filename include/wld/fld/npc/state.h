#pragma once

// The states of an NPC's state machine (RTTI wld::fld::npc::state::*, each derived from
// wld::base::State<wld::fld::npc::Npc>). The state manager's constructor creates them.

#include "types.h"
#include "wld/base/state.h"
#include "wld/fld/npc/npc.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

/** Mario is in the NPC's way: it waits. */
class Block : public base::State<Npc> {
public:
    Block(const char* name, s32 id);
    void update(Npc* npc) override;  // empty
    void enter(Npc* npc) override;
    void postCollision(Npc* npc) override;
    void exit(Npc* npc) override;
};

/** Something hurt the NPC: its damage script runs. */
class Damage : public base::State<Npc> {
public:
    Damage(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // empty
    void exit(Npc* npc) override;  // empty
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
};

/** A defeated NPC, hidden. */
class Dead : public base::State<Npc> {
public:
    Dead(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // empty
    void exit(Npc* npc) override;  // empty
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
};

/** The placed NPC starts its init script. */
class DisposPrepare : public base::State<Npc> {
public:
    DisposPrepare(const char* name, s32 id);
    void enter(Npc* npc) override;  // empty
    void exit(Npc* npc) override;  // empty
    void update(Npc* npc) override;
};

/** A battle ended without a winner. */
class Draw : public base::State<Npc> {
public:
    Draw(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // empty
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
    void exit(Npc* npc) override;
};

/** A battle starts. */
class Encount : public base::State<Npc> {
public:
    Encount(const char* name, s32 id);
    void update(Npc* npc) override;  // empty
    void postCollision(Npc* npc) override;  // empty
    void exit(Npc* npc) override;  // empty
    void enter(Npc* npc) override;
};

/** The NPC comes into the field. */
class Entry : public base::State<Npc> {
public:
    Entry(const char* name, s32 id);
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
    void postCollision(Npc* npc) override;
    void exit(Npc* npc) override;
};

/** The NPC is about to come into the field. */
class EntryWait : public base::State<Npc> {
public:
    EntryWait(const char* name, s32 id);
    void enter(Npc* npc) override;  // empty
    void postCollision(Npc* npc) override;  // empty
    void exit(Npc* npc) override;  // empty
    void update(Npc* npc) override;
};

/** Mario ran away from the battle. */
class Escaped : public base::State<Npc> {
public:
    Escaped(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // empty
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
    void exit(Npc* npc) override;
};

/** An event controls the NPC. */
class Event : public base::State<Npc> {
public:
    Event(const char* name, s32 id);
    void exit(Npc* npc) override;  // empty
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
    void postCollision(Npc* npc) override;
};

/** The NPC goes on during an event, until Mario can move again. */
class EventWait : public base::State<Npc> {
public:
    EventWait(const char* name, s32 id);
    void exit(Npc* npc) override;  // empty
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
    void postCollision(Npc* npc) override;

    s32 m_Count;  // 0x50: a frame count that update advances; enter clears it
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(EventWait) == 0x58, "EventWait layout");
static_assert(offsetof(EventWait, m_Count) == 0x50, "EventWait layout");

/** The NPC leaves the field, mostly as defeated. */
class Exit : public base::State<Npc> {
public:
    /** `actionType` is the action the exit runs (the attack exits pass their own). */
    Exit(const char* name, s32 id, s32 actionType = ACTION_TYPE_EXIT);
    void postCollision(Npc* npc) override;  // empty
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
    void exit(Npc* npc) override;

    s32 m_ActionType;  // 0x50: the action the exit runs
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(Exit) == 0x58, "Exit layout");
static_assert(offsetof(Exit, m_ActionType) == 0x50, "Exit layout");

/** The NPC was defeated by a dash, without a battle. */
class ExitByDashAttack : public Exit {
public:
    ExitByDashAttack(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // empty
    void exit(Npc* npc) override;  // empty
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
};

/** Runs the exit of its base with its own action. */
class ExitByFirstAttack : public Exit {
public:
    ExitByFirstAttack(const char* name, s32 id);
};

/** The NPC falls. */
class Fall : public base::State<Npc> {
public:
    Fall(const char* name, s32 id);
    void enter(Npc* npc) override;  // empty
    void postCollision(Npc* npc) override;  // empty
    void exit(Npc* npc) override;  // empty
    void update(Npc* npc) override;

    f32 m_Angle;  // 0x50: grows by 3 a frame up to 90 while the NPC falls
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(Fall) == 0x58, "Fall layout");
static_assert(offsetof(Fall, m_Angle) == 0x50, "Fall layout");

/** The enemy has seen Mario and chases him. */
class FindPlayer : public base::State<Npc> {
public:
    FindPlayer(const char* name, s32 id);
    void exit(Npc* npc) override;
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
    void postCollision(Npc* npc) override;
};

/** The enemy has lost Mario. */
class LostPlayer : public base::State<Npc> {
public:
    LostPlayer(const char* name, s32 id);
    void exit(Npc* npc) override;
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
    void postCollision(Npc* npc) override;
};

/** The NPC's normal life: its main script. */
class Normal : public base::State<Npc> {
public:
    Normal(const char* name, s32 id);
    void update(Npc* npc) override;
    void enter(Npc* npc) override;
    void postCollision(Npc* npc) override;
    void exit(Npc* npc) override;
};

/** The NPC is paused. */
class Pause : public base::State<Npc> {
public:
    Pause(const char* name, s32 id);
    void update(Npc* npc) override;  // empty
    void postCollision(Npc* npc) override;  // empty
    void enter(Npc* npc) override;
    void exit(Npc* npc) override;
};

/** Waits for the init script. */
class Prepare : public base::State<Npc> {
public:
    Prepare(const char* name, s32 id);
    void enter(Npc* npc) override;  // empty
    void postCollision(Npc* npc) override;  // empty
    void exit(Npc* npc) override;  // empty
    void update(Npc* npc) override;
};

/** Mario is in the NPC's range: its range script runs. */
class RangeAction : public base::State<Npc> {
public:
    RangeAction(const char* name, s32 id);
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
    void postCollision(Npc* npc) override;
    void exit(Npc* npc) override;

    s32 m_Count;  // 0x50: a frame count that postCollision advances; enter clears it
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(RangeAction) == 0x58, "RangeAction layout");
static_assert(offsetof(RangeAction, m_Count) == 0x50, "RangeAction layout");

/** Something hit the NPC: its reaction script runs. */
class Reaction : public base::State<Npc> {
public:
    Reaction(const char* name, s32 id);
    void exit(Npc* npc) override;
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
    void postCollision(Npc* npc) override;
};

/** Flurrie's wind blows the NPC. */
class ReactionWind : public base::State<Npc> {
public:
    ReactionWind(const char* name, s32 id);
    void enter(Npc* npc) override;  // empty
    void update(Npc* npc) override;  // empty
    void exit(Npc* npc) override;  // empty
    void postCollision(Npc* npc) override;
};

/** The enemy goes back to its place. */
class Return : public base::State<Npc> {
public:
    Return(const char* name, s32 id);
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
    void postCollision(Npc* npc) override;
    void exit(Npc* npc) override;
};

/** Mario can talk to the NPC. */
class Talkable : public base::State<Npc> {
public:
    Talkable(const char* name, s32 id);
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
    void postCollision(Npc* npc) override;
    void exit(Npc* npc) override;
};

/** Mario talks to the NPC. */
class Talking : public base::State<Npc> {
public:
    Talking(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // empty
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
    void exit(Npc* npc) override;
};

/** The NPC is over: it is removed once its scripts and its battle have ended. */
class Zombie : public base::State<Npc> {
public:
    Zombie(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // empty
    void exit(Npc* npc) override;  // empty
    void enter(Npc* npc) override;
    void update(Npc* npc) override;
};

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
