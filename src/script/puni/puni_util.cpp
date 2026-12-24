// Helpers of the Puni system of the Great Tree (mri): the saved local words of the Punies, the cloud
// wind, the drawing of a Puni, the end of its mode, the map's links and the Puni sounds. The GameCube
// game kept these in mri_puni.c.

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

// The group of local words the saved Punies are kept in.
static const char* const LSW_GROUP = "COURCE";

/**
 * The name of word `part` of the data `index` of `base`, and the data itself (the GameCube game's
 * puniswGetindex and puniswSetindex).
 */
std::string MakeLswName(const std::string& base, s32 index, s32 part) {
    return "_" + base + "_id" + std::to_string(index) + "_index" + std::to_string(part) + "_";
}

// FAKE: declared again as a function without side effects, so that the name made for it is not read again
// after the call.
extern "C" __attribute__((pure)) s32 GetLswPure(pouch::Switch* sw, const char* group, const char* name) __asm__("_ZN5pouch6Switch6getLswEPKcS2_");

/** Reads the saved place `index` of the group `base` out of its two words. */
void GetLswData(const std::string& base, s32 index, LswData* data) {
    s32 low = GetLswPure(pouch::g_Switch, LSW_GROUP, MakeLswName(base, index, 0).c_str());
    s32 high = GetLswPure(pouch::g_Switch, LSW_GROUP, MakeLswName(base, index, 1).c_str());
    // The seven bytes of the data: four in the first word, three in the second.
    u8* bytes = data->m_Bytes;
    bytes[0] = static_cast<u8>(low);
    bytes[1] = static_cast<u8>(low >> 8);
    bytes[2] = static_cast<u8>(low >> 16);
    bytes[3] = static_cast<u8>(low >> 24);
    bytes[4] = static_cast<u8>(high);
    bytes[5] = static_cast<u8>(high >> 8);
    bytes[6] = static_cast<u8>(high >> 16);
}

/** Saves the place `index` of the group `base` in its two words. */
void SetLswData(const std::string& base, s32 index, const LswData* data) {
    const u8* bytes = data->m_Bytes;
    s32 low;
    memcpy(&low, bytes, 4);
    s32 high = (bytes[6] << 16) | (bytes[5] << 8) | bytes[4];
    pouch::g_Switch->setLsw(LSW_GROUP, MakeLswName(base, index, 0).c_str(), low);
    pouch::g_Switch->setLsw(LSW_GROUP, MakeLswName(base, index, 1).c_str(), high);
}

/**
 * How strongly the cloud wind pushes at `pos`, 0 to 100, from the angle between Mario's facing and
 * `pos`; 0 outside the wind.
 */
