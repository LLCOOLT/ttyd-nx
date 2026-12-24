// The script namespace `jin_00`.

#include <algorithm>
#include <cmath>
#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "gfx/models/ext_obj.h"
#include "math/angle.h"
#include "math/interp.h"
#include "math/math.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "nn/util/util_MathEst.h"
#include "wld/angle.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "sys/system.h"
#include "wld/base/state.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/npc.h"
#include "script/ext_pose.h"
#include "script/game.h"
#include "wld/cam/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace jin_00 {

/** One of the event's sequences (0x70 bytes), one per Boo. */
struct Seq {
    math::Vec3 m_Vel;     // 0x0: the speed it flies off at (Huttobu)
    f32 m_Angle;          // 0x10: its angle round the centre, in radians
    u8 pad_14[0x20 - 0x14];
    math::Vec3 m_Offset;  // 0x20: its place from Mario at the start
    f32 m_Rate;           // 0x30: the move from m_From (0) to m_To
    f32 m_Speed;          // 0x34
    u8 pad_38[0x40 - 0x38];
    math::Vec3 m_From;    // 0x40
    math::Vec3 m_To;      // 0x50
    f32 m_Time;  // 0x60: set far ahead by TikadukuStop and Turiageru
    f32 m_Alpha;  // 0x64
    u8 m_Seq;  // 0x68: GetSeq
    u8 pad_69[0x6c - 0x69];
    s32 m_Target;  // 0x6c: -1 for none
};
static_assert(sizeof(Seq) == 0x70, "Seq layout");

// Seq::m_Seq: what a Boo does. Names invented.
const u8 SEQ_WAIT = 0;          // until its turn to appear
const u8 SEQ_APPEAR = 1;        // fades in on the orbit round Mario
const u8 SEQ_APPEARED = 2;      // until all of them are there
const u8 SEQ_READY = 3;         // until its time to turn round
const u8 SEQ_ORBIT = 4;
const u8 SEQ_APPROACH = 5;      // floats to Mario
const u8 SEQ_HESITATE = 6;      // at Mario, but the partner is out
const u8 SEQ_STICK = 7;         // holds on to Mario
const u8 SEQ_CALLED = 9;        // shows a motion of its own on the orbit
const u8 SEQ_10 = 10;           // Unknown: tested by TikadukuStop, nothing sets it
const u8 SEQ_FLY = 11;          // thrown off by the hammer
const u8 SEQ_GATHER_WAIT = 20;  // goes on circling until its turn (Syugo)
const u8 SEQ_GATHER = 21;       // moves to the centre Boo
const u8 SEQ_GATHERED = 22;
const u8 SEQ_BLOWN = 30;        // blown off the atomic Boo (Huttobu)
const u8 SEQ_LIFT = 80;         // lifts Mario (Turiageru)
const u8 SEQ_FLOAT = 81;        // Unknown: bobs up and down, nothing sets it
const u8 SEQ_GONE = 99;

// The Boos' states.
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its
// own file.
__attribute__((visibility("hidden"))) Seq* g_Seqs = nullptr;
// The rest of the event's state.
__attribute__((visibility("hidden"))) s32 g_EndProcNum = 0;
__attribute__((visibility("hidden"))) s32 g_HaritukiNum = 0;
__attribute__((visibility("hidden"))) s32 g_HuttobiNum = 0;
__attribute__((visibility("hidden"))) bool g_EventFlag = false;
// The frames since Mario began to walk (the centre follows him after twelve), the Boos in orbit that
// have been called out (one flag per sound slot), the rate the centre follows at, whether Mario has
// walked, and whether the hammer's sound has played (initTeresa clears the first four).
__attribute__((visibility("hidden"))) f32 g_MoveTime = 0;
__attribute__((visibility("hidden"))) bool g_UsedSlots[10] = {0};
__attribute__((visibility("hidden"))) f32 g_FollowRate = 0;
__attribute__((visibility("hidden"))) bool g_Moving = false;
__attribute__((visibility("hidden"))) bool g_HammerSePlayed = false;
// FAKE: `used` keeps its loads.
__attribute__((used)) math::Vec3 g_RotCenter;

/** The crowd's set-up and update. */
void initTeresa();
void updateTeresa();

}  // namespace jin_00

// Nothing reads this position. Guess: the map's base point.
// FAKE: `used` keeps its store in the static initialiser.
__attribute__((used)) static math::Vec3 s_BasePos(53.5f, 0.0f, 0.0f);

/** Mario's rumble while the Boos hold on to him. */
// FAKE: built by the constructor from a pointer, so that the file's initialiser stores it, as in the game.
static snd::Handle s_AdhereVoice(static_cast<const snd::HandlePtr*>(nullptr));

/** The Boos of the crowd. */
static const wld::fld::nannpc::Entry s_Entries[] = {
    {"テレサ", "N_WaitA1", 0.0f},
    {"テレサ", "N_WaitA1", 5.0f},
    {"テレサ", "N_WaitA1", 10.0f},
    {"テレサ", "N_WaitA1", 15.0f},
    {"テレサ", "N_WaitA1", 20.0f},
    {"テレサ", "N_WaitA1", 25.0f},
    {"テレサ", "N_WaitA1", 30.0f},
    {"テレサ", "N_WaitA1", 35.0f},
    {"テレサ", "N_WaitA1", 40.0f},
    {"テレサ", "N_WaitA1", 45.0f},
    {"テレサ", "N_WaitA1", 50.0f},
    {"テレサ", "N_WaitA1", 55.0f},
    {"テレサ", "N_WaitA1", 60.0f},
    {"テレサ", "N_WaitA1", 65.0f},
    {"テレサ", "N_WaitA1", 70.0f},
    {"テレサ", "N_WaitA1", 75.0f},
    {"テレサ", "N_WalkA1", 0.0f},
    {"テレサ", "N_WalkA1", 2.0f},
    {"テレサ", "N_WalkA1", 4.0f},
    {"テレサ", "N_WalkA1", 6.0f},
    {"テレサ", "N_WalkA1", 8.0f},
    {"テレサ", "N_DamageA1", 0.0f},
    {"テレサ", "N_DamageA1", 2.0f},
    {"テレサ", "N_DamageA1", 4.0f},
    {"テレサ", "N_DamageA1", 6.0f},
    {"テレサ", "N_AttackB1", 0.0f},
    {"テレサ", "N_AttackB1", 1.0f},
    {"テレサ", "N_AttackB1", 2.0f},
    {"テレサ", "N_AttackB1", 3.0f},
    {"テレサ", "N_AttackB1", 4.0f},
    {"テレサ", "N_AttackB1", 5.0f},
    {"テレサ", "N_AttackB1", 6.0f},
    {"テレサ", "N_AttackB1", 7.0f},
    {"テレサ", "N_AttackB1", 8.0f},
    {"テレサ", "N_AttackB1", 9.0f},
    {nullptr, nullptr, 0.0f},
};

