// The script namespace `jin_00`.

#include <algorithm>
#include <cmath>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "gfx/models/ext_obj.h"
#include "math/interp.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/npc.h"
#include "script/game.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace jin_00 {

// One of the event's sequences (0x70 bytes), one per Boo.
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

// The state of the event. Hidden: the event, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Seq* g_Seqs;            // 0x71026101c0
extern __attribute__((visibility("hidden"))) s32 g_EndProcNum;       // 0x71026101c8
extern __attribute__((visibility("hidden"))) s32 g_HaritukiNum;      // 0x71026101cc
extern __attribute__((visibility("hidden"))) s32 g_HuttobiNum;       // 0x71026101d0
extern __attribute__((visibility("hidden"))) bool g_EventFlag;       // 0x71026101ec
// The counters after g_HuttobiNum (0x71026101d4-0x71026101e8), cleared by initTeresa.
extern __attribute__((visibility("hidden"))) s32 g_Counts[6];
// FAKE: `used` keeps its loads while the event that sets it is not built (0x71026101f0).
__attribute__((used)) math::Vec3 g_RotCenter;

// The crowd's set-up and update (0x7100a59ee0, 0x7100a5a700).
void initTeresa();
void updateTeresa();

}  // namespace jin_00

// The Boos of the crowd.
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

// A random number from `min` to `min + range` in 32768 steps.
static inline f32 RandStep(f32 min, f32 range) {
    return (math::Randi(0, 0x7fff) / 32767.0f) * range + min;
}

// The Boos gather round the centre Boo: each moves from where it is to a random point within a
// ball round it, after a wait of its own.
// 0x7100a58b50
static void Syugo() {
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
    wld::fld::npc::NpcHandle handle = wld::fld::npc::GetHandle("中央テレサ", wld::fld::npc::NpcHandle());
    wld::fld::npc::Npc* center = handle.get();
    s32 num = wld::fld::nannpc::GetMassWork().num;
    jin_00::g_EndProcNum = 0;
    jin_00::g_HaritukiNum = 0;
    for (s32 i = 0; i < num; i++, npc++) {
        jin_00::Seq& seq = jin_00::g_Seqs[i];
        seq.m_From = npc->pos;
        f32 a1 = RandStep(0.0f, 6.2831f);
        f32 a2 = RandStep(0.0f, 6.2831f);
        f32 r1 = std::sqrt(RandStep(0.0f, 3.5f));
        f32 r2 = std::sqrt(RandStep(0.0f, 3.5f));
        const math::Vec3& pos = center->m_Position;
        seq.m_To = math::Vec3(pos.get_x() + r1 * nn::util::CosEst(a1), pos.get_y() + r1 * nn::util::SinEst(a1),
                              pos.get_z() + r2 * nn::util::CosEst(a2));
        seq.m_Rate = 0.0f;
        seq.m_Alpha = 254.0f;
        seq.m_Seq = 20;
        seq.m_Time = static_cast<f32>(i & 0xf) + static_cast<f32>(math::Randi(0, 9) * 30) + 1.0f;
    }
    as::Context::current()->done();
}

