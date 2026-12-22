// The script namespace `tou_02`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "math/angle.h"
#include "math/math.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/chr/chr.h"
#include "wld/chr/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

#include <cmath>
#include <cstring>
#include <map>
#include <string>

#include "gfx/models/ext_obj.h"
#include <random>

namespace tou_02 {

// One fan of the crowd (0x80 bytes), with the large crowd's pose of the same index
// (nannpc::MassNpc).
struct Fan {
    u16 flags;         // 0x00: FAN_FLAG_*
    s16 state;         // 0x02: 0 walking about
    s16 animIdx;       // 0x04: its FanAnim in FanWork::anim, -1 for none
    u8 pad_6[0x10 - 0x6];
    math::Vec3 pos;    // 0x10
    math::Vec3 vel;    // 0x20
    u8 pad_30[0x40 - 0x30];
    // 0x40: where a thrown fan (state 10) flies to; a blown fan's (20) offset so far.
    math::Vec3 target;
    // 0x50: a thrown fan's rise, speed along the ground and fall; a blown fan's step of the offset.
    union {
        struct {
            f32 rise;
            f32 speed;
            f32 gravity;
        };
        struct {
            f32 driftX;
            f32 driftY;
            f32 driftZ;
        };
    };
    s16 timer;         // 0x5c: the frames of the flight left
    u8 pad_5e[0x60 - 0x5e];
    snd::VoiceHandle voice;  // 0x60: the sound it made as it was hit, moved along with it
    bool back;         // 0x70: turned to show its back (the "裏" motions)
    u8 pad_71[0x80 - 0x71];
};
// The fan stands in for Mario, the champion, the reporter or the cameraman (fans 0 to 3): it is
// hidden and not counted.
const u16 FAN_FLAG_STAND_IN = 1;

// One motion of the crowd's entries (0x38 bytes): its character and motion, and the entries it
// spans.
struct FanAnim {
    char name[0x18];
    char anim[0x18];
    s32 start;  // 0x30
    s32 end;    // 0x34: the last entry
};

// The crowd's work (0x488 bytes).
struct FanWork {
    s32 num;             // 0x000: the number of fans
    Fan* fans;           // 0x008
    s32 animNum;         // 0x010
    FanAnim anim[20];    // 0x014
    f32 hammerTimer;     // 0x474: how long Mario's hammer has been out
    s32 count;           // 0x478: the fans still in the lobby (g_EndCount)
    u8 pad_47c[0x488 - 0x47c];
};

// 0x710260a488. Hidden: main reaches it directly.
extern __attribute__((visibility("hidden"))) FanWork* g_FanWork;

// The fans that are left (0x710260a480).
extern __attribute__((visibility("hidden"))) s32 g_EndCount;
// evt_ext_entry's flag: the crowd without the champion's stand-in (0x710260a484).
extern __attribute__((visibility("hidden"))) bool g_EntryFlag;
// Frames of the fans' touch vibration still due, two per touch (0x710260a4a0).
extern __attribute__((visibility("hidden"))) s32 g_TouchVib;

// The range the fans stand in (0x710260a490 to 0x710260a49c).
extern __attribute__((visibility("hidden"))) f32 g_FanMinX;
extern __attribute__((visibility("hidden"))) f32 g_FanMaxX;
extern __attribute__((visibility("hidden"))) f32 g_FanMinZ;
extern __attribute__((visibility("hidden"))) f32 g_FanMaxZ;

// The large crowd's init and main hooks.
void ext_fan_init();
void ext_fan_main();

}  // namespace tou_02

// A position the natives place things from (the map's base point).
static math::Vec3 s_BasePos(0.0f, 0.0f, -14.5f);

