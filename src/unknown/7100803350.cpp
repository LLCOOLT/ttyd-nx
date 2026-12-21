// Helpers of the puni system of the Great Tree (mri): the saved local words of the punis, the
// cloud wind, the end of a puni's mode, the map's links, the puni sounds and the puni counter's
// texture. The file's name is not known; the GameCube game kept these in mri_puni.c.

#include <cmath>
#include <cstring>
#include <string>

#include "eft/manager.h"
#include "fake.h"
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
// FAKE: pure attribute so GVN does not reload the temporary std::string after getLsw.
extern "C" __attribute__((pure)) s32 GetLswPure(pouch::Switch* sw, const char* group, const char* name)
    __asm__("_ZN5pouch6Switch6getLswEPKcS2_");

void GetLswData(const std::string& base, s32 index, LswData* data) {
    s32 low = GetLswPure(pouch::g_Switch, LSW_GROUP, MakeLswName(base, index, 0).c_str());
    s32 high = GetLswPure(pouch::g_Switch, LSW_GROUP, MakeLswName(base, index, 1).c_str());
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
    // FAKE: (docs/FAKES.md) main makes the 0 once, after the lookup, and returns it from d8.
    FAKE_VALUE_FP(rate);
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
    // The translation of the drawn pose, one coordinate at a time.
    auto setPoseX = [pose](f32 v) {
        math::Vec3 t = pose->m_Mtx->get_axis_w();
        t.set_x(v);
        pose->m_Mtx->set_axis_w(t);
    };
    auto setPoseY = [pose](f32 v) {
        math::Vec3 t = pose->m_Mtx->get_axis_w();
        t.set_y(v);
        pose->m_Mtx->set_axis_w(t);
    };
    auto setPoseZ = [pose](f32 v) {
        math::Vec3 t = pose->m_Mtx->get_axis_w();
        t.set_z(v);
        pose->m_Mtx->set_axis_w(t);
    };
    if ((flags & PUNI_FLAG_Animdrv) == 0) {
        u32 anim = static_cast<u32>(puni->m_Anim);
        // The two path sets as the lists, lengths and end markers of one table each.
        struct PathTable {
            const u32* paths[PuniSystem::PATH_TABLE_COUNT];
            s32 lengths[PuniSystem::PATH_TABLE_COUNT];
            u32 ends[PuniSystem::PATH_TABLE_COUNT];
        };
        PathTable* paths = reinterpret_cast<PathTable*>((flags & PUNI_FLAG_Toge) == 0 ? system->m_PathsA : system->m_PathsB);
        s32 count = paths->lengths[anim];
        const u32* table = paths->paths[anim];
        if ((flags & PUNI_FLAG_PoseCount) == 0) {
            s32 offset;
            if (puni->m_Mode == PUNI_MODE_PARENT_MAIN) {
                // Converted through s16: main converts back from the general register.
                offset = static_cast<s32>(static_cast<f32>(static_cast<s16>(puni->m_MarioDistance / 0.1f)) * 0.125f);
                if (anim == 0) {
                    offset += puni->m_Random * (count / 3);
                }
            } else {
                offset = puni->m_Random;
            }
            if (anim != static_cast<u32>(puni->m_AnimTime)) {
                u32 frame = static_cast<u32>(offset) + static_cast<u32>(g_PuniRetraceCount);
                pose->m_TexId = static_cast<s32>(table[frame % static_cast<u32>(count)]);
            }
        } else {
            s32 time = puni->m_JumpFrame;
            if (anim != static_cast<u32>(puni->m_AnimTime)) {
                u32 end = paths->ends[anim];
                s32 frame = time % count;
                if (static_cast<s32>(end) == -2 && count <= time) {
                    frame = count - 1;
                }
                pose->m_TexId = static_cast<s32>(table[frame]);
                time = puni->m_JumpFrame;
            }
            puni->m_JumpFrame = time + 1;
        }
        if ((puni->m_Flags & (PUNI_FLAG_Active | PUNI_FLAG_NoDisp)) == PUNI_FLAG_Active) {
            math::Vec3 tx = pose->m_Mtx->get_axis_w();
            tx.set_x(puni->m_Pos.get_x() + puni->m_Sway);
            pose->m_Mtx->set_axis_w(tx);
            math::Vec3 ty = pose->m_Mtx->get_axis_w();
            f32 y = puni->m_Pos.get_y() + puni->m_RollSpeed;
            // FAKE: (docs/FAKES.md) main stores the whole row after its y lane; the three assumes
            // put the row's load and store more than 30 instructions apart, past VectorCombine's
            // scan, so it does not narrow the store to the lane.
            FAKE_KEEP_VECTOR(ty._v);
            FAKE_KEEP_VECTOR(puni->m_Pos._v);
            FAKE_KEEP_VECTOR(puni->m_PrevPos._v);
            ty.set_y(y);
            pose->m_Mtx->set_axis_w(ty);
            math::Vec3 tz = pose->m_Mtx->get_axis_w();
            tz.set_z(puni->m_Pos.get_z() + *reinterpret_cast<const f32*>(puni->pad_78));
            pose->m_Mtx->set_axis_w(tz);
        } else {
            setPoseX(0.0f);
            setPoseY(-1000.0f);
            setPoseZ(0.0f);
        }
        pose->m_Spin = puni->m_Scale;
        pose->m_Dir = -puni->m_Dir;
        pose->m_ScaleX = puni->m_Roll;
        pose->m_ScaleY = puni->m_RollScale;
        puni->m_AnimTime = puni->m_Anim;
        return;
    }

    // The character drawn for the special puni, kept out of the collisions, and its
    // animation names.
    wld::fld::npc::Npc* npc;
    const char (*names)[0x10];
    if (flags & PUNI_FLAG_Guide) {
        npc = wld::fld::npc::GetHandle(g_PuniAnimName00.c_str(), wld::fld::npc::NpcHandle()).operator->();
        npc->m_HitShape->enabled = false;
        npc->setCheckToHitMap(false);
        names = system->m_AnimNames[0];
    } else if (flags & PUNI_FLAG_GuideSis) {
        npc = wld::fld::npc::GetHandle(g_PuniAnimName17.c_str(), wld::fld::npc::NpcHandle()).operator->();
        npc->m_HitShape->enabled = false;
        npc->setCheckToHitMap(false);
        names = system->m_AnimNames[1];
    } else if (flags & PUNI_FLAG_ChibiToge) {
        npc = wld::fld::npc::GetHandle(g_PuniAnimName34.c_str(), wld::fld::npc::NpcHandle()).operator->();
        npc->m_HitShape->enabled = false;
        npc->setCheckToHitMap(false);
        names = system->m_AnimNames[2];
    } else if (flags & PUNI_FLAG_Rival) {
        npc = wld::fld::npc::GetHandle(g_PuniAnimName48.c_str(), wld::fld::npc::NpcHandle()).operator->();
        npc->m_HitShape->enabled = false;
        npc->setCheckToHitMap(false);
        names = system->m_AnimNames[3];
    } else {
        npc = wld::fld::npc::GetHandle(g_PuniAnimName48.c_str(), wld::fld::npc::NpcHandle()).operator->();
        npc->m_HitShape->enabled = false;
        npc->setCheckToHitMap(false);
        names = system->m_AnimNames[3];
    }
    flags = puni->m_Flags;
    if ((flags & PUNI_FLAG_PoseCount) == 0) {
        s32 offset;
        if (puni->m_Mode == PUNI_MODE_PARENT_MAIN) {
            offset = static_cast<s32>(static_cast<f32>(static_cast<s16>(puni->m_MarioDistance / 0.1f)) * 0.125f);
            if (puni->m_Anim == 0) {
                offset += puni->m_Random * 40;
            }
        } else {
            offset = puni->m_Random;
        }
        puni->m_JumpFrame = offset + static_cast<u32>(g_PuniRetraceCount);
    } else {
        puni->m_JumpFrame++;
    }
    if ((flags & 0x20000) == 0 && puni->m_Anim != puni->m_AnimTime) {
        npc->changeAnime(names[static_cast<u32>(puni->m_Anim)], 0.0f, 0, false, false);
        if (puni->m_Flags & (PUNI_FLAG_Guide | PUNI_FLAG_GuideSis | PUNI_FLAG_Rival)) {
            if (puni->m_Anim == 10) {
                npc->changeAnime("N_Light_WaitA1", 0.0f, 1, false, false);
                f32 frame = 0.0f;
                gfx::ModelAnimSet* animSet = g_PuniScriptWork.m_LightAnimSet;
                if (animSet != nullptr) {
                    gfx::ModelAnim* light = animSet->m_Anims[1].get();
                    if (light != nullptr && light->m_FrameCtrl != nullptr) {
                        frame = light->m_FrameCtrl->m_Frame;
                    }
                }
                npc->m_ModelLoads.m_Model->setAnimeFrame(frame, 1);
            } else if (!npc->m_ModelLoads.m_AnimeNames[1].empty()) {
                npc->m_ModelLoads.m_AnimeNames[1] = "";
                npc->m_ModelLoads.m_Model->destroyAnime(1);
            }
        }
    }
    if ((puni->m_Flags & (PUNI_FLAG_Active | PUNI_FLAG_NoDisp)) == PUNI_FLAG_Active) {
        npc->m_Position = puni->m_Pos + *reinterpret_cast<const math::Vec3*>(&puni->m_Sway);
        wld::chr::HitShape* hit = npc->m_HitShape;
        for (wld::chr::HitShape::Part* part : hit->parts) {
            part->setGroup(0);
        }
        hit->group = 0;
        hit = npc->m_HitShape;
        for (wld::chr::HitShape::Part* part : hit->parts) {
            part->setCollideMask(0);
        }
        hit->collideMask = 0;
    } else {
        npc->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    }
    setPoseX(0.0f);
    setPoseY(-1000.0f);
    setPoseZ(0.0f);
    npc->m_Scale.set_x(puni->m_Scale);
    npc->m_Scale.set_y(puni->m_Scale);
    npc->m_Rot = math::Vec3(0.0f, puni->m_Dir, -puni->m_Roll);
    npc->m_Dir = puni->m_Dir;
    npc->m_RotCenter.set_y(puni->m_RollScale);
    puni->m_AnimTime = puni->m_Anim;
}

