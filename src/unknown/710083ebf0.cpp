// The core of the Great Tree's puni system (unit unknown/710083ebf0; the file name is not known):
// the lines the punis walk in, the per-map floor checks for mri_01 ... mri_17, the memory of the
// system and the callbacks wld::fld::sentai::puni drives each character with. The unit includes
// wld/fld/map/mri.h, so its static initialiser (0x7100843560) builds the header's name table.
// Names are invented (docs/NAME_PROVENANCE.md).

#include <algorithm>
#include <cstring>
#include <math.h>

#include "eft/manager.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "shop/shop.h"
#include "sys/time/manager.h"
#include "ui/hud/items.h"
#include "ui/manager.h"
#include "wld/base/model.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/sentai/puni/manager.h"

namespace mri {

PuniSystem* g_PuniSystem = nullptr;

// Switches of the current map's puni layout (0x71025e1f70, 0x71025e1f74, 0x71025e1fa8,
// 0x71025e1fa0, 0x71025e1fa4); not traced to their setters. Hidden: main reaches them directly.
// The punis join the line whenever Mario is near (under 30 instead of 15).
extern __attribute__((visibility("hidden"))) bool g_PuniJoinFar;
// The stair of mri_?? at (-14.5, -20, -6.4): a puni on it joins only Mario on it.
extern __attribute__((visibility("hidden"))) bool g_PuniStairCheck;
// The platform at (20, 0, 13): a puni joins only Mario on the same side of it.
extern __attribute__((visibility("hidden"))) bool g_PuniPlatformCheck;
// The dizzy stars over the jabbies are drawn (either switch).
extern __attribute__((visibility("hidden"))) bool g_PuniStarDisp1;
extern __attribute__((visibility("hidden"))) bool g_PuniStarDisp2;
// Puni turn switches (0x71025e1f4c - 0x71025e1f5c).
extern bool g_PuniTurnEnabledA;  // 0x71025e1f4c
extern bool g_PuniTurnEnabledB;  // 0x71025e1f50
extern bool g_PuniTurnMario;     // 0x71025e1f54
extern bool g_PuniTurnWin;       // 0x71025e1f58
extern bool g_PuniTurnIdle;      // 0x71025e1f5c

// The distance from (`x`, `z`) to (`cx`, `cz`), 0 for NaN.
static inline f32 DistanceXZ(f32 x, f32 z, f32 cx, f32 cz) {
    f32 dx = x - cx;
    f32 dz = z - cz;
    f32 distance = sqrtf(dz * dz + dx * dx + 0.0f);
    return isnan(distance) ? 0.0f : distance;
}

// Lets the characters following `puni` (its follower and the one beside it, and theirs) stray
// (0x710083ebf0).
// 0x710083ebf0
void puniHagureFollows(Puni* puni) {
    if (Puni* follower = puni->m_Follower) {
        follower->m_Mode = PUNI_MODE_HAGURE;
        puni->m_SubMode = 0;
        puniHagureFollows(follower);
        ResetPuni(follower);
    }
    if (Puni* target = puni->m_Target) {
        target->m_Mode = PUNI_MODE_HAGURE;
        puni->m_SubMode = 0;
        puniHagureFollows(target);
        ResetPuni(target);
    }
}

// Moves every character behind `puni` in its line one place forward (0x7100843240).
// 0x7100843240
void puniShiftOrderAfter(Puni* puni) {
    if (puni->m_Follower != nullptr) {
        puni->m_Follower->m_Order--;
        puniShiftOrderAfter(puni->m_Follower);
    }
    if (puni->m_Target != nullptr) {
        puni->m_Target->m_Order--;
        puniShiftOrderAfter(puni->m_Target);
    }
}

// 0x710083ec60
// FAKE: optnone (docs/FAKES.md): no attributes are inferred from this draft's body.
__attribute__((noinline, optnone)) void ResetPuni(Puni* puni) {
    Puni* leader = puni->m_Leader;
    Puni* follower = puni->m_Follower;
    Puni* target = puni->m_Target;
    puni->m_Side = -1;
    puni->m_Order = 0;
    puni->m_SavedFollower = follower;
    puni->m_SavedTarget = target;
    puni->m_Flags &= ~PUNI_FLAG_Parent;
    puni->m_Leader = nullptr;
    puni->m_Follower = nullptr;
    puni->m_Target = nullptr;
    puni->m_SavedLeader = leader;
    // Its follower (else the one beside it) takes its place in the line.
    if (follower != nullptr) {
        follower->m_Order--;
        puniShiftOrderAfter(follower);
        follower->m_Leader = leader;
        if (leader != nullptr) {
            if (leader->m_Follower == puni) {
                leader->m_Follower = follower;
            } else if (leader->m_Target == puni) {
                leader->m_Target = follower;
            }
        }
        follower->m_Target = target;
        if (target != nullptr) {
            target->m_Leader = follower;
        }
    } else if (target != nullptr) {
        target->m_Order--;
        puniShiftOrderAfter(target);
        target->m_Leader = leader;
        if (leader != nullptr) {
            if (leader->m_Follower == puni) {
                leader->m_Follower = target;
                target->m_Follower = nullptr;
                return;
            }
            if (leader->m_Target == puni) {
                leader->m_Target = target;
            }
        }
        target->m_Follower = nullptr;
    } else if (leader != nullptr) {
        if (leader->m_Follower == puni) {
            leader->m_Follower = nullptr;
        } else if (leader->m_Target == puni) {
            leader->m_Target = nullptr;
        }
    }
}

// Whether `puni` is near enough to Mario to join his line: under 15 (30 with g_PuniJoinFar), and
// on the same side of the platform and the stair the map has (0x710083ed80).
// 0x710083ed80
bool puniCheckJoin(Puni* puni) {
    if (g_PuniJoinFar && puni->m_MarioDistance < 30.0f) {
        return true;
    }
    wld::fld::player::Player* mario;
    if (g_PuniPlatformCheck &&
        (mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) != nullptr) {
        const math::Vec3& pos = mario->m_Position;
        bool marioOn = DistanceXZ(pos.get_x(), pos.get_z(), 20.0f, 13.0f) < 6.0f && fabsf(pos.get_y()) < 1.0f;
        f32 distance = DistanceXZ(puni->m_Pos.get_x(), puni->m_Pos.get_z(), 20.0f, 13.0f);
        if (marioOn) {
            if (distance >= 6.0f || fabsf(puni->m_Pos.get_y()) >= 1.0f) {
                return false;
            }
        } else if (distance < 6.0f && fabsf(puni->m_Pos.get_y()) < 1.0f) {
            return false;
        }
    }
    if (g_PuniStairCheck &&
        (mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) != nullptr) {
        bool puniOn = DistanceXZ(puni->m_Pos.get_x(), puni->m_Pos.get_z(), -14.5f, -6.4f) < 11.0f &&
                      fabsf(-20.0f - puni->m_Pos.get_y()) < 4.0f;
        if (puniOn) {
            const math::Vec3& pos = mario->m_Position;
            if (DistanceXZ(pos.get_x(), pos.get_z(), -14.5f, -6.4f) >= 11.0f) {
                return false;
            }
            if (pos.get_y() > -16.0f || pos.get_y() <= -22.95f) {
                return false;
            }
        }
    }
    return puni->m_MarioDistance < 15.0f;
}

// Puts `puni` back where the punis get stuck (PuniSystem::m_HamariPos), a little apart
// (0x710083f040).
// 0x710083f040
void puniReturnHamari(Puni* puni) {
    puni->m_Pos = g_PuniSystem->m_HamariPos;
    f32 dx = (RandRange(0.0f, 2.0f) - 1.0f) * 0.1f;
    puni->m_Pos.set_x(puni->m_Pos.get_x() + dx);
    f32 dz = (RandRange(0.0f, 2.0f) - 1.0f) * 0.1f;
    puni->m_Pos.set_z(puni->m_Pos.get_z() + dz);
    puni->m_PrevPos = puni->m_Pos;
}

// 0x710083f150
void MovePuniDefault(Puni* puni) { wld::fld::g_Manager->m_PuniManager->turn(puni); }

// Runs the mode of `puni` (0x710083f170): the normal, the parent, the search ... modes by
// m_Mode.
// 0x710083f170
void puniModeMain(Puni* puni) {
    switch (puni->m_Mode) {
    case PUNI_MODE_NORMAL:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModeNormal(puni);
        break;
    case PUNI_MODE_PARENT:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        if (puni->m_Leader == nullptr) {
            wld::fld::g_Manager->m_PuniManager->m_Leaders.push_back(puni);
        } else {
            puni->m_SubMode = 0;
            puni->m_Mode = PUNI_MODE_PARENT_MAIN;
            puni->m_Flags |= PUNI_FLAG_Parent | PUNI_FLAG_Option;
            puni->m_Rolling = false;
            puni->m_Roll = 0.0f;
            puni->m_RollScale = 0.0f;
            puni->m_RollSpeed = 0.0f;
            puni->m_StrayTime = 0.0f;
            puni->m_Anim = POSE_WLK_NUM;
            math::Vec3 diff = puni->m_Leader->m_Pos - puni->m_Pos;
            f32 dist = (math::Vec3::Zero() - diff).Length();
            if (isnan(dist)) {
                dist = 0.0f;
            }
            puni->m_LeaderDistance = dist;
            puni->m_PrevLeaderDistance = dist;
        }
        break;
    case PUNI_MODE_PARENT_MAIN:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModeParent(puni);
        break;
    case PUNI_MODE_SEARCH:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModeSearch(puni);
        break;
    case PUNI_MODE_MASS:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModeMass(puni);
        break;
    case PUNI_MODE_AWAY_JUMP:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModeAwayjump(puni);
        break;
    case PUNI_MODE_AWAY:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModeAway(puni);
        break;
    case PUNI_MODE_ATTACK:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModeAttack(puni);
        break;
    case PUNI_MODE_ESCAPE:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModeEscape(puni);
        break;
    case PUNI_MODE_DAMAGE:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModeDamage(puni);
        break;
    case PUNI_MODE_DAMAGE_POSE:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModeDamagePose(puni);
        break;
    case PUNI_MODE_PIYORI:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModePiyori(puni);
        break;
    case PUNI_MODE_RECOVER:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModeRecover(puni);
        break;
    case PUNI_MODE_DEAD:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModeDead(puni);
        break;
    case PUNI_MODE_WIND:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModeWind(puni);
        break;
    case PUNI_MODE_STOP:
        break;
    case PUNI_MODE_PREHAGURE:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModeBubbleDrift(puni);
        break;
    case PUNI_MODE_HAGURE:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModeBubble(puni);
        break;
    case PUNI_MODE_FALL:
    case PUNI_MODE_AWAY_FALL:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModeFall(puni);
        break;
    case PUNI_MODE_PREUPDRAFT:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModePreupdraft(puni);
        break;
    case PUNI_MODE_UPDRAFT:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModeUpdraft(puni);
        break;
    case PUNI_MODE_WONDER:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModeBubbleBreak(puni);
        break;
    case PUNI_MODE_FUNBARI:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModeBubbleFall(puni);
        break;
    case PUNI_MODE_WATER:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModeBubbleFloat(puni);
        break;
    case PUNI_MODE_TRAP:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModeBubbleNpc(puni);
        break;
    case PUNI_MODE_ENTER:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModeEnter(puni);
        break;
    case PUNI_MODE_EXIT:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puniModeExit(puni);
        break;
    case PUNI_MODE_POINT:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        if (puni->m_SubMode == 0) {
            math::Vec3 diff = g_PuniSystem->m_WinStart - puni->m_Pos;
            if (diff.LengthSquared() > g_PuniSystem->m_WinStartSpeed) {
                diff.Normalize();
                diff.set_y(0.0f);
                puni->m_Velocity += diff * 0.15f;
            } else {
                puni->m_Flags &= ~(PUNI_FLAG_Atari | PUNI_FLAG_Option);
                puni->m_Velocity = math::Vec3::Zero();
                puni->m_SubMode = 1;
            }
        } else if (puni->m_SubMode == 1) {
            math::Vec3 diff = g_PuniSystem->m_WinEnd - puni->m_Pos;
            if (diff.LengthSquared() > g_PuniSystem->m_WinEndSpeed) {
                diff.Normalize();
                diff.set_y(0.0f);
                puni->m_Velocity += diff * 0.2f;
            } else {
                puni->m_SubMode = 0;
                puni->m_Velocity = math::Vec3::Zero();
                puni->m_Mode = PUNI_MODE_FREE;
                puni->m_Flags = (puni->m_Flags & ~PUNI_FLAG_Option) | PUNI_FLAG_Atari;
                math::Vec3 hidePos(0.0f, -1000.0f, 0.0f);
                puni->m_Pos = hidePos;
                puni->m_PrevPos = hidePos;
            }
        }
        break;
    case PUNI_MODE_DOKAN:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puni->m_SubMode = 0;
        puni->m_Flags |= PUNI_FLAG_NoDisp;
        puni->m_Model->m_Flags |= PUNI_MODEL_FLAG_HIDE;
        puni->m_Velocity = math::Vec3::Zero();
        break;
    case PUNI_MODE_HOP:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModeHop(puni);
        break;
    case PUNI_MODE_JUMP:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModeJump(puni);
        break;
    case PUNI_MODE_HIGH_JUMP:
        puni->m_Flags |= PUNI_FLAG_Hagure;
        puniModeHighJump(puni);
        break;
    case PUNI_MODE_CUSTOM:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        if (puni->m_StateFunc != nullptr) {
            puni->m_StateFunc(puni);
        }
        break;
    default:
        break;
    }

    if (wld::chr::Chr* chr = puni->m_Chr.get()) {
        puni->m_Model->m_Visible = chr->isVisible();
    } else {
        puni->m_Model->m_Visible = false;
    }
}

static inline f32 SafeLength(const math::Vec3& v) {
    static const math::Vec3 s_Zero = math::Vec3Static::Zero();
    f32 len = (s_Zero - v).Length();
    return isnan(len) ? 0.0f : len;
}

// Moves `puni` by its mode (turns it, or moves it against the map with the squad manager),
// then checks the floors of the map (0x710083f7b0).
// 0x710083f7b0
void puniMoveMain(Puni* puni) {
    auto maybeFlip = [&]() {
        if (std::uniform_int_distribution<s32>(0, 600)(math::g_RandomEngine) < 1) {
            puni->m_Dir = puni->m_Dir <= 180.0f ? 270.0f : 90.0f;
        }
    };

    f32& dirWait = *reinterpret_cast<f32*>(puni->pad_c0);
    if (!g_PuniTurnEnabledA || !g_PuniTurnEnabledB) {
        if (puni->m_Mode == 0x19) {
            if (g_PuniMoveAreaB) {
                maybeFlip();
            }
        } else if (puni->m_Mode == 0xf && g_PuniTurnIdle) {
            maybeFlip();
        }
    } else if (static_cast<s32>(puni->m_Flags) < 0) {
        if (puni->m_Mode == 0x19) {
            if (g_PuniMoveAreaB) {
                maybeFlip();
            }
        } else if (puni->m_Mode == 0xf && g_PuniTurnIdle) {
            maybeFlip();
        }
    } else if (puni->m_Mode == 1 || puni->m_Mode == 2) {
        if (g_PuniTurnMario) {
            if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
                if (puni->m_Dir == mario->m_Dir) {
                    dirWait = 0.0f;
                    return;
                }
                if (dirWait == 0.0f) {
                    dirWait = std::uniform_real_distribution<f32>(0.0f, 30.0f)(math::g_RandomEngine) * 10.0f;
                    return;
                }
                dirWait += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * -16.666666f;
                if (dirWait > 0.0f) {
                    return;
                }
                puni->m_Dir = mario->m_Dir;
                dirWait = 0.0f;
                return;
            }
        }
    } else if (puni->m_Mode == 0x22 && g_PuniMoveAreaA && g_PuniTurnWin) {
        if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
            if (!(puni->m_Model->m_Flags & 2)) {
                puni->m_Dir = mario->m_Dir;
                return;
            }
            if (puni->m_Dir == mario->m_Dir) {
                dirWait = 0.0f;
                return;
            }
            if (dirWait == 0.0f) {
                dirWait = math::Randf(0.0f, 30.0f) * 10.0f;
                return;
            }
            dirWait += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * -16.666666f;
            if (dirWait > 0.0f) {
                return;
            }
            puni->m_Dir = mario->m_Dir;
            dirWait = 0.0f;
            return;
        }
    }

    switch (puni->m_Mode) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 7:
    case 8:
    case 0xb:
    case 0x11:
    case 0x19:
    case 0x1a:
    case 0x1b:
    case 0x1c:
        wld::fld::g_Manager->m_PuniManager->turn(puni);
        break;
    case 4: {
        f32 len = SafeLength(puni->m_Velocity);
        if (len == 0.0f) {
            break;
        }
        if (len > puni->m_Speed) {
            puni->m_Velocity *= puni->m_Speed / len;
        }
        wld::fld::g_Manager->m_PuniManager->move(puni, 2);
        if (puni->m_HitKind[0] == 0 && puni->m_HitKind[1] == 0) {
            puni->m_Flags &= ~0x400000u;
        } else {
            puni->m_Flags |= 0x400000u;
        }
        break;
    }
    case 5:
    case 6:
    case 0xe:
    case 0xf:
        break;
    case 9:
    case 0x1e:
    case 0x1f:
    case 0x20: {
        f32 len = SafeLength(puni->m_Velocity);
        if (len == 0.0f) {
            break;
        }
        wld::fld::g_Manager->m_PuniManager->move(puni, 1);
        if (puni->m_HitKind[0] == 0 && puni->m_HitKind[1] == 0) {
            puni->m_Flags &= ~0x400000u;
        } else {
            puni->m_Flags |= 0x400000u;
        }
        break;
    }
    case 0x21:
        if (puni->m_MoveFunc != nullptr) {
            puni->m_MoveFunc(puni);
        }
        break;
    default:
        return;
    }
    puniMapCheck(puni);
}