// The crowd's models: the frames of each character's walk, from the front and from the back.
static wld::fld::nannpc::Entry s_Entries[] = {
    {"キノピオ", "N_WalkA1", 2.0f},
    {"キノピオ", "N_WalkA1", 6.0f},
    {"キノピオ", "N_WalkA1", 10.0f},
    {"キノピオ", "N_WalkA1", 14.0f},
    {"キノピオ", "N_WalkA1", 18.0f},
    {"キノピオ", "N_WalkA1", 22.0f},
    {"キノピオ", "N_WalkA1", 26.0f},
    {"キノピオ", "N_WalkA1", 30.0f},
    {"キノピオ", "N_WalkA1", 34.0f},
    {"キノピオ", "N_WalkA1", 38.0f},
    {"キノピオ女", "N_WalkA1", 2.0f},
    {"キノピオ女", "N_WalkA1", 6.0f},
    {"キノピオ女", "N_WalkA1", 10.0f},
    {"キノピオ女", "N_WalkA1", 14.0f},
    {"キノピオ女", "N_WalkA1", 18.0f},
    {"キノピオ女", "N_WalkA1", 22.0f},
    {"キノピオ女", "N_WalkA1", 26.0f},
    {"キノピオ女", "N_WalkA1", 30.0f},
    {"キノピオ女", "N_WalkA1", 34.0f},
    {"キノピオ女", "N_WalkA1", 38.0f},
    {"ジュゲム", "N_WalkA1", 0.0f},
    {"ジュゲム", "N_WalkA1", 4.0f},
    {"ジュゲム", "N_WalkA1", 8.0f},
    {"ジュゲム", "N_WalkA1", 12.0f},
    {"ジュゲム", "N_WalkA1", 16.0f},
    {"ジュゲム", "N_WalkA1", 20.0f},
    {"ジュゲム", "N_WalkA1", 24.0f},
    {"ジュゲム", "N_WalkA1", 28.0f},
    {"キノピオ裏", "N_WalkA1", 2.0f},
    {"キノピオ裏", "N_WalkA1", 6.0f},
    {"キノピオ裏", "N_WalkA1", 10.0f},
    {"キノピオ裏", "N_WalkA1", 14.0f},
    {"キノピオ裏", "N_WalkA1", 18.0f},
    {"キノピオ裏", "N_WalkA1", 22.0f},
    {"キノピオ裏", "N_WalkA1", 26.0f},
    {"キノピオ裏", "N_WalkA1", 30.0f},
    {"キノピオ裏", "N_WalkA1", 34.0f},
    {"キノピオ裏", "N_WalkA1", 38.0f},
    {"キノピオ女裏", "N_WalkA1", 2.0f},
    {"キノピオ女裏", "N_WalkA1", 6.0f},
    {"キノピオ女裏", "N_WalkA1", 10.0f},
    {"キノピオ女裏", "N_WalkA1", 14.0f},
    {"キノピオ女裏", "N_WalkA1", 18.0f},
    {"キノピオ女裏", "N_WalkA1", 22.0f},
    {"キノピオ女裏", "N_WalkA1", 26.0f},
    {"キノピオ女裏", "N_WalkA1", 30.0f},
    {"キノピオ女裏", "N_WalkA1", 34.0f},
    {"キノピオ女裏", "N_WalkA1", 38.0f},
    {"ジュゲム裏", "N_WalkA1", 0.0f},
    {"ジュゲム裏", "N_WalkA1", 4.0f},
    {"ジュゲム裏", "N_WalkA1", 8.0f},
    {"ジュゲム裏", "N_WalkA1", 12.0f},
    {"ジュゲム裏", "N_WalkA1", 16.0f},
    {"ジュゲム裏", "N_WalkA1", 20.0f},
    {"ジュゲム裏", "N_WalkA1", 24.0f},
    {"ジュゲム裏", "N_WalkA1", 28.0f},
    {nullptr, nullptr, 0.0f},
};

// A random value from `min` to `max`, as the GameCube's rand() / 32767 gave it.
static inline f32 RandRange(f32 min, f32 max) {
    s32 r = std::uniform_int_distribution<s32>(0, 0x7ffe)(math::g_RandomEngine);
    return static_cast<f32>(r) / 32767.0f * (max - min) + min;
}

// Switches the fan `index` to the motion `anim` of the character `name` (unless it has that
// motion already), at a random frame of it.
static inline void ChangePose(s32 index, const char* name, const char* anim) {
    tou_02::FanWork* work = tou_02::g_FanWork;
    const tou_02::FanAnim* a = work->anim;
    for (s32 i = 0; i < work->animNum; i++, a++) {
        if (std::strcmp(a->name, name) == 0 && std::strcmp(a->anim, anim) == 0) {
            tou_02::Fan& fan = work->fans[index];
            if (fan.animIdx != i) {
                fan.animIdx = i;
                wld::fld::nannpc::MassNpc& npc = wld::fld::nannpc::GetMassWork().table[index];
                npc.texId = std::uniform_int_distribution<s32>(a->start, a->end)(math::g_RandomEngine);
            }
            return;
        }
    }
}

// ChangePose's search as ext_fan_init has it: switches the fan `index` to the motion `anim` of the
// character `name` (unless it has that motion already) and returns that motion, so the caller draws
// its random frame; nullptr when nothing changed. Returning the entry leaves its start/end reads after
// the switch, on the entry pointer (main keeps it in a register) rather than folded onto the loop.
static inline const tou_02::FanAnim* FindPose(s32 index, const char* name, const char* anim) {
    tou_02::FanWork* work = tou_02::g_FanWork;
    const tou_02::FanAnim* a = work->anim;
    for (s32 i = 0; i < work->animNum; i++, a++) {
        if (std::strcmp(a->name, name) == 0 && std::strcmp(a->anim, anim) == 0) {
            tou_02::Fan& fan = work->fans[index];
            if (fan.animIdx != i) {
                fan.animIdx = i;
                return a;
            }
            return nullptr;
        }
    }
    return nullptr;
}