f32 GetCloudWindRate(const math::Vec3& pos) {
    f32 rate = 0.0f;
    wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
    // FAKE: no code; the game makes the 0 once, after the lookup, and returns it from there.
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

/**
 * The pose and the drawn character of `puni` for this frame: the frame of its animation (by the
 * system's frame count, offset by its place, or by its own count with PUNI_FLAG_PoseCount), its
 * place (hidden far below while it is not shown) and its turn and scale.
 */
void puniAnimation(Puni* puni, PuniModel* model) {
    u32 flags = puni->m_Flags;
    if ((flags & PUNI_FLAG_DispcntOff) != 0) {
        return;
    }
    PuniSystem* system = g_PuniSystem;
    // The translation of the drawn pose, one coordinate at a time.
    auto setPoseX = [model](f32 v) {
        math::Vec3 t = model->m_Matrix->get_axis_w();
        t.set_x(v);
        model->m_Matrix->set_axis_w(t);
    };
    auto setPoseY = [model](f32 v) {
        math::Vec3 t = model->m_Matrix->get_axis_w();
        t.set_y(v);
        model->m_Matrix->set_axis_w(t);
    };
    auto setPoseZ = [model](f32 v) {
        math::Vec3 t = model->m_Matrix->get_axis_w();
        t.set_z(v);
        model->m_Matrix->set_axis_w(t);
    };
    if ((flags & PUNI_FLAG_Animdrv) == 0) {
        u32 anim = static_cast<u32>(puni->m_Anim);
        PuniSystem::MotionTable* motions = (flags & PUNI_FLAG_Toge) == 0 ? &system->m_Motions[0] : &system->m_Motions[1];
        s32 count = motions->m_Counts[anim];
        const u32* table = motions->m_Frames[anim];
        if ((flags & PUNI_FLAG_PoseCount) == 0) {
            s32 offset;
            if (puni->m_Mode == PUNI_MODE_PARENT_MAIN) {
                offset = static_cast<s32>(static_cast<f32>(static_cast<s16>(puni->m_MarioDistance / 0.1f)) * 0.125f);
                if (anim == 0) {
                    offset += puni->m_Number * (count / 3);
                }
            } else {
                offset = puni->m_Number;
            }
            if (anim != static_cast<u32>(puni->m_PrevAnim)) {
                u32 frame = static_cast<u32>(offset) + static_cast<u32>(g_PuniRetraceCount);
                model->m_Frame = static_cast<s32>(table[frame % static_cast<u32>(count)]);
            }
        } else {
            s32 time = puni->m_JumpFrame;
            if (anim != static_cast<u32>(puni->m_PrevAnim)) {
                u32 end = motions->m_Ends[anim];
                s32 frame = time % count;
                if (end == PuniSystem::MOTION_END_HOLD && count <= time) {
                    frame = count - 1;
                }
                model->m_Frame = static_cast<s32>(table[frame]);
                time = puni->m_JumpFrame;
            }
            puni->m_JumpFrame = time + 1;
        }
        if ((puni->m_Flags & (PUNI_FLAG_Active | PUNI_FLAG_NoDisp)) == PUNI_FLAG_Active) {
            math::Vec3 tx = model->m_Matrix->get_axis_w();
            tx.set_x(puni->m_Pos.get_x() + puni->m_OffsetX);
            model->m_Matrix->set_axis_w(tx);
            math::Vec3 ty = model->m_Matrix->get_axis_w();
            f32 y = puni->m_Pos.get_y() + puni->m_OffsetY;
            // FAKE: the assumes make no code; they keep the read and the write of the whole vector far enough
            // apart, so that the compiler does not write only the one component.
            FAKE_KEEP_VECTOR(ty._v);
            FAKE_KEEP_VECTOR(puni->m_Pos._v);
            FAKE_KEEP_VECTOR(puni->m_PrevPos._v);
            ty.set_y(y);
            model->m_Matrix->set_axis_w(ty);
            math::Vec3 tz = model->m_Matrix->get_axis_w();
            tz.set_z(puni->m_Pos.get_z() + puni->m_OffsetZ);
            model->m_Matrix->set_axis_w(tz);
        } else {
            setPoseX(0.0f);
            setPoseY(-1000.0f);
            setPoseZ(0.0f);
        }
        model->m_Scale = puni->m_Scale;
        model->m_Dir = -puni->m_Dir;
        model->m_RotZ = puni->m_Roll;
        model->m_PivotY = puni->m_RollPivotY;
        puni->m_PrevAnim = puni->m_Anim;
        return;
    }

    // The character drawn for the special Puni, kept out of the collisions, and its
    // animation names.
    wld::fld::npc::Npc* npc;
    const char (*names)[0x10];
    if (flags & PUNI_FLAG_Guide) {
        npc = wld::fld::npc::GetHandle(GUIDESTRING.c_str(), wld::fld::npc::NpcHandle()).operator->();
        npc->m_HitShape->m_Enabled = false;
        npc->setCheckToHitMap(false);
        names = system->m_AnimNames[0];
    } else if (flags & PUNI_FLAG_GuideSis) {
        npc = wld::fld::npc::GetHandle(GUIDESISSTRING.c_str(), wld::fld::npc::NpcHandle()).operator->();
        npc->m_HitShape->m_Enabled = false;
        npc->setCheckToHitMap(false);
        names = system->m_AnimNames[1];
    } else if (flags & PUNI_FLAG_ChibiToge) {
        npc = wld::fld::npc::GetHandle(CHIBITOGESTRING.c_str(), wld::fld::npc::NpcHandle()).operator->();
        npc->m_HitShape->m_Enabled = false;
        npc->setCheckToHitMap(false);
        names = system->m_AnimNames[2];
    } else if (flags & PUNI_FLAG_Rival) {
        npc = wld::fld::npc::GetHandle(RIVALSTRING.c_str(), wld::fld::npc::NpcHandle()).operator->();
        npc->m_HitShape->m_Enabled = false;
        npc->setCheckToHitMap(false);
        names = system->m_AnimNames[3];
    } else {
        npc = wld::fld::npc::GetHandle(RIVALSTRING.c_str(), wld::fld::npc::NpcHandle()).operator->();
        npc->m_HitShape->m_Enabled = false;
        npc->setCheckToHitMap(false);
        names = system->m_AnimNames[3];
    }
    flags = puni->m_Flags;
    if ((flags & PUNI_FLAG_PoseCount) == 0) {
        s32 offset;
        if (puni->m_Mode == PUNI_MODE_PARENT_MAIN) {
            offset = static_cast<s32>(static_cast<f32>(static_cast<s16>(puni->m_MarioDistance / 0.1f)) * 0.125f);
            if (puni->m_Anim == POSE_NOM_NUM) {
                offset += puni->m_Number * 40;
            }
        } else {
            offset = puni->m_Number;
        }
        puni->m_JumpFrame = offset + static_cast<u32>(g_PuniRetraceCount);
    } else {
        puni->m_JumpFrame++;
    }
    if ((flags & PUNI_FLAG_AnimOff) == 0 && puni->m_Anim != puni->m_PrevAnim) {
        npc->changeAnime(names[static_cast<u32>(puni->m_Anim)], 0, 0.0f, false, false);
        if (puni->m_Flags & (PUNI_FLAG_Guide | PUNI_FLAG_GuideSis | PUNI_FLAG_Rival)) {
            if (puni->m_Anim == POSE_HAG_NUM) {
                npc->changeAnime("N_Light_WaitA1", 1, 0.0f, false, false);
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
        npc->m_Position = puni->m_Pos + puni->offset();
        collision::object::ObjRoot* hit = npc->m_HitShape;
        for (auto& entry : hit->m_Shapes) {
            collision::hit::ShapeObj* part = entry.get();
            part->SetGroupMarked(0);
        }
        hit->m_Group = 0;
        hit = npc->m_HitShape;
        for (auto& entry : hit->m_Shapes) {
            collision::hit::ShapeObj* part = entry.get();
            part->SetCollideMask(0);
        }
        hit->m_CollideMask = 0;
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
    npc->m_RotCenter.set_y(puni->m_RollPivotY);
    puni->m_PrevAnim = puni->m_Anim;
}

/**
 * Fills g_PuniMotionFrames: the pictures of each motion one after the other, in the order the motion
 * lists of the system number them. The maps with Jabbies (area codes 9 and 12) have theirs in place of
 * the Punies' jump, surprise and bubble motions.
 */
// FAKE: noinline: the game calls it out of line, and clang would inline it.
__attribute__((noinline)) void MakePuniTexBuf() {
    PuniMotionFrame* entry = g_PuniMotionFrames;
    auto addEntries = [&](const std::string& model, const std::string& anim, s32 count) {
        f32 frame = 0.0f;
        for (s32 i = 0; i < count; i++) {
            strcpy(entry->m_Model, model.c_str());
            strcpy(entry->m_Anim, anim.c_str());
            entry->m_Frame = frame;
            frame += 1.0f;
            entry++;
        }
    };
    addEntries(PUNIGROUP, PUNIANIM_NOM, 20);
    addEntries(PUNIGROUP_HAGURE, PUNIANIM_NOM2, 20);
    addEntries(PUNIGROUP_HAGURE, PUNIANIM_HAG, 12);
    addEntries(PUNIGROUP, PUNIANIM_WLK, 5);
    addEntries(PUNIGROUP_HAGURE, PUNIANIM_WLK2, 5);
    addEntries(PUNIGROUP, PUNIANIM_RUN, 5);
    addEntries(PUNIGROUP_HAGURE, PUNIANIM_RUN2, 5);
    addEntries(PUNIGROUP, PUNIANIM_DMG, 1);
    addEntries(PUNIGROUP, PUNIANIM_DWN, 9);
    addEntries(PUNIGROUP, PUNIANIM_ROL, 1);
    addEntries(PUNIGROUP, PUNIANIM_END, 1);
    // In mri_11 and mri_08, where the Punies fight (an area code is the number of the map plus one).
    if (g_PuniSystem->m_AreaCode == 12 || g_PuniSystem->m_AreaCode == 9) {
        // The longest run counts its entries before filling each.
        f32 frame = 0.0f;
        s32 i = 0;
        while (i < 24) {
            i++;
            strcpy(entry->m_Model, TOGEGROUP.c_str());
            strcpy(entry->m_Anim, TOGEANIM_NOM.c_str());
            entry->m_Frame = frame;
            frame += 1.0f;
            entry++;
        }
        addEntries(TOGEGROUP, TOGEANIM_WLK, 12);
        addEntries(TOGEGROUP, TOGEANIM_DMG, 1);
        addEntries(TOGEGROUP, TOGEANIM_DWN, 7);
        addEntries(TOGEGROUP, TOGEANIM_ROL, 1);
        addEntries(TOGEGROUP, TOGEANIM_CNF, 1);
    } else {
        addEntries(PUNIGROUP, PUNIANIM_JPU, 10);
        addEntries(PUNIGROUP, PUNIANIM_JPD, 10);
        addEntries(PUNIGROUP, PUNIANIM_WON, 4);
        addEntries(PUNIGROUP, PUNIANIM_BUB, 4);
    }
    entry->m_Model[0] = '\0';
    entry->m_Anim[0] = '\0';
    entry->m_Frame = 0.0f;
}

/** Copies the animation names into the Puni system. */
void InitPuniSystem() {
    PuniSystem* system = g_PuniSystem;
    strcpy(system->m_AnimNames[0][0], GUIDEANIM_NOM.c_str());
    strcpy(system->m_AnimNames[0][1], GUIDEANIM_NOM2.c_str());
    strcpy(system->m_AnimNames[0][2], GUIDEANIM_WLK.c_str());
    strcpy(system->m_AnimNames[0][3], GUIDEANIM_WLK2.c_str());
    strcpy(system->m_AnimNames[0][4], GUIDEANIM_RUN.c_str());
    strcpy(system->m_AnimNames[0][5], GUIDEANIM_RUN2.c_str());
    strcpy(system->m_AnimNames[0][6], GUIDEANIM_DMG.c_str());
    strcpy(system->m_AnimNames[0][7], GUIDEANIM_DWN.c_str());
    strcpy(system->m_AnimNames[0][8], GUIDEANIM_ROL.c_str());
    strcpy(system->m_AnimNames[0][9], GUIDEANIM_END.c_str());
    strcpy(system->m_AnimNames[0][10], GUIDEANIM_HAG.c_str());
    strcpy(system->m_AnimNames[0][11], GUIDEANIM_JPU.c_str());
    strcpy(system->m_AnimNames[0][12], GUIDEANIM_JPD.c_str());
    strcpy(system->m_AnimNames[0][13], GUIDEANIM_WON.c_str());
    strcpy(system->m_AnimNames[0][14], GUIDEANIM_BUB.c_str());

    strcpy(system->m_AnimNames[1][0], GUIDESISANIM_NOM.c_str());
    strcpy(system->m_AnimNames[1][1], GUIDESISANIM_NOM2.c_str());
    strcpy(system->m_AnimNames[1][2], GUIDESISANIM_WLK.c_str());
    strcpy(system->m_AnimNames[1][3], GUIDESISANIM_WLK2.c_str());
    strcpy(system->m_AnimNames[1][4], GUIDESISANIM_RUN.c_str());
    strcpy(system->m_AnimNames[1][5], GUIDESISANIM_RUN2.c_str());
    strcpy(system->m_AnimNames[1][6], GUIDESISANIM_DMG.c_str());
    strcpy(system->m_AnimNames[1][7], GUIDESISANIM_DWN.c_str());
    strcpy(system->m_AnimNames[1][8], GUIDESISANIM_ROL.c_str());
    strcpy(system->m_AnimNames[1][9], GUIDESISANIM_END.c_str());
    strcpy(system->m_AnimNames[1][10], GUIDESISANIM_HAG.c_str());
    strcpy(system->m_AnimNames[1][11], GUIDESISANIM_JPU.c_str());
    strcpy(system->m_AnimNames[1][12], GUIDESISANIM_JPD.c_str());
    strcpy(system->m_AnimNames[1][13], GUIDESISANIM_WON.c_str());
    strcpy(system->m_AnimNames[1][14], GUIDESISANIM_BUB.c_str());

    strcpy(system->m_AnimNames[2][0], CHIBITOGEANIM_NOM.c_str());
    strcpy(system->m_AnimNames[2][1], CHIBITOGEANIM_NOM.c_str());
    strcpy(system->m_AnimNames[2][2], CHIBITOGEANIM_WLK.c_str());
    strcpy(system->m_AnimNames[2][3], CHIBITOGEANIM_WLK.c_str());
    strcpy(system->m_AnimNames[2][4], CHIBITOGEANIM_RUN.c_str());
    strcpy(system->m_AnimNames[2][5], CHIBITOGEANIM_RUN.c_str());
    strcpy(system->m_AnimNames[2][6], CHIBITOGEANIM_DMG.c_str());
    strcpy(system->m_AnimNames[2][7], CHIBITOGEANIM_DWN.c_str());
    strcpy(system->m_AnimNames[2][8], CHIBITOGEANIM_ROL.c_str());
    strcpy(system->m_AnimNames[2][9], CHIBITOGEANIM_END.c_str());
    strcpy(system->m_AnimNames[2][10], CHIBITOGEANIM_HAG.c_str());
    strcpy(system->m_AnimNames[2][11], CHIBITOGEANIM_JPU.c_str());
    strcpy(system->m_AnimNames[2][12], CHIBITOGEANIM_JPD.c_str());
    strcpy(system->m_AnimNames[2][13], CHIBITOGEANIM_WON.c_str());
    strcpy(system->m_AnimNames[2][14], CHIBITOGEANIM_BUB.c_str());

    strcpy(system->m_AnimNames[3][0], RIVALANIM_NOM.c_str());
    strcpy(system->m_AnimNames[3][1], RIVALANIM_NOM2.c_str());
    strcpy(system->m_AnimNames[3][2], RIVALANIM_WLK.c_str());
    strcpy(system->m_AnimNames[3][3], RIVALANIM_WLK2.c_str());
    strcpy(system->m_AnimNames[3][4], RIVALANIM_RUN.c_str());
    strcpy(system->m_AnimNames[3][5], RIVALANIM_RUN2.c_str());
    strcpy(system->m_AnimNames[3][6], RIVALANIM_DMG.c_str());
    strcpy(system->m_AnimNames[3][7], RIVALANIM_DWN.c_str());
    strcpy(system->m_AnimNames[3][8], RIVALANIM_ROL.c_str());
    strcpy(system->m_AnimNames[3][9], RIVALANIM_END.c_str());
    strcpy(system->m_AnimNames[3][10], RIVALANIM_HAG.c_str());
    strcpy(system->m_AnimNames[3][11], RIVALANIM_JPU.c_str());
    strcpy(system->m_AnimNames[3][12], RIVALANIM_JPD.c_str());
    strcpy(system->m_AnimNames[3][13], RIVALANIM_WON.c_str());
    strcpy(system->m_AnimNames[3][14], RIVALANIM_BUB.c_str());
}

/**
 * Clears what the last mode left over a character as a new mode starts: kills its effect, hides its
 * character and stops the balloon's sound (the GameCube game's puniDeleteEffect, which SetMode calls
 * after the reset).
 */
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

/** The number of the map's links before the debug and save ones. */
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

// The label of the sound by the number of Punies it is played for (1, 2-5, 6-10, 11-50, more).
#define PUNI_COUNT_LABEL(count, prefix, suffix) ({ const char* l_; if ((count) == 1) l_ = prefix "1" suffix; else if ((count) < 3) l_ = prefix "2" suffix; else if ((count) < 6) l_ = prefix "3" suffix; else if ((count) < 11) l_ = prefix "4" suffix; else if ((count) < 51) l_ = prefix "5" suffix; else l_ = prefix "6" suffix; l_; })

// Plays `label` at `pos` on `handle`, replacing the sound it plays unless that is `label` already; with
// `onlyIdle` a playing sound is never replaced.
// FAKE: macros instead of inline helpers: the game has the code written out at each use.
#define PLAY_PUNI_SE(handle, label, pos, onlyIdle)                                                                                             \
    do {                                                                                                                                       \
        const char* seLabel = (label);                                                                                                         \
        if (!(handle).isValid()) {                                                                                                             \
            (handle) = snd::se::PlayPos("", seLabel, (pos).get_x(), (pos).get_y(), (pos).get_z(), snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0); \
        } else if (!(onlyIdle) && strcmp((handle).Get<snd::VoiceBase>()->m_SubLabel, seLabel) != 0) {                                          \
            snd::se::Stop((handle), snd::Fade(0.0f));                                                                                          \
            (handle) = snd::se::PlayPos("", seLabel, (pos).get_x(), (pos).get_y(), (pos).get_z(), snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0); \
        }                                                                                                                                      \
    } while (0)

// Stops the sound of `handle`, leaving it empty.
#define STOP_PUNI_SE(handle)                          \
    do {                                              \
        if ((handle).isValid()) {                     \
            snd::se::Stop((handle), snd::Fade(0.0f)); \
            (handle) = snd::Handle();                 \
        }                                             \
    } while (0)

/**
 * The sounds of the Punies as a crowd, on the handles of the first character: the pipe sounds
 * as Punies go into or out of a pipe, the surprise jump, and the follow loop of the walking and
 * running Punies, each at the middle of the Punies it is played for and chosen by their number.
 */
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
