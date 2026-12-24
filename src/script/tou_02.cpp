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
#include "script/ext_pose.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/angle.h"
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
#include "wld/system.h"

#include <cmath>
#include <cstring>
#include <map>
#include <string>

#include "gfx/models/ext_obj.h"
#include <random>

namespace tou_02 {

/** One fan of the crowd (0x80 bytes), with the large crowd's pose of the same index (nannpc::MassNpc). */
struct Fan {
    u16 flags;         // 0x00: FAN_FLAG_*
    s16 state;         // 0x02: FAN_STATE_*
    s16 animIdx;       // 0x04: its FanAnim in FanWork::anim, -1 for none
    u8 pad_6[0x10 - 0x6];
    math::Vec3 pos;    // 0x10
    math::Vec3 vel;    // 0x20
    u8 pad_30[0x40 - 0x30];
    // 0x40: where a thrown fan flies to; a blown fan's offset so far.
    math::Vec3 target;
    /** 0x50: a thrown fan's rise, speed along the ground and fall; a blown fan's step of the offset. */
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

// Fan::state. Names invented.
const s16 FAN_STATE_WALK = 0;
const s16 FAN_STATE_THROWN = 10;  // flies off along an arc
const s16 FAN_STATE_BLOWN = 20;   // blown away by the wind
const s16 FAN_STATE_END = 100;    // hides the fan, then goes on to a state without a step

/** One motion of the crowd's entries (0x38 bytes): its character and motion, and the entries it spans. */
struct FanAnim {
    char name[0x18];
    char anim[0x18];
    s32 start;  // 0x30
    s32 end;    // 0x34: the last entry
};

/** The crowd's work (0x488 bytes). */
struct FanWork {
    s32 num;             // 0x000: the number of fans
    Fan* fans;           // 0x008
    s32 animNum;         // 0x010
    FanAnim anim[20];    // 0x014
    f32 hammerTimer;     // 0x474: how long Mario's hammer has been out
    s32 count;           // 0x478: the fans still in the lobby (g_EndCount)
    u8 pad_47c[0x488 - 0x47c];
};

FanWork* g_FanWork;

// The fans that are left.
s32 g_EndCount;
// evt_ext_entry's flag: the crowd without the champion's stand-in.
bool g_EntryFlag;
// Frames of the fans' touch vibration still due, two per touch.
s32 g_TouchVib;

// The range the fans stand in.
f32 g_FanMinX;
f32 g_FanMaxX;
f32 g_FanMinZ;
f32 g_FanMaxZ;

/** The large crowd's init and main hooks. */
void ext_fan_init();
void ext_fan_main();
/** The parts of the main hook. */
void ext_fan_gather(const math::Vec3& center);
void ext_fan_separate(s32 marioIdx, f32 touchDepth);
void ext_fan_turn(const math::Vec3& center);

}  // namespace tou_02

/** A position the natives place things from (the map's base point). */
static math::Vec3 s_BasePos(0.0f, 0.0f, -14.5f);

/** The crowd's models: the frames of each character's walk, from the front and from the back. */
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

/** A random value from `min` to `max`, as the GameCube's rand() / 32767 gave it. */
static inline f32 RandRange(f32 min, f32 max) {
    s32 r = std::uniform_int_distribution<s32>(0, 0x7ffe)(math::g_RandomEngine);
    return static_cast<f32>(r) / 32767.0f * (max - min) + min;
}

/**
 * Switches the fan `index` to the motion `anim` of the character `name` (unless it has that motion already)
 * and returns that motion, so the caller draws its random frame; nullptr when nothing changed.
 */
static inline const tou_02::FanAnim* FindPose(s32 index, const char* name, const char* anim) {
    tou_02::FanWork* work = tou_02::g_FanWork;
    const tou_02::FanAnim* a = work->anim;
    s32 i;
    for (i = 0; i < work->animNum; i++, a++) {
        if (std::strcmp(a->name, name) == 0 && std::strcmp(a->anim, anim) == 0) {
            break;
        }
    }
    if (i < work->animNum) {
        tou_02::Fan& fan = work->fans[index];
        if (fan.animIdx != i) {
            fan.animIdx = i;
            return a;
        }
    }
    return nullptr;
}

/**
 * Sets up the crowd: the motions found in s_Entries, then each fan walking about near the base point, facing
 * a random way, as a toad, a toadette or a lakitu.
 */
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
            pose->flags |= EXTPOSE_FLAG_DispOn | EXTPOSE_FLAG_Pera | EXTPOSE_FLAG_ShadowOff;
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
            fan->state = FAN_STATE_WALK;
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

/** `deg` in radians. */
static inline f32 DegToRad(f32 deg) {
    return deg * 6.2831855f / 360.0f;
}

/** The voice of a fan by its motion (0 a toad, 1 a toadette, 2 a lakitu). */
static inline const char* AudienceSe(s16 animIdx, const char* knp, const char* knpk, const char* jgm) {
    const char* se = animIdx == 1 ? knpk : jgm;
    return animIdx == 0 ? knp : se;
}

/** The vibration of a fan touching Mario at `pos`. */
static inline void PlayTouch(const math::Vec3& pos) {
    snd::se::PlayPos("", "VIB_NPC_tou_Touch", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                     snd::Fade(0.0f), 0.0f, 1.0f);
}

/** Whether the shape of a hit object takes part in the hits. */
static inline bool IsShapeOn(const collision::hit::ShapeObj* shape) {
    return (shape->m_Owner == nullptr || shape->m_Owner->isEnabled()) &&
           shape->m_Enabled && shape->m_Active;
}

// The bits of Flags::action while Koops's shell flies out and returns, which the fans react to.
static const u32 KOURA_ATTACK_ACTIONS =
    wld::fld::player::ACTION_KOURA_ATTACK | wld::fld::player::ACTION_KOURA_ATTACK_RET;

/** Two more frames of the touch vibration, up to two touches. */
static inline void AddTouch() {
    if (tou_02::g_TouchVib < 4) {
        tou_02::g_TouchVib += 2;
    }
}

/** The walking fans drift towards `center`, the stand-in of the champion. */
void tou_02::ext_fan_gather(const math::Vec3& center) {
    // FAKE: spare vector locals: `toward` out here, and `dir` and `step` set after their
    // declarations.
    math::Vec3 toward;
    Fan* next = g_FanWork->fans;
    for (s32 i = 0; i < g_FanWork->num; i++, next++) {
        Fan& fan = *next;
        if (fan.state != FAN_STATE_WALK) {
            continue;
        }
        toward = center - fan.pos;
        if (math::Vec3Static::Distance(math::Vec3::Zero(), toward) > 0.0f) {
            toward.Normalize();
            math::Vec3 dir;
            dir = toward;
            dir.set_y(0.0f);
            math::Vec3 step;
            step = dir * (0.1f * 0.1f);
            fan.vel = fan.vel + step;
        }
    }
}

/**
 * Two walking fans closer than 3 push each other apart. Mario (the fan `marioIdx`) feels it when they touch
 * within `touchDepth` in depth.
 */
void tou_02::ext_fan_separate(s32 marioIdx, f32 touchDepth) {
    FanWork* work = g_FanWork;
    Fan* nextFan = work->fans;
    for (s32 i = 0; i < work->num; i++, nextFan++) {
        Fan& fan = *nextFan;
        if (fan.state != FAN_STATE_WALK) {
            continue;
        }
        Fan* nextOther = work->fans;
        for (s32 j = 0; j < work->num; j++, nextOther++) {
            Fan& other = *nextOther;
            if (other.state != FAN_STATE_WALK || i == j) {
                continue;
            }
            math::Vec3 apart = fan.pos - other.pos;
            if (math::Vec3Static::DistanceSquared(fan.pos, other.pos) < 9.0f) {
                // FAKE: spare vector locals: `push`, `dir` and `half`.
                math::Vec3 push;
                push = apart;
                push.set_y(0.0f);
                push.Normalize();
                math::Vec3 dir;
                dir = push;
                math::Vec3 half;
                half = dir * 0.5f;
                fan.vel = fan.vel + half;
                other.vel = other.vel - half;
                if (((i == marioIdx && (other.flags & FAN_FLAG_STAND_IN) == 0) ||
                     (j == marioIdx && (fan.flags & FAN_FLAG_STAND_IN) == 0)) &&
                    std::fabs(fan.pos.get_z() - other.pos.get_z()) < touchDepth) {
                    AddTouch();
                }
            }
        }
    }
}

/** The fans past `center` in depth show their backs. */
void tou_02::ext_fan_turn(const math::Vec3& center) {
    Fan* next = g_FanWork->fans;
    for (s32 i = 0; i < g_FanWork->num; i++, next++) {
        Fan& fan = *next;
        if (fan.state != FAN_STATE_WALK) {
            continue;
        }
        // The motion switched to, when it changed; its random frame is drawn once for both sides.
        const FanAnim* anim = nullptr;
        if (center.get_z() + 0.5f < fan.pos.get_z()) {
            if (!fan.back) {
                fan.back = true;
                switch (fan.animIdx) {
                case 0:
                    anim = FindPose(i, "キノピオ裏", "N_WalkA1");
                    break;
                case 1:
                    anim = FindPose(i, "キノピオ女裏", "N_WalkA1");
                    break;
                case 2:
                    anim = FindPose(i, "ジュゲム裏", "N_WalkA1");
                    break;
                }
            }
        } else if (center.get_z() - 0.5f > fan.pos.get_z() && fan.back) {
            fan.back = false;
            switch (fan.animIdx) {
            case 3:
                anim = FindPose(i, "キノピオ", "N_WalkA1");
                break;
            case 4:
                anim = FindPose(i, "キノピオ女", "N_WalkA1");
                break;
            case 5:
                anim = FindPose(i, "ジュゲム", "N_WalkA1");
                break;
            }
        }
        if (anim != nullptr) {
            wld::fld::nannpc::MassNpc& npc = wld::fld::nannpc::GetMassWork().table[i];
            npc.texId = std::uniform_int_distribution<s32>(anim->start, anim->end)(math::g_RandomEngine);
        }
    }
}

/** `pos` at the height `y`. */
static inline math::Vec3 AtHeight(const math::Vec3& pos, f32 y) {
    math::Vec3 result(pos.get_x(), pos.get_y(), pos.get_z());
    result.set_y(y);
    return result;
}

/**
 * The crowd's frame: the stand-ins follow Mario and the NPCs, the fans walk, flee Mario and his hammer and
 * are knocked about, and the range they stand in is kept.
 */
void tou_02::ext_fan_main() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if ((mario->getStateManager()->m_Player->m_StopWait->flags & wld::fld::player::STOP_WAIT_AIR) == 0 &&
        mario->getStateManager()->m_Player->m_Hammer->m_State == wld::fld::player::HAMMER_STATE_NONE) {
        g_FanWork->hammerTimer = 0.0f;
    } else {
        g_FanWork->hammerTimer += pouch::g_PouchData->fieldTimeStep;
    }

