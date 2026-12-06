// Helpers of the puni system of the Great Tree (mri): the saved local words of the punis, the
// cloud wind, the end of a puni's mode, the map's links, the puni sounds and the puni counter's
// texture. The file's name is not known; the GameCube game kept these in mri_puni.c.

#include <cmath>
#include <cstring>
#include <string>

#include "eft/manager.h"
#include "math/matrix.h"
#include "nn/util/util_MathEst.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "wld/angle.h"
#include "wld/chr/chr.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace mri {

// The group of local words the saved punis are kept in.
static const char* const LSW_GROUP = "COURCE";

// 0x7100803350
std::string MakeLswName(const std::string& base, s32 index, s32 part) {
    return "_" + base + "_id" + std::to_string(index) + "_index" + std::to_string(part) + "_";
}

// 0x7100803620
void GetLswData(const std::string& base, s32 index, LswData* data) {
    s32 low = pouch::g_Switch->getLsw(LSW_GROUP, MakeLswName(base, index, 0).c_str());
    s32 high = pouch::g_Switch->getLsw(LSW_GROUP, MakeLswName(base, index, 1).c_str());
    // The seven bytes of the data: four in the first word, three in the second.
    u8* bytes = reinterpret_cast<u8*>(data);
    bytes[0] = static_cast<u8>(low);
    bytes[1] = static_cast<u8>(low >> 8);
    bytes[2] = static_cast<u8>(low >> 16);
    bytes[3] = static_cast<u8>(low >> 24);
    bytes[4] = static_cast<u8>(high);
    bytes[5] = static_cast<u8>(high >> 8);
    bytes[6] = static_cast<u8>(high >> 16);
}

// 0x7100803780
void SetLswData(const std::string& base, s32 index, const LswData* data) {
    const u8* bytes = reinterpret_cast<const u8*>(data);
    s32 low;
    memcpy(&low, bytes, 4);
    s32 high = (bytes[6] << 16) | (bytes[5] << 8) | bytes[4];
    pouch::g_Switch->setLsw(LSW_GROUP, MakeLswName(base, index, 0).c_str(), low);
    pouch::g_Switch->setLsw(LSW_GROUP, MakeLswName(base, index, 1).c_str(), high);
}

// 0x71008038d0
f32 GetCloudWindRate(const math::Vec3& pos) {
    f32 rate = 0.0f;
    wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
    if (mario != nullptr) {
        math::Vec3 at(vsetq_lane_f32(pos.get_y() + 1.0f, pos._v, 1));
        if (wld::fld::party::g_Manager->isInCloudWind(at)) {
            f32 angle = wld::AngleABf(mario->m_Position.get_x(), mario->m_Position.get_z(), pos.get_x(), pos.get_z());
            f32 diff = std::fmod(angle - mario->m_Direction.m_Angle, 360.0f);
            diff = std::fmod(diff + 360.0f, 360.0f);
            rate = std::fabs(nn::util::CosEst((diff + 0.0f) * 3.1415927f / 180.0f));
            rate *= 100.0f;
        }
    }
    return rate;
}