// Sets up the crowd: the motions found in s_Entries, then each fan walking about near the base
// point, facing a random way, as a toad, a toadette or a lakitu.
// 0x7100a397e0
void tou_02::ext_fan_init() {
    FanWork* work = static_cast<FanWork*>(g_ScriptAllocator.Allocate(sizeof(FanWork), 0x20));
    g_FanWork = work;
    std::memset(work, 0, sizeof(FanWork));
    work->num = wld::fld::nannpc::GetMassWork().num;
    Fan* fans = static_cast<Fan*>(g_ScriptAllocator.Allocate(work->num * sizeof(Fan), 0x20));
    work = g_FanWork;
    work->fans = fans;
    std::memset(work->fans, 0, work->num * sizeof(Fan));
    g_FanMinX = 10000.0f;
    g_FanMaxX = -10000.0f;
    g_FanMinZ = 10000.0f;
    g_FanMaxZ = -10000.0f;

    // The motions: one per run of entries of the same character and motion.
    {
        char name[64];
        char anim[64];
        name[0] = '\0';
        anim[0] = '\0';
        work->animNum = -1;
        s32 start;
        s32 i = 0;
        for (const wld::fld::nannpc::Entry* entry = s_Entries; entry->chr != nullptr; entry++, i++) {
            if (std::strcmp(entry->chr, name) != 0) {
                std::strcpy(name, entry->chr);
                anim[0] = '\0';
            }
            if (std::strcmp(entry->anime, anim) != 0) {
                std::strcpy(anim, entry->anime);
                work->animNum++;
                start = i;
            }
            std::strcpy(work->anim[work->animNum].name, name);
            std::strcpy(work->anim[work->animNum].anim, anim);
            work->anim[work->animNum].start = start;
            work->anim[work->animNum].end = i;
        }
        work->animNum++;
    }

    Fan* fan = work->fans;
    wld::fld::nannpc::MassNpc* pose = wld::fld::nannpc::GetMassWork().table.get();
    // The first test reads the count already loaded; each later one reads g_FanWork again.
    s32 n = 0;
    if (work->num > 0) {
        do {
            pose->flags |= 7;
            pose->mtx = math::Mtx43::Identity();
            pose->pos = math::Vec3(0.0f, 0.0f, 0.0f);
            pose->dir = RandRange(0.0f, 360.0f);
            fan->animIdx = -1;
            const FanAnim* found;
            switch (std::uniform_int_distribution<s32>(0, 999)(math::g_RandomEngine) % 3) {
            case 0:
                found = FindPose(n, "キノピオ", "N_WalkA1");
                break;
            case 1:
                found = FindPose(n, "キノピオ女", "N_WalkA1");
                break;
            default:
                found = FindPose(n, "ジュゲム", "N_WalkA1");
                break;
            }
            if (found != nullptr) {
                wld::fld::nannpc::MassNpc& npc = wld::fld::nannpc::GetMassWork().table[n];
                npc.texId = std::uniform_int_distribution<s32>(found->start, found->end)(math::g_RandomEngine);
            }
            fan->state = 0;
            f32 x = RandRange(-100.0f, 100.0f);
            f32 z = RandRange(-100.0f, 100.0f);
            fan->vel = math::Vec3(0.0f, 0.0f, 0.0f);
            fan->voice = snd::VoiceHandle();
            fan->pos = s_BasePos + math::Vec3(x, 0.0f, z) * 0.1f;
            fan->back = false;
        } while (pose++, fan++, ++n < g_FanWork->num);
    }
    g_TouchVib = 0;
}

// The direction from (ax, az) to (bx, bz), as main takes it inline.
static inline f32 CalcDirTo(f32 ax, f32 az, f32 bx, f32 bz) { return math::CalcDir(bx - ax, bz - az); }

// The fan's flight (state 10) or run-away (state 20) starts; its voice is the handle of the
// sound it plays.
static const char* AudienceSe(s16 animIdx, const char* knp, const char* knpk, const char* jgm) {
    const char* se = animIdx == 1 ? knpk : jgm;
    return animIdx == 0 ? knp : se;
}

static inline void PlayFanSe(tou_02::Fan& fan, const char* se) {
    snd::fnd::Vec3 at(fan.pos.get_x(), fan.pos.get_y(), fan.pos.get_z());
    fan.voice = snd::se::PlayPos("", se, at, snd::Fade(0.0f), 0.0f, 1.0f);
}