/** A random number from `min` to `min + range` in 32768 steps. */
static inline f32 RandStep(f32 min, f32 range) {
    return (math::Randi(0, 0x7fff) / 32767.0f) * range + min;
}

/**
 * The Boos gather round the centre Boo: each moves from where it is to a random point within a ball round
 * it, after a wait of its own.
 */
static void Syugo() {
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    wld::fld::npc::Npc* center = wld::fld::npc::GetHandle("中央テレサ", wld::fld::npc::NpcHandle()).get();
    s32 num = wld::fld::nannpc::GetMassWork().num;
    jin_00::g_EndProcNum = 0;
    jin_00::g_HaritukiNum = 0;
    for (s32 i = 0; i < num; i++, npc++) {
        jin_00::g_Seqs[i].m_From = npc->pos;
        f32 angleXY = RandStep(0.0f, 6.2831f);
        f32 angleZ = RandStep(0.0f, 6.2831f);
        f32 radiusXY = std::sqrt(RandStep(0.0f, 3.5f));
        f32 radiusZ = std::sqrt(RandStep(0.0f, 3.5f));
        {
            jin_00::Seq& seq = jin_00::g_Seqs[i];
            const math::Vec3& pos = center->m_Position;
            seq.m_To.set_x(pos.get_x() + radiusXY * math::CosRad(angleXY));
            seq.m_To.set_y(pos.get_y() + radiusXY * math::SinRad(angleXY));
            seq.m_To.set_z(pos.get_z() + radiusZ * math::CosRad(angleZ));
            seq.m_Rate = 0.0f;
        }
        s32 step = math::Randi(0, 9);
        f32 wait = static_cast<f32>(i & 0xf) + static_cast<f32>(step * 30);
        jin_00::Seq& seq = jin_00::g_Seqs[i];
        seq.m_Alpha = 254.0f;
        seq.m_Seq = jin_00::SEQ_GATHER_WAIT;
        seq.m_Time = wait + 1.0f;
    }
    as::Context::current()->done();
}

/**
 * The Boos are blown off the atomic Boo: each flies out at its angle and falls, every second one with a
 * sound.
 */
static void Huttobu() {
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    wld::fld::npc::Npc* atomic = wld::fld::npc::GetHandle("アトミックテレサ", wld::fld::npc::NpcHandle()).get();
    s32 num = wld::fld::nannpc::GetMassWork().num;
    jin_00::g_EndProcNum = 0;
    for (s32 i = 0; i < num; i++, npc++) {
        jin_00::Seq& seq = jin_00::g_Seqs[i];
        npc->flags = EXTPOSE_FLAG_DispOn | EXTPOSE_FLAG_Pera;
        npc->pos = atomic->m_Position;
        seq.m_Vel.set_x(math::SinRad(seq.m_Angle) * 4.0f * 0.1f);
        f32 vy = RandStep(6.0f, 6.0f) * 0.1f;
        jin_00::Seq& s2 = jin_00::g_Seqs[i];
        s2.m_Vel.set_y(vy);
        f32 cos = math::CosRad(s2.m_Angle);
        f32 vz = cos * 0.1f;
        s2.m_Vel.set_z(vz);
        f32 rand = math::Randi(0, 0x7fff) / 32767.0f;
        jin_00::Seq& s3 = jin_00::g_Seqs[i];
        s3.m_Alpha = 254.0f;
        s3.m_Seq = jin_00::SEQ_BLOWN;
        f32 range = vz > 0.0f ? 7.5f : 3.0f;
        // FAKE: leaves the debug information of these two values out, which changes the order of the sums.
        __attribute__((nodebug)) f32 scaled = rand * range;
        f32 base = vz > 0.0f ? 5.0f : -5.0f;
        f32 z = s3.m_Vel.get_z();
        s3.m_Vel.set_z((base + scaled) * z);
        if (i & 1) {
            snd::se::Play("", "SE_EVT_jin_TRS_Group_Fall", snd::Fade(0.0f), 0.0f, 1.0f);
        }
    }
    as::Context::current()->done();
}

/** Each Boo starts at a random place round Mario, facing him, and comes in after its wait. */
void jin_00::initTeresa() {
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    s32 num = wld::fld::nannpc::GetMassWork().num;
    g_Seqs = static_cast<Seq*>(g_ScriptAllocator.Allocate(0x5780, 0x20));
    for (s32 i = 0; i < num; i++, npc++) {
        npc->flags = EXTPOSE_FLAG_Pera;
        npc->setRotate = true;
        const math::Mtx43& identity = math::Mtx43::Identity();
        Seq& seq = g_Seqs[i];
        npc->mtx = identity;
        seq.m_Vel = math::Vec3Static::Zero();
        seq.m_Angle = 0.0f;
        seq.m_Offset = math::Vec3Static::Zero();
        seq.m_Rate = 0.0f;
        seq.m_Speed = 0.0f;
        seq.m_From = math::Vec3Static::Zero();
        // FAKE: the stores of m_To, m_Time, m_Alpha and m_Seq stand in the game's order, with g_Seqs read again
        // before m_To's z.
        const math::Vec3& zero = math::Vec3Static::Zero();
        seq.m_To.set_x(zero.get_x());
        seq.m_To.set_y(zero.get_y());
        f32 z = zero.get_z();
        std::memset(&seq.m_Time, 0, sizeof(seq.m_Time) + sizeof(seq.m_Alpha));
        seq.m_Seq = SEQ_WAIT;
        Seq& again = g_Seqs[i];
        seq.m_To.set_z(z);
        again.m_Angle = 0.0f;
        f32 time = math::intplGetValue(1, 0.0f, 250.0f, static_cast<f32>(i), 200.0f);
        Seq& boo = g_Seqs[i];
        boo.m_Time = time;
        boo.m_Alpha = 0.0f;
        boo.m_Seq = SEQ_WAIT;
        boo.m_Target = -1;
        boo.m_Speed = math::Randf(0.1f);
        boo.m_Offset.set_x(math::Randf(-40.0f, 40.0f));
        boo.m_Offset.set_y(math::Randf(1.0f, 40.0f));
        boo.m_Offset.set_z(math::Randf(-23.5f, 23.5f));
        npc->pos.set_x(boo.m_Offset.get_x() + mario->m_Position.get_x());
        npc->pos.set_y(boo.m_Offset.get_y());
        npc->pos.set_z(mario->m_Position.get_z() + boo.m_Offset.get_z());
        npc->dir = mario->m_Position.get_x() < npc->pos.get_x() ? 90.0f : 270.0f;
    }
    g_EndProcNum = 0;
    g_HaritukiNum = 0;
    g_HuttobiNum = 0;
    g_MoveTime = 0.0f;
    for (bool& used : g_UsedSlots) {
        used = false;
    }
    g_FollowRate = 0.0f;
    g_Moving = false;
    g_RotCenter = math::Vec3(mario->m_Position.get_x(), 0.0f, mario->m_Position.get_z());
    // The Boos' models glow a little.
    for (auto& model : wld::fld::nannpc::GetMassWork().models) {
        if (model.second != nullptr) {
            model.second->setEmissionAllMaterial(0.01f);
        }
    }
}