// The pose and the drawn character of `puni` for this frame: the frame of its animation (by the
// system's frame count, offset by its place, or by its own count with PUNI_FLAG_PoseCount), its
// place (hidden far below while it is not shown) and its turn and scale.
// 0x7100803b90
void puniAnimation(Puni* puni, PuniPose* pose) {
    u32 flags = puni->m_Flags;
    if ((flags & PUNI_FLAG_DispcntOff) != 0) {
        return;
    }
    PuniSystem* system = g_PuniSystem;
    if ((flags & PUNI_FLAG_Animdrv) == 0) {
        s32 anim = puni->m_Anim;
        bool toge = (flags & PUNI_FLAG_Toge) != 0;
        const u32* table = toge ? system->m_PathsB[anim] : system->m_PathsA[anim];
        s32 count = toge ? system->m_PathLengthsB[anim] : system->m_PathLengthsA[anim];
        u32 end = toge ? system->m_PathEndsB[anim] : system->m_PathEndsA[anim];
        if ((flags & PUNI_FLAG_PoseCount) == 0) {
            s32 offset;
            if (puni->m_Mode == PUNI_MODE_PARENT_MAIN) {
                offset = static_cast<s32>(static_cast<f32>(static_cast<s32>(puni->m_MarioDistance / 0.1f)) * 0.125f);
                if (anim == 0) {
                    offset += puni->m_Random * (count / 3);
                }
            } else {
                offset = puni->m_Random;
            }
            if (anim != puni->m_AnimTime) {
                u32 frame = static_cast<u32>(offset + static_cast<s32>(g_PuniRetraceCount));
                pose->m_TexId = static_cast<s32>(table[count != 0 ? frame % static_cast<u32>(count) : frame]);
            }
        } else {
            s32 time = puni->m_JumpFrame;
            if (anim != puni->m_AnimTime) {
                s32 frame = count != 0 ? time % count : time;
                if (count <= time && static_cast<s32>(end) == -2) {
                    frame = count - 1;
                }
                pose->m_TexId = static_cast<s32>(table[frame]);
                time = puni->m_JumpFrame;
            }
            puni->m_JumpFrame = time + 1;
        }
        if ((puni->m_Flags & (PUNI_FLAG_Active | PUNI_FLAG_NoDisp)) == PUNI_FLAG_Active) {
            math::Vec3 pos(puni->m_Pos.get_x() + puni->m_Sway, puni->m_Pos.get_y() + puni->m_RollSpeed,
                           puni->m_Pos.get_z() + *reinterpret_cast<const f32*>(puni->pad_78));
            pose->m_Mtx->SetTranslate(pos);
        } else {
            pose->m_Mtx->SetTranslate(math::Vec3(0.0f, -1000.0f, 0.0f));
        }
        pose->m_Dir = -puni->m_Dir;
        pose->m_ScaleX = puni->m_Roll;
        pose->m_ScaleY = puni->m_RollScale;
        puni->m_AnimTime = puni->m_Anim;
        return;
    }

    s32 set = 3;
    wld::fld::npc::Npc* npc = nullptr;
    if (flags & PUNI_FLAG_Guide) {
        set = 0;
        npc = wld::fld::npc::GetHandle(g_PuniAnimNames[0].c_str(), wld::fld::npc::NpcHandle()).get();
        npc->show();
    } else if (flags & PUNI_FLAG_GuideSis) {
        set = 1;
        npc = wld::fld::npc::GetHandle(g_PuniAnimNames[17].c_str(), wld::fld::npc::NpcHandle()).get();
        npc->show();
    } else if (flags & PUNI_FLAG_ChibiToge) {
        set = 2;
        npc = wld::fld::npc::GetHandle(g_PuniAnimNames[34].c_str(), wld::fld::npc::NpcHandle()).get();
        npc->show();
    } else if (flags & PUNI_FLAG_Rival) {
        set = 3;
        npc = wld::fld::npc::GetHandle(g_PuniAnimNames[48].c_str(), wld::fld::npc::NpcHandle()).get();
        npc->show();
    } else {
        npc = wld::fld::npc::GetHandle(g_PuniAnimNames[48].c_str(), wld::fld::npc::NpcHandle()).get();
        npc->show();
    }
    if ((puni->m_Flags & PUNI_FLAG_PoseCount) == 0) {
        s32 offset;
        if (puni->m_Mode == PUNI_MODE_PARENT_MAIN) {
            offset = static_cast<s32>(static_cast<f32>(static_cast<s32>(puni->m_MarioDistance / 0.1f)) * 0.125f);
            if (puni->m_Anim == 0) {
                offset += puni->m_Random * 40;
            }
        } else {
            offset = puni->m_Random;
        }
        puni->m_JumpFrame = offset + static_cast<s32>(g_PuniRetraceCount);
    } else {
        puni->m_JumpFrame++;
    }
    if ((puni->m_Flags & 0x20000) == 0 && puni->m_Anim != puni->m_AnimTime) {
        npc->changeAnime(system->m_AnimNames[set][puni->m_Anim], 0.0f, 0, false, false);
        if (puni->m_Flags & (PUNI_FLAG_Guide | PUNI_FLAG_GuideSis | PUNI_FLAG_Rival)) {
            if (puni->m_Anim == 10) {
                npc->changeAnime("N_Light_WaitA1", 0.0f, 1, false, false);
            } else {
                npc->m_ModelLoads.m_Model.get()->destroyAnime(1);
            }
        }
    }
    if ((puni->m_Flags & (PUNI_FLAG_Active | PUNI_FLAG_NoDisp)) == PUNI_FLAG_Active) {
        npc->m_Position = puni->m_Pos + *reinterpret_cast<const math::Vec3*>(&puni->m_Sway);
    } else {
        npc->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    }
    for (wld::chr::HitShape::Part* part : npc->m_HitShape->parts) {
        part->setGroup(0);
    }
    npc->m_HitShape->group = 0;
    pose->m_Mtx->SetTranslate(math::Vec3(0.0f, -1000.0f, 0.0f));
    npc->m_Scale = math::Vec3(puni->m_Scale, puni->m_Scale, puni->m_Scale);
    npc->m_Direction.m_Angle = puni->m_Dir;
    puni->m_AnimTime = puni->m_Anim;
}