// Whether the named shape of a hit object takes part in the hits.
static inline bool IsShapeOn(const collision::hit::ShapeObj* shape) {
    return (shape->m_Owner == nullptr || reinterpret_cast<const wld::chr::HitShape*>(shape->m_Owner)->isEnabled()) &&
           shape->m_Enabled && shape->m_Active;
}

// A hit that throws the fan off: it flies to a point far to the side, up and down along an arc.
static void StartFling(tou_02::Fan& fan) {
    fan.state = 10;
    f32 angle = RandRange(135.0f, 225.0f);
    f32 distance = RandRange(400.0f, 500.0f);
    fan.target = math::Vec3(fan.pos.get_x() + distance * math::SinDeg(angle), -100.0f,
                            fan.pos.get_z() - distance * math::CosDeg(angle));
    fan.speed = RandRange(4.0f, 6.0f);
    fan.gravity = RandRange(0.1f, 0.2f);
    f32 dz = fan.target.get_z() - fan.pos.get_z();
    f32 dx = fan.target.get_x() - fan.pos.get_x();
    f32 dy = fan.target.get_y() - fan.pos.get_y();
    f32 length = std::sqrt(dx * dx + dz * dz);
    fan.timer = static_cast<s16>(length / fan.speed);
    f32 frames = static_cast<f32>(fan.timer);
    fan.rise = dy / frames + fan.gravity * frames * 0.5f;
    PlayFanSe(fan, AudienceSe(fan.animIdx, "SE_EVT_tou_Audience_KNP2", "SE_EVT_tou_Audience_KNPK2",
                              "SE_EVT_tou_Audience_JGM2"));
    // FAKE: prevent BranchFolder from tail-merging StartFling's PlayFanSe into StartBlow's
    FAKE_BARRIER();
}

// The partner's wind blows the fan away from Mario's side.
static void StartBlow(tou_02::Fan& fan, const wld::fld::player::Player* mario) {
    f32 angle = CalcDirTo(mario->m_Position.get_x(), mario->m_Position.get_z(), fan.pos.get_x(), fan.pos.get_z());
    wld::fld::party::Party* following = wld::fld::party::g_Manager->m_Following;
    f32 side = 90.0f;
    if (following != nullptr && following->m_PartyMemberType == 5) {
        side = following->m_Direction.isLeft() ? 270.0f : 90.0f;
    }
    f32 away = math::CorrectDeg(side + (math::CorrectDeg(angle - side + 180.0f) - 180.0f) * 0.5f);
    fan.state = 20;
    fan.target = math::Vec3();
    f32 speed = RandRange(0.1f, 0.2f);
    fan.driftX = speed * math::SinDeg(away);
    fan.driftY = RandRange(0.03f, 0.06f);
    fan.driftZ = -(speed * math::CosDeg(away));
    fan.timer = 0x78;
    PlayFanSe(fan, AudienceSe(fan.animIdx, "SE_EVT_tou_Audience_KNP1", "SE_EVT_tou_Audience_KNPK1",
                              "SE_EVT_tou_Audience_JGM1"));
}

// The bits of Flags::action the fans react to: Mario's hammer swinging, and the partner's
// attack (provisional names).
static const u32 ACTION_HAMMER_SWING = 0x2;
static const u32 ACTION_PARTY_HITTING = 0x2800;