// The Boos are blown off the atomic Boo: each flies out at its angle and falls, every second one
// with a sound.
// 0x7100a59260
static void Huttobu() {
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
    wld::fld::npc::NpcHandle handle = wld::fld::npc::GetHandle("アトミックテレサ", wld::fld::npc::NpcHandle());
    wld::fld::npc::Npc* atomic = handle.get();
    s32 num = wld::fld::nannpc::GetMassWork().num;
    jin_00::g_EndProcNum = 0;
    bool sound = false;
    for (s32 i = 0; i < num; i++, npc++) {
        jin_00::Seq& seq = jin_00::g_Seqs[i];
        npc->flags = 3;
        npc->pos = atomic->m_Position;
        seq.m_Vel.set_x(nn::util::SinEst(seq.m_Angle) * 4.0f * 0.1f);
        f32 vz = nn::util::CosEst(seq.m_Angle) * 0.1f;
        seq.m_Vel.set_z(vz);
        seq.m_Vel.set_y(RandStep(6.0f, 6.0f) * 0.1f);
        f32 rand = math::Randi(0, 0x7fff) / 32767.0f;
        seq.m_Alpha = 254.0f;
        seq.m_Seq = 30;
        f32 range = vz <= 0.0f ? 3.0f : 7.5f;
        f32 base = vz <= 0.0f ? -5.0f : 5.0f;
        seq.m_Vel.set_z((base + rand * range) * seq.m_Vel.get_z());
        if (sound) {
            snd::se::Play("SE_EVT_jin_TRS_Group_Fall", "", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        sound = !sound;
    }
    as::Context::current()->done();
}

// Each Boo starts at a random place round Mario, facing him, and comes in after its wait.
// 0x7100a59ee0
void jin_00::initTeresa() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    s32 num = wld::fld::nannpc::GetMassWork().num;
    g_Seqs = static_cast<Seq*>(g_ScriptAllocator.Allocate(0x5780, 0x20));
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
    for (s32 i = 0; i < num; i++, npc++) {
        npc->flags = 2;
        // TODO: byte 0xac of the MassNpc is set to 1 (not mapped).
        npc->mtx = math::Mtx43::Identity();
        Seq& seq = g_Seqs[i];
        seq.m_Vel = math::Vec3::Zero();
        seq.m_Angle = 0.0f;
        seq.m_Offset = math::Vec3::Zero();
        seq.m_Rate = 0.0f;
        seq.m_Speed = 0.0f;
        seq.m_From = math::Vec3::Zero();
        seq.m_To = math::Vec3::Zero();
        seq.m_Time = 0.0f;
        seq.m_Alpha = 0.0f;
        seq.m_Seq = 0;
        seq.m_Angle = 0.0f;
        seq.m_Time = math::intplGetValue(1, 0.0f, 250.0f, static_cast<f32>(i), 200.0f);
        seq.m_Alpha = 0.0f;
        seq.m_Seq = 0;
        seq.m_Target = -1;
        seq.m_Speed = math::Randf(0.1f);
        seq.m_Offset.set_x(math::Randf(-40.0f, 40.0f));
        seq.m_Offset.set_y(math::Randf(1.0f, 40.0f));
        seq.m_Offset.set_z(math::Randf(-23.5f, 23.5f));
        f32 x = seq.m_Offset.get_x() + mario->m_Position.get_x();
        npc->pos = math::Vec3(x, seq.m_Offset.get_y(), mario->m_Position.get_z() + seq.m_Offset.get_z());
        npc->dir = x <= mario->m_Position.get_x() ? 270.0f : 90.0f;
    }
    g_EndProcNum = 0;
    g_HaritukiNum = 0;
    g_HuttobiNum = 0;
    for (s32& count : g_Counts) {
        count = 0;
    }
    g_RotCenter = math::Vec3(mario->m_Position.get_x(), 0.0f, mario->m_Position.get_z());
    // The Boos' models glow a little.
    for (auto& model : wld::fld::nannpc::GetMassWork().models) {
        if (model.second != nullptr) {
            model.second->setEmissionAllMaterial(0.01f);
        }
    }
}

// TODO: the Boos' frame (0x3b08 bytes): each Boo's sequence (Seq::m_Seq) moves it in from its
// start round Mario, sticks it to Mario (g_HaritukiNum, HARITUKI_MAX), gathers it (Syugo, 20),
// blows it off (Huttobu, 30; g_HuttobiNum), fades it by m_Alpha and counts it in g_EndProcNum
// when done; a pose change resets the entry's animation (nannpc::ResetEntryAnime,
// SetEntryAnimePlay).
// 0x7100a5a700
void jin_00::updateTeresa() {
    s32 num = wld::fld::nannpc::GetMassWork().num;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    f32 step = pouch::g_PouchData->fieldTimeStep;

    auto* hitRoot = reinterpret_cast<collision::object::ObjRoot*>(mario->m_HitShape);
    const collision::hit::ShapeObj* kaiten = hitRoot->FindShape("hammer_kaiten");
    bool kaitenActive = kaiten != nullptr && kaiten->m_Enabled && kaiten->m_Active;
    if (kaitenActive) {
        if (!g_EventFlag) {
            const char* se = "SE_EVT_jin_TRS_Fly4";
            if (g_HaritukiNum == 1) {
                se = "SE_EVT_jin_TRS_Fly1";
            } else if (g_HaritukiNum >= 2 && g_HaritukiNum <= 5) {
                se = "SE_EVT_jin_TRS_Fly2";
            } else if (g_HaritukiNum >= 6 && g_HaritukiNum <= 10) {
                se = "SE_EVT_jin_TRS_Fly3";
            }
            if (g_HaritukiNum >= 1) {
                mario->playSE(se, 1.0f, 0.0f);
            }
        }
    }

    math::Vec3 diff = mario->m_Position - g_RotCenter;
    if (diff.LengthSquared() > 0.0001f) {
        g_RotCenter += diff * (0.05f * step);
    }

    for (s32 i = 0; i < num; i++, npc++) {
        Seq& seq = g_Seqs[i];
        switch (seq.m_Seq) {
        case 0:
            if (g_EventFlag) {
                npc->texId = 0;
                seq.m_Time += step;
                if (seq.m_Time >= 60.0f) {
                    seq.m_Seq = 1;
                    seq.m_Time = 0.0f;
                }
            }
            break;
        case 4:
            seq.m_Time += step;
            break;
        case 7: {
            npc->texId = ((pouch::g_PouchData->vCount + i * i) % 5) | 0x10;
            s32 t = static_cast<s32>(seq.m_Time);
            seq.m_Time += step;
            f32 shake = (t & 7) == 0 ? 0.05f : ((t & 7) == 3 ? -0.1f : 0.0f);
            npc->pos.set_x(mario->m_Position.get_x() + seq.m_Offset.get_x() + shake);
            npc->pos.set_y(mario->m_Position.get_y() + seq.m_Offset.get_y());
            npc->pos.set_z(mario->m_Position.get_z() + seq.m_Offset.get_z());
            break;
        }
        case 10:
        case 11:
            npc->texId = 21 + ((pouch::g_PouchData->vCount + i) % 4);
            npc->pos += seq.m_Vel * step;
            seq.m_Vel.set_y(seq.m_Vel.get_y() - 0.01f * step);
            seq.m_Alpha -= 4.0f * step;
            if (seq.m_Alpha <= 0.0f) {
                seq.m_Alpha = 0.0f;
                npc->flags &= ~1;
                seq.m_Seq = 9;
                g_EndProcNum++;
            }
            break;
        case 20:
            seq.m_Rate += seq.m_Speed * step;
            if (seq.m_Rate >= 1.0f) {
                seq.m_Rate = 1.0f;
                npc->pos = seq.m_To;
                seq.m_Seq = 9;
                g_EndProcNum++;
            } else {
                npc->pos = seq.m_From + (seq.m_To - seq.m_From) * seq.m_Rate;
            }
            break;
        case 30:
            npc->texId = 21 + ((pouch::g_PouchData->vCount + i) % 4);
            npc->pos = npc->pos + seq.m_Vel * step;
            seq.m_Vel.set_y(seq.m_Vel.get_y() - 0.01f * step);
            seq.m_Alpha -= 4.0f * step;
            if (seq.m_Alpha <= 0.0f) {
                seq.m_Alpha = 0.0f;
                npc->flags &= ~1;
                seq.m_Seq = 9;
                g_EndProcNum++;
            }
            break;
        case 80:
            npc->texId = 25;
            npc->pos.set_y(npc->pos.get_y() + 0.3f * step);
            seq.m_Alpha -= 5.0f * step;
            if (seq.m_Alpha <= 0.0f) {
                seq.m_Alpha = 0.0f;
                npc->flags &= ~1;
                seq.m_Seq = 9;
                g_EndProcNum++;
            }
            break;
        default:
            break;
        }
        npc->alpha = seq.m_Alpha / 255.0f;
    }

    if (g_HaritukiNum > 0) {
        mario->playSE("VIB_TRS_jin_Adhere_lp", 1.0f, 0.0f);
    }
}

static void ExtEntry() {
    wld::fld::nannpc::SetupWithCount(200, s_Entries, jin_00::initTeresa, jin_00::updateTeresa, nullptr);
    as::Context::current()->done();
}

static void SetEventFlag(bool flag) {
    jin_00::g_EventFlag = flag;
    as::Context::current()->done();
}

// Stops the Boos that are not flying off.
static void TikadukuStop() {
    s32 num = wld::fld::nannpc::GetMassWork().num;
    jin_00::Seq* seqs = jin_00::g_Seqs;
    for (s32 i = 0; i < num; i++) {
        jin_00::Seq& seq = seqs[i];
        if (seq.m_Seq != 10 && seq.m_Seq != 11) {
            seq.m_Seq = 4;
            seq.m_Time = 99999.0f;
        }
    }
    as::Context::current()->done();
}

static void DispOff() {
    s32 num = wld::fld::nannpc::GetMassWork().num;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
    for (s32 i = 0; i < num; i++, npc++) {
        npc->flags = 0;
    }
    as::Context::current()->done();
}

static void Turiageru() {
    s32 num = wld::fld::nannpc::GetMassWork().num;
    jin_00::g_EndProcNum = 0;
    jin_00::Seq* seqs = jin_00::g_Seqs;
    for (s32 i = 0; i < num; i++) {
        jin_00::Seq& seq = seqs[i];
        if (seq.m_Seq != 9) {
            if (seq.m_Seq == 7) {
                seq.m_Seq = 80;
            } else {
                seq.m_Time = 99999.0f;
            }
        }
    }
    as::Context::current()->done();
}

static void End() {
    wld::fld::nannpc::ReleaseWithCount();
    as::Context::current()->done();
}

static s32 GetSeq(s32 index) {
    as::Context::current()->done();
    return jin_00::g_Seqs[index].m_Seq;
}

static s32 GetEndProcNum() {
    as::Context::current()->done();
    return jin_00::g_EndProcNum;
}

static s32 GetHaritukiNum() {
    as::Context::current()->done();
    return jin_00::g_HaritukiNum;
}

static s32 GetHuttobiNum() {
    as::Context::current()->done();
    return jin_00::g_HuttobiNum;
}

// Waits until all 200 have finished.
static void WaitEndSeq() {
    s32 num = jin_00::g_EndProcNum;
    as::Context* context = as::Context::current();
    if (num != 200) {
        context->wait();
    } else {
        context->done();
    }
}

static math::Vec3 GetRotCenter() {
    math::Vec3 center;
    center = jin_00::g_RotCenter;
    as::Context::current()->done();
    return center;
}

static void MarioSpd() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    mario->m_StickMoveScale = (f32)std::min(jin_00::g_HaritukiNum, 20) / -20.0f + 1.0f;
    as::Context::current()->done();
}

static void Effect(const math::Vec3& pos) {
    as::Context::current()->done();
}

const s32 NUM_TERESA = 200;  // 0x7100d50580
const s32 HARITUKI_MAX = 20;  // 0x7100d50584
const s32 HUTTOBASU_MAX = 20;  // 0x7100d50588

// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(53.5f, 0.0f, 0.0f);

// The script API of namespace `jin_00`.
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