    math::Vec3 marioPos(0.0f, 0.0f, 0.0f);
    s32 marioIdx = -1;
    if (g_EntryFlag) {
        // Without the champion: fan 0 at Mario, 1 at the reporter, 2 at the cameraman.
        wld::fld::nannpc::MassNpc* pose = wld::fld::nannpc::GetMassWork().table.get();
        Fan* fan = g_FanWork->fans;
        for (s32 i = 0; i < 3; i++, fan++, pose++) {
            math::Vec3 pos;
            switch (i) {
            case 0:
                marioIdx = 0;
                marioPos = mario->m_Position;
                pos = marioPos;
                fan->pos = pos;
                pose->flags &= ~EXTPOSE_FLAG_DispOn;
                fan->flags |= FAN_FLAG_STAND_IN;
                break;
            case 1:
                pos = wld::fld::npc::GetHandle("レポーター", wld::fld::npc::NpcHandle())->m_Position;
                fan->pos = pos;
                pose->flags &= ~EXTPOSE_FLAG_DispOn;
                fan->flags |= FAN_FLAG_STAND_IN;
                break;
            case 2:
                pos = wld::fld::npc::GetHandle("カメラマン１", wld::fld::npc::NpcHandle())->m_Position;
                fan->pos = pos;
                pose->flags &= ~EXTPOSE_FLAG_DispOn;
                fan->flags |= FAN_FLAG_STAND_IN;
                break;
            }
        }
    } else {
        // The stand-ins: fan 0 at Mario, 1 at the champion, 2 at the reporter, 3 at the cameraman.
        wld::fld::nannpc::MassNpc* standInPose = wld::fld::nannpc::GetMassWork().table.get();
        Fan* standInFan = g_FanWork->fans;
        for (s32 i = 0;; i++, standInFan++, standInPose++) {
            math::Vec3 pos;
            switch (i) {
            case 0:
                marioIdx = 0;
                pos = mario->m_Position;
                standInFan->pos = pos;
                standInPose->flags &= ~EXTPOSE_FLAG_DispOn;
                standInFan->flags |= FAN_FLAG_STAND_IN;
                break;
            case 1:
                pos = wld::fld::npc::GetHandle("チャンピョン", wld::fld::npc::NpcHandle())->m_Position;
                marioPos = pos;
                standInFan->pos = pos;
                standInPose->flags &= ~EXTPOSE_FLAG_DispOn;
                standInFan->flags |= FAN_FLAG_STAND_IN;
                break;
            case 2:
                pos = wld::fld::npc::GetHandle("レポーター", wld::fld::npc::NpcHandle())->m_Position;
                standInFan->pos = pos;
                standInPose->flags &= ~EXTPOSE_FLAG_DispOn;
                standInFan->flags |= FAN_FLAG_STAND_IN;
                break;
            case 3:
                pos = wld::fld::npc::GetHandle("カメラマン１", wld::fld::npc::NpcHandle())->m_Position;
                standInFan->pos = pos;
                standInPose->flags &= ~EXTPOSE_FLAG_DispOn;
                standInFan->flags |= FAN_FLAG_STAND_IN;
                goto stand_in_done;
            }
        }
    }
stand_in_done:

