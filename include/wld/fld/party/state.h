#pragma once

// The states of a partner's state machine (RTTI wld::fld::party::state::*, each derived from
// wld::fld::party::PartyState, a wld::base::State<wld::fld::party::Party>). The state manager's constructor creates them.

#include <string>

#include "math/vector.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/fld/party/party.h"

// The base state's vtable is the manager's (src/wld/fld/party/party_state_manager.cpp).
// Kept (possibly original): instantiated in another file, as in the game.
extern template class wld::base::State<wld::fld::party::Party>;

namespace wld {
namespace fld {
namespace party {
/**
 * What the states of a partner derive from (RTTI wld::fld::party::PartyState; it has no vtable of its own).
 */
class PartyState : public base::State<Party> {
public:
    PartyState(const char* name, s32 id) : State(name, id) {}
};

namespace state {

/** The partner turns into paper with Mario. */
class BeginSlitMode : public PartyState {
public:
    BeginSlitMode(const char* name, s32 id);
    ~BeginSlitMode() override;  // empty
    void enter(Party* party) override;
    void update(Party* party) override;
    void postCollision(Party* party) override;
    void exit(Party* party) override;

    bool m_Finished;  // 0x4d (the base's tail padding): set as update changes to the next state; exit tests it
};
static_assert(sizeof(BeginSlitMode) == 0x50, "BeginSlitMode layout");
static_assert(offsetof(BeginSlitMode, m_Finished) == 0x4d, "BeginSlitMode layout");

/** The partner uses its ability. */
class Command : public PartyState {
public:
    Command(const char* name, s32 id);
    void update(Party* party) override;
    void enter(Party* party) override;
    void postCollision(Party* party) override;
    void exit(Party* party) override;

    math::Vec3 m_StartPos;  // 0x50: the partner's position in the last update
    bool m_HitShapeActive;  // 0x60: the partner's hit shape took part in the collisions in the last update
    bool m_OnJin10;         // 0x61: the command started on the map jin_10
    u8 pad_62[0x70 - 0x62];
};
static_assert(sizeof(Command) == 0x70, "Command layout");
static_assert(offsetof(Command, m_StartPos) == 0x50, "Command layout");
static_assert(offsetof(Command, m_OnJin10) == 0x61, "Command layout");

/** The partner tells its hint. */
class CommandHint : public PartyState {
public:
    CommandHint(const char* name, s32 id);
    void enter(Party* party) override;
    void update(Party* party) override;
};

/** Runs after Mario. */
class Dash : public PartyState {
public:
    Dash(const char* name, s32 id);
    void exit(Party* party) override;  // empty
    void enter(Party* party) override;
    void update(Party* party) override;
    void postCollision(Party* party) override;
};

/** The partner turns back from paper. */
class EndSlitMode : public PartyState {
public:
    EndSlitMode(const char* name, s32 id);
    ~EndSlitMode() override;  // empty
    void postCollision(Party* party) override;
    void enter(Party* party) override;
    void update(Party* party) override;
    void exit(Party* party) override;

    bool m_FacingLeft;  // 0x4d (the base's tail padding): whether the partner faced left on enter
};
static_assert(sizeof(EndSlitMode) == 0x50, "EndSlitMode layout");
static_assert(offsetof(EndSlitMode, m_FacingLeft) == 0x4d, "EndSlitMode layout");

/** Falls. */
class Fall : public PartyState {
public:
    Fall(const char* name, s32 id);
    void postCollision(Party* party) override;
    void enter(Party* party) override;
    void update(Party* party) override;
    void exit(Party* party) override;

    f32 m_Time;          // 0x50: the time fallen, advanced by the frame time
    f32 m_AnimeTime;     // 0x54: the same, for the fall animation
    bool m_ChangeAnime;  // 0x58: the fall animation is still to be set
    u8 pad_59[0x60 - 0x59];
};
static_assert(sizeof(Fall) == 0x60, "Fall layout");
static_assert(offsetof(Fall, m_Time) == 0x50, "Fall layout");
static_assert(offsetof(Fall, m_ChangeAnime) == 0x58, "Fall layout");

/** Falls forward after a jump ahead. */
class FallDir : public PartyState {
public:
    FallDir(const char* name, s32 id);
    void enter(Party* party) override;
    void update(Party* party) override;
    void postCollision(Party* party) override;
    void exit(Party* party) override;

    f32 m_Time;  // 0x50: the time fallen, advanced by the frame time
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(FallDir) == 0x58, "FallDir layout");
static_assert(offsetof(FallDir, m_Time) == 0x50, "FallDir layout");

/** The partner is not started yet. */
class Init : public PartyState {
public:
    Init(const char* name, s32 id);
    void enter(Party* party) override;  // empty
    void postCollision(Party* party) override;  // empty
    void exit(Party* party) override;  // empty
    void update(Party* party) override;
};

/** Jumps after Mario. */
class Jump : public PartyState {
public:
    Jump(const char* name, s32 id);
    void exit(Party* party) override;  // empty
    void enter(Party* party) override;
    void update(Party* party) override;
    void postCollision(Party* party) override;
};

/** Jumps straight ahead. */
class JumpDir : public PartyState {
public:
    JumpDir(const char* name, s32 id);
    void exit(Party* party) override;  // empty
    void enter(Party* party) override;
    void update(Party* party) override;
    void postCollision(Party* party) override;
};

/** Lands. */
class Landing : public PartyState {
public:
    Landing(const char* name, s32 id);
    void exit(Party* party) override;  // empty
    void enter(Party* party) override;
    void update(Party* party) override;
    void postCollision(Party* party) override;
};

/** Goes back to the last good place. */
class Return : public PartyState {
public:
    Return(const char* name, s32 id);
    void postCollision(Party* party) override;
    void enter(Party* party) override;
    void update(Party* party) override;
    void exit(Party* party) override;
};

/** Stands beside Mario. */
class Stay : public PartyState {
public:
    Stay(const char* name, s32 id);
    void postCollision(Party* party) override;
    void enter(Party* party) override;
    void update(Party* party) override;
    void exit(Party* party) override;
};

/** A script stops the partner. */
class Stop : public PartyState {
public:
    Stop(const char* name, s32 id);
    void postCollision(Party* party) override;  // empty
    void enter(Party* party) override;
    void update(Party* party) override;
    void exit(Party* party) override;

    std::string m_SubAnime;  // 0x50: the animation last given to the partner's sub model
};
static_assert(sizeof(Stop) == 0x68, "Stop layout");
static_assert(offsetof(Stop, m_SubAnime) == 0x50, "Stop layout");

/** Walks after Mario. */
class Walk : public PartyState {
public:
    Walk(const char* name, s32 id);
    void exit(Party* party) override;  // empty
    void enter(Party* party) override;
    void update(Party* party) override;
    void postCollision(Party* party) override;
};

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