// Fills the puni counter's texture table (g_PuniTexEntries).
// 0x7100804a60
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void MakePuniTexBuf() {
    PuniTexEntry* entry = g_PuniTexEntries;
    auto addEntries = [&](s32 nameIdx, s32 texIdx, s32 count) {
        f32 index = 0.0f;
        for (s32 i = 0; i < count; i++) {
            strcpy(entry->m_Name, g_PuniTexNames[nameIdx].c_str());
            strcpy(entry->m_Texture, g_PuniTexNames[texIdx].c_str());
            entry->m_Index = index;
            index += 1.0f;
            entry++;
        }
    };
    addEntries(0, 2, 20);
    addEntries(1, 3, 20);
    addEntries(1, 12, 12);
    addEntries(0, 4, 5);
    addEntries(1, 5, 5);
    addEntries(0, 6, 5);
    addEntries(1, 7, 5);
    addEntries(0, 8, 1);
    addEntries(0, 9, 9);
    addEntries(0, 10, 1);
    addEntries(0, 11, 1);
    if (g_PuniSystem->m_AreaCode == 12 || g_PuniSystem->m_AreaCode == 9) {
        addEntries(18, 19, 24);
        addEntries(18, 20, 12);
        addEntries(18, 22, 1);
        addEntries(18, 25, 7);
        addEntries(18, 23, 1);
        addEntries(18, 24, 1);
    } else {
        addEntries(0, 13, 10);
        addEntries(0, 14, 10);
        addEntries(0, 15, 4);
        addEntries(0, 16, 4);
    }
    entry->m_Name[0] = '\0';
    entry->m_Texture[0] = '\0';
    entry->m_Index = 0.0f;
}

// Which of g_PuniAnimNames each slot of PuniSystem::m_AnimNames takes (main writes the 60
// copies out one by one; the table is FAKE).
static const u8 s_PuniAnimNameIndices[PuniSystem::ANIM_SET_COUNT][PuniSystem::ANIM_NAME_COUNT] = {
    {0, 1, 2, 3, 4, 5, 6, 7, 9, 8, 10, 11, 12, 13, 14},
    {17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31},
    {34, 34, 35, 35, 36, 36, 37, 38, 40, 39, 41, 42, 43, 44, 45},
    {48, 49, 50, 51, 52, 53, 54, 55, 57, 56, 58, 59, 60, 61, 62},
};

// 0x71008042d0
void InitPuniSystem() {
    PuniSystem* system = g_PuniSystem;
#pragma clang loop unroll(full)
    for (s32 set = 0; set < PuniSystem::ANIM_SET_COUNT; set++) {
#pragma clang loop unroll(full)
        for (s32 i = 0; i < PuniSystem::ANIM_NAME_COUNT; i++) {
            strcpy(system->m_AnimNames[set][i], g_PuniAnimNames[s_PuniAnimNameIndices[set][i]].c_str());
        }
    }
}

// 0x71008060f0
void StartPuniMode(Puni* puni) {
    if (puni->m_Effect.isValid()) {
        eft::g_Manager->killEffect(puni->m_Effect.m_Effect);
        puni->m_Effect.m_Effect = nullptr;
    }
    if (wld::chr::Chr* chr = puni->m_Chr.get()) {
        chr->hide();
    }
    if (puni->m_BalloonSe.isValid()) {
        snd::se::Stop(puni->m_BalloonSe, snd::Fade(0.0f));
    }
}

// 0x71008061c0
s32 CountMapLinks() {
    wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
    s32 count = links->m_Count;
    for (s32 i = 0; i < count; i++) {
        const char* name = links->get(i)->nameOrNull();
        if (strncmp(name, "dbg_", 4) == 0 || strcmp(name, "__save") == 0) {
            return i;
        }
    }
    return count < 1 ? 0 : count;
}

// The label of the sound by the number of punis it is played for (1, 2-5, 6-10, 11-50, more):
// main writes the six names out in each place it chooses one.
#define PUNI_COUNT_LABEL(count, prefix, suffix)                                                               ((count) == 1                                                                                                   ? prefix "1" suffix                                                                                        : (count) < 3 ? prefix "2" suffix                                                                                        : (count) < 6 ? prefix "3" suffix                                                                                        : (count) < 11 ? prefix "4" suffix                                                                                        : (count) < 51 ? prefix "5" suffix : prefix "6" suffix)