// Fills the puni counter's texture table (g_PuniTexEntries).
// 0x7100804a60
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void MakePuniTexBuf() {
    PuniTexEntry* entry = g_PuniTexEntries;
    auto addEntries = [&](const std::string& name, const std::string& texture, s32 count) {
        f32 index = 0.0f;
        for (s32 i = 0; i < count; i++) {
            strcpy(entry->m_Name, name.c_str());
            strcpy(entry->m_Texture, texture.c_str());
            entry->m_Index = index;
            index += 1.0f;
            entry++;
        }
    };
    addEntries(g_PuniTexName00, g_PuniTexName02, 20);
    addEntries(g_PuniTexName01, g_PuniTexName03, 20);
    addEntries(g_PuniTexName01, g_PuniTexName12, 12);
    addEntries(g_PuniTexName00, g_PuniTexName04, 5);
    addEntries(g_PuniTexName01, g_PuniTexName05, 5);
    addEntries(g_PuniTexName00, g_PuniTexName06, 5);
    addEntries(g_PuniTexName01, g_PuniTexName07, 5);
    addEntries(g_PuniTexName00, g_PuniTexName08, 1);
    addEntries(g_PuniTexName00, g_PuniTexName09, 9);
    addEntries(g_PuniTexName00, g_PuniTexName10, 1);
    addEntries(g_PuniTexName00, g_PuniTexName11, 1);
    if (g_PuniSystem->m_AreaCode == 12 || g_PuniSystem->m_AreaCode == 9) {
        // The longest run counts its entries before filling each.
        f32 index = 0.0f;
        s32 i = 0;
        while (i < 24) {
            i++;
            strcpy(entry->m_Name, g_PuniTexName18.c_str());
            strcpy(entry->m_Texture, g_PuniTexName19.c_str());
            entry->m_Index = index;
            index += 1.0f;
            entry++;
        }
        addEntries(g_PuniTexName18, g_PuniTexName20, 12);
        addEntries(g_PuniTexName18, g_PuniTexName22, 1);
        addEntries(g_PuniTexName18, g_PuniTexName25, 7);
        addEntries(g_PuniTexName18, g_PuniTexName23, 1);
        addEntries(g_PuniTexName18, g_PuniTexName24, 1);
    } else {
        addEntries(g_PuniTexName00, g_PuniTexName13, 10);
        addEntries(g_PuniTexName00, g_PuniTexName14, 10);
        addEntries(g_PuniTexName00, g_PuniTexName15, 4);
        addEntries(g_PuniTexName00, g_PuniTexName16, 4);
    }
    entry->m_Name[0] = '\0';
    entry->m_Texture[0] = '\0';
    entry->m_Index = 0.0f;
}