    // How close in depth two fans touch for Mario to feel it.
    f32 touchDepth = g_EntryFlag ? 3.0f : 1.5f;
    for (f32 step = pouch::g_PouchData->fieldTimeStep; step > 0.0f; step -= 1.0f) {
        ext_fan_gather(marioPos);
        ext_fan_separate(marioIdx, touchDepth);

        // Mario's hammer and the partners' attacks hit the fans that are still walking.
        Fan* nextFan = g_FanWork->fans;
        for (s32 i = 0; i < g_FanWork->num; i++, nextFan++) {
            Fan& fan = *nextFan;
            if (fan.state != FAN_STATE_WALK) {
                continue;
            }
            wld::fld::player::Player* p = wld::fld::g_Manager->m_PlayerManager->find("mario");
            if ((fan.flags & FAN_FLAG_STAND_IN) != 0) {
                continue;
            }
            bool flung = false;
            f32 height = p->m_Position.get_y();
            if (height <= 0.99f) {
                collision::hit::ShapeObj* impact =
                    p->m_HitShape->FindShape("hammer_impact");
                if (IsShapeOn(impact) && (p->m_Flags->action & wld::fld::player::ACTION_HAMMER) != 0) {
                    f32 dx = p->m_SystemCtrl->hammerHeadPos.get_x() - fan.pos.get_x();
                    f32 dz = p->m_SystemCtrl->hammerHeadPos.get_z() - fan.pos.get_z();
                    flung = std::sqrt(dx * dx + dz * dz) <= 7.0f;
                }
                if (!flung) {
                    height = p->m_Position.get_y();
                }
            }
            // The height is tested again for the spin, read anew when the swing was looked at and missed.
            if (!flung && height <= 0.99f) {
                collision::hit::ShapeObj* kaiten =
                    p->m_HitShape->FindShape("hammer_kaiten");
                if (IsShapeOn(kaiten)) {
                    math::Vec3 at = fan.pos;
                    f32 dx = p->m_Position.get_x() - at.get_x();
                    f32 dz = p->m_Position.get_z() - at.get_z();
                    flung = std::sqrt(dx * dx + dz * dz) <= 7.0f;
                }
            }
            if (!flung) {
                wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
                if (party != nullptr) {
                    if (party->m_PartyMemberType == pouch::PARTY_NOKOTARO) {
                        if ((p->m_Flags->action & KOURA_ATTACK_ACTIONS) != 0) {
                            flung = math::Vec3Static::Distance(
                                        party->m_Position,
                                        math::Vec3(fan.pos.get_x(), fan.pos.get_y(), fan.pos.get_z())) <= 2.4f;
                        }
                    } else if (party->m_PartyMemberType == pouch::PARTY_CLOUD) {
                        collision::hit::ShapeObj* wind =
                            party->m_HitShape->FindShape("wind_hit");
                        if (IsShapeOn(wind)) {
                            // The wind reaches as far across as the fan lies along the line it
                            // blows, within 3 of the partner's depth.
                            math::Vec3 at = fan.pos;
                            wld::fld::player::Player* windMario = wld::fld::player::g_Manager->find("mario");
                            f32 width = 0.0f;
                            if (windMario != nullptr) {
                                if (wld::fld::party::g_Manager->isInCloudWind(AtHeight(at, 1.0f))) {
                                    f32 deg = math::CorrectDeg(
                                        wld::AngleABf(windMario->m_Position.get_x(), windMario->m_Position.get_z(),
                                                      at.get_x(), at.get_z()) -
                                        windMario->m_Direction.m_Angle);
                                    width = std::fabs(wld::CosRad(deg * 3.1415927f / 180.0f)) * 100.0f;
                                }
                            }
                            math::Vec3 rel = at - party->m_Position;
                            f32 across = std::fabs(rel.get_x());
                            f32 depth = std::fabs(rel.get_z());
                            if (across < width && depth <= 3.0f) {
                                // FAKE: the jump only puts this arm's code after the thrown fan's.
                                goto blow;
                            }
                        }
                    }
                }
            }
            if (!flung) {
                wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
                if (party != nullptr && party->m_PartyMemberType == pouch::PARTY_BARREL) {
                    collision::hit::ShapeObj* blast =
                        party->m_HitShape->FindShape("blast_hit");
                    if (IsShapeOn(blast)) {
                        flung = math::Vec3Static::Distance(
                                    party->m_Position,
                                    math::Vec3(fan.pos.get_x(), fan.pos.get_y(), fan.pos.get_z())) <= 8.0f;
                    }
                }
            }
            if (flung) {
                // Thrown off: it flies to a point far to the side, up and down along an arc.
                fan.state = FAN_STATE_THROWN;
                f32 rad = DegToRad(RandRange(135.0f, 225.0f));
                f32 distance = RandRange(400.0f, 500.0f);
                fan.target = math::Vec3(fan.pos.get_x() + distance * math::SinRad(rad), -100.0f,
                                        fan.pos.get_z() - distance * math::CosRad(rad));
                fan.speed = RandRange(4.0f, 6.0f);
                fan.gravity = RandRange(0.1f, 0.2f);
                math::Vec3 to = fan.target;
                f32 x = fan.pos.get_x();
                f32 y = fan.pos.get_y();
                f32 z = fan.pos.get_z();
                f32 dz = to.get_z() - z;
                f32 dx = to.get_x() - x;
                f32 dy = to.get_y() - y;
                f32 length = std::sqrt(dx * dx + dz * dz);
                fan.timer = static_cast<s16>(length / fan.speed);
                f32 frames = static_cast<f32>(fan.timer);
                fan.rise = dy / frames + fan.gravity * frames * 0.5f;
                fan.voice = snd::se::PlayPos(
                    "",
                    AudienceSe(fan.animIdx, "SE_EVT_tou_Audience_KNP2", "SE_EVT_tou_Audience_KNPK2",
                               "SE_EVT_tou_Audience_JGM2"),
                    snd::fnd::Vec3(fan.pos.get_x(), fan.pos.get_y(), fan.pos.get_z()), snd::Fade(0.0f), 0.0f,
                    1.0f);
            }
            continue;

        blow:
            {
                // Blown away from Mario's side.
                f32 angle = wld::AngleABf(mario->m_Position.get_x(), mario->m_Position.get_z(),
                                          fan.pos.get_x(), fan.pos.get_z());
                wld::fld::party::Party* following = wld::fld::party::g_Manager->m_Following;
                f32 side = 90.0f;
                if (following != nullptr && following->m_PartyMemberType == pouch::PARTY_CLOUD) {
                    side = following->m_Direction.isLeft() ? 270.0f : 90.0f;
                }
                f32 away = math::CorrectDeg(side + math::WrapDeg(angle - side, 0.0f) * 0.5f);
                fan.state = FAN_STATE_BLOWN;
                fan.target = math::Vec3();
                f32 speed = RandRange(0.1f, 0.2f);
                f32 rad = DegToRad(away);
                fan.driftX = speed * math::SinRad(rad);
                fan.driftY = RandRange(0.03f, 0.06f);
                fan.driftZ = speed * -math::CosRad(rad);
                fan.timer = 120;
                fan.voice = snd::se::PlayPos(
                    "",
                    AudienceSe(fan.animIdx, "SE_EVT_tou_Audience_KNP1", "SE_EVT_tou_Audience_KNPK1",
                               "SE_EVT_tou_Audience_JGM1"),
                    snd::fnd::Vec3(fan.pos.get_x(), fan.pos.get_y(), fan.pos.get_z()),
                    snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }

        // FAKE: OUT_OF_LINE_ACCESSOR: a call here that the link inlines to nothing, so g_FanWork is
        // loaded afresh for the two loops below until the link, as in the game.
        (void)wld::fld::nannpc::GetMassWorkOutOfLine();
        g_FanWork->count = g_FanWork->num;
        // Each fan's step.
        wld::fld::nannpc::MassNpc* stepPose = wld::fld::nannpc::GetMassWork().table.get();
        Fan* stepFan = g_FanWork->fans;
        for (s32 i = 0; i < g_FanWork->num; i++, stepPose++, stepFan++) {
            Fan& fan = *stepFan;
            wld::fld::nannpc::MassNpc& pose = *stepPose;
            switch (fan.state) {
            case FAN_STATE_THROWN: {
                f32 rise = fan.rise * 0.1f;
                f32 y = fan.pos.get_y() + rise;
                fan.pos.set_y(y);
                fan.rise -= fan.gravity;
                f32 rad = DegToRad(
                    wld::AngleABf(fan.pos.get_x(), fan.pos.get_z(), fan.target.get_x(), fan.target.get_z()));
                f32 x = fan.pos.get_x() + fan.speed * math::SinRad(rad) * 0.1f;
                f32 z = fan.pos.get_z() + fan.speed * -math::CosRad(rad) * 0.1f;
                fan.pos = math::Vec3(x, y, z);
                fan.timer--;
                if (fan.timer < 0) {
                    fan.state = FAN_STATE_END;
                }
                snd::se::SetPos(fan.voice, snd::fnd::Vec3(fan.pos.get_x(), fan.pos.get_y(), fan.pos.get_z()));
                break;
            }
            case FAN_STATE_WALK: {
                math::Vec3 heading = fan.vel;
                heading.Normalize();
                // FAKE: a spare vector local, `dir`.
                math::Vec3 dir;
                dir = heading;
                fan.vel = dir * 0.1f;
                math::Vec3 away = math::Vec3::Zero();
                math::Vec3 vel = fan.vel;
                away = fan.pos - mario->m_Position;
                f32 near = math::Vec3Static::DistanceSquared(fan.pos, mario->m_Position);
                math::Vec3 next = vel + fan.pos;
                f32 nextNear = math::Vec3Static::DistanceSquared(next, mario->m_Position);
                if (near < 6.25f && !(near <= nextNear)) {
                    // Walking into Mario: bounce off him.
                    math::Vec3 normal = away;
                    normal.set_y(0.0f);
                    // Scaled to length 1 twice.
                    normal = math::Vec3Static::Normalize(normal);
                    normal.Normalize();
                    fan.vel = fan.vel - normal * (fan.vel.Dot(normal) * 2.0f);
                    if (i != marioIdx) {
                        AddTouch();
                    }
                } else {
                    fan.pos.set_x(next.get_x());
                    fan.pos.set_z(next.get_z());
                    fan.vel.set_x(fan.vel.get_x() * 0.6f);
                    fan.vel.set_z(fan.vel.get_z() * 0.6f);
                }
                if (i != marioIdx) {
                    // The range of the stage, and the door of the arena.
                    f32 minX = s_BasePos.get_x() - 30.0f;
                    if (fan.pos.get_x() < minX) {
                        fan.pos.set_x(minX);
                    }
                    f32 maxX = s_BasePos.get_x() + 30.0f;
                    if (fan.pos.get_x() > maxX) {
                        fan.pos.set_x(maxX);
                    }
                    f32 z = fan.pos.get_z();
                    f32 maxZ = (static_cast<f32>(i) / 100.0f + 170.0f) * 0.1f + s_BasePos.get_z();
                    if (z > maxZ) {
                        fan.pos.set_z(maxZ);
                    }
                    if (fan.pos.get_z() <= -30.5f) {
                        fan.pos.set_z(-30.5f);
                    }
                    if (fan.pos.get_x() >= -7.0f && fan.pos.get_x() <= 7.0f) {
                        math::Vec3 at = fan.pos;
                        if (at.get_z() <= -25.0f) {
                            auto& list = wld::fld::g_Manager->m_MobjManager->m_ChrList;
                            for (auto it = list.begin(); it != list.end(); ++it) {
                                if (std::strcmp(it->m_Name, "Mobj_DoorArenaC_1") == 0) {
                                    wld::fld::mobj::Mobj* door = wld::chr::DynamicCast<wld::fld::mobj::Mobj>(&*it);
                                    if (door != nullptr) {
                                        const char* motion = door->m_ModelLoads.m_AnimeNames[0].c_str();
                                        if (std::strcmp(motion, "開く") == 0 ||
                                            std::strcmp(motion, "開く静止") == 0) {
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
                }
                break;
            }
            case FAN_STATE_BLOWN: {
                fan.timer--;
                if (fan.timer > 0) {
                    // One coordinate at a time, first the offset, then the place.
                    // FAKE: a local for each step of the sums.
                    f32 dx = fan.driftX;
                    f32 x = fan.target.get_x();
                    x += dx;
                    fan.target.set_x(x);
                    f32 dy = fan.driftY;
                    f32 y = fan.target.get_y();
                    y += dy;
                    fan.target.set_y(y);
                    f32 dz = fan.driftZ;
                    f32 z = fan.target.get_z();
                    z += dz;
                    fan.target.set_z(z);
                    f32 ox = fan.target.get_x() * 0.1f;
                    f32 px = fan.pos.get_x() + ox;
                    fan.pos.set_x(px);
                    f32 oy = fan.target.get_y() * 0.1f;
                    f32 py = fan.pos.get_y() + oy;
                    fan.pos.set_y(py);
                    f32 oz = fan.target.get_z() * 0.1f;
                    f32 pz = fan.pos.get_z() + oz;
                    fan.pos.set_z(pz);
                } else {
                    fan.state = FAN_STATE_END;
                }
                snd::se::SetPos(fan.voice, snd::fnd::Vec3(fan.pos.get_x(), fan.pos.get_y(), fan.pos.get_z()));
                break;
            }
            case FAN_STATE_END: {
                pose.flags &= ~(EXTPOSE_FLAG_DispOn | EXTPOSE_FLAG_Pera);
                fan.state++;
                break;
            }
            }
            if ((fan.flags & FAN_FLAG_STAND_IN) != 0 || fan.state != FAN_STATE_WALK) {
                g_FanWork->count--;
            }
            pose.pos = fan.pos;
            pose.dir = wld::AngleABf(marioPos.get_x(), marioPos.get_z(), fan.pos.get_x(), fan.pos.get_z());
        }

        Fan* rangeFan = g_FanWork->fans;
        wld::fld::nannpc::MassNpc* rangePose = wld::fld::nannpc::GetMassWork().table.get();
        g_FanMaxX = -10000.0f;
        g_FanMinX = 10000.0f;
        g_FanMaxZ = -10000.0f;
        g_FanMinZ = 10000.0f;
        for (s32 i = 0; i < g_FanWork->num; i++, rangeFan++, rangePose++) {
            // The stand-in fan 0 does not count.
            if ((rangePose->flags & EXTPOSE_FLAG_DispOn) && rangeFan->state == FAN_STATE_WALK && i != marioIdx) {
                f32 x = rangePose->pos.get_x();
                f32 z = rangePose->pos.get_z();
                if (g_FanMinX > x) {
                    g_FanMinX = x;
                }
                if (g_FanMaxX < x) {
                    g_FanMaxX = x;
                }
                if (g_FanMaxZ < z) {
                    g_FanMaxZ = z;
                }
                if (g_FanMinZ > z) {
                    g_FanMinZ = z;
                }
            }
        }
    }
    g_EndCount = g_FanWork->count;

    ext_fan_turn(marioPos);

    if (g_TouchVib <= 0) {
        return;
    }
    if ((g_TouchVib & 1) == 0) {
        wld::fld::player::Player* p = wld::fld::g_Manager->m_PlayerManager->find("mario");
        auto* obj = p->m_HitShape;
        if (obj->FindShape(".")->m_Group != 4) {
            PlayTouch(p->m_Position);
        }
    }
    g_TouchVib = g_TouchVib > 0 ? g_TouchVib - 1 : 0;
}

/** Sets the crowd of `pose_num` fans up; `flag` leaves the champion's stand-in out. */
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

/** Clears the count of the fans in the lobby. */
static void evt_ext_init() {
    tou_02::g_EndCount = 0;
    as::Context::current()->done();
}

/** How many fans are still in the lobby. */
static s32 evt_end_count() {
    as::Context::current()->done();
    return tou_02::g_EndCount;
}

/** The area the fans stand in. */
static void get_fan_pos_range(f32& min_x, f32& max_x, f32& min_z, f32& max_z) {
    min_x = tou_02::g_FanMinX;
    max_x = tou_02::g_FanMaxX;
    min_z = tou_02::g_FanMinZ;
    max_z = tou_02::g_FanMaxZ;
    as::Context::current()->done();
}

/** The script API of namespace `tou_02`. */
static as::RegisterGlobalFunction s_evt_ext_init("tou_02", asFUNCTION(evt_ext_init), "void evt_ext_init()");
static as::RegisterGlobalFunction s_evt_ext_entry("tou_02", asFUNCTION(evt_ext_entry), "void evt_ext_entry(int pose_num, int flag)");
static as::RegisterGlobalFunction s_evt_end_count("tou_02", asFUNCTION(evt_end_count), "as_s32 evt_end_count()");
static as::RegisterGlobalFunction s_get_fan_pos_range("tou_02", asFUNCTION(get_fan_pos_range), "void get_fan_pos_range(as_f32& min_x, as_f32& max_x, as_f32& min_z, as_f32& max_z)");
