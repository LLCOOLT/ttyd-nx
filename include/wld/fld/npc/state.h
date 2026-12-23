#pragma once

// The states of an NPC's state machine (RTTI wld::fld::npc::state::*, each derived from
// wld::base::State<wld::fld::npc::Npc>). The state manager's constructor (0x710054c0f4) creates them;
// only the members their methods use are mapped.
//
// The first override declared in each class is one the state's file defines (an empty one where
// there is one): it is the key function, which emits the vtable and the deleting destructor there.

#include "types.h"
#include "wld/base/state.h"
#include "wld/fld/npc/npc.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

class Block : public base::State<Npc> {
public:
    Block(const char* name, s32 id);
    void update(Npc* npc) override;  // 0x71005449c8: empty
    void enter(Npc* npc) override;  // 0x710054496c
    void postCollision(Npc* npc) override;  // 0x71005449cc
    void exit(Npc* npc) override;  // 0x7100544c08
};

class Damage : public base::State<Npc> {
public:
    Damage(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // 0x7100544f5c: empty
    void exit(Npc* npc) override;  // 0x7100544f60: empty
    void enter(Npc* npc) override;  // 0x7100544c88
    void update(Npc* npc) override;  // 0x7100544df8
};

class Dead : public base::State<Npc> {
public:
    Dead(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // 0x7100545018: empty
    void exit(Npc* npc) override;  // 0x710054501c: empty
    void enter(Npc* npc) override;  // 0x7100544f8c
    void update(Npc* npc) override;  // 0x7100545008
};

class DisposPrepare : public base::State<Npc> {
public:
    DisposPrepare(const char* name, s32 id);
    void enter(Npc* npc) override;  // 0x7100545048: empty
    void exit(Npc* npc) override;  // 0x7100545128: empty
    void update(Npc* npc) override;  // 0x710054504c
};

class Draw : public base::State<Npc> {
public:
    Draw(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // 0x71005452bc: empty
    void enter(Npc* npc) override;  // 0x7100545154
    void update(Npc* npc) override;  // 0x7100545188
    void exit(Npc* npc) override;  // 0x71005452c0
};

class Encount : public base::State<Npc> {
public:
    Encount(const char* name, s32 id);
    void update(Npc* npc) override;  // 0x7100545328: empty
    void postCollision(Npc* npc) override;  // 0x710054532c: empty
    void exit(Npc* npc) override;  // 0x7100545330: empty
    void enter(Npc* npc) override;  // 0x7100545300
};

class Entry : public base::State<Npc> {
public:
    Entry(const char* name, s32 id);
    void enter(Npc* npc) override;  // 0x710054535c
    void update(Npc* npc) override;  // 0x710054537c
    void postCollision(Npc* npc) override;  // 0x7100545434
    void exit(Npc* npc) override;  // 0x7100545454
};

class EntryWait : public base::State<Npc> {
public:
    EntryWait(const char* name, s32 id);
    void enter(Npc* npc) override;  // 0x71005454b0: empty
    void postCollision(Npc* npc) override;  // 0x710054559c: empty
    void exit(Npc* npc) override;  // 0x71005455a0: empty
    void update(Npc* npc) override;  // 0x71005454b4
};

class Escaped : public base::State<Npc> {
public:
    Escaped(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // 0x7100545798: empty
    void enter(Npc* npc) override;  // 0x71005455cc
    void update(Npc* npc) override;  // 0x7100545600
    void exit(Npc* npc) override;  // 0x710054579c
};

class Event : public base::State<Npc> {
public:
    Event(const char* name, s32 id);
    void exit(Npc* npc) override;  // 0x71005457fc: empty
    void enter(Npc* npc) override;  // 0x71005457dc
    void update(Npc* npc) override;  // 0x71005457e4
    void postCollision(Npc* npc) override;  // 0x71005457ec
};

class EventWait : public base::State<Npc> {
public:
    EventWait(const char* name, s32 id);
    void exit(Npc* npc) override;  // 0x710054598c: empty
    void enter(Npc* npc) override;  // 0x7100545828
    void update(Npc* npc) override;  // 0x7100545860
    void postCollision(Npc* npc) override;  // 0x7100545868

    s32 m_Count;  // 0x50: a frame count that update advances; enter clears it
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(EventWait) == 0x58, "EventWait layout");
static_assert(offsetof(EventWait, m_Count) == 0x50, "EventWait layout");

class Exit : public base::State<Npc> {
public:
    // `actionType` is the action the exit runs (the attack exits pass their own).
    Exit(const char* name, s32 id, s32 actionType = ACTION_TYPE_EXIT);
    void postCollision(Npc* npc) override;  // 0x7100545bfc: empty
    void enter(Npc* npc) override;  // 0x71005459b8
    void update(Npc* npc) override;  // 0x7100545a6c
    void exit(Npc* npc) override;  // 0x7100545c00

