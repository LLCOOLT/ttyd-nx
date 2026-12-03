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
#include "wld/fld/nannpc.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/player.h"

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
    u8 pad_30[0x60 - 0x30];
    s64 time;          // 0x60
    s32 timer;         // 0x68
    u8 pad_6c[0x70 - 0x6c];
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
    s32 hammerTimer;     // 0x474: how long Mario's hammer has been out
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
    for (s32 i = 0; i < work->animNum; i++) {
        const tou_02::FanAnim& a = work->anim[i];
        if (std::strcmp(a.name, name) == 0 && std::strcmp(a.anim, anim) == 0) {
            tou_02::Fan& fan = work->fans[index];
            if (fan.animIdx != i) {
                fan.animIdx = i;
                wld::fld::nannpc::MassNpc& npc = wld::fld::nannpc::GetMassWork().table[index];
                npc.texId = std::uniform_int_distribution<s32>(a.start, a.end)(math::g_RandomEngine);
            }
            return;
        }
    }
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

    wld::fld::nannpc::MassNpc* pose = wld::fld::nannpc::GetMassWork().table;
    Fan* fan = work->fans;
    for (s32 n = 0; n < g_FanWork->num; n++, pose++, fan++) {
        pose->flags |= 7;
        pose->mtx = math::Mtx43::Identity();
        pose->pos = math::Vec3(0.0f, 0.0f, 0.0f);
        pose->dir = RandRange(0.0f, 360.0f);
        fan->animIdx = -1;
        switch (std::uniform_int_distribution<s32>(0, 999)(math::g_RandomEngine) % 3) {
        case 0:
            ChangePose(n, "キノピオ", "N_WalkA1");
            break;
        case 1:
            ChangePose(n, "キノピオ女", "N_WalkA1");
            break;
        default:
            ChangePose(n, "ジュゲム", "N_WalkA1");
            break;
        }
        fan->state = 0;
        f32 x = RandRange(-100.0f, 100.0f);
        f32 z = RandRange(-100.0f, 100.0f);
        fan->vel = math::Vec3(0.0f, 0.0f, 0.0f);
        fan->time = 0;
        fan->back = false;
        fan->timer = 0x2000;
        fan->pos = s_BasePos + math::Vec3(x, 0.0f, z) * 0.1f;
    }
    g_TouchVib = 0;
}

// The back-facing motions of the fans' characters, and the front-facing ones.
static const char* const s_BackNames[3] = {"キノピオ裏", "キノピオ女裏", "ジュゲム裏"};
static const char* const s_FrontNames[3] = {"キノピオ", "キノピオ女", "ジュゲム"};

