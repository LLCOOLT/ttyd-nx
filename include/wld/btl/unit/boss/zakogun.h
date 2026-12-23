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

// One member of the horde (0xa0 bytes).
struct ZakoGun {
    s8 reserved;      // 0x00: only cleared
    // The member's state; -1 once it has left (the escape natives wait for it). Group 1: 20 in
    // line, 30 attacking, 80-89 dead, 90 escaping, 95/96 holding still (ZakogunStartSukima).
    s8 state;         // 0x01
    u8 pad_2[0x4 - 0x2];
    // Frames left of the move from start to target, and its length.
    f32 timer;        // 0x04
    f32 timerMax;     // 0x08
    u8 pad_c[0x10 - 0xc];
    math::Vec3 pos;   // 0x10
    math::Vec3 home;  // 0x20
    // The pose's texture (MassNpc::texId), the one before it (-1 after the init), and the
    // texture animation: the number of frames, the frames each one is shown and the count.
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
    // The turn in degrees about x, y and z: plain floats (main stores them one by one).
    nn::util::Float3 rot;  // 0x90
    u8 pad_9c[0xa0 - 0x9c];
};
static_assert(sizeof(ZakoGun) == 0xa0, "ZakoGun layout");
static_assert(offsetof(ZakoGun, poseBase) == 0x30, "ZakoGun layout");
static_assert(offsetof(ZakoGun, rot) == 0x90, "ZakoGun layout");

// FAKE: one of the work's models. Main never stores the handle's vptr in the work: it sets only the
// handle's fields after it (util::HandleData's defaults), so the handle sits in raw storage with only
// those constructed.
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

// The horde's shared work (0x1a0 bytes; allocated by ZakogunExtInit).
struct ZakoGunWork {
    // The formation in use: 0 to 2 for group1 to group3.
    s32 flag = 0;      // 0x00
    // The index of the unit the formation attacks (BattleWork::m_Units).
    s32 targetId = 0;  // 0x04
    u8 pad_8[0x10 - 0x8];
    math::Vec3 unk_10;  // 0x10: only cleared
    // The third formation's ball (ZakogunAttack32): its state and timer, position, turn and speed,
    // and the time of its stop.
    s32 state = 0;        // 0x20
    f32 timer = 0.0f;     // 0x24
    u8 pad_28[0x30 - 0x28];
    math::Vec3 pos;   // 0x30
    math::Vec3 unk_40;  // 0x40: only cleared
    math::Vec3 unk_50;  // 0x50: only cleared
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
    // The rolling sound of the third formation's ball.
    // FAKE: main stores the ball sound's index before its serial, as snd::Handle::Invalidate does
    // (the default constructor's stores before it are dead).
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

// The work (0x71025b5e90) and the members (0x71025b5e98), defined with group1.
extern ZakoGunWork* zakogun_work;
extern ZakoGun* zakogun;

// The first unit of one of the three groups, or null (0x71006fb1f0).
BTLUNIT* FindZakoGroup();

// The large crowd's init and frame hooks zakogun_entry sets the horde up with (0x71006f8b50,
// 0x71006f9030); the frame is the dispatcher of the formations' frames (the GameCube release's
// zakogun_ext_main1 to 3), which runs the other two.
void ZakogunExtInit();
void ZakogunExtMain();
void ZakogunExtMain2();  // 0x71006fd980
void ZakogunExtMain3();  // 0x71006ffb30

// The set-up of member `i` and its pose (the GameCube release's zakogun_ext_init123_common): the
// pose shown below the stage facing right, the member cleared (0x71006fb8d0).
void ZakogunExtInitCommon(fld::nannpc::MassNpc* pose, s32 i);

// Gives every member the still animation of the formation again (0x71006fb110; the GameCube
// release's zakogun_damage_pose_cancel).
void ZakogunDamagePoseCancel(bool isFirstCall);

// Sets member `zako`'s texture animation to `num` textures from `base`, `div` frames each, unless
// it shows it already (the GameCube release's zakogun_set_pose).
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