// 0x71008042d0
void InitPuniSystem() {
    PuniSystem* system = g_PuniSystem;
    strcpy(system->m_AnimNames[0][0], g_PuniAnimName00.c_str());
    strcpy(system->m_AnimNames[0][1], g_PuniAnimName01.c_str());
    strcpy(system->m_AnimNames[0][2], g_PuniAnimName02.c_str());
    strcpy(system->m_AnimNames[0][3], g_PuniAnimName03.c_str());
    strcpy(system->m_AnimNames[0][4], g_PuniAnimName04.c_str());
    strcpy(system->m_AnimNames[0][5], g_PuniAnimName05.c_str());
    strcpy(system->m_AnimNames[0][6], g_PuniAnimName06.c_str());
    strcpy(system->m_AnimNames[0][7], g_PuniAnimName07.c_str());
    strcpy(system->m_AnimNames[0][8], g_PuniAnimName09.c_str());
    strcpy(system->m_AnimNames[0][9], g_PuniAnimName08.c_str());
    strcpy(system->m_AnimNames[0][10], g_PuniAnimName10.c_str());
    strcpy(system->m_AnimNames[0][11], g_PuniAnimName11.c_str());
    strcpy(system->m_AnimNames[0][12], g_PuniAnimName12.c_str());
    strcpy(system->m_AnimNames[0][13], g_PuniAnimName13.c_str());
    strcpy(system->m_AnimNames[0][14], g_PuniAnimName14.c_str());

    strcpy(system->m_AnimNames[1][0], g_PuniAnimName17.c_str());
    strcpy(system->m_AnimNames[1][1], g_PuniAnimName18.c_str());
    strcpy(system->m_AnimNames[1][2], g_PuniAnimName19.c_str());
    strcpy(system->m_AnimNames[1][3], g_PuniAnimName20.c_str());
    strcpy(system->m_AnimNames[1][4], g_PuniAnimName21.c_str());
    strcpy(system->m_AnimNames[1][5], g_PuniAnimName22.c_str());
    strcpy(system->m_AnimNames[1][6], g_PuniAnimName23.c_str());
    strcpy(system->m_AnimNames[1][7], g_PuniAnimName24.c_str());
    strcpy(system->m_AnimNames[1][8], g_PuniAnimName25.c_str());
    strcpy(system->m_AnimNames[1][9], g_PuniAnimName26.c_str());
    strcpy(system->m_AnimNames[1][10], g_PuniAnimName27.c_str());
    strcpy(system->m_AnimNames[1][11], g_PuniAnimName28.c_str());
    strcpy(system->m_AnimNames[1][12], g_PuniAnimName29.c_str());
    strcpy(system->m_AnimNames[1][13], g_PuniAnimName30.c_str());
    strcpy(system->m_AnimNames[1][14], g_PuniAnimName31.c_str());

    strcpy(system->m_AnimNames[2][0], g_PuniAnimName34.c_str());
    strcpy(system->m_AnimNames[2][1], g_PuniAnimName34.c_str());
    strcpy(system->m_AnimNames[2][2], g_PuniAnimName35.c_str());
    strcpy(system->m_AnimNames[2][3], g_PuniAnimName35.c_str());
    strcpy(system->m_AnimNames[2][4], g_PuniAnimName36.c_str());
    strcpy(system->m_AnimNames[2][5], g_PuniAnimName36.c_str());
    strcpy(system->m_AnimNames[2][6], g_PuniAnimName37.c_str());
    strcpy(system->m_AnimNames[2][7], g_PuniAnimName38.c_str());
    strcpy(system->m_AnimNames[2][8], g_PuniAnimName40.c_str());
    strcpy(system->m_AnimNames[2][9], g_PuniAnimName39.c_str());
    strcpy(system->m_AnimNames[2][10], g_PuniAnimName41.c_str());
    strcpy(system->m_AnimNames[2][11], g_PuniAnimName42.c_str());
    strcpy(system->m_AnimNames[2][12], g_PuniAnimName43.c_str());
    strcpy(system->m_AnimNames[2][13], g_PuniAnimName44.c_str());
    strcpy(system->m_AnimNames[2][14], g_PuniAnimName45.c_str());

    strcpy(system->m_AnimNames[3][0], g_PuniAnimName48.c_str());
    strcpy(system->m_AnimNames[3][1], g_PuniAnimName49.c_str());
    strcpy(system->m_AnimNames[3][2], g_PuniAnimName50.c_str());
    strcpy(system->m_AnimNames[3][3], g_PuniAnimName51.c_str());
    strcpy(system->m_AnimNames[3][4], g_PuniAnimName52.c_str());
    strcpy(system->m_AnimNames[3][5], g_PuniAnimName53.c_str());
    strcpy(system->m_AnimNames[3][6], g_PuniAnimName54.c_str());
    strcpy(system->m_AnimNames[3][7], g_PuniAnimName55.c_str());
    strcpy(system->m_AnimNames[3][8], g_PuniAnimName57.c_str());
    strcpy(system->m_AnimNames[3][9], g_PuniAnimName56.c_str());
    strcpy(system->m_AnimNames[3][10], g_PuniAnimName58.c_str());
    strcpy(system->m_AnimNames[3][11], g_PuniAnimName59.c_str());
    strcpy(system->m_AnimNames[3][12], g_PuniAnimName60.c_str());
    strcpy(system->m_AnimNames[3][13], g_PuniAnimName61.c_str());
    strcpy(system->m_AnimNames[3][14], g_PuniAnimName62.c_str());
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
    s32 i;
    for (i = 0; i < count; i++) {
        const char* name = links->get(i)->nameOrNull();
        if (strncmp(name, "dbg_", 4) == 0 || strcmp(name, "__save") == 0) {
            break;
        }
    }
    return i;
}