// The floors of the current map that move the punis: GSWF_MRI_09_YUKA00, GSWF_MRI_12_YUKA00,
// GSWF_MRI_17_YUKA00 and the turning cross of mri_?? (IsInCrossArea) (0x710083fcb0).
// 0x710083fcb0
void puniMapCheck(Puni* puni) {
    if (!(puni->m_Flags & PUNI_FLAG_Mikata)) {
        return;
    }
    if (puni->m_Mode == PUNI_MODE_JUMP || puni->m_Mode == PUNI_MODE_HIGH_JUMP) {
        return;
    }

    auto stairStep = [](f32 delta) -> f32 {
        f32 t = delta * 0.5f;
        return t > 0.5f ? (t - 0.5f) * 2.0f : 0.0f;
    };

    switch (g_PuniSystem->m_YMode) {
    case PUNI_YMODE_MRI_02: {
        math::Vec3 pos = puni->m_Pos;
        math::Vec3 floor = s_Position2 + math::Vec3(0.0f, 0.0f, -2.0f);
        puni->m_Pos.set_y(floor.get_y());
        if (pos.get_z() <= floor.get_z() + 4.9f && pos.get_z() >= floor.get_z() - 4.9f &&
            pos.get_x() <= floor.get_x() + 4.9f && pos.get_x() >= floor.get_x() - 4.9f) {
            puni->m_Pos.set_y(floor.get_y() - g_SwitchWork->m_Depth);
        }
        break;
    }
    case PUNI_YMODE_MRI_09: {
        math::Vec3 pos = puni->m_Pos;
        if (pos.get_x() >= 42.0f && pos.get_x() < 47.0f) {
            if (pos.get_z() < 4.25f) {
                if (pos.get_y() <= -8.0f) {
                    if (pos.get_y() > -9.0f) {
                        puni->m_Pos.set_y(std::max(pos.get_y() - 1.0f, -10.0f));
                    } else if (pos.get_y() >= -10.0f) {
                        f32 t = (pos.get_x() - 45.0f) * 0.5f;
                        if (t >= 0.5f) {
                            puni->m_Pos.set_y(pos.get_y() + (t - 0.5f) * 2.0f);
                        }
                    }
                }
            } else if (pos.get_z() < 12.0f) {
                puni->m_Pos.set_y(std::max(pos.get_y() - 1.0f, -10.0f));
            }
        } else if (pos.get_x() >= 47.0f && pos.get_x() < 60.0f &&
                   pos.get_y() >= -10.0f && pos.get_y() <= 0.0f) {
            f32 z6 = s_Position6.get_z();
            f32 y6 = s_Position6.get_y();
            f32 z = pos.get_z();
            if (z <= z6 - 5.5f) {
                puni->m_Pos.set_y(y6 + 10.0f);
            } else if (z <= z6 - 3.5f) {
                puni->m_Pos.set_y(y6 + 9.0f + stairStep(z6 - 3.5f - z));
            } else if (z <= z6 - 1.5f) {
                puni->m_Pos.set_y(y6 + 8.0f + stairStep(z6 - 1.5f - z));
            } else if (z <= z6 + 0.5f) {
                puni->m_Pos.set_y(y6 + 7.0f + stairStep(z6 + 0.5f - z));
            } else if (z <= z6 + 2.5f) {
                puni->m_Pos.set_y(y6 + 6.0f + stairStep(z6 + 2.5f - z));
            } else if (z <= z6 + 4.5f) {
                puni->m_Pos.set_y(y6 + 5.0f + stairStep(z6 + 4.5f - z));
            } else if (z <= z6 + 6.5f) {
                puni->m_Pos.set_y(y6 + 4.0f + stairStep(z6 + 6.5f - z));
            } else if (z <= z6 + 8.5f) {
                puni->m_Pos.set_y(y6 + 3.0f + stairStep(z6 + 8.5f - z));
            } else if (z <= z6 + 10.5f) {
                puni->m_Pos.set_y(y6 + 2.0f + stairStep(z6 + 10.5f - z));
            } else if (z <= z6 + 12.5f) {
                puni->m_Pos.set_y(y6 + 1.0f + stairStep(z6 + 12.5f - z));
            } else if (z <= z6 + 14.5f) {
                puni->m_Pos.set_y(y6 + stairStep(z6 + 14.5f - z));
            } else {
                puni->m_Pos.set_y(y6);
            }
        }
        math::Vec3 cur = puni->m_Pos;
        if (cur.get_x() >= -17.0f && cur.get_x() <= 17.0f &&
            cur.get_z() >= -8.0f && cur.get_z() <= 14.0f) {
            puni->m_Pos.set_y(0.0f);
        }
        if (!pouch::g_Switch->getGswf("GSWF_MRI_09_YUKA00")) {
            math::Vec3 base = s_Position6;
            math::Vec3 c1 = base + math::Vec3(0.0f, 0.0f, 7.5f);
            math::Vec3 p = puni->m_Pos;
            if (p.get_z() <= c1.get_z() + 3.5f && p.get_z() >= c1.get_z() - 3.5f &&
                p.get_x() <= c1.get_x() + 3.5f && p.get_x() >= c1.get_x() - 3.5f) {
                puni->m_Pos.set_y(base.get_y() + 0.6f);
            } else {
                math::Vec3 c2 = base + math::Vec3(0.0f, 0.0f, 8.5f);
                if (p.get_z() <= c2.get_z() + 4.5f && p.get_z() >= c2.get_z() - 4.5f &&
                    p.get_x() <= c2.get_x() + 4.5f && p.get_x() >= c2.get_x() - 4.5f) {
                    puni->m_Pos.set_y(base.get_y());
                }
            }
        }
        break;
    }
    case PUNI_YMODE_MRI_12: {
        puni->m_Pos.set_y(0.0f);
        if (!pouch::g_Switch->getGswf("GSWF_MRI_12_YUKA00")) {
            math::Vec3 c = s_Position7 + math::Vec3(-4.5f, 0.0f, -6.4f);
            math::Vec3 p = puni->m_Pos;
            if (p.get_z() <= c.get_z() + 3.5f && p.get_z() >= c.get_z() - 3.5f &&
                p.get_x() <= c.get_x() + 3.5f && p.get_x() >= c.get_x() - 3.5f) {
                puni->m_Pos.set_y(s_Position7.get_y() + 0.6f);
            }
        }
        break;
    }
    case PUNI_YMODE_MRI_14: {
        math::Vec3 pos = puni->m_Pos;
        puni->m_Pos.set_y(0.0f);
        f32 dx = pos.get_x() - 35.0f;
        f32 dz = pos.get_z();
        f32 rad = nn::util::DegreeToRadian(45.0f);
        f32 s = sinf(rad);
        f32 c = cosf(rad);
        f32 rx = dx * c - dz * s + 35.0f;
        f32 rz = dx * s + dz * c;
        if (rz <= 9.9f && rz >= -9.9f && rx <= 44.9f && rx >= 25.1f &&
            dz <= 9.9f && dz >= -9.9f && pos.get_x() <= 44.9f && pos.get_x() >= 25.1f) {
            puni->m_Pos.set_y(-0.4f - g_SwitchWork->m_Depth);
        } else if (IsInCrossArea(14.9f, pos.get_x(), pos.get_z())) {
            puni->m_Pos.set_y(-0.4f);
        } else if (IsInCrossArea(19.9f, pos.get_x(), pos.get_z())) {
            puni->m_Pos.set_y(-0.2f);
        }
        break;
    }
    case PUNI_YMODE_MRI_16_00: {
        u32 oldFlags2 = puni->m_Flags2;
        puni->m_Flags2 &= ~PUNI_FLAG2_KAIDANHOSEI;
        math::Vec3 pos = puni->m_Pos;
        math::Vec3 base = s_Position9;
        f32 x9 = base.get_x();
        f32 y9 = base.get_y();
        f32 z9 = base.get_z();
        if (pos.get_y() <= y9 - 20.0f && pos.get_y() >= y9 - 40.0f) {
            if (pos.get_x() <= x9 + 4.0f && pos.get_x() >= x9 - 21.0f &&
                pos.get_z() >= z9 - 20.0f && pos.get_z() <= z9 - 7.646314f) {
                f32 x = pos.get_x();
                f32 y;
                if (x <= x9 - 19.0f) {
                    y = y9 - 32.0f;
                } else if (x <= x9 - 17.0f) {
                    y = y9 - 33.0f + stairStep(x9 - 17.0f - x);
                } else if (x <= x9 - 15.0f) {
                    y = y9 - 34.0f + stairStep(x9 - 15.0f - x);
                } else if (x <= x9 - 13.0f) {
                    y = y9 - 35.0f + stairStep(x9 - 13.0f - x);
                } else if (x <= x9 - 11.0f) {
                    y = y9 - 36.0f + stairStep(x9 - 11.0f - x);
                } else if (x <= x9 - 9.0f) {
                    y = y9 - 37.0f + stairStep(x9 - 9.0f - x);
                } else if (x <= x9 - 7.0f) {
                    y = y9 - 38.0f + stairStep(x9 - 7.0f - x);
                } else if (x <= x9 - 5.0f) {
                    y = y9 - 39.0f + stairStep(x9 - 5.0f - x);
                } else if (x <= x9 - 3.0f) {
                    y = y9 - 40.0f + stairStep(x9 - 3.0f - x);
                } else {
                    y = y9 - 40.0f;
                }
                puni->m_Pos.set_y(y);
                if (y < y9 - 32.0f && y > y9 - 40.0f) {
                    puni->m_Flags2 |= PUNI_FLAG2_KAIDANHOSEI;
                }
            } else if (pos.get_x() <= x9 + 4.0f && pos.get_x() >= x9 - 20.0f &&
                       pos.get_z() > z9 - 7.646314f && pos.get_z() < z9 + 20.0f) {
                puni->m_Pos.set_y(y9 - 40.0f);
            }
        }
        if (!(puni->m_Flags2 & (PUNI_FLAG2_ENEMY_HIT | PUNI_FLAG2_KAIDANHOSEI)) &&
            (oldFlags2 & PUNI_FLAG2_KAIDANHOSEI)) {
            if (puni->m_Pos.get_z() > z9 - 7.646314f && puni->m_PrevPos.get_z() <= z9 - 7.646314f) {
                puni->m_Pos.set_z(puni->m_PrevPos.get_z() - 2e-5f);
            }
        }
        break;
    }
    case PUNI_YMODE_MRI_16_01: {
        u32 oldFlags2 = puni->m_Flags2;
        puni->m_Flags2 &= ~PUNI_FLAG2_KAIDANHOSEI;
        math::Vec3 pos = puni->m_Pos;
        math::Vec3 base = s_Position9;
        f32 x9 = base.get_x();
        f32 y9 = base.get_y();
        f32 z9 = base.get_z();
        if (pos.get_y() <= y9 + 10.0f && pos.get_y() >= y9 - 0.001f) {
            if (!(pos.get_x() <= x9 + 4.0f && pos.get_x() >= x9 - 20.0f &&
                  pos.get_z() >= z9 - 20.0f && pos.get_z() < z9 + 20.0f)) {
                puni->m_Pos.set_y(y9 - 20.0f);
            }
            if (pos.get_x() <= x9 + 4.0f && pos.get_x() >= x9 - 21.0f &&
                pos.get_z() <= z9 + 6.000006f && pos.get_z() >= z9 - 1.000012f) {
                f32 x = pos.get_x();
                f32 y;
                if (x <= x9 - 19.0f) {
                    y = y9 + 8.0f;
                } else if (x <= x9 - 17.0f) {
                    y = y9 + 7.0f + stairStep(x9 - 17.0f - x);
                } else if (x <= x9 - 15.0f) {
                    y = y9 + 6.0f + stairStep(x9 - 15.0f - x);
                } else if (x <= x9 - 13.0f) {
                    y = y9 + 5.0f + stairStep(x9 - 13.0f - x);
                } else if (x <= x9 - 11.0f) {
                    y = y9 + 4.0f + stairStep(x9 - 11.0f - x);
                } else if (x <= x9 - 9.0f) {
                    y = y9 + 3.0f + stairStep(x9 - 9.0f - x);
                } else if (x <= x9 - 7.0f) {
                    y = y9 + 2.0f + stairStep(x9 - 7.0f - x);
                } else if (x <= x9 - 5.0f) {
                    y = y9 + 1.0f + stairStep(x9 - 5.0f - x);
                } else if (x <= x9 - 3.0f) {
                    y = y9 + stairStep(x9 - 3.0f - x);
                } else {
                    y = y9;
                }
                puni->m_Pos.set_y(y);
                if (y < y9 + 8.0f && y > y9 - 0.001f) {
                    puni->m_Flags2 |= PUNI_FLAG2_KAIDANHOSEI;
                }
            }
        }
        if (!(puni->m_Flags2 & (PUNI_FLAG2_ENEMY_HIT | PUNI_FLAG2_KAIDANHOSEI)) &&
            (oldFlags2 & PUNI_FLAG2_KAIDANHOSEI)) {
            if (puni->m_Pos.get_z() > z9 + 6.000006f && puni->m_PrevPos.get_z() <= z9 + 6.000006f) {
                puni->m_Pos.set_z(puni->m_PrevPos.get_z() - 2e-5f);
            }
            if (puni->m_Pos.get_z() < z9 - 1.000012f && puni->m_PrevPos.get_z() >= z9 - 1.000012f) {
                puni->m_Pos.set_z(puni->m_PrevPos.get_z() + 2e-5f);
            }
        }
        break;
    }
    case PUNI_YMODE_MRI_17: {
        if (pouch::g_Switch->getGswf("GSWF_MRI_17_YUKA00")) {
            puni->m_Pos.set_y(0.0f);
        } else {
            math::Vec3 pos = puni->m_Pos;
            if (pos.get_y() == 0.0f) {
                if (pos.get_z() <= 0.0f && pos.get_z() >= -7.0f &&
                    pos.get_x() <= 17.5f && pos.get_x() >= 10.5f) {
                    puni->m_Pos.set_y(0.6f);
                }
            } else {
                if (pos.get_z() <= 0.1f && pos.get_z() >= -7.1f &&
                    pos.get_x() <= 17.6f && pos.get_x() >= 10.4f) {
                    puni->m_Pos.set_y(0.6f);
                }
            }
        }
        break;
    }
    default:
        break;
    }

    switch (g_PuniSystem->m_YMode) {
    case PUNI_YMODE_MRI_09:
    case PUNI_YMODE_MRI_12:
    case PUNI_YMODE_MRI_17:
        if (fabsf(puni->m_Pos.get_y() - puni->m_PrevPos.get_y()) > 1.1f) {
            puni->m_Pos.set_y(puni->m_PrevPos.get_y());
        }
        break;
    case PUNI_YMODE_MRI_16_00:
    case PUNI_YMODE_MRI_16_01:
        if (fabsf(puni->m_PrevPos.get_y() - puni->m_Pos.get_y()) > 1.1f) {
            puni->m_Pos = puni->m_PrevPos;
        }
        break;
    default:
        break;
    }
}