// The crowd's frame: the stand-ins follow Mario and the NPCs, the fans walk, flee Mario and his
// hammer and are knocked about, and the range they stand in is kept.
// 0x7100a39db0
void tou_02::ext_fan_main() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if ((mario->getStateManager()->m_Player->m_StopWait->flags & 0x400) == 0 &&
        mario->getStateManager()->m_Player->m_Hammer->m_State == 0) {
        g_FanWork->hammerTimer = 0.0f;
    } else {
        g_FanWork->hammerTimer += pouch::g_PouchData->fieldTimeStep;
    }

    wld::fld::nannpc::MassNpc* poses = wld::fld::nannpc::GetMassWork().table.get();
    Fan* fans = g_FanWork->fans;
    math::Vec3 marioPos(0.0f, 0.0f, 0.0f);
    s32 marioIdx = -1;
    if (g_EntryFlag) {
        marioIdx = 0;
        marioPos = mario->m_Position;
        fans[0].pos = marioPos;
        poses[0].flags &= ~1;
        fans[0].flags |= FAN_FLAG_STAND_IN;
        math::Vec3 repPos = wld::fld::npc::GetHandle("レポーター", wld::fld::npc::NpcHandle())->m_Position;
        fans[1].pos = repPos;
        poses[1].flags &= ~1;
        fans[1].flags |= FAN_FLAG_STAND_IN;
        math::Vec3 camPos = wld::fld::npc::GetHandle("カメラマン１", wld::fld::npc::NpcHandle())->m_Position;
        fans[2].pos = camPos;
        poses[2].flags &= ~1;
        fans[2].flags |= FAN_FLAG_STAND_IN;
        goto stand_in_done;
    } else {
        // The stand-ins: fan 0 at Mario, 1 at the champion, 2 at the reporter, 3 at the cameraman.
        Fan* standInFan = fans;
        wld::fld::nannpc::MassNpc* standInPose = poses;
        for (s32 i = 0; i < 4; i++, standInFan++, standInPose++) {
            math::Vec3 pos;
            switch (i) {
            case 0:
                marioIdx = i;
                pos = mario->m_Position;
                standInFan->pos = pos;
                standInPose->flags &= ~1;
                standInFan->flags |= FAN_FLAG_STAND_IN;
                break;
            case 1:
                pos = wld::fld::npc::GetHandle("チャンピョン", wld::fld::npc::NpcHandle())->m_Position;
                marioPos = pos;
                standInFan->pos = pos;
                standInPose->flags &= ~1;
                standInFan->flags |= FAN_FLAG_STAND_IN;
                break;
            case 2:
                pos = wld::fld::npc::GetHandle("レポーター", wld::fld::npc::NpcHandle())->m_Position;
                standInFan->pos = pos;
                standInPose->flags &= ~1;
                standInFan->flags |= FAN_FLAG_STAND_IN;
                break;
            case 3:
                pos = wld::fld::npc::GetHandle("カメラマン１", wld::fld::npc::NpcHandle())->m_Position;
                standInFan->pos = pos;
                standInPose->flags &= ~1;
                standInFan->flags |= FAN_FLAG_STAND_IN;
                i = 4;
                break;
            }
        }
    }