// The label of the sound by the number of punis it is played for (1, 2-5, 6-10, 11-50, more):
// main writes the six names out in each place it chooses one, as an if/else chain on one label.
#define PUNI_COUNT_LABEL(count, prefix, suffix) ({ const char* l_; if ((count) == 1) l_ = prefix "1" suffix; else if ((count) < 3) l_ = prefix "2" suffix; else if ((count) < 6) l_ = prefix "3" suffix; else if ((count) < 11) l_ = prefix "4" suffix; else if ((count) < 51) l_ = prefix "5" suffix; else l_ = prefix "6" suffix; l_; })

// Plays `label` at `pos` on `handle`, replacing the sound it plays unless that is `label` already;
// with `onlyIdle` a playing sound is never replaced. Main has the code at each of the call sites, so each
// keeps its own stack slot for the Fade.
// FAKE: macros instead of inline helpers (docs/FAKES.md).
#define PLAY_PUNI_SE(handle, label, pos, onlyIdle) do { const char* seLabel = (label); if (!(handle).isValid()) { (handle) = snd::se::PlayPos("", seLabel, (pos).get_x(), (pos).get_y(), (pos).get_z(), snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0); } else if (!(onlyIdle) && strcmp((handle).Get<snd::VoiceBase>()->m_SubLabel, seLabel) != 0) { snd::se::Stop((handle), snd::Fade(0.0f)); (handle) = snd::se::PlayPos("", seLabel, (pos).get_x(), (pos).get_y(), (pos).get_z(), snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0); } } while (0)

