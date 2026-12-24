#pragma once

// The X-Naut horde of the chapter 5 boss battle (the units boss/gundan_zako_group1 to group3):
// the members drawn as the large crowd's poses (fld::nannpc::SetupWithCount) and the work they
// share. Only what the group natives use is mapped; the names follow the GameCube release.

#include "math/matrix.h"
#include "math/vector.h"
#include "nn/util/util_MathTypes.h"
#include "snd/handle_ptr.h"
#include "types.h"
#include "wld/btl/unit/model.h"
#include "wld/fld/nannpc.h"

namespace wld {
namespace btl {
namespace unit {
class BTLUNIT;
namespace boss {

// The number of members of the horde, and of each formation.
const s32 ZAKOGUN_MAX = 500;
const s32 ZAKOGUN_GROUP1_NUM = 6;
const s32 ZAKOGUN_GROUP2_NUM = 25;
const s32 ZAKOGUN_GROUP3_NUM = 500;

// ZakoGunWork::flag: the formation in use. The unit names count from 1 (group1 to group3).
const s32 ZAKOGUN_FORMATION_TOWER = 0;    // six members stand on each other's shoulders
const s32 ZAKOGUN_FORMATION_CEILING = 1;  // 25 members hang from the iron frame
const s32 ZAKOGUN_FORMATION_CROWD = 2;    // 500 members stand on the stage and roll as a ball

// ZakoGun::state, for each formation. The scripts' natives set the first state of the attack, the defeat and
// the escape and wait until the members are back in their places or gone; the rest follow by themselves.
// The same in every formation:
const s32 ZAKO_STATE_GONE = -1;
const s32 ZAKO_STATE_INIT = 0;
const s32 ZAKO_STATE_DEAD = 80;  // the start of the defeat; the states up to 89 belong to it
const s32 ZAKO_STATE_ESCAPE = 90;

// The tower.
const s32 ZAKO1_STATE_WAIT = 5;             // until the timer is over
const s32 ZAKO1_STATE_APPEAR = 10;          // put at a random place on the right
const s32 ZAKO1_STATE_RETURN = 12;          // chooses the place beside the unit's home
const s32 ZAKO1_STATE_RUN_HOME = 15;
const s32 ZAKO1_STATE_CLIMB = 16;           // the upper rows, once the row below stands: starts the jump up
const s32 ZAKO1_STATE_CLIMB_JUMP = 17;
const s32 ZAKO1_STATE_STAND = 20;           // in place, bobbing
const s32 ZAKO1_STATE_ATTACK = 30;          // the lower row lifts the others
const s32 ZAKO1_STATE_LIFT = 35;
const s32 ZAKO1_STATE_LIFTED = 36;          // a pause of 30 frames
const s32 ZAKO1_STATE_CHARGE = 40;          // starts the run to 100 before the target
const s32 ZAKO1_STATE_CHARGE_RUN = 45;
const s32 ZAKO1_STATE_LEAP = 50;            // starts the jump onto the target
const s32 ZAKO1_STATE_LEAP_JUMP = 55;
const s32 ZAKO1_STATE_LEAP_HIT = 58;        // the last ten frames of the jump, after the hit
const s32 ZAKO1_STATE_LANDED = 60;          // a pause of 30 frames
const s32 ZAKO1_STATE_ATTACK_END = 62;      // the unit goes home, and its members with RETURN
const s32 ZAKO1_STATE_DEAD_TIP_LOWER = 81;  // the lower row tips over
const s32 ZAKO1_STATE_DEAD_TIP_MIDDLE = 82;
const s32 ZAKO1_STATE_DEAD_TIP_TOP = 83;
const s32 ZAKO1_STATE_DEAD_SPIN = 84;
const s32 ZAKO1_STATE_DEAD_FALL = 85;       // falls on its back
const s32 ZAKO1_STATE_HOLD = 95;            // holds still where the unit is (ZakogunStartSukima)
const s32 ZAKO1_STATE_HOLD_SHAKE = 96;      // the same, shaking

// The ceiling.
const s32 ZAKO2_STATE_APPEAR = 5;         // put under the ceiling
const s32 ZAKO2_STATE_HANG = 10;          // in place
const s32 ZAKO2_STATE_ATTACK = 20;        // starts a swing along the ceiling towards the target
const s32 ZAKO2_STATE_SWING = 25;
const s32 ZAKO2_STATE_DROP = 30;          // lets go above the target
const s32 ZAKO2_STATE_FALL = 35;
const s32 ZAKO2_STATE_LANDED = 40;        // until all have landed
const s32 ZAKO2_STATE_ASIDE_WAIT = 45;
const s32 ZAKO2_STATE_ASIDE_HOP = 48;
const s32 ZAKO2_STATE_ASIDE_RUN = 49;     // off the stage on the left
const s32 ZAKO2_STATE_RETURN = 50;        // starts a swing along the ceiling back to its place
const s32 ZAKO2_STATE_RETURN_SWING = 55;
const s32 ZAKO2_STATE_SHAKE = 60;         // the shaking attack
const s32 ZAKO2_STATE_SHAKE_WAIT = 65;
const s32 ZAKO2_STATE_DEAD_WAIT = 82;
const s32 ZAKO2_STATE_DEAD_DROP = 83;     // falls from the ceiling
const s32 ZAKO2_STATE_DEAD_BOUNCE = 84;   // starts the first bounce
const s32 ZAKO2_STATE_DEAD_BOUNCE_JUMP = 85;
const s32 ZAKO2_STATE_DEAD_BOUNCE2 = 86;  // starts the second, smaller one
const s32 ZAKO2_STATE_DEAD_BOUNCE2_JUMP = 87;
const s32 ZAKO2_STATE_DEAD_SPIN = 88;
const s32 ZAKO2_STATE_DEAD_FALL = 89;     // falls on its back

// The crowd.
const s32 ZAKO3_STATE_WAIT = 3;           // until the timer is over
const s32 ZAKO3_STATE_ENTER = 5;          // starts the run in from the right
const s32 ZAKO3_STATE_ENTER_RUN = 10;
const s32 ZAKO3_STATE_STAND = 15;         // in place
const s32 ZAKO3_STATE_GATHER = 20;        // chooses its place on the ball
const s32 ZAKO3_STATE_GATHER_WAIT = 25;   // the lower places first
const s32 ZAKO3_STATE_GATHER_JUMP = 30;
const s32 ZAKO3_STATE_ON_BALL_WAIT = 35;  // on the ball, until all are
const s32 ZAKO3_STATE_ON_BALL = 40;
const s32 ZAKO3_STATE_SCATTER = 50;       // the ball breaks apart: starts the jump off it
const s32 ZAKO3_STATE_SCATTER_JUMP = 55;
const s32 ZAKO3_STATE_RETURN = 60;        // starts the run back to its place
const s32 ZAKO3_STATE_RETURN_RUN = 65;
const s32 ZAKO3_STATE_DEAD_SPIN = 82;
const s32 ZAKO3_STATE_DEAD_FALL = 85;     // falls on its back

// ZakoGunWork::state: the ball of the crowd (ZakogunAttack32).
const s32 ZAKO_BALL_STATE_START = 0;
const s32 ZAKO_BALL_STATE_BACK_UP = 5;    // rolls to the right
const s32 ZAKO_BALL_STATE_STOP = 6;       // slows down and stands for a moment
const s32 ZAKO_BALL_STATE_CHARGE = 7;     // rolls left over the target and off the stage
const s32 ZAKO_BALL_STATE_RETURN = 8;     // put beyond the right edge
const s32 ZAKO_BALL_STATE_ROLL_IN = 9;
const s32 ZAKO_BALL_STATE_END = 15;       // a pause of 20 frames

// ZakoGun::poseBase: the first texture of each animation. The numbers of textures and of frames each one shows
// always go with the animation (ZakogunSetPose).
const s32 ZAKO_POSE_WAIT = 0;            // 20 textures
const s32 ZAKO_POSE_LIFT = 0x14;         // 1
const s32 ZAKO_POSE_STAND = 0x15;        // 1: in the tower
const s32 ZAKO_POSE_RUN = 0x16;          // 10
const s32 ZAKO_POSE_ATTACK = 0x20;       // 1
const s32 ZAKO_POSE_DAMAGE = 0x21;       // 3
const s32 ZAKO_POSE_JUMP = 0x24;         // 1
const s32 ZAKO_POSE_HANG = 0x25;         // 4
const s32 ZAKO_POSE_HANG_SHAKE = 0x29;   // 3
const s32 ZAKO_POSE_DROP = 0x2c;         // 1
const s32 ZAKO_POSE_HANG_DAMAGE = 0x2d;  // 3

/** One member of the horde (0xa0 bytes). */
struct ZakoGun {
    s8 reserved;      // 0x00: only cleared
    s8 state;         // 0x01: ZAKO_STATE_*, and ZAKO1_, ZAKO2_ or ZAKO3_STATE_* for the formation
    u8 pad_2[0x4 - 0x2];
    // Frames left of the move from start to target, and its length.
    f32 timer;        // 0x04
    f32 timerMax;     // 0x08
    u8 pad_c[0x10 - 0xc];
    math::Vec3 pos;   // 0x10
    math::Vec3 home;  // 0x20
    // The pose's first texture (ZAKO_POSE_*, for MassNpc::texId), the one before it (-1 after the init), and
    // the texture animation: the number of frames, the frames each one is shown and the count.
    s32 poseBase;     // 0x30
    s32 posePrev;     // 0x34
    s32 poseNum;      // 0x38
    s32 poseDiv;      // 0x3c
    s32 poseCount;    // 0x40
    u8 pad_44[0x50 - 0x44];
    math::Vec3 start;   // 0x50
    math::Vec3 target;  // 0x60
    math::Vec3 vel;     // 0x70
    math::Vec3 ofs;     // 0x80
    // The turn in degrees about x, y and z.
    nn::util::Float3 rot;  // 0x90
    u8 pad_9c[0xa0 - 0x9c];
};
static_assert(sizeof(ZakoGun) == 0xa0, "ZakoGun layout");
static_assert(offsetof(ZakoGun, poseBase) == 0x30, "ZakoGun layout");
static_assert(offsetof(ZakoGun, rot) == 0x90, "ZakoGun layout");

// FAKE: one of the work's models. The original never stores the handle's vptr in the work: it sets only
// the handle's fields after it (util::HandleData's defaults), so the handle sits in raw storage with
// only those constructed.
/** A model of the horde. */
class ZakoModelSlot {
public:
    ZakoModelSlot() { util::HandleData* d = new (m_Storage + sizeof(void*)) util::HandleData(util::HandleData::NoInit()); d->m_Index = util::HANDLE_INDEX_NONE; d->m_Serial = 0; d->m_Type = util::HANDLE_TYPE_NONE; d->m_Object = nullptr; }
    ZakoModelSlot& operator=(const ModelHandle& handle) {
        *reinterpret_cast<ModelHandle*>(m_Storage) = handle;
        return *this;
    }
    Model* operator->() { return reinterpret_cast<ModelHandle*>(m_Storage)->operator->(); }
    Model* get() { return reinterpret_cast<ModelHandle*>(m_Storage)->get(); }

private:
    alignas(ModelHandle) u8 m_Storage[sizeof(ModelHandle)];
};

/** The horde's shared work (0x1a0 bytes; allocated by ZakogunExtInit). */
struct ZakoGunWork {
    s32 flag = 0;      // 0x00: the formation in use (ZAKOGUN_FORMATION_*)
    // The index of the unit the formation attacks (BattleWork::m_Units).
    s32 targetId = 0;  // 0x04
    u8 pad_8[0x10 - 0x8];
    math::Vec3 reserved_10;  // 0x10: only cleared
    // The crowd's ball (ZakogunAttack32): its state (ZAKO_BALL_STATE_*) and timer, position, turn and speed,
    // and the time of its stop.
    s32 state = 0;        // 0x20
    f32 timer = 0.0f;     // 0x24
    u8 pad_28[0x30 - 0x28];
    math::Vec3 pos;   // 0x30
    math::Vec3 reserved_40;  // 0x40: only cleared
    math::Vec3 reserved_50;  // 0x50: only cleared
    // The ball's radius: the members gather in a 22 by 22 grid over it (ZakogunExtMain3).
    f32 radius = 0.0f;  // 0x60
    f32 angle = 0.0f;   // 0x64
    u8 pad_68[0x70 - 0x68];
    math::Vec3 speed;   // 0x70: x is the ball's speed
    f32 stopTime = 0.0f;  // 0x80
    u8 pad_84[0x90 - 0x84];
    // The ceiling's move (DownCeil, UpCeil): its start and end, the frames left of it and its
    // length.
    math::Vec3 start;  // 0x90
    math::Vec3 end;    // 0xa0
    f32 timer2 = 0.0f;  // 0xb0
    f32 steps = 0.0f;   // 0xb4
    // The members that have landed (ZakogunAttack2).
    s32 count = 0;      // 0xb8
    u8 pad_bc[0xc0 - 0xbc];
    /** The rolling sound of the third formation's ball. */
    // FAKE: the original stores the ball sound's index before its serial, as snd::Handle::Invalidate
    // does (the default constructor's stores before it are dead).
    struct BallSe : snd::VoiceHandle {
        BallSe() { Invalidate(); }
        using snd::VoiceHandle::operator=;
    };
    BallSe ballSe;  // 0xc0
    // Whether the second formation's fall attack played its sounds of the members going aside
    // and coming back; cleared once all are back in line. The third formation uses the same two
    // for its ball's landing and breaking apart (ZakogunExtMain3), and the next for its leaving.
    bool fallAsideSe = false;   // 0xd0
    bool fallReturnSe = false;  // 0xd1
    bool disappearSe = false;   // 0xd2
    u8 pad_d3[0xd8 - 0xd3];
    // The members (zakogun).
    ZakoGun* members = nullptr;  // 0xd8
    // The models "zako1" to "zako6" of the members in front.
    ZakoModelSlot models[6];  // 0xe0
};
static_assert(sizeof(ZakoGunWork) == 0x1a0, "ZakoGunWork layout");
static_assert(offsetof(ZakoGunWork, radius) == 0x60, "ZakoGunWork layout");
static_assert(offsetof(ZakoGunWork, timer2) == 0xb0, "ZakoGunWork layout");
static_assert(offsetof(ZakoGunWork, models) == 0xe0, "ZakoGunWork layout");

// The work and the members, defined with group1.
extern ZakoGunWork* zakogun_work;
extern ZakoGun* zakogun;

/** The first unit of one of the three groups, or null. */
BTLUNIT* FindZakoGroup();

/**
 * The large crowd's init and frame hooks zakogun_entry sets the horde up with; the frame is the dispatcher of
 * the formations' frames (the GameCube release's zakogun_ext_main1 to 3), which runs the other two.
 */
void ZakogunExtInit();
void ZakogunExtMain();
void ZakogunExtMain2();
void ZakogunExtMain3();

/**
 * The set-up of member `i` and its pose (the GameCube release's zakogun_ext_init123_common): the pose shown
 * below the stage facing right, the member cleared.
 */
void ZakogunExtInitCommon(fld::nannpc::MassNpc* pose, s32 i);

/**
 * Gives every member the still animation of the formation again (the GameCube release's
 * zakogun_damage_pose_cancel).
 */
void ZakogunDamagePoseCancel(bool isFirstCall);

/**
 * Sets member `zako`'s texture animation to `num` textures from `base`, `div` frames each, unless
 * it shows it already (the GameCube release's zakogun_set_pose).
 */
inline void ZakogunSetPose(ZakoGun* zako, s32 base, s32 num, s32 div) {
    if (zako->posePrev == base || zako->poseBase != base) {
        zako->posePrev = zako->poseBase;
        zako->poseBase = base;
        zako->poseNum = num;
        zako->poseDiv = div;
        zako->poseCount = 0;
    }
}

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