// The update callback CreatePunis gives every character (0x7100840b30).
// 0x7100840b30
void UpdatePuniCallback(Puni* puni) {
    // TODO: not drafted (0x7100840b30, 7444 bytes): runs puniModeMain and puniMoveMain for the
    // characters.
    (void)puni;
}

// 0x7100842850
void InitPuniMemory() {
    // TODO: the allocator at 0x710254cb90 (an nn::mem::StandardAllocator of the puni unit) gives
    // the system (0x890 bytes), the characters (0xd3 of 0x290 bytes), the work at 0x71025e1f40
    // (0x3520 bytes, cleared) and g_SwitchWork; each is cleared and its handles reset.
    g_PuniSystem = new PuniSystem();
    g_Punis = new Puni[0xd3]();
    g_SwitchWork = new SwitchWork();
}

static u32 s_MarioPosChangeCount;

// The init callback CreatePunis gives every character (0x7100842a50).
// 0x7100842a50
void InitPuniCallback(Puni* puni) {
    (void)puni;
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    const char* mapName = pouch::g_PouchData->mapName.c_str();
    g_PuniFallCheckA = strcmp(mapName, "mri_05") == 0;
    g_PuniSpotMap = strcmp(mapName, "mri_12") == 0;

    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    f32 r = static_cast<f32>(dist(math::g_RandomEngine)) / 32767.0f;
    g_PuniSystem->m_RandA = static_cast<s32>(pouch::g_PouchData->fieldTime) +
                            static_cast<s32>(r * 99999992.0f + 99999992.0f) + 0x3a3b01f9;
    g_PuniSystem->m_RandB = 0x21708331;
    g_PuniSystem->m_Guide = g_Punis;

    g_Punis[0].m_Flags |= 0x180404;
    g_Punis[0].m_Anim = 0x22;
    g_Punis[0].m_Pos = mario->m_Position;
    g_Punis[0].m_PrevPos = mario->m_Position;
    g_Punis[0].m_RollScale = 1.0f;
    g_Punis[0].m_LinkIndex = 0;
    g_Punis[0].m_Order = 0;
    s_MarioPosChangeCount = mario->m_PosChangeCount;

    static const nn::util::MatrixRowMajor4x3f s_Identity = nn::util::MatrixRowMajor4x3f::ConstantIdentity;

    for (s32 i = 1; i < 0xd3; i++) {
        Puni& cur = g_Punis[i];
        PuniScriptWork::Entry& entry = g_PuniScriptWork.m_Entries[i - 1];
        *reinterpret_cast<u64*>(&entry) = 3;
        *reinterpret_cast<u32*>(reinterpret_cast<u8*>(&entry) + 0xc) = 0;

        nn::util::MatrixRowMajor4x3f* mtx =
            *reinterpret_cast<nn::util::MatrixRowMajor4x3f**>(reinterpret_cast<u8*>(&entry) + 0x18);
        *mtx = s_Identity;
        mtx->_m.val[3] = nn::util::neon::VectorSet(0.0f, -1000.0f, 0.0f);

        cur.m_Model = reinterpret_cast<PuniModel*>(&entry);
        cur.m_Flags2 = 0;
        cur.m_Side = i;
        cur.m_Order = -1;
        cur.m_Scale = 1.0f;
        cur.m_Speed = 0.3f;
        cur.m_Sway = 0.0f;
        cur.m_RollSpeed = 0.0f;
        *reinterpret_cast<u32*>(reinterpret_cast<u8*>(&cur) + 0x78) = 0;
        *reinterpret_cast<u32*>(reinterpret_cast<u8*>(&cur) + 0x7c) = 0;
        cur.m_Dir = 0.0f;
        *reinterpret_cast<u32*>(reinterpret_cast<u8*>(&cur) + 0xc0) = 0;
        cur.m_Roll = 0.0f;
        cur.m_RollScale = 1.0f;

        if (g_PuniFallCheckA && i <= 0x66) {
            wld::fld::mobj::EntryParam param = {};
            param.name = "Mobj_BubbleSoap";
            param.kind = "Mobj_BubbleSoap";
            param.index = -1;
            wld::fld::mobj::Manager* mobjMgr = wld::fld::g_Manager->m_MobjManager;
            wld::fld::mobj::Mobj* mobj = new (mobjMgr->m_MobjAlloc.Alloc()) wld::fld::mobj::Mobj(mobjMgr);
            mobj->init(param);
            mobjMgr->m_ChrList.push_back(*mobj);
            cur.m_Chr = wld::Handle<wld::chr::Chr>(mobj);
            if (cur.m_Chr.isValid()) {
                cur.m_Chr->hide();
                cur.m_Chr->m_ModelLoads.m_Model.get()->disableSoundSignal(true, true);
                cur.m_Chr->m_HitShape->enabled = false;
                cur.m_Chr->updateVisibility();
                f32 scale = (cur.m_Side == 4) ? 1.4f : 1.1f;
                cur.m_Chr->m_Scale *= scale;
            }
        }
    }

    g_PuniSystem->m_PuniNumDisp = 1;
    g_PuniSystem->m_PuniNumAlpha = 0xff;
    g_PuniSystem->m_FollowSeWait = 0.0f;
    g_PuniMaze = static_cast<PuniMaze*>(g_ScriptAllocator.Allocate(sizeof(PuniMaze), 0x20));
    memset(g_PuniMaze, 0, sizeof(PuniMaze));
}