// Stops the sound of `handle`, leaving it empty (at each call site, as above).
#define STOP_PUNI_SE(handle)                                                                                      \
    do {                                                                                                          \
        if ((handle).isValid()) {                                                                                 \
            snd::se::Stop((handle), snd::Fade(0.0f));                                                             \
            (handle) = snd::Handle();                                                                             \
        }                                                                                                         \
    } while (0)

// The sounds of the punis as a crowd, on the handles of the first character: the pipe sounds
// as punis go into or out of a pipe, the surprise jump, and the follow loop of the walking and
// running punis, each at the middle of the punis it is played for and chosen by their number.
// 0x71008062d0
void puniSound() {
    Puni* leader = &g_Punis[0];
    math::Vec3 followPos = leader->m_Pos;
    math::Vec3 jumpPos = leader->m_Pos;
    bool firstJump = true;
    bool firstFollow = true;
    s32 jumps = 0;
    s32 outs = 0;
    s32 ins = 0;
    s32 follows = 0;
    s32 i = 1;
    for (; i <= MIKATA_END; i++) {
        Puni* puni = &g_Punis[i];
        if ((puni->m_Flags & PUNI_FLAG_Active) == 0) {
            continue;
        }
        if (puni->m_Mode == PUNI_MODE_EXIT && puni->m_DokanEnabled) {
            ins++;
        } else if (puni->m_Mode == PUNI_MODE_ENTER && puni->m_ExitShrink && puni->m_Scale > 0.0f) {
            outs++;
        } else if (puni->m_Mode == PUNI_MODE_AWAY_JUMP) {
            jumps++;
            if (firstJump) {
                jumpPos = puni->m_Pos;
            } else {
                jumpPos = (jumpPos + puni->m_Pos) * 0.5f;
            }
            firstJump = false;
        } else if (static_cast<u32>(puni->m_Anim - POSE_WLK_NUM) < 4) {
            follows++;
            if (firstFollow) {
                followPos = puni->m_Pos;
            } else {
                followPos = (followPos + puni->m_Pos) * 0.5f;
            }
            firstFollow = false;
        }
    }
    if (ins > 0) {
        const char* label = PUNI_COUNT_LABEL(ins, "SE_PNI_FS_Dokan_In_", "");
        if (leader->m_DokanInCount < ins) {
            leader->m_DokanInCount = ins;
            PLAY_PUNI_SE(leader->m_DokanInSe, label, leader->m_Pos, false);
        }
        STOP_PUNI_SE(leader->m_WindSe);
    } else {
        leader->m_DokanInCount = 0;
    }
    if (outs >= 1) {
        const char* label = PUNI_COUNT_LABEL(outs, "SE_PNI_FS_Dokan_Out_", "");
        if (leader->m_DokanOutCount < outs) {
            leader->m_DokanOutCount = outs;
            PLAY_PUNI_SE(leader->m_DokanOutSe, label, leader->m_Pos, false);
        }
    } else {
        leader->m_DokanOutCount = 0;
        // No crowd sounds while a pipe sound plays, a battle runs or starts, the battle entries
        // are not empty or the game is over.
        wld::fld::Manager* field = wld::fld::g_Manager;
        if (outs == 0 && ins == 0 && !field->isBattle()) {
            if (jumps > 0) {
                PLAY_PUNI_SE(leader->m_SurpriseSe, PUNI_COUNT_LABEL(jumps, "SE_PNI_Surprise_Jump_", ""), jumpPos, true);
            }
            if (follows > 0) {
                PLAY_PUNI_SE(leader->m_WindSe, PUNI_COUNT_LABEL(follows, "SE_PNI_FS_Follows_", "_lp"), followPos, false);
            } else {
                STOP_PUNI_SE(leader->m_WindSe);
            }
        }
    }
    // The follow loop goes along with the crowd.
    if (leader->m_WindSe.isValid()) {
        snd::se::SetPos(leader->m_WindSe, followPos.get_x(), followPos.get_y(), followPos.get_z());
    }
}

}  // namespace mri