/** 90 - `heading`, wrapped into [0, 360): the direction the Boos' turn (MassNpc::angle) is made in. */
static inline f32 TurnFromHeading(f32 heading) {
    if (heading >= 0.0f && heading < 90.0f) {
        return 90.0f - heading;
    } else if (heading >= 90.0f && heading < 180.0f) {
        return 360.0f - (heading + -90.0f);
    } else if (heading >= 180.0f && heading < 270.0f) {
        return (270.0f - heading) + 180.0f;
    } else {
        return (360.0f - heading) + 90.0f;
    }
}

/** Whether the shape's owner is switched on. */
static inline bool IsRootOn(const collision::object::ObjRoot& root) {
    return root.m_Enabled && root.m_Active;
}

/** Whether the Boos advance their sequence (when the event flag is on or no system stop is set). */
static inline bool IsRunning() {
    return jin_00::g_EventFlag || !(sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_STOP);
}

/** The turn of a Boo at pos towards Mario. */
inline f32 TurnToMario(const math::Vec3& pos, const wld::fld::player::Player* mario) {
    math::Vec3 center = mario->m_Position;
    math::Vec3 d = pos - center;
    return TurnFromHeading(wld::AngleABf(0.0f, 0.0f, d.get_x(), d.get_z()));
}

/**
 * Moves the Boo's alpha towards the one (128 to 254) it shows for its turn, by 256 over fifteen frames at
 * most: the less it faces away from the way Mario looks, the fainter. True when the turn lies between a
 * quarter and three quarters round.
 */
inline bool UpdateAlpha(jin_00::Seq& seq, f32 turn, const wld::fld::player::Player* mario) {
    bool full = false;
    f32 diff = std::fabs((math::CorrectDeg((360.0f - mario->m_Dir) + 90.0f) + 0.0f) - turn);
    f32 target;
    if (diff < 90.0f) {
        target = ((90.0f - diff) / 90.0f) * 126.0f + 128.0f;
    } else if (diff < 270.0f) {
        target = 254.0f;
        full = true;
    } else {
        target = ((270.0f - diff) / 90.0f) * 126.0f + 128.0f;
    }
    f32 rate = 256.0f / (pouch::g_PouchData->fieldTimeStep * 15.0f);
    if (!(seq.m_Alpha < target)) {
        seq.m_Alpha = std::fmax(target, seq.m_Alpha - rate);
    } else {
        seq.m_Alpha = std::fmin(seq.m_Alpha + rate, target);
    }
    return full;
}

/** The length of `v` as the crowd measures it. */
static inline f32 LengthOf(const math::Vec3& v) {
    return math::Vec3Static::Distance(math::Vec3Static::Zero(), v);
}

/** `v` as the sound library's vector. */
static inline snd::fnd::Vec3 ToSnd(const math::Vec3& v) {
    math::Vec3 pos = v;
    return snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
}

/** `v` made unit length (zero stays zero). */
static inline math::Vec3 Unit(math::Vec3 v) {
    v.Normalize();
    math::Vec3 res;
    res = v;
    return res;
}

/** The Boo's offset after the turn by its angle (the trail round Mario). */
static inline math::Vec3 TurnedOffset(const jin_00::Seq& seq) {
    math::Vec3 offset(seq.m_Offset.get_x(), 0.0f, seq.m_Offset.get_z());
    math::Mtx43 rot;
    rot.SetRotateAxis('Y', seq.m_Angle);
    return rot.Transform(offset);
}

/** `x` in degrees as a sine, by the estimate. */
static inline f32 SinDeg(f32 degree) {
    return nn::util::SinEst(nn::util::DegreeToRadian(degree));
}

/** The motion the Boo shows while it is held on Mario or flies: (vCount + i * i) % 5 | 0x10. */
static inline s32 HeldTex(s32 i) {
    return static_cast<u32>(pouch::g_PouchData->vCount + i * i) % 5 | 0x10;
}

/** Whether the sprite of the partner in the command state is out (the Boos stop sticking then). */
static inline bool IsPartnerCommand() {
    if (static_cast<s32>(wld::fld::party::g_Manager->getPartyList().size()) < 1) {
        return false;
    }
    wld::fld::party::Party* following = wld::fld::party::g_Manager->m_Following;
    if (following->m_PartyMemberType != pouch::PARTY_VIVIAN) {
        return false;
    }
    u32 index = following->m_Index;
    wld::fld::party::Party* partner = static_cast<wld::fld::party::Party*>(util::g_HandleSlots[following->m_Type][index].object);
    wld::base::State<wld::fld::party::Party>* state = partner->m_StateManager->m_Current;
    return state != nullptr && state->m_Id == wld::fld::party::STATE_COMMAND;
}

/**
 * The Boo's place on the orbit round the centre, shared by the three sequences that gather it: it is shown
 * at the angle it holds; false while a stop keeps it still (hidden once it is past the screen's edge).
 */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
static inline __attribute__((always_inline)) bool OrbitPlace(wld::fld::nannpc::MassNpc* npc, s32 i,
                                                             wld::fld::player::Player* mario, math::Vec3& pos) {
    if (!IsRunning()) {
        if (npc->pos.get_z() < -25.2f) {
            npc->flags &= ~EXTPOSE_FLAG_DispOn;
        }
        return false;
    }
    npc->flags |= EXTPOSE_FLAG_DispOn;
    npc->texId = (static_cast<u32>(pouch::g_PouchData->vCount) / 5 + i * i) & 0xf;
    npc->dir = mario->m_Position.get_x() < npc->pos.get_x() ? 90.0f : 270.0f;
    math::Vec3 turned = TurnedOffset(jin_00::g_Seqs[i]);
    f32 y = jin_00::g_Seqs[i].m_Offset.get_y();
    pos = turned + jin_00::g_RotCenter;
    npc->pos = math::Vec3(pos.get_x(), y, pos.get_z());
    return true;
}

