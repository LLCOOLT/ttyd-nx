#pragma once

// The states of the player's state machine (RTTI wld::fld::player::state::*, each derived from
// wld::base::State<wld::fld::player::Player>). The state manager's constructor (0x710053b324)
// creates them; only the members their methods use are mapped.
//
// The overrides that are written come first in each class: the first one declared is the key
// function, which emits the vtable and the deleting destructor in src/wld/fld/player/player.cpp.

#include <string>

#include "types.h"
#include "wld/base/state.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

class Damage : public State {
public:
    void postCollision(Player* player) override;  // 0x7100518518: empty
    void exit(Player* player) override;           // 0x710051851c: empty
    void enter(Player* player) override;          // 0x7100518400
    void update(Player* player) override;         // 0x7100518468
};

class Fall : public State {
public:
    void update(Player* player) override;         // 0x710051892c: empty
    void postCollision(Player* player) override;  // 0x7100518930: empty
    void exit(Player* player) override;           // 0x7100518934: empty
    void enter(Player* player) override;          // 0x7100518548
};

class Hammer : public State {
public:
    void postCollision(Player* player) override;  // 0x710051bfe0
    void exit(Player* player) override;           // 0x710051bfe8
    void enter(Player* player) override;          // 0x7100518960
    void update(Player* player) override;         // 0x710051964c
};

class Idle : public State {
public:
    void update(Player* player) override;         // 0x710051c514: empty
    void postCollision(Player* player) override;  // 0x710051c518: empty
    void exit(Player* player) override;           // 0x710051c51c: empty
    void enter(Player* player) override;          // 0x710051c500
};

class Init : public State {
public:
    void enter(Player* player) override;          // 0x710051c548: empty
    void update(Player* player) override;         // 0x710051c54c: empty
    void postCollision(Player* player) override;  // 0x710051c550: empty
    void exit(Player* player) override;           // 0x710051c554: empty
};

class Jump : public State {
public:
    void postCollision(Player* player) override;  // 0x710051d400: empty
    void exit(Player* player) override;           // 0x710051d404: empty
    void enter(Player* player) override;          // 0x710051c580
    void update(Player* player) override;         // 0x710051d30c
};

class KnockBack : public State {
public:
    void postCollision(Player* player) override;  // 0x710051d5e8: empty
    void exit(Player* player) override;           // 0x710051d5ec: empty
    void enter(Player* player) override;          // 0x710051d430
    void update(Player* player) override;         // 0x710051d538
};

class Ototo : public State {
public:
    void postCollision(Player* player) override;  // 0x710051e510
    void enter(Player* player) override;          // 0x710051dc74
    void update(Player* player) override;         // 0x710051df48
    void exit(Player* player) override;           // 0x710051e54c
};

// The paper-plane state (another unit; its methods start at 0x71008dc58c). Only the member
// Player::toPlaneMode sets is mapped.
class PlaneMode : public State {
public:
    ~PlaneMode() override;  // 0x71008dc58c: the key function, not decompiled

    u8 pad_4d[0x54 - 0x4d];
    s32 m_Side;  // 0x54: PLANE_SIDE_*
};

// PlaneMode::m_Side values: from the direction the plane starts in.
const s32 PLANE_SIDE_BACK = 1;   // 180 degrees or more
const s32 PLANE_SIDE_FRONT = 2;  // less than 180 degrees

class Run : public State {
public:
    void exit(Player* player) override;           // 0x710051f220: empty
    void enter(Player* player) override;          // 0x710051e690
    void update(Player* player) override;         // 0x710051ea40
    void postCollision(Player* player) override;  // 0x710051f0f8
};

class Stop : public State {
public:
    void update(Player* player) override;         // 0x7100520580
    void enter(Player* player) override;          // 0x71005203c4
    void postCollision(Player* player) override;  // 0x7100520600
    void exit(Player* player) override;           // 0x710052071c

    bool m_EndHammer;    // 0x4d: put the hammer away once the stop-and-wait no longer keeps it
    std::string m_Anime;  // 0x50
};

class Walk : public State {
public:
    void exit(Player* player) override;           // 0x71005212d8: empty
    void enter(Player* player) override;          // 0x71005209cc
    void update(Player* player) override;         // 0x7100520c70
    void postCollision(Player* player) override;  // 0x71005211b0
};

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