stand_in_done:

    // How close in depth two fans touch for Mario to feel it.
    f32 touchDepth = g_EntryFlag ? 3.0f : 1.5f;
    for (f32 step = pouch::g_PouchData->fieldTimeStep; step > 0.0f; step -= 1.0f) {
        if (g_FanWork->num > 0) {
            // The fans drift towards the stand-in of the champion.
            Fan* loop1Fan = g_FanWork->fans;
            for (s32 i = 0; i < g_FanWork->num; i++, loop1Fan++) {
                Fan& fan = *loop1Fan;
                if (fan.state != 0) {
                    continue;
                }
                math::Vec3 toward = marioPos - fan.pos;
                if (math::Vec3Static::Distance(math::Vec3::Zero(), toward) > 0.0f) {
                    toward.Normalize();
                    toward.set_y(0.0f);
                    fan.vel += toward * (0.1f * 0.1f);
                }
            }

            // Two fans closer than 3 push each other apart.
            Fan* loop2Fan = g_FanWork->fans;
            for (s32 i = 0; i < g_FanWork->num; i++, loop2Fan++) {
                Fan& fan = *loop2Fan;
                if (fan.state != 0) {
                    continue;
                }
                Fan* loop2Other = g_FanWork->fans;
                for (s32 j = 0; j < g_FanWork->num; j++, loop2Other++) {
                    Fan& other = *loop2Other;
                    if (other.state != 0 || i == j) {
                        continue;
                    }
                    math::Vec3 apart = fan.pos - other.pos;
                    if (math::Vec3Static::DistanceSquared(fan.pos, other.pos) < 9.0f) {
                        math::Vec3 push = apart;
                        push.set_y(0.0f);
                        push.Normalize();
                        fan.vel += push * 0.5f;
                        other.vel -= push * 0.5f;
                        if (((i == marioIdx && (other.flags & FAN_FLAG_STAND_IN) == 0) ||
                             (j == marioIdx && (fan.flags & FAN_FLAG_STAND_IN) == 0)) &&
                            std::fabs(fan.pos.get_z() - other.pos.get_z()) < touchDepth && g_TouchVib < 4) {
                            g_TouchVib += 2;
                        }
                    }
                }
            }

            // Mario's hammer and the partners' attacks hit the fans that are still walking.
            Fan* loop3Fan = g_FanWork->fans;
            for (s32 i = 0; i < g_FanWork->num; i++, loop3Fan++) {
                Fan& fan = *loop3Fan;
                if (fan.state != 0) {
                    continue;
                }
                wld::fld::player::Player* p = wld::fld::g_Manager->m_PlayerManager->find("mario");
                if ((fan.flags & FAN_FLAG_STAND_IN) != 0) {
                    continue;
                }
                bool flung = false;
                if (p->m_Position.get_y() <= 0.99f) {
                    collision::hit::ShapeObj* impact =
                        reinterpret_cast<collision::object::ObjRoot*>(p->m_HitShape)->FindShape("hammer_impact");
                    if (IsShapeOn(impact) && (p->m_Flags->action & ACTION_HAMMER_SWING) != 0) {
                        f32 dx = p->m_SystemCtrl->hammerHeadPos.get_x() - fan.pos.get_x();
                        f32 dz = p->m_SystemCtrl->hammerHeadPos.get_z() - fan.pos.get_z();
                        flung = std::sqrt(dx * dx + dz * dz) <= 7.0f;
                    }
                    if (!flung) {
                        collision::hit::ShapeObj* kaiten =
                            reinterpret_cast<collision::object::ObjRoot*>(p->m_HitShape)->FindShape("hammer_kaiten");
                        if (IsShapeOn(kaiten)) {
                            f32 dx = p->m_Position.get_x() - fan.pos.get_x();
                            f32 dz = p->m_Position.get_z() - fan.pos.get_z();
                            flung = std::sqrt(dx * dx + dz * dz) <= 7.0f;
                        }
                    }
                }
                if (!flung) {
                    wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
                    if (party != nullptr) {
                        if (party->m_PartyMemberType == 2) {
                            if ((p->m_Flags->action & ACTION_PARTY_HITTING) != 0) {
                                flung = math::Vec3Static::Distance(fan.pos, party->m_Position) <= 2.4f;
                            }
                        } else if (party->m_PartyMemberType == 5) {
                            collision::hit::ShapeObj* wind =
                                reinterpret_cast<collision::object::ObjRoot*>(party->m_HitShape)->FindShape("wind_hit");
                            if (IsShapeOn(wind)) {
                                // The wind reaches as far across as the fan lies along the line it
                                // blows, within 3 of the partner's depth.
                                math::Vec3 at = fan.pos;
                                wld::fld::player::Player* windMario = wld::fld::player::g_Manager->find("mario");
                                f32 width = 0.0f;
                                if (windMario != nullptr) {
                                    if (wld::fld::party::g_Manager->isInCloudWind(
                                            math::Vec3(at.get_x(), 1.0f, at.get_z()))) {
                                        f32 angle = CalcDirTo(windMario->m_Position.get_x(),
                                                                   windMario->m_Position.get_z(), at.get_x(),
                                                                   at.get_z());
                                        width = std::fabs(math::CosDeg(
                                                    math::CorrectDeg(angle - windMario->m_Direction.m_Angle))) *
                                                100.0f;
                                    }
                                }
                                if (std::fabs(at.get_x() - party->m_Position.get_x()) < width &&
                                    std::fabs(at.get_z() - party->m_Position.get_z()) <= 3.0f) {
                                    StartBlow(fan, mario);
                                    continue;
                                }
                            }
                        }
                    }
                }
                if (!flung) {
                    wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
                    if (party != nullptr && party->m_PartyMemberType == 3) {
                        collision::hit::ShapeObj* blast =
                            reinterpret_cast<collision::object::ObjRoot*>(party->m_HitShape)->FindShape("blast_hit");
                        if (IsShapeOn(blast)) {
                            flung = math::Vec3Static::Distance(fan.pos, party->m_Position) <= 8.0f;
                        }
                    }
                }
                if (flung) {
                    StartFling(fan);
                }
            }
        }

        g_FanWork->count = g_FanWork->num;
        // Each fan's step by its state: 0 walking, 10 thrown along an arc, 20 blown away, 100 gone.
        Fan* loop4Fan = g_FanWork->fans;
        wld::fld::nannpc::MassNpc* loop4Pose = wld::fld::nannpc::GetMassWork().table.get();
        for (s32 i = 0; i < g_FanWork->num; i++, loop4Fan++, loop4Pose++) {
            Fan& fan = *loop4Fan;
            wld::fld::nannpc::MassNpc& pose = *loop4Pose;
            switch (fan.state) {
            case 10: {
                f32 y = fan.pos.get_y() + fan.rise * 0.1f;
                fan.pos.set_y(y);
                fan.rise -= fan.gravity;
                f32 heading = CalcDirTo(fan.pos.get_x(), fan.pos.get_z(), fan.target.get_x(), fan.target.get_z());
                f32 x = fan.pos.get_x() + fan.speed * math::SinDeg(heading) * 0.1f;
                f32 z = fan.pos.get_z() - fan.speed * math::CosDeg(heading) * 0.1f;
                fan.pos = math::Vec3(x, y, z);
                fan.timer--;
                if (fan.timer < 0) {
                    fan.state = 100;
                }
                snd::se::SetPos(fan.voice, snd::fnd::Vec3(fan.pos.get_x(), fan.pos.get_y(), fan.pos.get_z()));
                break;
            }
            case 0: {
                math::Vec3 heading = fan.vel;
                heading.Normalize();
                fan.vel = heading * 0.1f;
                math::Vec3 away = math::Vec3::Zero();
                away = fan.pos - mario->m_Position;
                f32 near = math::Vec3Static::DistanceSquared(fan.pos, mario->m_Position);
                f32 next = math::Vec3Static::DistanceSquared(fan.pos + fan.vel, mario->m_Position);
                if (near < 6.25f && next < near) {
                    // Walking into Mario: bounce off him.
                    math::Vec3 normal = away;
                    normal.set_y(0.0f);
                    normal.Normalize();
                    fan.vel = fan.vel - normal * (fan.vel.Dot(normal) * 2.0f);
                    if (i != marioIdx && g_TouchVib < 4) {
                        g_TouchVib += 2;
                    }
                } else {
                    fan.pos = math::Vec3(fan.pos.get_x() + fan.vel.get_x(), fan.pos.get_y(),
                                         fan.pos.get_z() + fan.vel.get_z());
                    fan.vel = math::Vec3(fan.vel.get_x() * 0.6f, fan.vel.get_y(), fan.vel.get_z() * 0.6f);
                }
                if (i != marioIdx) {
                    // The range of the stage, and the door of the arena.
                    f32 minX = s_BasePos.get_x() - 30.0f;
                    if (fan.pos.get_x() < minX) {
                        fan.pos.set_x(minX);
                    }
                    f32 maxX = s_BasePos.get_x() + 30.0f;
                    if (maxX < fan.pos.get_x()) {
                        fan.pos.set_x(maxX);
                    }
                    f32 maxZ = (static_cast<f32>(i) / 100.0f + 170.0f) * 0.1f + s_BasePos.get_z();
                    if (maxZ < fan.pos.get_z()) {
                        fan.pos.set_z(maxZ);
                    }
                    if (fan.pos.get_z() <= -30.5f) {
                        fan.pos.set_z(-30.5f);
                    }
                    if (fan.pos.get_x() >= -7.0f && fan.pos.get_x() <= 7.0f && fan.pos.get_z() <= -25.0f) {
                        auto& list = wld::fld::g_Manager->m_MobjManager->m_ChrList;
                        for (auto it = list.begin(); it != list.end(); ++it) {
                            if (std::strcmp(it->m_Name, "Mobj_DoorArenaC_1") == 0) {
                                wld::fld::mobj::Mobj* door = wld::chr::DynamicCast<wld::fld::mobj::Mobj>(&*it);
                                if (door != nullptr) {
                                    const char* motion = door->m_ModelLoads.m_AnimeNames[0].c_str();
                                    if (std::strcmp(motion, "開く") == 0 || std::strcmp(motion, "開く静止") == 0) {
                                        // The door is opening: the fans are pushed back in front of it.
                                        fan.pos.set_z(fan.pos.get_z() + 0.2f);
                                        if (-25.0f <= fan.pos.get_z()) {
                                            fan.pos.set_z(-25.0f);
                                        }
                                    }
                                }
                                break;
                            }
                        }
                    }
                }
                break;
            }
            case 20: {
                fan.timer--;
                if (fan.timer <= 0) {
                    fan.state = 100;
                } else {
                    fan.target = math::Vec3(fan.target.get_x() + fan.driftX, fan.target.get_y() + fan.driftY,
                                            fan.target.get_z() + fan.driftZ);
                    fan.pos = fan.pos + fan.target * 0.1f;
                }
                snd::se::SetPos(fan.voice, snd::fnd::Vec3(fan.pos.get_x(), fan.pos.get_y(), fan.pos.get_z()));
                break;
            }
            case 100: {
                pose.flags &= ~3;
                fan.state++;
                break;
            }
            }
            if ((fan.flags & FAN_FLAG_STAND_IN) != 0 || fan.state != 0) {
                g_FanWork->count--;
            }
            pose.pos = fan.pos;
            pose.dir = CalcDirTo(marioPos.get_x(), marioPos.get_z(), fan.pos.get_x(), fan.pos.get_z());
        }

        g_FanMinX = 10000.0f;
        g_FanMaxX = -10000.0f;
        g_FanMinZ = 10000.0f;
        g_FanMaxZ = -10000.0f;
        s32 loop5Num = g_FanWork->num;
        Fan* loop5Fan = g_FanWork->fans;
        wld::fld::nannpc::MassNpc* loop5Pose = poses;
        for (s32 i = 0; i < loop5Num; i++, loop5Fan++, loop5Pose++) {
            // The stand-in fan 0 does not count.
            if ((loop5Pose->flags & 1) && loop5Fan->state == 0 && i != marioIdx) {
                f32 x = loop5Pose->pos.get_x();
                f32 z = loop5Pose->pos.get_z();
                if (x < g_FanMinX) {
                    g_FanMinX = x;
                }
                if (x > g_FanMaxX) {
                    g_FanMaxX = x;
                }
                if (z > g_FanMaxZ) {
                    g_FanMaxZ = z;
                }
                if (z < g_FanMinZ) {
                    g_FanMinZ = z;
                }
            }
        }
    }
    g_EndCount = g_FanWork->count;

    // The fans past the champion's depth show their backs.
    Fan* loop6Fan = g_FanWork->fans;
    for (s32 i = 0; i < g_FanWork->num; i++, loop6Fan++) {
        Fan& fan = *loop6Fan;
        if (fan.state != 0) {
            continue;
        }
        if (fan.pos.get_z() > marioPos.get_z() + 0.5f) {
            if (!fan.back) {
                fan.back = true;
                const FanAnim* anim = nullptr;
                if (fan.animIdx == 2) {
                    anim = FindPose(i, "ジュゲム裏", "N_WalkA1");
                } else if (fan.animIdx == 1) {
                    anim = FindPose(i, "キノピオ女裏", "N_WalkA1");
                } else if (fan.animIdx == 0) {
                    anim = FindPose(i, "キノピオ裏", "N_WalkA1");
                }
                if (anim != nullptr) {
                    poses[i].texId = std::uniform_int_distribution<s32>(anim->start, anim->end)(math::g_RandomEngine);
                }
            }
        } else if (fan.pos.get_z() < marioPos.get_z() - 0.5f && fan.back) {
            fan.back = false;
            const FanAnim* anim = nullptr;
            if (fan.animIdx == 5) {
                anim = FindPose(i, "ジュゲム", "N_WalkA1");
            } else if (fan.animIdx == 4) {
                anim = FindPose(i, "キノピオ女", "N_WalkA1");
            } else if (fan.animIdx == 3) {
                anim = FindPose(i, "キノピオ", "N_WalkA1");
            }
            if (anim != nullptr) {
                poses[i].texId = std::uniform_int_distribution<s32>(anim->start, anim->end)(math::g_RandomEngine);
            }
        }
    }

    if (g_TouchVib > 0) {
        if ((g_TouchVib & 1) == 0) {
            wld::fld::player::Player* p = wld::fld::g_Manager->m_PlayerManager->find("mario");
            auto* obj = reinterpret_cast<collision::object::ObjRoot*>(p->m_HitShape);
            if (obj->FindShape(".")->m_Group != 4) {
                math::Vec3 pos = p->m_Position;
                snd::se::PlayPos("", "VIB_NPC_tou_Touch",
                                 snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }
        g_TouchVib--;
        if (g_TouchVib < 0) {
            g_TouchVib = 0;
        }
    }
}

// Sets the crowd of `pose_num` fans up; `flag` leaves the champion's stand-in out.
// 0x7100a394a0
static void evt_ext_entry(s32 pose_num, s32 flag) {
    wld::fld::nannpc::SetupWithCount(pose_num, s_Entries, tou_02::ext_fan_init, tou_02::ext_fan_main, nullptr);
    std::map<std::string, gfx::models::ExtObj*>& models = wld::fld::nannpc::GetMassWork().models;
    for (std::map<std::string, gfx::models::ExtObj*>::iterator it = models.begin(); it != models.end(); ++it) {
        gfx::models::ExtObj* model = it->second;
        if (model != nullptr) {
            model->m_SkipFrustumCulling = true;
            model->m_ReflectionFlags |= gfx::models::DefaultObj::REFLECTION_FLAG_FACE_TARGET;
        }
    }
    tou_02::g_EntryFlag = flag != 0;
    tou_02::g_EndCount = pose_num;
    as::Context::current()->done();
}

static void evt_ext_init() {
    tou_02::g_EndCount = 0;
    as::Context::current()->done();
}

static s32 evt_end_count() {
    as::Context::current()->done();
    return tou_02::g_EndCount;
}

static void get_fan_pos_range(f32& min_x, f32& max_x, f32& min_z, f32& max_z) {
    min_x = tou_02::g_FanMinX;
    max_x = tou_02::g_FanMaxX;
    min_z = tou_02::g_FanMinZ;
    max_z = tou_02::g_FanMaxZ;
    as::Context::current()->done();
}


// The script API of namespace `tou_02`.
static as::RegisterGlobalFunction s_evt_ext_init("tou_02", asFUNCTION(evt_ext_init), "void evt_ext_init()");
static as::RegisterGlobalFunction s_evt_ext_entry("tou_02", asFUNCTION(evt_ext_entry), "void evt_ext_entry(int pose_num, int flag)");
static as::RegisterGlobalFunction s_evt_end_count("tou_02", asFUNCTION(evt_end_count), "as_s32 evt_end_count()");
static as::RegisterGlobalFunction s_get_fan_pos_range("tou_02", asFUNCTION(get_fan_pos_range), "void get_fan_pos_range(as_f32& min_x, as_f32& max_x, as_f32& min_z, as_f32& max_z)");