// Plays `label` at `pos` on `handle`, replacing the sound it plays unless that is `label` already;
// with `onlyIdle` a playing sound is never replaced.
// FAKE: always_inline (docs/FAKES.md): main expands it at each of the call sites.
__attribute__((always_inline)) static inline void PlayPuniSe(snd::Handle& handle, const char* label, const math::Vec3& pos, bool onlyIdle) {
    if (handle.isValid()) {
        if (onlyIdle || strcmp(handle.Get<snd::VoiceBase>()->m_SubLabel, label) == 0) {
            return;
        }
        snd::se::Stop(handle, snd::Fade(0.0f));
    }
    handle = snd::se::PlayPos("", label, pos.get_x(), pos.get_y(), pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f, 0,
                              0x10001, 0);
}

// Stops the sound of `handle`, leaving it empty.
// FAKE: always_inline (docs/FAKES.md): main expands it at each of the call sites.
__attribute__((always_inline)) static inline void StopPuniSe(snd::Handle& handle) {
    if (handle.isValid()) {
        snd::se::Stop(handle, snd::Fade(0.0f));
        handle = snd::Handle();
    }
}

// The sounds of the punis as a crowd, on the handles of the first character: the pipe sounds
// as punis go into or out of a pipe, the surprise jump, and the follow loop of the walking and
// running punis, each at the middle of the punis it is played for and chosen by their number.
// 0x71008062d0
void puniSound() {
    Puni* leader = &g_Punis[0];
    math::Vec3 followPos = leader->m_Pos;
    math::Vec3 jumpPos = leader->m_Pos;
    bool firstFollow = true;
    bool firstJump = true;
    s32 follows = 0;
    s32 jumps = 0;
    s32 outs = 0;
    s32 ins = 0;
    for (s32 i = 1; i <= MIKATA_END; i++) {
        Puni* puni = &g_Punis[i];
        if ((puni->m_Flags & PUNI_FLAG_Active) == 0) {
            continue;
        }
        if (puni->m_Mode == PUNI_MODE_AWAY_JUMP) {
            jumps++;
            jumpPos = firstJump ? puni->m_Pos : (jumpPos + puni->m_Pos) * 0.5f;
            firstJump = false;
        } else if (puni->m_Mode == PUNI_MODE_ENTER && puni->m_ExitShrink && puni->m_Scale > 0.0f) {
            outs++;
        } else if (puni->m_Mode == PUNI_MODE_EXIT && puni->m_DokanEnabled) {
            ins++;
        } else if (static_cast<u32>(puni->m_Anim - POSE_WLK_NUM) < 4) {
            follows++;
            followPos = firstFollow ? puni->m_Pos : (followPos + puni->m_Pos) * 0.5f;
            firstFollow = false;
        }
    }
    if (ins < 1) {
        leader->m_DokanInCount = 0;
    } else {
        if (leader->m_DokanInCount < ins) {
            leader->m_DokanInCount = ins;
            PlayPuniSe(leader->m_DokanInSe, PUNI_COUNT_LABEL(ins, "SE_PNI_FS_Dokan_In_", ""), leader->m_Pos, false);
        }
        StopPuniSe(leader->m_WindSe);
    }
    if (outs >= 1) {
        if (leader->m_DokanOutCount < outs) {
            leader->m_DokanOutCount = outs;
            PlayPuniSe(leader->m_DokanOutSe, PUNI_COUNT_LABEL(outs, "SE_PNI_FS_Dokan_Out_", ""), leader->m_Pos, false);
        }
    } else {
        leader->m_DokanOutCount = 0;
        // No crowd sounds while a pipe sound plays, a battle runs or starts, the battle entries
        // are not empty or the game is over.
        wld::fld::Manager* field = wld::fld::g_Manager;
        if (outs == 0 && ins == 0 && !field->m_InBattle && field->m_NpcManager->m_BattleEntries.size() <= 0 &&
            !field->m_BattleStarting && !pouch::g_PouchData->gameoverNoCheck) {
            if (jumps > 0 && !leader->m_SurpriseSe.isValid()) {
                PlayPuniSe(leader->m_SurpriseSe, PUNI_COUNT_LABEL(jumps, "SE_PNI_Surprise_Jump_", ""), jumpPos, true);
            }
            if (follows < 1) {
                StopPuniSe(leader->m_WindSe);
            } else {
                PlayPuniSe(leader->m_WindSe, PUNI_COUNT_LABEL(follows, "SE_PNI_FS_Follows_", "_lp"), followPos, false);
            }
        }
    }
    // The follow loop goes along with the crowd.
    if (leader->m_WindSe.isValid()) {
        snd::se::SetPos(leader->m_WindSe, followPos.get_x(), followPos.get_y(), followPos.get_z());
    }
}

}  // namespace mri
