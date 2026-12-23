#pragma once

// The states of a partner's state machine (RTTI wld::fld::party::state::*, each derived from
// wld::base::State<wld::fld::party::Party>). The state manager's constructor (0x71005769b8) creates them;
// only the members their methods use are mapped.
//
// The first override declared in each class is one the state's file defines (an empty one where
// there is one): it is the key function, which emits the vtable and the deleting destructor there.

#include <string>

#include "math/vector.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/fld/party/party.h"

// The base state's vtable is the manager's (src/wld/fld/party/party_state_manager.cpp).
// Kept (possibly original): instantiated in another file, as in main.
extern template class wld::base::State<wld::fld::party::Party>;

namespace wld {
namespace fld {
namespace party {
namespace state {

class BeginSlitMode : public base::State<Party> {
public:
    BeginSlitMode(const char* name, s32 id);
    ~BeginSlitMode() override;  // 0x71008f8488: empty
    void enter(Party* party) override;  // 0x71008f84b4
    void update(Party* party) override;  // 0x71008f861c
    void postCollision(Party* party) override;  // 0x71008f8958
    void exit(Party* party) override;  // 0x71008f8b04

    bool m_Finished;  // 0x4d (the base's tail padding): set as update changes to the next state; exit tests it
};
static_assert(sizeof(BeginSlitMode) == 0x50, "BeginSlitMode layout");
static_assert(offsetof(BeginSlitMode, m_Finished) == 0x4d, "BeginSlitMode layout");

class Command : public base::State<Party> {
public:
    Command(const char* name, s32 id);
    void update(Party* party) override;  // 0x7100572280
    void enter(Party* party) override;  // 0x7100571f28
    void postCollision(Party* party) override;  // 0x7100572414
    void exit(Party* party) override;  // 0x7100572e0c

    math::Vec3 m_StartPos;  // 0x50: the partner's position when the command started
    // Both flags at +0x108 and +0x10c of the partner's HitShape were set as the command started
    // (provisional name).
    bool m_HitShapeActive;  // 0x60
    bool m_OnJin10;         // 0x61: the command started on the map jin_10
    u8 pad_62[0x70 - 0x62];
};
static_assert(sizeof(Command) == 0x70, "Command layout");
static_assert(offsetof(Command, m_StartPos) == 0x50, "Command layout");
static_assert(offsetof(Command, m_OnJin10) == 0x61, "Command layout");

class CommandHint : public base::State<Party> {
public:
    CommandHint(const char* name, s32 id);
    void enter(Party* party) override;  // 0x7100aa5b20
    void update(Party* party) override;  // 0x7100aa5c00
};

class Dash : public base::State<Party> {
public:
    Dash(const char* name, s32 id);
    void exit(Party* party) override;  // 0x7100573664: empty
    void enter(Party* party) override;  // 0x7100572fac
    void update(Party* party) override;  // 0x7100573214
    void postCollision(Party* party) override;  // 0x710057365c
};

class EndSlitMode : public base::State<Party> {
public:
    EndSlitMode(const char* name, s32 id);
    ~EndSlitMode() override;  // 0x71008f8c08: empty
    void postCollision(Party* party) override;  // 0x71008f9008
    void enter(Party* party) override;  // 0x71008f8c34
    void update(Party* party) override;  // 0x71008f8cfc
    void exit(Party* party) override;  // 0x71008f9010

    bool m_FacingLeft;  // 0x4d (the base's tail padding): whether the partner faced left on enter
};
static_assert(sizeof(EndSlitMode) == 0x50, "EndSlitMode layout");
static_assert(offsetof(EndSlitMode, m_FacingLeft) == 0x4d, "EndSlitMode layout");

class Fall : public base::State<Party> {
public:
    Fall(const char* name, s32 id);
    void postCollision(Party* party) override;  // 0x71005739c8
    void enter(Party* party) override;  // 0x7100573690
    void update(Party* party) override;  // 0x71005737ac
    void exit(Party* party) override;  // 0x7100573a90