// The draw callback (0x7100842fc0): the HP-up mark's time and the dizzy stars of the jabbies.
// 0x7100842fc0
void DrawPuniCallback(Puni* /* puni */) {
    if (!g_PuniStarDisp1 && !g_PuniStarDisp2) {
        return;
    }
    for (s32 i = 1; i < 0xd3; i++) {
        Puni& puni = g_Punis[i];
        if ((puni.m_Flags & (PUNI_FLAG_Event | PUNI_FLAG_Dead | PUNI_FLAG_Active)) != PUNI_FLAG_Active) {
            continue;
        }
        if (puni.m_Flags2 & PUNI_FLAG2_HPUP) {
            // TODO: the s32 at 0x38 counts the mark's frames (30).
        }
        if (!(puni.m_Flags2 & PUNI_FLAG2_PIYOPIYO)) {
            if (puni.m_Effect.isValid()) {
                eft::g_Manager->killEffect(puni.m_Effect.m_Effect);
                puni.m_Effect.m_Effect = nullptr;
            }
            continue;
        }
        if (!puni.m_Effect.isValid()) {
            nn::util::Vector3fType pos = {0.0f, -1000.0f, 0.0f};
            puni.m_Effect = eft::g_Manager->entry("Eff_chTGE_FLD_Star", pos, nn::util::Vector3f::ConstantZero,
                                                  1.0f, false);
            if (!puni.m_Effect.isValid()) {
                continue;
            }
        }
        // TODO: every emitter of the effect is moved to the character's position, one higher.
    }
}

