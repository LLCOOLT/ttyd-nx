// The bubble modes of the punis of the Great Tree: the bubble a puni rides bursts, the puni falls,
// floats and drifts in it, and the bubble NPCs. The file name is not known.

#include <algorithm>
#include <cmath>
#include <random>

#include "eft/manager.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_VectorZeroW.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/sentai/puni/manager.h"

namespace mri {

// The NPCs that ride bubbles in place of the special characters.
static const char* const BUBBLE_NPC_GUIDE = "ガイド";
static const char* const BUBBLE_NPC_GUIDE_SIS = "ガイド妹";
static const char* const BUBBLE_NPC_RIVAL = "ライバル";

// A random number from -1 to 1 (the system's 15-bit random number).
static f32 BubbleRandom() {
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    s32 value = dist(math::g_RandomEngine);
    return static_cast<f32>(value) / 32767.0f + static_cast<f32>(value) / 32767.0f + 0.0f - 1.0f;
}

// The bubble bursts: the puni shows its won pose for 20 frames, then holds on (PUNI_MODE_FUNBARI).
// 0x71008644f0
void puniModeBubbleBreak(Puni* puni) {
    f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
    switch (puni->m_SubMode) {
    case 0:
        snd::se::PlayPos("", "SE_EVT_mri_Bubble_Break", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                         puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        eft::g_Manager->entry("Eff_mri_FLD_Balloon_Break", puni->m_Pos, nn::util::Vector3f::ConstantZero, 1.0f,
                              false);
        StartPuniMode(puni);
        puni->m_JumpFrame = 0;
        puni->m_Anim = POSE_WON_NUM;
        puni->m_Flags |= PUNI_FLAG_PoseCount;
        puni->m_SubMode = 1;
        puni->m_ModeWait = 20.0f;
        break;
    case 1:
        break;
    default:
        return;
    }
    puni->m_ModeWait -= step;
    if (puni->m_ModeWait <= 0.0f) {
        puni->m_Model->m_Flags &= ~PUNI_MODEL_FLAG_HIDE;
        puni->m_SubMode = 0;
        puni->m_Mode = PUNI_MODE_FUNBARI;
        puni->m_Anim = 2;  // FIXME: the pose 2 has no POSE_*_NUM name here
        puni->m_Flags &= ~PUNI_FLAG_PoseCount;
    }
}

// The bubble carries the puni down to the first active favourite target, rocking it as it sinks,
// then lets it fall (PUNI_MODE_FALL).
// 0x7100864670
void puniModeBubbleFall(Puni* puni) {
    // The step is read before the switch: its low rank keeps main's step * k + angle order (the
    // load is sunk into the rocking case later, at the machine level).
    f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
    switch (puni->m_SubMode) {
    case 1:
    case 2: {
        // FIXME: m_JumpBaseY holds the rock's angle (degrees), m_JumpA its rise and m_JumpB the
        // side the target lies on (1 or -1); the jump names do not fit this mode.
        f32 angle = puni->m_JumpBaseY;
        // Main builds pi in a register (a literal, not the SDK's FloatPi).
        f32 s = nn::util::SinEst(angle * 3.14159265f / 180.0f);
        f32 speed = puni->m_JumpB * 0.080000006f;
        // Main's select takes 0.5 when angle <= 180 (fcsel hi), so NaN gives 0.45.
        f32 scale = !(angle <= 180.0f) ? 0.45f : 0.5f;
        puni->m_JumpA = scale * s;
        f32 next = std::min(step * 5.2941175f + angle, 360.0f);
        puni->m_Velocity = math::Vec3(speed, 0.0f, puni->m_FallSpeedZ);
        puni->m_JumpBaseY = next;
        wld::fld::g_Manager->m_PuniManager->move(puni, 0);
        // m_Sway, m_RollSpeed and the word after them are one vector (as in puniSound); main sets
        // its y lane, so the reset stores the whole vector.
        math::Vec3& offset = *reinterpret_cast<math::Vec3*>(&puni->m_Sway);
        f32 wait = puni->m_ModeWait;
        offset.set_y(step * puni->m_JumpA + offset.get_y());
        puni->m_ModeWait = wait - step;
        if (wait - step <= 0.0f) {
            puni->m_SubMode = 5;
            offset.set_y(0.0f);
        }
        break;
    }
    case 0: {
        PuniTarget* target = nullptr;
        for (s32 i = 0; i < PUNI_TAR_NUM; i++) {
            PuniTarget& candidate = g_PuniSystem->m_Targets[i];
            if ((~candidate.m_Flags & (PUNI_TARFLAG_Active | PUNI_TARFLAG_Favarite)) == 0) {
                target = &candidate;
                break;
            }
        }
        if (target != nullptr) {
            bool left = puni->m_Pos.get_x() > target->m_Pos.get_x();
            f32 side = left ? -1.0f : 1.0f;
            f32 dir = left ? 270.0f : 90.0f;
            puni->m_JumpB = side;
            puni->m_Dir = dir;
            // The target's z is read here, before the constant stores: main loads it ahead of them.
            f32 speedZ = (target->m_Pos.get_z() - puni->m_Pos.get_z()) / 68.0f;
            puni->m_RollSpeed = 0.0f;
            puni->m_ModeWait = 68.0f;
            puni->m_Velocity.set_x(0.080000006f);
            puni->m_JumpBaseY = 1.0f;
            puni->m_FallSpeedZ = speedZ;
            puni->m_Model->m_Flags |= PUNI_MODEL_FLAG_HIDE;
            puni->m_SubMode = 1;
            return;
        } else {
            puni->m_SubMode = 5;
        }
        break;
    }
    }
    // The fall starts once the bubble is down (or no target was found).
    if (puni->m_SubMode != 5) {
        return;
    }
    // The velocity is cleared before the mode is set: this order lets the flag byte be loaded
    // ahead of both stores, as in main.
    puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
    puni->m_Mode = PUNI_MODE_FALL;
    if (!(puni->m_Flags & PUNI_FLAG_ChibiToge)) {
        puni->m_FallSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_FallDown", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                                          puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    puni->m_Anim = 0;
    puni->m_Model->m_Flags &= ~PUNI_MODEL_FLAG_HIDE;
    puni->m_SubMode = 0;
}

// The puni floats hidden for 60 frames, then is pushed back against the way it moved and hops out
// of the bubble over 30 milliseconds of field time; then it strays (PUNI_MODE_HAGURE).
// 0x7100864ac0
void puniModeBubbleFloat(Puni* puni) {
    f32 wait;
    switch (puni->m_SubMode) {
    case 0:
        puni->m_ModeWait = 60.0f;
        wait = 60.0f;
        puni->m_Flags |= PUNI_FLAG_NoDisp;
        puni->m_SubMode = 1;
        break;
    case 1:
        wait = puni->m_ModeWait;
        break;
    case 2: {
        math::Vec3 back = puni->m_LastVelocity;
        back.Normalize();
        math::Vec3 pos = puni->m_Pos;
        s64 startTime = pouch::g_PouchData->fieldTime;
        puni->m_JumpBaseY = -8.0f;  // FIXME: the hop's t*t factor
        f32 jumpA = (puni->m_SafePos.get_y() - pos.get_y()) + 8.0f;  // FIXME: the hop's t factor
        puni->m_SubMode = 3;
        puni->m_StartTime = startTime;
        puni->m_MoveStart = pos;
        math::Vec3 dest = pos + back * -2.0f;
        puni->m_SafePos.set_x(dest.get_x());
        puni->m_SafePos.set_z(dest.get_z());
        puni->m_JumpA = jumpA;
    }
        // fall through
    case 3: {
        s32 time = static_cast<s32>(
            nn::os::ConvertToTimeSpan(nn::os::Tick(pouch::g_PouchData->fieldTime - puni->m_StartTime))
                .GetMilliSeconds());
        if (time < 30) {
            f32 t = static_cast<f32>(time) / 30.0f;
            puni->m_Pos.set_x(IntplValue(puni->m_MoveStart.get_x(), puni->m_SafePos.get_x(), 0, time, 30, false));
            f32 z = IntplValue(puni->m_MoveStart.get_z(), puni->m_SafePos.get_z(), 0, time, 30, false);
            math::Vec3 pos = puni->m_Pos;
            f32 y = t * (t * puni->m_JumpBaseY + puni->m_JumpA) + puni->m_MoveStart.get_y();
            pos.set_y(y);
            pos.set_z(z);
            puni->m_Pos = pos;
            // Main stores the previous position as its own lane-2/lane-3 inserts after m_Pos's
            // store; a plain copy is folded into one stp.
            puni->m_PrevPos._v = nn::util::neon::VectorZeroW(puni->m_Pos._v);
            puni->m_PrevPos.set_z(z);
            return;
        }
        puni->m_SubMode = 4;
        puni->m_Pos = puni->m_SafePos;
        puni->m_PrevPos = puni->m_SafePos;
        return;
    }
    case 4:
        puni->m_Anim = POSE_NOM_NUM;
        puni->m_SubMode = 0;
        puni->m_Mode = PUNI_MODE_HAGURE;
        // fall through
    default:
        return;
    }
    f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
    puni->m_ModeWait = wait - step;
    if (wait - step <= 0.0f) {
        puni->m_Flags &= ~PUNI_FLAG_NoDisp;
        puni->m_SubMode = 2;
    }
}

// True when the floor under `pos` is a trap floor (attribute bit 31, not bit 3 nor a 'c' face).
static bool OnTrapFloor(const math::Vec3& pos) {
    math::Vec3 start = pos + math::Vec3(0.0f, 0.1f, 0.0f);
    CollisionSegment segment;
    segment.m_Start = start;
    segment.m_End = math::Vec3(nn::util::neon::VectorZeroW((start + math::Vec3(0.0f, -0.3f, 0.0f))._v));
    CollisionResult result;
    if (!g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
        return false;
    }
    if (result.m_Hit.m_Attribute & 8) {
        return false;
    }
    if (static_cast<char>(result.m_Hit.m_Word28) == 'c') {
        return false;
    }
    return (result.m_Hit.m_Attribute & 0x80000000) != 0;
}

// The puni drifts to where the punis get stuck (PuniSystem::m_HamariPos), give or take 0.1, when
// the map tests its floor and the floor is there; then it strays (PUNI_MODE_HAGURE).
// 0x7100864d20
void puniModeBubbleDrift(Puni* puni) {
    switch (puni->m_SubMode) {
    case 0:
        // FAKE: weak branch weight (docs/FAKES.md): main falls into the trap-floor body.
        if (g_PuniFallCheckA && __builtin_expect_with_probability(OnTrapFloor(puni->m_Pos), 1, 0.6)) {
            puni->m_Pos = g_PuniSystem->m_HamariPos;
            f32 dx = BubbleRandom() * 0.1f;
            puni->m_Pos.set_x(puni->m_Pos.get_x() + dx);
            f32 dz = BubbleRandom() * 0.1f;
            puni->m_Pos.set_z(puni->m_Pos.get_z() + dz);
            puni->m_PrevPos = puni->m_Pos;
        }
        puni->m_SubMode = 1;
        break;
    case 1:
        puni->m_Mode = PUNI_MODE_HAGURE;
        puni->m_SubMode = 0;
        break;
    }
}

// The puni sways in its bubble: it turns from side to side a random number of times, rests, and
// starts again. A near enemy sets the punis running (PUNI_MODEALL_AWAY), a target gathers it, the
// wind takes it, a line takes it back, and with no floor under it it falls.
// 0x7100864f20
void puniModeBubble(Puni* puni) {
    f32 wait;
    switch (puni->m_SubMode) {
    case 0:
        puni->m_Anim = POSE_HAG_NUM;
        puni->m_Flags |= PUNI_FLAG_Option;
        puni->m_SubMode = 1;
        // fall through
    case 1: {
        // FIXME: m_RouteIndex holds the frames between turns and m_RouteEnd the number of turns.
        // math::Randi (random.cpp) is inlined only at the link, so the frame keeps no distribution
        // objects and the common end stays a tail call, as in main.
        puni->m_RouteIndex = math::Randi(0x7fff) % 21 + 30;
        puni->m_RouteEnd = math::Randi(0x7fff) % 6 + 5;
        puni->m_ModeWait = static_cast<f32>(puni->m_RouteIndex);
        puni->m_JumpB = static_cast<f32>(puni->m_RouteEnd);
        puni->m_SubMode = 5;  // after the conversions: main stores it after the route end
        wait = puni->m_ModeWait;
        break;
    }
    case 5:
        wait = puni->m_ModeWait;
        break;
    case 8:
    case 9: {
        if (puni->m_SubMode == 8) {
            puni->m_ModeWait = 30.0f;
            puni->m_SubMode = 9;
        }
        f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
        puni->m_ModeWait -= step;
        if (puni->m_ModeWait <= 0.0f) {
            puni->m_SubMode = 10;
        }
        goto check;
    }
    case 10:
    case 11: {
        if (puni->m_SubMode == 10) {
            puni->m_ModeWait = static_cast<f32>(math::Randi(0x7fff) % 41 + 100);
            puni->m_SubMode = 11;
        }
        f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
        puni->m_ModeWait -= step;
        if (puni->m_ModeWait <= 0.0f) {
            puni->m_SubMode = 1;
        }
        goto check;
    }
    default:
        goto check;
    }
    {
        f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
        puni->m_ModeWait = wait - step;
        if (wait - step <= 0.0f) {
            f32 turns = puni->m_JumpB;
            // The direction first: main converts the turns before it subtracts the step.
            puni->m_Dir = (static_cast<s32>(turns) & 1) ? 90.0f : 270.0f;
            puni->m_JumpB = turns - step;
            if (puni->m_JumpB <= 0.0f) {
                puni->m_SubMode = 8;
            } else {
                puni->m_ModeWait = static_cast<f32>(puni->m_RouteIndex);
            }
        }
    }
check:
    if (puni->m_AwayTarget != -1 && puni->m_AwayTargetDistance < 100.0f) {
        g_PuniSystem->m_Attack = PUNI_MODEALL_AWAY;
    } else if (puni->m_MassTarget != -1) {
        ResetPuni(puni);
        puni->m_Mode = PUNI_MODE_MASS;
    } else if (puni->m_Wind > 10.0f) {
        ResetPuni(puni);
        puni->m_Floor = g_PuniSystem->m_KururinFloor;
        puni->m_Mode = PUNI_MODE_WIND;
        if (!(puni->m_Flags & PUNI_FLAG_ChibiToge)) {
            puni->m_WindSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_Voice1", puni->m_Pos.get_x(),
                                              puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
        puni->m_SubMode = 0;
        StartPuniMode(puni);
        return;
    } else if (puniCheckJoin(puni)) {
        puni->m_Mode = PUNI_MODE_PARENT;
        puniFukki(puni);
        StartPuniMode(puni);
        return;
    } else {
        if (!g_PuniFallCheckA && !g_PuniFallCheckB) {
            return;
        }
        // Each puni tests its floor once every 102 frames.
        if (static_cast<u32>(puni->m_Random) != g_PuniFrame % 102) {
            return;
        }
        // The manager is read before the vectors are built (main loads it ahead of the stores),
        // `hit` is zeroed whole (one stp) and `down` is named, so the sound's result keeps a slot
        // of its own as in main's frame.
        wld::fld::sentai::puni::Manager* manager = wld::fld::g_Manager->m_PuniManager;
        math::Vec3 hit;
        math::Vec3 start = puni->m_Pos + math::Vec3(0.0f, 0.1f, 0.0f);
        math::Vec3 down(0.0f, -1.0f, 0.0f);
        if (manager->checkFloor(start, down, &hit, 1.0f) != 0) {
            return;
        }
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        puni->m_Mode = PUNI_MODE_FALL;
        puni->m_SubMode = 0;
        puni->m_Rolling = false;
        puni->m_Roll = 0.0f;
        puni->m_RollScale = 0.0f;
        puni->m_RollSpeed = 0.0f;
        puni->m_FallSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_FallDown", puni->m_Pos.get_x(),
                                          puni->m_Pos.get_y(), puni->m_Pos.get_z(),
                                          snd::Fade(0.0f), 0.0f, 1.0f);
        puni->m_Anim = POSE_NOM_NUM;
        // Main clears the roll again after the sound (0x7100865dec).
        puni->m_Roll = 0.0f;
        puni->m_RollScale = 0.0f;
        puni->m_RollSpeed = 0.0f;
        return;
    }
    puni->m_SubMode = 0;
    StartPuniMode(puni);
}

// Hides the bubble NPCs of the special characters among the flags and stops drawing them as punis.
// 0x7100865930
void puniBubbleNpcEnd(Puni* puni) {
    if (puni->m_Flags & PUNI_FLAG_Guide) {
        wld::fld::npc::Npc* npc = wld::fld::npc::GetHandle(BUBBLE_NPC_GUIDE, wld::fld::npc::NpcHandle()).operator->();
        puni->m_Flags = (puni->m_Flags & ~(PUNI_FLAG_NoDisp | PUNI_FLAG_Option)) | PUNI_FLAG_Option;
        npc->hide();
    }
    if (puni->m_Flags & PUNI_FLAG_GuideSis) {
        wld::fld::npc::Npc* npc = wld::fld::npc::GetHandle(BUBBLE_NPC_GUIDE_SIS, wld::fld::npc::NpcHandle()).operator->();
        puni->m_Flags = (puni->m_Flags & ~(PUNI_FLAG_NoDisp | PUNI_FLAG_Option)) | PUNI_FLAG_Option;
        npc->hide();
    }
    if (puni->m_Flags & PUNI_FLAG_Rival) {
        wld::fld::npc::Npc* npc = wld::fld::npc::GetHandle(BUBBLE_NPC_RIVAL, wld::fld::npc::NpcHandle()).operator->();
        puni->m_Flags = (puni->m_Flags & ~(PUNI_FLAG_NoDisp | PUNI_FLAG_Option)) | PUNI_FLAG_Option;
        npc->hide();
    }
}

// Shows a bubble NPC in place of a special character, at its place and direction.
// Where the story stands against the event called `name` (pouch::GswEvent::CompareNo).
static inline s32 CompareEvent(const char* name) {
    // FAKE: CompareNo works on the global pouch and never reads its object; main passes no
    // object at all (x0 is left as it is), which an object that is never set gives.
    const pouch::GswEvent* event;
    return event->CompareNo(as::string(name).c_str());
}

// A special character in a bubble: before the event STG2_21_04 it is drawn as its NPC. A target
// gathers it (PUNI_MODE_MASS) and the wind takes it (PUNI_MODE_WIND), each ending the NPC.
// 0x7100865410
void puniModeBubbleNpc(Puni* puni) {
    // The NPC lookups are written out: main gives each one's handles stack slots of their own,
    // which an inlined helper's would share.
    if (puni->m_SubMode == 0) {
        if (CompareEvent("STG2_21_04") == -1) {
            if (puni->m_Flags & PUNI_FLAG_Guide) {
                {
                    wld::fld::npc::Npc* npc = wld::fld::npc::GetHandle(BUBBLE_NPC_GUIDE, wld::fld::npc::NpcHandle()).operator->();
                    puni->m_Flags |= PUNI_FLAG_NoDisp;
                    npc->show();
                    npc->m_Position = puni->m_Pos;
                    npc->m_Dir = puni->m_Dir;
                    puni->m_Flags |= PUNI_FLAG_Option;
                }
            }
            if (puni->m_Flags & PUNI_FLAG_GuideSis) {
                {
                    wld::fld::npc::Npc* npc = wld::fld::npc::GetHandle(BUBBLE_NPC_GUIDE_SIS, wld::fld::npc::NpcHandle()).operator->();
                    puni->m_Flags |= PUNI_FLAG_NoDisp;
                    npc->show();
                    npc->m_Position = puni->m_Pos;
                    npc->m_Dir = puni->m_Dir;
                    puni->m_Flags |= PUNI_FLAG_Option;
                }
            }
            if (puni->m_Flags & PUNI_FLAG_Rival) {
                {
                    wld::fld::npc::Npc* npc = wld::fld::npc::GetHandle(BUBBLE_NPC_RIVAL, wld::fld::npc::NpcHandle()).operator->();
                    puni->m_Flags |= PUNI_FLAG_NoDisp;
                    npc->show();
                    npc->m_Position = puni->m_Pos;
                    npc->m_Dir = puni->m_Dir;
                    puni->m_Flags |= PUNI_FLAG_Option;
                }
            }
        }
        puni->m_PrevMode = puni->m_Mode;
        puni->m_SubMode = 1;
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    s32 mode;
    if (puni->m_Wind > 10.0f) {
        puniBubbleNpcEnd(puni);
        ResetPuni(puni);
        puni->m_Floor = g_PuniSystem->m_KururinFloor;
        puni->m_PrevMode = puni->m_Mode;
        puni->m_WindSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_Voice1", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                                          puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        mode = PUNI_MODE_WIND;
    } else {
        if (puni->m_MassTarget == -1) {
            return;
        }
        if (puni->m_Flags & PUNI_FLAG_Guide) {
            wld::fld::npc::GetHandle(BUBBLE_NPC_GUIDE, wld::fld::npc::NpcHandle())->hide();
        }
        if (puni->m_Flags & PUNI_FLAG_GuideSis) {
            wld::fld::npc::GetHandle(BUBBLE_NPC_GUIDE_SIS, wld::fld::npc::NpcHandle())->hide();
        }
        if (puni->m_Flags & PUNI_FLAG_Rival) {
            wld::fld::npc::GetHandle(BUBBLE_NPC_RIVAL, wld::fld::npc::NpcHandle())->hide();
        }
        puni->m_Flags |= PUNI_FLAG_Option;
        puniBubbleNpcEnd(puni);
        ResetPuni(puni);
        puni->m_PrevMode = puni->m_Mode;
        mode = PUNI_MODE_MASS;
    }
    puni->m_Mode = mode;
    puni->m_SubMode = 0;
    puni->m_Rolling = false;
    puni->m_Roll = 0.0f;
    puni->m_RollScale = 0.0f;
    puni->m_RollSpeed = 0.0f;
}

}  // namespace mri
