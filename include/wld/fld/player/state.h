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

    u8 pad_4d[0x50 - 0x4d];
    s32 m_Step;  // 0x50: PLANE_STEP_*
    s32 m_Side;  // 0x54: PLANE_SIDE_*
};

// PlaneMode::m_Step value the shortcut tests look for: the player may open them from the plane.
const s32 PLANE_STEP_SHORTCUT = 7;

// PlaneMode::m_Side values: from the direction the plane starts in.
const s32 PLANE_SIDE_BACK = 1;   // 180 degrees or more
const s32 PLANE_SIDE_FRONT = 2;  // less than 180 degrees

// Bowser's fire breath (methods from 0x71008efb40).
class KoopaBreath : public State {
public:
    ~KoopaBreath() override;  // 0x71008efb40
    void enter(Player* player) override;          // 0x71008efb6c
    void update(Player* player) override;         // 0x71008efc04
    void postCollision(Player* player) override;  // 0x71008f0488
    void exit(Player* player) override;           // 0x71008f0718
};

// The spring jump (methods from 0x71008f0b88).
class JabaraJump : public State {
public:
    ~JabaraJump() override;  // 0x71008f0b88
    void enter(Player* player) override;          // 0x71008f0bb4
    void update(Player* player) override;         // 0x71008f0c88
    void postCollision(Player* player) override;  // 0x71008f1374
    void exit(Player* player) override;           // 0x71008f1424
};

// The start of the ship mode (methods from 0x71008f67e0).
class BeginShipMode : public State {
public:
    ~BeginShipMode() override;  // 0x71008f67e0
    void enter(Player* player) override;          // 0x71008f680c
    void update(Player* player) override;         // 0x71008f69f8
    void postCollision(Player* player) override;  // 0x71008f6da0: empty
    void exit(Player* player) override;           // 0x71008f6da4
};

// The start of the slit mode (methods from 0x71008f72b0).
class BeginSlitMode : public State {
public:
    ~BeginSlitMode() override;  // 0x71008f72b0
    void enter(Player* player) override;          // 0x71008f72dc
    void update(Player* player) override;         // 0x71008f745c
    void postCollision(Player* player) override;  // 0x71008f7b64
    void exit(Player* player) override;           // 0x71008f7c10
};

// The end of the slit mode (methods from 0x71008f7d60).
class EndSlitMode : public State {
public:
    ~EndSlitMode() override;  // 0x71008f7d60
    void enter(Player* player) override;          // 0x71008f7d8c
    void update(Player* player) override;         // 0x71008f7e80
    void postCollision(Player* player) override;  // 0x71008f838c
    void exit(Player* player) override;           // 0x71008f8440
};

// The start of the roll mode (methods from 0x71008f9190).
class BeginRollMode : public State {
public:
    ~BeginRollMode() override;  // 0x71008f9190
    void enter(Player* player) override;          // 0x71008f91bc
    void update(Player* player) override;         // 0x71008f93d4
    void postCollision(Player* player) override;  // 0x71008f9914: empty
    void exit(Player* player) override;           // 0x71008f9918
};

// The end of the roll mode (methods from 0x71008f9b0c).
class EndRollMode : public State {
public:
    ~EndRollMode() override;  // 0x71008f9b0c
    void enter(Player* player) override;          // 0x71008f9b38
    void update(Player* player) override;         // 0x71008f9d98
    void postCollision(Player* player) override;  // 0x71008fa0c4: empty
    void exit(Player* player) override;           // 0x71008fa0c8
};

// The start of the spin hammer (methods from 0x71008e2af8).
class HammerKaiten : public State {
public:
    ~HammerKaiten() override;  // 0x71008e2af8
    void enter(Player* player) override;          // 0x71008e2b24
    void update(Player* player) override;         // 0x71008e2bec
    void postCollision(Player* player) override;  // 0x71008e3428
    void exit(Player* player) override;           // 0x71008e34d8
};

// Sinking into water (methods from 0x71008fa39c).
class WaterDown : public State {
public:
    void exit(Player* player) override;           // 0x71008fab9c: empty
    void enter(Player* player) override;          // 0x71008fa39c
    void update(Player* player) override;         // 0x71008fa4d4
    void postCollision(Player* player) override;  // 0x71008fa9a8
};

// Rising out of water (methods from 0x71008fabc8).
class WaterUp : public State {
public:
    void exit(Player* player) override;           // 0x71008fb530: empty
    void enter(Player* player) override;          // 0x71008fabc8
    void update(Player* player) override;         // 0x71008fae58
    void postCollision(Player* player) override;  // 0x71008fb4a8
};

// The falling half of a jump (methods from 0x7100515fc0).
class AirDown : public State {
public:
    void exit(Player* player) override;           // 0x7100516db8
    void enter(Player* player) override;          // 0x7100515fc0
    void update(Player* player) override;         // 0x710051625c
    void postCollision(Player* player) override;  // 0x7100516ac4
};

// The end of the ship mode (another unit; its methods start at 0x71008f6db0). Only the members
// the state manager sets are mapped.
class EndShipMode : public State {
public:
    ~EndShipMode() override;                      // 0x71008f6db0
    void enter(Player* player) override;          // 0x71008f6ddc
    void update(Player* player) override;         // 0x71008f6ed4
    void postCollision(Player* player) override;  // 0x71008f7294
    void exit(Player* player) override;           // 0x71008f7298

    void setLanding(math::Vec3 pos, f32 dir) {
        m_LandPos = pos;
        m_LandDir = dir;
    }

    u8 pad_4d[0x50 - 0x4d];
    math::Vec3 m_LandPos;  // 0x50: where the ship landed
    f32 m_LandDir;         // 0x60
};

class Stay : public State {
public:
    void postCollision(Player* player) override;  // 0x7100520060
    void enter(Player* player) override;          // 0x710051f24c
    void update(Player* player) override;         // 0x710051f88c
    void exit(Player* player) override;           // 0x71005201c8

    u8 pad_4d[0x68 - 0x4d];
};

// The rising half of a jump (another unit; its methods start at 0x7100516e48). Only the member
// the jump state clears is mapped.
class AirUp : public State {
public:
    void enter(Player* player) override;          // 0x7100516e48
    void update(Player* player) override;         // 0x7100516f64
    void postCollision(Player* player) override;  // 0x7100517258
    void exit(Player* player) override;           // 0x7100518220

    u8 pad_4d[0x50 - 0x4d];
    f32 m_JabaraTime;  // 0x50: 0 when a jabara jump starts, -1 once the state ends
};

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