    f32 m_Time;          // 0x50: the time fallen, advanced by the frame time
    f32 m_AnimeTime;     // 0x54: the same, for the fall animation
    bool m_ChangeAnime;  // 0x58: the fall animation is still to be set
    u8 pad_59[0x60 - 0x59];
};
static_assert(sizeof(Fall) == 0x60, "Fall layout");
static_assert(offsetof(Fall, m_Time) == 0x50, "Fall layout");
static_assert(offsetof(Fall, m_ChangeAnime) == 0x58, "Fall layout");

class FallDir : public base::State<Party> {
public:
    FallDir(const char* name, s32 id);
    void enter(Party* party) override;  // 0x7100573b14
    void update(Party* party) override;  // 0x7100573c40
    void postCollision(Party* party) override;  // 0x7100573db8
    void exit(Party* party) override;  // 0x7100573ee0

    f32 m_Time;  // 0x50: the time fallen, advanced by the frame time
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(FallDir) == 0x58, "FallDir layout");
static_assert(offsetof(FallDir, m_Time) == 0x50, "FallDir layout");

class Init : public base::State<Party> {
public:
    Init(const char* name, s32 id);
    void enter(Party* party) override;  // 0x7100573f2c: empty
    void postCollision(Party* party) override;  // 0x710057402c: empty
    void exit(Party* party) override;  // 0x7100574030: empty
    void update(Party* party) override;  // 0x7100573f30
};

class Jump : public base::State<Party> {
public:
    Jump(const char* name, s32 id);
    void exit(Party* party) override;  // 0x710057446c: empty
    void enter(Party* party) override;  // 0x710057405c
    void update(Party* party) override;  // 0x7100574264
    void postCollision(Party* party) override;  // 0x71005743a4
};

class JumpDir : public base::State<Party> {
public:
    JumpDir(const char* name, s32 id);
    void exit(Party* party) override;  // 0x710057481c: empty
    void enter(Party* party) override;  // 0x7100574498
    void update(Party* party) override;  // 0x71005745b4
    void postCollision(Party* party) override;  // 0x71005746f4
};

class Landing : public base::State<Party> {
public:
    Landing(const char* name, s32 id);
    void exit(Party* party) override;  // 0x7100574a80: empty
    void enter(Party* party) override;  // 0x7100574848
    void update(Party* party) override;  // 0x7100574920
    void postCollision(Party* party) override;  // 0x7100574a78
};

class Return : public base::State<Party> {
public:
    Return(const char* name, s32 id);
    void postCollision(Party* party) override;  // 0x7100575110
    void enter(Party* party) override;  // 0x7100574aac
    void update(Party* party) override;  // 0x7100574c2c
    void exit(Party* party) override;  // 0x7100575118
};

class Stay : public base::State<Party> {
public:
    Stay(const char* name, s32 id);
    void postCollision(Party* party) override;  // 0x7100575e08
    void enter(Party* party) override;  // 0x7100575260
    void update(Party* party) override;  // 0x710057562c
    void exit(Party* party) override;  // 0x7100575e10
};

class Stop : public base::State<Party> {
public:
    Stop(const char* name, s32 id);
    void postCollision(Party* party) override;  // 0x710057620c: empty
    void enter(Party* party) override;  // 0x7100575ec8
    void update(Party* party) override;  // 0x7100575fcc
    void exit(Party* party) override;  // 0x7100576210

    std::string m_SubAnime;  // 0x50: the animation last given to the partner's sub model
};
static_assert(sizeof(Stop) == 0x68, "Stop layout");
static_assert(offsetof(Stop, m_SubAnime) == 0x50, "Stop layout");

class Walk : public base::State<Party> {
public:
    Walk(const char* name, s32 id);
    void exit(Party* party) override;  // 0x71005768e0: empty
    void enter(Party* party) override;  // 0x7100576310
    void update(Party* party) override;  // 0x710057656c
    void postCollision(Party* party) override;  // 0x71005768d8
};

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