/** The first free sound slot, or -1. */
static inline s32 FindFreeSlot() {
    for (s32 i = 0; i < 10; i++) {
        if (!jin_00::g_UsedSlots[i]) {
            return i;
        }
    }
    return -1;
}

/**
 * The Boos' frame: each Boo appears round Mario, circles him, floats to him and holds on to him (g_HaritukiNum
 * counts them; 20 stop him), and is thrown off when his hammer spins. Syugo gathers the Boos in one place, Huttobu
 * blows them away. The centre of the orbit follows Mario once he has moved.
 */
void jin_00::updateTeresa() {
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    s32 num = wld::fld::nannpc::GetMassWork().num;
    f32 step = pouch::g_PouchData->fieldTimeStep;
    (void)step;

    auto* hitRoot = mario->m_HitShape;
    const collision::hit::ShapeObj* kaiten = hitRoot->FindShape("hammer_kaiten");
    bool kaitenOn = (kaiten->m_Owner == nullptr || IsRootOn(*kaiten->m_Owner)) && kaiten->m_Enabled && kaiten->m_Active;
    if (kaitenOn) {
        if (!g_HammerSePlayed) {
            g_HammerSePlayed = true;
            if (g_HaritukiNum == 1) {
                mario->playSE("SE_EVT_jin_TRS_Fly1", 1.0f, 0.0f);
            } else if (g_HaritukiNum >= 2 && g_HaritukiNum <= 5) {
                mario->playSE("SE_EVT_jin_TRS_Fly2", 1.0f, 0.0f);
            } else if (g_HaritukiNum >= 6 && g_HaritukiNum <= 10) {
                mario->playSE("SE_EVT_jin_TRS_Fly3", 1.0f, 0.0f);
            } else if (g_HaritukiNum >= 11) {
                mario->playSE("SE_EVT_jin_TRS_Fly4", 1.0f, 0.0f);
            }
        }
    } else {
        g_HammerSePlayed = false;
    }

    // The centre of the orbit follows Mario once he has walked for a while.
    math::Vec3 delta;
    delta = mario->m_Position - g_RotCenter;
    if (mario->m_MoveSpeed > 0.0f) {
        g_Moving = true;
    }
    if (g_Moving) {
        g_MoveTime += pouch::g_PouchData->fieldTimeStep;
    }
    if (g_MoveTime > 12.0f) {
        g_FollowRate = std::fmin(g_FollowRate + pouch::g_PouchData->fieldTimeStep * 0.01f, 0.26f);
        if (delta.get_x() != 0.0f || delta.get_y() != 0.0f || delta.get_z() != 0.0f) {
            f32 rate = math::intplGetValue(0, 0.0f, 0.26f, LengthOf(delta), 50.0f);
            if (g_FollowRate > rate) {
                g_FollowRate = rate;
            }
            delta = Unit(delta) * (g_FollowRate * pouch::g_PouchData->fieldTimeStep);
            g_RotCenter = g_RotCenter + delta;
            math::Vec3 rest;
            rest = g_RotCenter - mario->m_Position;
            if (LengthOf(rest) < 0.03f) {
                g_RotCenter = mario->m_Position;
                if (mario->m_MoveSpeed == 0.0f) {
                    g_FollowRate = 0.0f;
                    g_Moving = false;
                    g_MoveTime = 0.0f;
                }
            }
        } else {
            g_RotCenter = mario->m_Position;
            if (mario->m_MoveSpeed == 0.0f) {
                g_FollowRate = 0.0f;
                g_Moving = false;
                g_MoveTime = 0.0f;
            }
        }
    }

    u32 stickBits = mario->m_Flags->event & (wld::fld::player::EVENT_ENTER | wld::fld::player::EVENT_EXIT);
    bool partnerCommand = IsPartnerCommand();
    s32 soundCount = 0;
    // FAKE: `i` is declared before the loop, so that its start value is set after stickBits.
    s32 i;
    for (i = 0; i < num; i++, npc++) {
        // Shared by the cases.
        // BUG: `turn` is only set in SEQ_APPROACH while the Boo is more than 2 away, and is read without a
        // value otherwise.
        math::Vec3 place;
        math::Vec3 diff;
        f32 dist;
        f32 turn;
        s32 tex;
        // FAKE: only SEQ_APPEARED uses it; made here it makes the other cases look larger to the compiler.
        f32 number = static_cast<f32>(i);
        bool full;
        switch (g_Seqs[i].m_Seq) {
        // FAKE: SEQ_GATHERED stands first; the order of the cases decides which values the compiler keeps ready.
        case SEQ_GATHERED: {
            npc->texId = HeldTex(i);
            f32 time = g_Seqs[i].m_Time;
            if ((static_cast<s32>(time) & 7U) == 0) {
                npc->pos.set_x(0.2f + npc->pos.get_x());
            } else if ((static_cast<s32>(time) & 7U) == 3) {
                npc->pos.set_x(-0.2f + npc->pos.get_x());
            }
            g_Seqs[i].m_Time = g_Seqs[i].m_Time + 1.0f;
            break;
        }
        case SEQ_WAIT: {
            bool eventFlag = g_EventFlag;
            if (!eventFlag && (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_STOP)) {
                continue;
            }
            npc->texId = 0;
            g_Seqs[i].m_Time -= pouch::g_PouchData->fieldTimeStep;
            if (g_Seqs[i].m_Time <= 0.0f) {
                if (i == 0) {
                    if (eventFlag) {
                        snd::se::Play("", "SE_EVT_jin_TRS_Group_Appear", snd::Fade(0.0f), 0.0f, 1.0f);
                    } else {
                        snd::se::Play("", "SE_EVT_jin_TRS_Group_Appear2", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                g_Seqs[i].m_Seq++;
            }
            break;
        }
        case SEQ_APPEAR: {
            if (!OrbitPlace(npc, i, mario, place)) {
                continue;
            }
            turn = TurnToMario(place, mario);
            npc->angle = turn;
            {
                f32 ramp = pouch::g_PouchData->fieldTimeStep * 3.0f + g_Seqs[i].m_Alpha;
                g_Seqs[i].m_Alpha = ramp;
                UpdateAlpha(g_Seqs[i], turn, mario);
                if (!(g_Seqs[i].m_Alpha < ramp)) {
                    g_Seqs[i].m_Alpha = ramp;
                    if (!(ramp >= 254.0f)) {
                        break;
                    }
                    g_Seqs[i].m_Alpha = 254.0f;
                }
            }
            g_Seqs[i].m_Seq++;
            g_EndProcNum++;
            break;
        }
        case SEQ_APPEARED: {
            if (!OrbitPlace(npc, i, mario, place)) {
                continue;
            }
            turn = TurnToMario(place, mario);
            npc->angle = turn;
            UpdateAlpha(g_Seqs[i], turn, mario);
            if (g_EndProcNum == 200) {
                g_Seqs[i].m_Time = number + 1.0f;
                g_Seqs[i].m_Seq++;
            }
            break;
        }
        case SEQ_READY:
            if (!OrbitPlace(npc, i, mario, place)) {
                continue;
            }
            g_Seqs[i].m_Time -= pouch::g_PouchData->fieldTimeStep;
            if (g_Seqs[i].m_Time <= 0.0f) {
                npc->flags &= ~EXTPOSE_FLAG_Pera;
                f32 base = static_cast<f32>(i * 30);
                f32 time = static_cast<f32>(math::Randi(0, 0x7fff) % 11 - 5);
                g_Seqs[i].m_Time = base + time + 300.0f;
                g_Seqs[i].m_Seq++;
            }
            break;
        case SEQ_ORBIT: {
            if (!IsRunning()) {
                if (npc->pos.get_z() < -25.2f) {
                    npc->flags &= ~EXTPOSE_FLAG_DispOn;
                }
                continue;
            }
            npc->flags |= EXTPOSE_FLAG_DispOn;
            npc->texId = HeldTex(i);
            math::Vec3 turned = TurnedOffset(g_Seqs[i]);
            diff = turned;
            dist = LengthOf(diff);
            math::Vec3 target = turned + g_RotCenter;
            npc->pos.set_x(target.get_x());
            npc->pos.set_z(target.get_z());
            g_Seqs[i].m_Speed = std::fmin(g_Seqs[i].m_Speed + pouch::g_PouchData->fieldTimeStep * 0.01f, 1.2f);
            g_Seqs[i].m_Angle = math::CorrectDeg(g_Seqs[i].m_Angle + g_Seqs[i].m_Speed * pouch::g_PouchData->fieldTimeStep);
            turn = TurnToMario(npc->pos, mario);
            npc->angle = turn;
            if (dist < 5.0f && g_HuttobiNum > 19) {
                g_Seqs[i].m_Alpha = std::fmax(g_Seqs[i].m_Alpha - 2.125f, 0.0f);
                break;
            }
            full = UpdateAlpha(g_Seqs[i], turn, mario);
            if (g_HuttobiNum < 20) {
                if (full && math::Randi(0, 499) == 312) {
                    s32 slot = FindFreeSlot();
                    if (slot >= 0) {
                        g_Seqs[i].m_Time = 100.0f;
                        g_Seqs[i].m_Target = slot;
                        g_Seqs[i].m_Seq = SEQ_CALLED;
                        g_UsedSlots[slot] = true;
                    }
                }
                if (!partnerCommand && (g_HuttobiNum < 20 || g_HaritukiNum < 20)) {
                    g_Seqs[i].m_Time -= pouch::g_PouchData->fieldTimeStep;
                    if (g_Seqs[i].m_Time <= 0.0f) {
                        g_Seqs[i].m_Offset.set_x(turned.get_x() + g_RotCenter.get_x());
                        g_Seqs[i].m_Offset.set_z(turned.get_z() + g_RotCenter.get_z());
                        g_Seqs[i].m_Time = 0.0f;
                        g_Seqs[i].m_Rate = 0.0f;
                        g_Seqs[i].m_Seq++;
                    }
                }
            }
            break;
        }
        case SEQ_APPROACH:
            if (!IsRunning()) {
                if (npc->pos.get_z() < -25.2f) {
                    npc->flags &= ~EXTPOSE_FLAG_DispOn;
                }
                continue;
            }
            npc->flags |= EXTPOSE_FLAG_DispOn;
            npc->texId = HeldTex(i);
            {
                math::Vec3 offset;
                offset = g_Seqs[i].m_Offset;
                delta = mario->m_Position - offset;
                dist = LengthOf(delta);
                f32 bob = math::intplGetValue(4, 1.5f, 5.0f, dist - 2.0f, 40.0f);
                delta = Unit(delta) * (pouch::g_PouchData->fieldTimeStep * 0.18f);
                math::Vec3 moved = offset + delta;
                offset = moved;
                g_Seqs[i].m_Offset = offset;
                if (LengthOf(offset) > 2.0f) {
                    npc->pos.set_x(moved.get_x());
                    npc->pos.set_z(moved.get_z());
                }
                npc->pos.set_y(bob + (offset.get_y() + bob * SinDeg(g_Seqs[i].m_Rate)));
                g_Seqs[i].m_Rate = pouch::g_PouchData->fieldTimeStep * 6.0f + g_Seqs[i].m_Rate;
                math::CorrectDeg(g_Seqs[i].m_Rate);
                diff = offset - mario->m_Position;
                if (LengthOf(diff) <= 2.0f) {
                    f32 height = (npc->pos - mario->m_Position).get_y();
                    if (height > -0.2f && height < 1.0f) {
                        if (partnerCommand) {
                            g_Seqs[i].m_Seq = SEQ_HESITATE;
                        } else {
                            f32 x = npc->pos.get_x() - mario->m_Position.get_x();
                            g_Seqs[i].m_Offset.set_x(x);
                            g_Seqs[i].m_Offset.set_y(npc->pos.get_y() - mario->m_Position.get_y());
                            g_Seqs[i].m_Offset.set_z((npc->pos.get_z() - mario->m_Position.get_z()) + 0.25f);
                            g_Seqs[i].m_Seq = SEQ_STICK;
                            if (stickBits == 0) {
                                g_HaritukiNum++;
                                if (soundCount < 4) {
                                    soundCount++;
                                    math::Vec3 pos = mario->m_Position;
                                    snd::se::PlayPos("", "VIB_TRS_jin_Adhere",
                                                     ToSnd(pos),
                                                     snd::Fade(0.0f), 0.0f, 1.0f);
                                }
                            }
                        }
                    }
                }
                if (dist > 2.0f) {
                    f32 heading = TurnToMario(npc->pos, mario);
                    f32 from = heading <= 90.0f ? 0.0f : (heading <= 270.0f ? 180.0f : 360.0f);
                    turn = math::intplGetValue(1, from, heading, dist - 2.0f, 5.0f);
                    npc->angle = turn;
                }
                UpdateAlpha(g_Seqs[i], turn, mario);
            }
            break;
        case SEQ_HESITATE:
            if (!IsRunning()) {
                continue;
            }
            if (!partnerCommand) {
                g_Seqs[i].m_Offset.set_x(npc->pos.get_x() - mario->m_Position.get_x());
                g_Seqs[i].m_Offset.set_y(npc->pos.get_y() - mario->m_Position.get_y());
                g_Seqs[i].m_Offset.set_z((npc->pos.get_z() - mario->m_Position.get_z()) + 0.25f);
                g_Seqs[i].m_Seq = SEQ_STICK;
                if (stickBits == 0) {
                    g_HaritukiNum++;
                    if (soundCount < 4) {
                        soundCount++;
                        math::Vec3 pos = mario->m_Position;
                        snd::se::PlayPos("", "VIB_TRS_jin_Adhere",
                                         ToSnd(pos),
                                         snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
            }
            break;
        case SEQ_STICK: {
            if (!IsRunning()) {
                continue;
            }
            npc->texId = HeldTex(i);
            Seq& seq = g_Seqs[i];
            s32 t = static_cast<s32>(seq.m_Time);
            f32 shake = (t & 7) == 0 ? 0.1f : ((t & 7) == 3 ? -0.1f : 0.0f);
            seq.m_Time += 1.0f;
            f32 x = mario->m_Position.get_x() + seq.m_Offset.get_x() + shake;
            npc->pos.set_x(x);
            f32 y = mario->m_Position.get_y() + seq.m_Offset.get_y() + SinDeg(seq.m_Rate) + 1.0f;
            npc->pos.set_y(y);
            f32 z = mario->m_Position.get_z() + seq.m_Offset.get_z();
            npc->pos.set_z(z);
            if (g_HammerSePlayed) {
                delta = math::Vec3(nn::util::neon::VectorSetLanes(x, y, z)) - mario->m_Position;
                delta = Unit(delta);
                g_Seqs[i].m_Vel.set_x(delta.get_x() * 0.42f);
                f32 up = (math::Randi(0, 0x7fff) / 32767.0f) * 0.39999998f + 0.6f;
                g_Seqs[i].m_Vel.set_y(up);
                f32 side = delta.get_z();
                f32 rand = math::Randi(0, 0x7fff) / 32767.0f;
                f32 scale = side > 0.0f ? 0.75f : 0.3f;
                f32 base = side > 0.0f ? 0.52f : -0.5f;
                g_Seqs[i].m_Seq = SEQ_FLY;
                g_Seqs[i].m_Vel.set_z((base + scale * rand) * delta.get_z());
                g_HaritukiNum--;
                g_HuttobiNum++;
                mario->entryEffect("Eff_MAR_FLD_Hummer_Unwind", math::Vec3Static::Zero());
            }
            break;
        }
        case SEQ_CALLED: {
            if (!IsRunning()) {
                continue;
            }
            if (npc->texId != (tex = g_Seqs[i].m_Target + 25)) {
                npc->texId = tex;
                wld::fld::nannpc::SetEntryAnimePlay(tex, true);
                wld::fld::nannpc::ResetEntryAnime(tex);
            }
            {
                math::Vec3 turned = TurnedOffset(g_Seqs[i]);
                dist = LengthOf(delta);
                math::Vec3 target = turned + g_RotCenter;
                npc->pos.set_x(target.get_x());
                npc->pos.set_z(target.get_z());
            }
            g_Seqs[i].m_Speed = std::fmin(g_Seqs[i].m_Speed + pouch::g_PouchData->fieldTimeStep * 0.01f, 1.2f);
            g_Seqs[i].m_Angle = math::CorrectDeg(g_Seqs[i].m_Angle + g_Seqs[i].m_Speed * pouch::g_PouchData->fieldTimeStep);
            turn = TurnToMario(npc->pos, mario);
            npc->angle = turn;
            if (dist < 5.0f && g_HuttobiNum > 19) {
                g_Seqs[i].m_Alpha = std::fmax(g_Seqs[i].m_Alpha - 2.125f, 0.0f);
            } else {
                full = UpdateAlpha(g_Seqs[i], turn, mario);
                g_Seqs[i].m_Time -= pouch::g_PouchData->fieldTimeStep;
                if (!full || g_Seqs[i].m_Time <= 0.0f) {
                    s32 rand = math::Randi(0, 0x7fff);
                    g_Seqs[i].m_Seq = SEQ_ORBIT;
                    g_Seqs[i].m_Time = static_cast<f32>(rand % 301 + 200);
                    g_UsedSlots[g_Seqs[i].m_Target] = false;
                    g_Seqs[i].m_Target = -1;
                }
                break;
            }
            [[fallthrough]];
        }
        case SEQ_FLY: {
            npc->texId = ((pouch::g_PouchData->vCount + i * i) & 3U) + 0x15;
            f32 left = pouch::g_PouchData->fieldTimeStep;
            while (left > 0.0f) {
                f32 dt = std::fmin(left, 1.0f);
                npc->pos.set_x(npc->pos.get_x() + dt * g_Seqs[i].m_Vel.get_x());
                npc->pos.set_y(npc->pos.get_y() + dt * g_Seqs[i].m_Vel.get_y());
                npc->pos.set_z(npc->pos.get_z() + dt * g_Seqs[i].m_Vel.get_z());
                f32 fall = dt * -0.030000001f;
                g_Seqs[i].m_Vel.set_y(g_Seqs[i].m_Vel.get_y() + fall);
                if (npc->pos.get_y() < -2.0f) {
                    npc->flags = 0;
                    g_Seqs[i].m_Seq = SEQ_GONE;
                    break;
                }
                left -= dt;
            }
            break;
        }
        case SEQ_GATHER_WAIT: {
            npc->texId = HeldTex(i);
            {
                math::Vec3 turned = TurnedOffset(g_Seqs[i]);
                diff = turned;
                dist = LengthOf(diff);
                math::Vec3 target = turned + g_RotCenter;
                npc->pos.set_x(target.get_x());
                npc->pos.set_y(npc->pos.get_y() + nn::util::SinEst(g_Seqs[i].m_Rate * 1.2f) * 0.4f * 0.1f);
                npc->pos.set_z(target.get_z());
                f32 rate = pouch::g_PouchData->fieldTimeStep * 0.08f + g_Seqs[i].m_Rate;
                g_Seqs[i].m_Rate = rate > 3.1415927f ? rate - 3.1415927f : rate;
                f32 angle = pouch::g_PouchData->fieldTimeStep * 1.2f + g_Seqs[i].m_Angle;
                g_Seqs[i].m_Angle = angle > 360.0f ? angle - 360.0f : angle;
            }
            turn = TurnToMario(npc->pos, mario);
            npc->angle = turn;
            if (dist < 5.0f) {
                f32 old = g_Seqs[i].m_Alpha;
                f32 limit = std::fmin(old + 2.125f, 254.0f);
                UpdateAlpha(g_Seqs[i], turn, mario);
                g_Seqs[i].m_Alpha = std::fmin(limit, g_Seqs[i].m_Alpha);
            } else {
                UpdateAlpha(g_Seqs[i], turn, mario);
            }
            g_Seqs[i].m_Time -= pouch::g_PouchData->fieldTimeStep;
            if (g_Seqs[i].m_Time <= 0.0f) {
                npc->flags = EXTPOSE_FLAG_DispOn | EXTPOSE_FLAG_Pera;
                g_Seqs[i].m_From.set_x(npc->pos.get_x());
                g_Seqs[i].m_From.set_y(npc->pos.get_y());
                g_Seqs[i].m_From.set_z(npc->pos.get_z());
                g_Seqs[i].m_Rate = 0.0f;
                g_Seqs[i].m_Seq++;
                if (g_Seqs[i].m_From.get_x() < g_Seqs[i].m_To.get_x()) {
                    npc->dir = 270.0f;
                } else {
                    npc->dir = 90.0f;
                }
            }
            break;
        }
        case SEQ_GATHER:
            npc->texId = HeldTex(i);
            if (g_Seqs[i].m_Rate >= 1.0f) {
                g_Seqs[i].m_Seq = SEQ_GATHERED;
                snd::se::PlayPos("", "SFX_STG4_TELESA_TOGETHER1", npc->pos.get_x(), npc->pos.get_y(),
                                 npc->pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                g_EndProcNum++;
            } else {
                f32 r = g_Seqs[i].m_Rate;
                f32 rest = 1.0f - r;
                math::Vec3 from = g_Seqs[i].m_From;
                math::Vec3 to = g_Seqs[i].m_To;
                f32 x = rest * from.get_x() + r * to.get_x();
                f32 y = rest * from.get_y() + r * to.get_y();
                f32 z = rest * from.get_z() + r * to.get_z();
                npc->pos = math::Vec3(nn::util::neon::VectorSetLanes(x, y, z));
                g_Seqs[i].m_Rate = pouch::g_PouchData->fieldTimeStep * 0.01f + g_Seqs[i].m_Rate;
            }
            break;
        case SEQ_BLOWN: {
            npc->texId = ((pouch::g_PouchData->vCount + i * i) & 3U) + 0x15;
            f32 left = pouch::g_PouchData->fieldTimeStep;
            bool gone = false;
            while (left > 0.0f) {
                f32 dt = std::fmin(left, 1.0f);
                npc->pos.set_x(npc->pos.get_x() + dt * g_Seqs[i].m_Vel.get_x());
                npc->pos.set_y(npc->pos.get_y() + dt * g_Seqs[i].m_Vel.get_y());
                npc->pos.set_z(npc->pos.get_z() + dt * g_Seqs[i].m_Vel.get_z());
                f32 fall = dt * -0.030000001f;
                g_Seqs[i].m_Vel.set_y(g_Seqs[i].m_Vel.get_y() + fall);
                if (npc->pos.get_y() < s_BasePos.get_y() + -1.0f) {
                    npc->flags = 0;
                    g_Seqs[i].m_Seq = SEQ_GONE;
                    gone = true;
                    break;
                }
                left -= dt;
            }
            if (gone) {
                g_EndProcNum++;
            }
            break;
        }
        case SEQ_LIFT: {
            npc->texId = HeldTex(i);
            Seq& seq = g_Seqs[i];
            s32 t = static_cast<s32>(seq.m_Time);
            f32 shake = (t & 7) == 0 ? 0.1f : ((t & 7) == 3 ? -0.1f : 0.0f);
            seq.m_Time += 1.0f;
            npc->pos.set_x(mario->m_Position.get_x() + seq.m_Offset.get_x() + shake);
            npc->pos.set_y(mario->m_Position.get_y() + seq.m_Offset.get_y());
            break;
        }
        case SEQ_FLOAT: {
            npc->texId = HeldTex(i);
            f32 bob = math::intplGetValue(4, 1.5f, 5.0f, LengthOf(delta) - 2.0f, 40.0f);
            npc->pos.set_y(bob + (g_Seqs[i].m_Offset.get_y() + bob * SinDeg(g_Seqs[i].m_Rate)));
            g_Seqs[i].m_Rate = pouch::g_PouchData->fieldTimeStep * 6.0f + g_Seqs[i].m_Rate;
            math::CorrectDeg(g_Seqs[i].m_Rate);
            break;
        }
        default:
            break;
        }
        npc->alpha = g_Seqs[i].m_Alpha / 255.0f;
    }

    // Mario slows as the Boos stick to him, and the rumble swells.
    s32 held = g_HaritukiNum;
    mario->m_StickMoveScale = static_cast<f32>(held < 20 ? 20 - held : 0) / 20.0f;
    f32 volume = math::intplGetValue(0, 0.2f, 1.0f, static_cast<f32>(held - 1), 19.0f);
    if (!(s_AdhereVoice.isValid() || g_HaritukiNum < 1)) {
        s_AdhereVoice = mario->playSE("VIB_TRS_jin_Adhere_lp", 1.0f, 0.0f);
        s_AdhereVoice.Get<snd::Voice>()->SetVolume(volume, snd::Fade(0.0f));
    } else if (s_AdhereVoice.isValid()) {
        bool stop = g_HaritukiNum < 1 || partnerCommand;
        snd::Voice* voice = s_AdhereVoice.Get<snd::Voice>();
        if (!stop) {
            if (voice->IsActive()) {
                s_AdhereVoice.Get<snd::Voice>()->SetVolume(volume, snd::Fade(0.0f));
            } else {
                s_AdhereVoice = mario->playSE("VIB_TRS_jin_Adhere_lp", volume, 0.0f);
            }
        } else {
            voice->Stop(snd::Fade(0.0f), false);
        }
    }
}

/** Sets up the crowd of 200 Boos that come at Mario. */
static void ExtEntry() {
    wld::fld::nannpc::SetupWithCount(200, s_Entries, jin_00::initTeresa, jin_00::updateTeresa, nullptr);
    as::Context::current()->done();
}

/** Lets the Boos go on moving during an event, or not. */
static void SetEventFlag(bool flag) {
    jin_00::g_EventFlag = flag;
    as::Context::current()->done();
}

/** Stops the Boos that are not flying off. */
static void TikadukuStop() {
    s32 num = wld::fld::nannpc::GetMassWork().num;
    jin_00::Seq* seqs = jin_00::g_Seqs;
    for (s32 i = 0; i < num; i++) {
        jin_00::Seq& seq = seqs[i];
        if (seq.m_Seq != jin_00::SEQ_10 && seq.m_Seq != jin_00::SEQ_FLY) {
            seq.m_Seq = jin_00::SEQ_ORBIT;
            seq.m_Time = 99999.0f;
        }
    }
    as::Context::current()->done();
}

/** Hides all Boos of the crowd. */
static void DispOff() {
    s32 num = wld::fld::nannpc::GetMassWork().num;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    for (s32 i = 0; i < num; i++, npc++) {
        npc->flags = 0;
    }
    as::Context::current()->done();
}

/** Lets the Boos that hold on to Mario lift him, and lets the others hold still. Guess: from the name. */
static void Turiageru() {
    s32 num = wld::fld::nannpc::GetMassWork().num;
    jin_00::g_EndProcNum = 0;
    jin_00::Seq* seqs = jin_00::g_Seqs;
    for (s32 i = 0; i < num; i++) {
        jin_00::Seq& seq = seqs[i];
        if (seq.m_Seq != jin_00::SEQ_CALLED) {
            if (seq.m_Seq == jin_00::SEQ_STICK) {
                seq.m_Seq = jin_00::SEQ_LIFT;
            } else {
                seq.m_Time = 99999.0f;
            }
        }
    }
    as::Context::current()->done();
}

/** Ends the crowd of Boos. */
static void End() {
    wld::fld::nannpc::ReleaseWithCount();
    as::Context::current()->done();
}

/** What the Boo `index` is doing, as a step of its sequence. */
static s32 GetSeq(s32 index) {
    as::Context::current()->done();
    return jin_00::g_Seqs[index].m_Seq;
}

/** How many Boos have finished their part of the scene. */
static s32 GetEndProcNum() {
    as::Context::current()->done();
    return jin_00::g_EndProcNum;
}

/** How many Boos hold on to Mario. */
static s32 GetHaritukiNum() {
    as::Context::current()->done();
    return jin_00::g_HaritukiNum;
}

/** How many Boos have been thrown off. */
static s32 GetHuttobiNum() {
    as::Context::current()->done();
    return jin_00::g_HuttobiNum;
}

/** Waits until all 200 have finished. */
static void WaitEndSeq() {
    s32 num = jin_00::g_EndProcNum;
    as::Context* context = as::Context::current();
    if (num != 200) {
        context->wait();
    } else {
        context->done();
    }
}

/** The point around which the Boos circle. */
static math::Vec3 GetRotCenter() {
    math::Vec3 center;
    center = jin_00::g_RotCenter;
    as::Context::current()->done();
    return center;
}

/** Slows Mario down by the number of Boos that hold on to him; with 20 of them he cannot move. */
static void MarioSpd() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    mario->m_StickMoveScale = (f32)std::min(jin_00::g_HaritukiNum, 20) / -20.0f + 1.0f;
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void Effect(const math::Vec3& pos) {
    as::Context::current()->done();
}

const s32 NUM_TERESA = 200;
const s32 HARITUKI_MAX = 20;
const s32 HUTTOBASU_MAX = 20;

/** The script API of namespace `jin_00`. */
static as::RegisterGlobalProperty s_NUM_TERESA("jin_00", "as_s32 NUM_TERESA", &NUM_TERESA);
static as::RegisterGlobalProperty s_HARITUKI_MAX("jin_00", "as_s32 HARITUKI_MAX", &HARITUKI_MAX);
static as::RegisterGlobalProperty s_HUTTOBASU_MAX("jin_00", "as_s32 HUTTOBASU_MAX", &HUTTOBASU_MAX);
static as::RegisterGlobalFunction s_ExtEntry("jin_00", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_SetEventFlag("jin_00", asFUNCTION(SetEventFlag), "void SetEventFlag(bool flag)");
static as::RegisterGlobalFunction s_GetSeq("jin_00", asFUNCTION(GetSeq), "int GetSeq(int index)");
static as::RegisterGlobalFunction s_TikadukuStop("jin_00", asFUNCTION(TikadukuStop), "void TikadukuStop(void)");
static as::RegisterGlobalFunction s_Syugo("jin_00", asFUNCTION(Syugo), "void Syugo(void)");
static as::RegisterGlobalFunction s_DispOff("jin_00", asFUNCTION(DispOff), "void DispOff(void)");
static as::RegisterGlobalFunction s_Huttobu("jin_00", asFUNCTION(Huttobu), "void Huttobu(void)");
static as::RegisterGlobalFunction s_Turiageru("jin_00", asFUNCTION(Turiageru), "void Turiageru(void)");
static as::RegisterGlobalFunction s_End("jin_00", asFUNCTION(End), "void End(void)");
static as::RegisterGlobalFunction s_GetEndProcNum("jin_00", asFUNCTION(GetEndProcNum), "int GetEndProcNum(void)");
static as::RegisterGlobalFunction s_GetHaritukiNum("jin_00", asFUNCTION(GetHaritukiNum), "int GetHaritukiNum(void)");
static as::RegisterGlobalFunction s_GetHuttobiNum("jin_00", asFUNCTION(GetHuttobiNum), "int GetHuttobiNum(void)");
static as::RegisterGlobalFunction s_WaitEndSeq("jin_00", asFUNCTION(WaitEndSeq), "void WaitEndSeq(void)");
static as::RegisterGlobalFunction s_GetRotCenter("jin_00", asFUNCTION(GetRotCenter), "math::Vec3 GetRotCenter(void)");
static as::RegisterGlobalFunction s_MarioSpd("jin_00", asFUNCTION(MarioSpd), "void MarioSpd(void)");
static as::RegisterGlobalFunction s_Effect("jin_00", asFUNCTION(Effect), "void Effect(const math::Vec3& pos)");