// Whether (`x`, `z`) is in both the square of half-size `size` around (35, 0) and the same
// square turned by 45 degrees (0x7100843430).
// 0x7100843430
bool IsInCrossArea(f32 size, f32 x, f32 z) {
    bool inX1 = !(35.0f - size > x);
    bool inX2 = !(size + 35.0f < x);
    bool inX = inX2 & inX1;
    bool inZ1 = !(0.0f - size > z);
    bool inZ2 = !(size + 0.0f < z);
    bool inZ = inZ2 & inZ1;
    f32 dx = x - 35.0f;
    f32 angle = nn::util::FloatPi / nn::util::detail::FloatDegree180 * 45.0f;
    f32 s = sinf(angle);
    f32 c = cosf(angle);
    f32 rx = dx * c - s * z + 35.0f;
    f32 rz = dx * s + c * z + 0.0f;
    bool inRotX1 = !(35.0f - size > rx);
    bool inRotX2 = !(size + 35.0f < rx);
    bool inRotX = inRotX2 & inRotX1;
    bool inRotZ1 = !(0.0f - size > rz);
    bool inRotZ2 = !(size + 0.0f < rz);
    bool inRotZ = inRotZ2 & inRotZ1;
    bool inRot = inRotZ & inRotX;
    bool res = inRot & inZ;
    return res & inX;
}

// 0x71008432a0
void DispPuniNum(s32 kind, u32 numbers) {
    (void)kind;
    const char* shopMap = *reinterpret_cast<const char* const*>(
        reinterpret_cast<const u8*>(&shop::g_ShopWork) + 0x168);
    if (std::strcmp(pouch::g_PouchData->mapName.c_str(), shopMap) != 0 ||
        shop::g_ShopWork.m_Flags != 0) {
        return;
    }

    s32 max = numbers & 0xffff;
    s32 mode = *reinterpret_cast<const s32*>(g_PuniSystem->m_PuniNumMode);
    bool change = mode != 0;
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario != nullptr) {
        change = !mario->isLowPriorityStop() && (mode != 0);
    }

    s32 count;
    if (g_PuniSystem->m_FollowSeWait > 0.0f) {
        count = *reinterpret_cast<s32*>(g_PuniSystem->pad_848);
        g_PuniSystem->m_FollowSeWait -= std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
    } else {
        count = static_cast<s32>(numbers) >> 16;
        *reinterpret_cast<s32*>(g_PuniSystem->pad_848) = count;
    }
    ui::g_Manager->m_PuniCounter->dispNum(count, max, change);
}

}  // namespace mri