// The crowd's frame: the stand-ins follow Mario and the NPCs, the fans walk, flee Mario and his
// hammer and are knocked about, and the range they stand in is kept.
// 0x7100a39db0
void tou_02::ext_fan_main() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    FanWork* work = g_FanWork;
    if ((mario->m_StateManager->m_Player->m_StopWait->flags & 0x400) == 0 &&
        mario->m_StateManager->m_Player->m_Hammer->m_State == 0) {
        work->hammerTimer = 0;
    }
    *reinterpret_cast<f32*>(&work->hammerTimer) += pouch::g_PouchData->fieldTimeStep;

    wld::fld::nannpc::MassNpc* poses = wld::fld::nannpc::GetMassWork().table;
    Fan* fans = work->fans;
    math::Vec3 marioPos;
    if (!g_EntryFlag) {
        // The stand-ins: fan 0 at Mario, 1 at the champion, 2 at the reporter, 3 at the cameraman.
        static const char* const s_StandIns[4] = {nullptr, "チャンピョン", "レポーター", "カメラマン１"};
        for (s32 i = 0; i < 4; i++) {
            math::Vec3 pos;
            if (i == 0) {
                pos = mario->m_Position;
            } else {
                pos = wld::fld::npc::GetHandle(s_StandIns[i], wld::fld::npc::NpcHandle())->m_Position;
            }
            if (i == 1) {
                marioPos = pos;
            }
            fans[i].pos = pos;
            poses[i].flags &= ~1;
            fans[i].flags |= FAN_FLAG_STAND_IN;
        }
    } else {
        marioPos = mario->m_Position;
        fans[0].pos = marioPos;
        poses[0].flags &= ~1;
        fans[0].flags |= FAN_FLAG_STAND_IN;
        fans[1].pos = wld::fld::npc::GetHandle("レポーター", wld::fld::npc::NpcHandle())->m_Position;
        poses[1].flags &= ~1;
        fans[1].flags |= FAN_FLAG_STAND_IN;
        fans[2].pos = wld::fld::npc::GetHandle("カメラマン１", wld::fld::npc::NpcHandle())->m_Position;
        poses[2].flags &= ~1;
        fans[2].flags |= FAN_FLAG_STAND_IN;
    }

    for (f32 step = pouch::g_PouchData->fieldTimeStep; step > 0.0f; step -= 1.0f) {
        for (s32 i = 0; i < work->num; i++) {
            Fan& fan = work->fans[i];
            if (fan.state != 0 || (fan.flags & FAN_FLAG_STAND_IN) != 0) {
                continue;
            }
            wld::fld::player::Player* p = wld::fld::g_Manager->m_PlayerManager->find("mario");
            auto* obj = reinterpret_cast<collision::object::ObjRoot*>(p->m_HitShape);
            bool hit = false;
            if (p->m_Position.get_y() <= 1.0f) {
                const collision::hit::ShapeObj* impact = obj->FindShape("hammer_impact");
                if (impact != nullptr && impact->m_Enabled && impact->m_Active &&
                    (*reinterpret_cast<const u8*>(p->m_Flags) & 2) != 0) {
                    math::Vec3 diff = p->m_Position - fan.pos;
                    if (std::sqrt(diff.get_x() * diff.get_x() + diff.get_z() * diff.get_z()) <= 7.0f) {
                        hit = true;
                    }
                }
                if (!hit) {
                    const collision::hit::ShapeObj* kaiten = obj->FindShape("hammer_kaiten");
                    if (kaiten != nullptr && kaiten->m_Enabled && kaiten->m_Active) {
                        math::Vec3 diff = p->m_Position - fan.pos;
                        if (std::sqrt(diff.get_x() * diff.get_x() + diff.get_z() * diff.get_z()) <= 7.0f) {
                            hit = true;
                        }
                    }
                }
            }
            if (!hit) {
                wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
                if (party != nullptr) {
                    if (party->m_PartyMemberType == 5) {
                        auto* partyObj = reinterpret_cast<collision::object::ObjRoot*>(party->m_HitShape);
                        const collision::hit::ShapeObj* wind = partyObj->FindShape("wind_hit");
                        if (wind != nullptr && wind->m_Enabled && wind->m_Active) {
                            hit = true;
                        }
                    } else if (party->m_PartyMemberType == 2) {
                        math::Vec3 diff = party->m_Position - fan.pos;
                        if (std::sqrt(diff.get_x() * diff.get_x() + diff.get_z() * diff.get_z()) <= 2.4f) {
                            hit = true;
                        }
                    }
                }
            }
            if (hit) {
                fan.timer = 0x78;
                fan.state = 1;
                f32 angle = math::AngleABf(marioPos.get_x(), marioPos.get_z(), fan.pos.get_x(), fan.pos.get_z());
                fan.vel.set_x(math::SinDeg(angle) * 0.5f);
                fan.vel.set_z(-math::CosDeg(angle) * 0.5f);
                static const char* const s_AudienceSe[3] = {
                    "SE_EVT_tou_Audience_KNP1",
                    "SE_EVT_tou_Audience_KNPK1",
                    "SE_EVT_tou_Audience_JGM1",
                };
                const char* se = (fan.animIdx >= 0 && fan.animIdx < 3) ? s_AudienceSe[fan.animIdx] : s_AudienceSe[2];
                snd::se::PlayPos("", se, snd::fnd::Vec3(fan.pos.get_x(), fan.pos.get_y(), fan.pos.get_z()),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }

        g_FanMinX = 10000.0f;
        g_FanMaxX = -10000.0f;
        g_FanMinZ = 10000.0f;
        g_FanMaxZ = -10000.0f;
        for (s32 i = 0; i < work->num; i++) {
            // The stand-in fan 0 does not count.
            if ((poses[i].flags & 1) && work->fans[i].state == 0 && i != 0) {
                f32 x = poses[i].pos.get_x();
                f32 z = poses[i].pos.get_z();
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
    g_EndCount = work->count;

    // The fans past the champion's depth show their backs.
    for (s32 i = 0; i < work->num; i++) {
        Fan& fan = work->fans[i];
        if (fan.state != 0) {
            continue;
        }
        if (fan.pos.get_z() > marioPos.get_z() + 0.5f) {
            if (!fan.back) {
                fan.back = true;
                if (fan.animIdx >= 0 && fan.animIdx < 3) {
                    ChangePose(i, s_BackNames[fan.animIdx], "N_WalkA1");
                }
            }
        } else if (fan.pos.get_z() < marioPos.get_z() - 0.5f && fan.back) {
            fan.back = false;
            if (fan.animIdx >= 3 && fan.animIdx < 6) {
                ChangePose(i, s_FrontNames[fan.animIdx - 3], "N_WalkA1");
            }
        }
    }

    if (g_TouchVib > 0) {
        if ((g_TouchVib & 1) == 0) {
            wld::fld::player::Player* p = wld::fld::g_Manager->m_PlayerManager->find("mario");
            auto* obj = reinterpret_cast<collision::object::ObjRoot*>(p->m_HitShape);
            if (obj->FindShape(".")->m_ShapeKind != 4) {
                snd::se::PlayPos("", "VIB_NPC_tou_Touch",
                                 snd::fnd::Vec3(p->m_Position.get_x(), p->m_Position.get_y(), p->m_Position.get_z()),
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