    s32 m_ActionType;  // 0x50: the action the exit runs
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(Exit) == 0x58, "Exit layout");
static_assert(offsetof(Exit, m_ActionType) == 0x50, "Exit layout");

class ExitByDashAttack : public Exit {
public:
    ExitByDashAttack(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // 0x7100545e38: empty
    void exit(Npc* npc) override;  // 0x7100545e3c: empty
    void enter(Npc* npc) override;  // 0x7100545c44
    void update(Npc* npc) override;  // 0x7100545cc4
};

// Runs the exit of its base with its own action.
class ExitByFirstAttack : public Exit {
public:
    ExitByFirstAttack(const char* name, s32 id);
};

class Fall : public base::State<Npc> {
public:
    Fall(const char* name, s32 id);
    void enter(Npc* npc) override;  // 0x7100545e90: empty
    void postCollision(Npc* npc) override;  // 0x710054615c: empty
    void exit(Npc* npc) override;  // 0x7100546160: empty
    void update(Npc* npc) override;  // 0x7100545e94

    f32 m_Angle;  // 0x50: grows by 3 a frame up to 90 while the NPC falls
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(Fall) == 0x58, "Fall layout");
static_assert(offsetof(Fall, m_Angle) == 0x50, "Fall layout");

class FindPlayer : public base::State<Npc> {
public:
    FindPlayer(const char* name, s32 id);
    void exit(Npc* npc) override;  // 0x710054682c
    void enter(Npc* npc) override;  // 0x710054618c
    void update(Npc* npc) override;  // 0x71005462f4
    void postCollision(Npc* npc) override;  // 0x7100546458
};

class LostPlayer : public base::State<Npc> {
public:
    LostPlayer(const char* name, s32 id);
    void exit(Npc* npc) override;  // 0x7100546ba8
    void enter(Npc* npc) override;  // 0x7100546894
    void update(Npc* npc) override;  // 0x71005469b0
    void postCollision(Npc* npc) override;  // 0x7100546b14
};

class Normal : public base::State<Npc> {
public:
    Normal(const char* name, s32 id);
    void update(Npc* npc) override;  // 0x7100546cb4
    void enter(Npc* npc) override;  // 0x7100546be8
    void postCollision(Npc* npc) override;  // 0x7100546d30
    void exit(Npc* npc) override;  // 0x71005471c8
};

class Pause : public base::State<Npc> {
public:
    Pause(const char* name, s32 id);
    void update(Npc* npc) override;  // 0x7100547258: empty
    void postCollision(Npc* npc) override;  // 0x710054725c: empty
    void enter(Npc* npc) override;  // 0x7100547204
    void exit(Npc* npc) override;  // 0x7100547260
};

class Prepare : public base::State<Npc> {
public:
    Prepare(const char* name, s32 id);
    void enter(Npc* npc) override;  // 0x71005472e0: empty
    void postCollision(Npc* npc) override;  // 0x7100547430: empty
    void exit(Npc* npc) override;  // 0x7100547434: empty
    void update(Npc* npc) override;  // 0x71005472e4
};

class RangeAction : public base::State<Npc> {
public:
    RangeAction(const char* name, s32 id);
    void enter(Npc* npc) override;  // 0x7100547460
    void update(Npc* npc) override;  // 0x71005474f0
    void postCollision(Npc* npc) override;  // 0x7100547550
    void exit(Npc* npc) override;  // 0x71005476b0

    s32 m_Count;  // 0x50: a frame count that postCollision advances; enter clears it
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(RangeAction) == 0x58, "RangeAction layout");
static_assert(offsetof(RangeAction, m_Count) == 0x50, "RangeAction layout");

class Reaction : public base::State<Npc> {
public:
    Reaction(const char* name, s32 id);
    void exit(Npc* npc) override;  // 0x7100547d58
    void enter(Npc* npc) override;  // 0x7100547750
    void update(Npc* npc) override;  // 0x710054790c
    void postCollision(Npc* npc) override;  // 0x7100547be8
};

class ReactionWind : public base::State<Npc> {
public:
    ReactionWind(const char* name, s32 id);
    void enter(Npc* npc) override;  // 0x7100868d6c: empty
    void update(Npc* npc) override;  // 0x7100868d70: empty
    void exit(Npc* npc) override;  // 0x7100868de4: empty
    void postCollision(Npc* npc) override;  // 0x7100868d74
};

class Return : public base::State<Npc> {
public:
    Return(const char* name, s32 id);
    void enter(Npc* npc) override;  // 0x7100547da4
    void update(Npc* npc) override;  // 0x7100547de8
    void postCollision(Npc* npc) override;  // 0x7100547f24
    void exit(Npc* npc) override;  // 0x7100548254
};

class Talkable : public base::State<Npc> {
public:
    Talkable(const char* name, s32 id);
    void enter(Npc* npc) override;  // 0x71005482b4
    void update(Npc* npc) override;  // 0x7100548388
    void postCollision(Npc* npc) override;  // 0x710054855c
    void exit(Npc* npc) override;  // 0x7100548778
};

class Talking : public base::State<Npc> {
public:
    Talking(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // 0x7100548a38: empty
    void enter(Npc* npc) override;  // 0x71005487b0
    void update(Npc* npc) override;  // 0x71005488e0
    void exit(Npc* npc) override;  // 0x7100548a3c
};

class Zombie : public base::State<Npc> {
public:
    Zombie(const char* name, s32 id);
    void postCollision(Npc* npc) override;  // 0x7100548d34: empty
    void exit(Npc* npc) override;  // 0x7100548d38: empty
    void enter(Npc* npc) override;  // 0x7100548aec
    void update(Npc* npc) override;  // 0x7100548b0c
};

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
