// The core of the Great Tree's puni system (unit unknown/710083ebf0; the file name is not known):
// the lines the punis walk in, the per-map floor checks for mri_01 ... mri_17, the memory of the
// system and the callbacks wld::fld::sentai::puni drives each character with. The unit includes
// wld/fld/map/mri.h, so its static initialiser (0x7100843560) builds the header's name table.
// Names are invented (docs/NAME_PROVENANCE.md).

#include <algorithm>
#include <cstring>
#include <math.h>
#include <new>

#include "eft/manager.h"
#include "fake.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_VectorZeroW.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "shop/shop.h"
#include "sys/system.h"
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
#include "wld/system.h"

namespace math {
// A second copy of Randf(min, max), defined with the random engine (src/math/random_engine.cpp).
f32 RandRange(f32 min, f32 max);
}  // namespace math

namespace mri {

PuniSystem* g_PuniSystem = nullptr;

f32 RandRange(f32 min, f32 max) {
    s32 random;
    {
        std::uniform_int_distribution<s32> dist(0, 0x7fff);
        random = dist(math::g_RandomEngine);
    }
    return min + (max - min) * (random / 32767.0f);
}
// The punis (0x71025e1f68), allocated by InitPuniMemory.
Puni* g_Punis;

// Switches of the current map's puni layout (0x71025e1f70, 0x71025e1f74, 0x71025e1fa8,
// 0x71025e1fa0, 0x71025e1fa4); not traced to their setters. Hidden: main reaches them directly.
// The punis join the line whenever Mario is near (under 30 instead of 15).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) bool g_PuniJoinFar;
// The stair of mri_?? at (-14.5, -20, -6.4): a puni on it joins only Mario on it.
extern __attribute__((visibility("hidden"))) bool g_PuniStairCheck;
// The platform at (20, 0, 13): a puni joins only Mario on the same side of it.
extern __attribute__((visibility("hidden"))) bool g_PuniPlatformCheck;
// The dizzy stars over the jabbies are drawn (either switch).
extern __attribute__((visibility("hidden"))) bool g_PuniStarDisp1;
extern __attribute__((visibility("hidden"))) bool g_PuniStarDisp2;
// The fall tests of the modes (mri.h): defined here, so only this unit reaches them directly.
bool g_PuniLongReach;   // 0x71025e1f70 (puniModeParent reads it and g_PuniSpotMap through the GOT)
bool g_PuniSpotMap;     // 0x71025e1f74
u32 g_PuniFrame;        // 0x71025e1f78 (puniModeBubble reads it through the GOT)
bool g_PuniFallCheckB;  // 0x71025e1f88
bool g_PuniFallCheckA;  // 0x71025e1fa8
bool g_PuniFallCheckC;  // 0x71025e1f30
// Puni turn switches (0x71025e1f4c - 0x71025e1f5c), set each frame by UpdatePuniCallback: defined
// here, as main's direct stores show.
bool g_PuniTurnEnabledA;  // 0x71025e1f4c
bool g_PuniTurnEnabledB;  // 0x71025e1f50
bool g_PuniTurnMario;     // 0x71025e1f54
bool g_PuniTurnWin;       // 0x71025e1f58
bool g_PuniTurnIdle;      // 0x71025e1f5c
// The camera-turn maps (mri.h; the jabble manager reads them through the GOT).
bool g_PuniTurnByCameraA;  // 0x71025e1fa0
bool g_PuniTurnByCameraB;  // 0x71025e1fa4
// The map areas of the jabble manager's move (mri.h; it reads them through the GOT).
bool g_PuniMoveAreaA;  // 0x71025e1f8c
bool g_PuniMoveAreaB;  // 0x71025e1f90

// The distance from (`x`, `z`) to (`cx`, `cz`), 0 for NaN. The halves are built as each difference
// is computed (main inserts dx before computing dz; Vec3(dx, 0, dz) computes both first).
static inline f32 DistanceXZ(f32 x, f32 z, f32 cx, f32 cz) {
    float32x2_t dx0 = {x - cx, 0.0f};
    float32x2_t dz0 = {z - cz, 0.0f};
    f32 distance = math::Vec3(vcombine_f32(dx0, dz0)).Length();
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
void ResetPuni(Puni* puni) {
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
        if (marioOn) {
            if (!(DistanceXZ(puni->m_Pos.get_x(), puni->m_Pos.get_z(), 20.0f, 13.0f) < 6.0f &&
                  fabsf(puni->m_Pos.get_y()) < 1.0f)) {
                return false;
            }
        } else if (DistanceXZ(puni->m_Pos.get_x(), puni->m_Pos.get_z(), 20.0f, 13.0f) < 6.0f &&
                   fabsf(puni->m_Pos.get_y()) < 1.0f) {
            return false;
        }
    }
    if (g_PuniStairCheck &&
        (mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) != nullptr) {
        bool puniOn = DistanceXZ(puni->m_Pos.get_x(), puni->m_Pos.get_z(), -14.5f, -6.4f) < 11.0f &&
                      fabsf(-20.0f - puni->m_Pos.get_y()) < 4.0f;
        if (puniOn) {
            const math::Vec3& pos = mario->m_Position;
            if (!(DistanceXZ(pos.get_x(), pos.get_z(), -14.5f, -6.4f) < 11.0f && pos.get_y() <= -16.0f &&
                  pos.get_y() > -22.95)) {
                return false;
            }
        }
    }
    return puni->m_MarioDistance < 15.0f;
}

// Puts `puni` back where the punis get stuck (PuniSystem::m_HamariPos), a little apart
// (0x710083f040).
// 0x710083f040
// FAKE: noinline: main calls it out of line from the fall modes.
__attribute__((noinline)) void puniReturnHamari(Puni* puni) {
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
            puni->m_Rolling = false;
            puni->m_Roll = 0.0f;
            puni->m_RollScale = 0.0f;
            puni->m_RollSpeed = 0.0f;
            puni->m_Flags |= PUNI_FLAG_Parent | PUNI_FLAG_Option;
            math::Vec3 diff;
            diff = puni->m_Leader->m_Pos - puni->m_Pos;
            static const math::Vec3 s_Zero(nn::util::Vector3f::ConstantZero);
            puni->m_StrayTime = 0.0f;
            puni->m_Anim = POSE_WLK_NUM;
            f32 dist = (s_Zero - diff).Length();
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
            if (math::Vec3Static::DistanceSquared(math::Vec3(g_PuniSystem->m_WinStart), puni->m_Pos) >
                g_PuniSystem->m_WinStartSpeed) {
                math::Vec3 diff;
                diff = math::Vec3(g_PuniSystem->m_WinStart) - puni->m_Pos;
                math::Vec3 dir;
                dir = math::Vec3Static::Normalize(diff);
                dir.set_y(0.0f);
                math::Vec3 add;
                add = dir * 0.15f;
                puni->m_Velocity = puni->m_Velocity + add;
            } else {
                puni->m_Flags &= ~(PUNI_FLAG_Atari | PUNI_FLAG_Option);
                puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
                puni->m_SubMode = 1;
            }
        } else if (puni->m_SubMode == 1) {
            if (math::Vec3Static::DistanceSquared(math::Vec3(g_PuniSystem->m_WinEnd), puni->m_Pos) >
                g_PuniSystem->m_WinEndSpeed) {
                math::Vec3 diff;
                diff = math::Vec3(g_PuniSystem->m_WinEnd) - puni->m_Pos;
                math::Vec3 dir;
                dir = math::Vec3Static::Normalize(diff);
                dir.set_y(0.0f);
                math::Vec3 add;
                add = dir * 0.2f;
                puni->m_Velocity = puni->m_Velocity + add;
            } else {
                math::Vec3 hidePos(0.0f, -1000.0f, 0.0f);
                puni->m_Mode = PUNI_MODE_FREE;
                puni->m_SubMode = 0;
                puni->m_Pos = hidePos;
                puni->m_PrevPos = hidePos;
                puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
                puni->m_Flags &= ~PUNI_FLAG_Option;
            }
        }
        break;
    case PUNI_MODE_DOKAN:
        puni->m_Flags &= ~PUNI_FLAG_Hagure;
        puni->m_SubMode = 0;
        puni->m_Flags |= PUNI_FLAG_NoDisp;
        puni->m_Model->m_Flags |= PUNI_MODEL_FLAG_HIDE;
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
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
    return math::Vec3Static::Distance(math::Vec3Static::Zero(), v);
}

// Moves `puni` by its mode (turns it, or moves it against the map with the squad manager),
// then checks the floors of the map (0x710083f7b0).
// 0x710083f7b0
void puniMoveMain(Puni* puni) {
    auto maybeFlip = [&]() {
        if (math::Randi(0, 600) < 1) {
            puni->m_Dir = puni->m_Dir > 180.0f ? 90.0f : 270.0f;
        }
    };

    f32& dirWait = *reinterpret_cast<f32*>(puni->pad_c0);
    if (!g_PuniTurnEnabledA || !g_PuniTurnEnabledB) {
        if (puni->m_Mode != 0x19) {
            if (puni->m_Mode == 0xf && g_PuniTurnIdle) {
                maybeFlip();
            }
        } else if (g_PuniMoveAreaB) {
            if (math::Randi(0, 600) > 0) {
            } else {
                puni->m_Dir = puni->m_Dir > 180.0f ? 90.0f : 270.0f;
            }
        }
    } else if (static_cast<s32>(puni->m_Flags) < 0) {
        if (puni->m_Mode != 0x19) {
            if (puni->m_Mode == 0xf && g_PuniTurnIdle) {
                maybeFlip();
            }
        } else if (g_PuniMoveAreaB) {
            maybeFlip();
        }
    } else if (puni->m_Mode == 1 || puni->m_Mode == 2) {
        if (g_PuniTurnMario) {
            if (wld::fld::player::Player* mario = wld::fld::player::GetMario()) {
                if (puni->m_Dir != mario->m_Dir) {
                    if (dirWait == 0.0f) {
                        dirWait = math::Randf(0.0f, 30.0f) * 10.0f;
                        return;
                    }
                    dirWait += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * -16.666666f;
                    if (!(dirWait <= 0.0f)) {
                        return;
                    }
                    puni->m_Dir = mario->m_Dir;
                }
                dirWait = 0.0f;
                return;
            }
        }
    } else if (puni->m_Mode == 0x22 && g_PuniMoveAreaA && g_PuniTurnWin) {
        if (wld::fld::player::Player* mario = wld::fld::player::GetMario()) {
            if (!(puni->m_Model->m_Flags & 2)) {
                puni->m_Dir = mario->m_Dir;
                return;
            }
            if (puni->m_Dir == mario->m_Dir) {
                dirWait = 0.0f;
                return;
            }
            if (dirWait == 0.0f) {
                dirWait = math::RandRange(0.0f, 30.0f) * 10.0f;
                return;
            }
            dirWait += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * -16.666666f;
            if (!(dirWait <= 0.0f)) {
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
        // Main loads the manager before the length (it is kept across the zero vector's guard).
        wld::fld::sentai::puni::Manager* manager = wld::fld::g_Manager->m_PuniManager;
        f32 len = SafeLength(puni->m_Velocity);
        if (len == 0.0f) {
            break;
        }
        if (len > puni->m_Speed) {
            // Assigned through Vec3::operator=, which clears w (main's mov v0.s[3], wzr).
            puni->m_Velocity = puni->m_Velocity * (puni->m_Speed / len);
        }
        manager->move(puni, 2);
        if (puni->m_HitKind[0] == 0 && puni->m_HitKind[1] == 0) {
            puni->m_Flags &= ~0x400000u;
        } else {
            puni->m_Flags |= 0x400000u;
        }
        // Its own tail call (not `break`): main merges the flag store of both arms into one.
        puniMapCheck(puni);
        return;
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
        wld::fld::sentai::puni::Manager* manager = wld::fld::g_Manager->m_PuniManager;
        f32 len = SafeLength(puni->m_Velocity);
        if (len == 0.0f) {
            break;
        }
        manager->move(puni, 1);
        if (puni->m_HitKind[0] == 0 && puni->m_HitKind[1] == 0) {
            puni->m_Flags &= ~0x400000u;
        } else {
            puni->m_Flags |= 0x400000u;
        }
        puniMapCheck(puni);
        return;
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

// Whether (`x`, `z`) is in the square of half-size `size` around (`cx`, `cz`).
static inline bool IsInSquare(f32 size, f32 cx, f32 cz, f32 x, f32 z) {
    bool inX1 = !(cx - size > x);
    bool inX2 = !(cx + size < x);
    bool inX = inX2 & inX1;
    bool inZ1 = !(cz - size > z);
    bool inZ2 = !(cz + size < z);
    bool inZ = inZ2 & inZ1;
    return inZ && inX;
}

// The rise of a stair step two units deep that starts at `low`: none on its upper half.
static inline f32 StairRise(f32 low, f32 v) {
    f32 t = (low + 2.0f - v) * 0.5f;
    return t > 0.5f ? (t - 0.5f) * 2.0f : 0.0f;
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

    const math::Vec3& pos = puni->m_Pos;  // read again at each use
    switch (g_PuniSystem->m_YMode) {
    case PUNI_YMODE_MRI_02: {
        puni->m_Pos.set_y(s_Position2.get_y() + 0.0f);
        if (IsInSquare(4.9f, s_Position2.get_x() + 0.0f, s_Position2.get_z() - 2.0f, pos.get_x(), pos.get_z())) {
            puni->m_Pos.set_y(s_Position2.get_y() - g_SwitchWork->m_Depth);
        }
        break;
    }
    case PUNI_YMODE_MRI_09: {
        if (pos.get_x() < 42.0f) {
            // The height stays.
        } else if (pos.get_x() < 47.0f) {
            if (pos.get_z() < 4.25f) {
                if (pos.get_y() > -8.0f) {
                    // The height stays.
                } else if (pos.get_y() > -9.0f) {
                    puni->m_Pos.set_y(std::fmax(pos.get_y() - 1.0f, -10.0f));
                } else if (pos.get_y() >= -10.0f) {
                    f32 t = (pos.get_x() - 45.0f) * 0.5f;
                    puni->m_Pos.set_y(t < 0.5f ? -10.0f : (t - 0.5f) * 2.0f - 10.0f);
                }
            } else if (pos.get_z() < 12.0f) {
                puni->m_Pos.set_y(std::fmax(pos.get_y() - 1.0f, -10.0f));
            }
        } else if (pos.get_x() < 60.0f && pos.get_y() >= -10.0f && pos.get_y() <= 0.0f) {
            math::Vec3 base = s_Position6;
            f32 z6 = base.get_z();
            f32 z = pos.get_z();
            if (z <= z6 - 5.5f) {
                puni->m_Pos.set_y(base.get_y() + 10.0f);
            } else if (z <= z6 - 3.5f) {
                puni->m_Pos.set_y(base.get_y() + 9.0f + StairRise(z6 - 5.5f, z));
            } else if (z <= z6 - 1.5f) {
                puni->m_Pos.set_y(base.get_y() + 8.0f + StairRise(z6 - 3.5f, z));
            } else if (z <= z6 + 0.5f) {
                puni->m_Pos.set_y(base.get_y() + 7.0f + StairRise(z6 - 1.5f, z));
            } else if (z <= z6 + 2.5f) {
                puni->m_Pos.set_y(base.get_y() + 6.0f + StairRise(z6 + 0.5f, z));
            } else if (z <= z6 + 4.5f) {
                puni->m_Pos.set_y(base.get_y() + 5.0f + StairRise(z6 + 2.5f, z));
            } else if (z <= z6 + 6.5f) {
                puni->m_Pos.set_y(base.get_y() + 4.0f + StairRise(z6 + 4.5f, z));
            } else if (z <= z6 + 8.5f) {
                puni->m_Pos.set_y(base.get_y() + 3.0f + StairRise(z6 + 6.5f, z));
            } else if (z <= z6 + 10.5f) {
                puni->m_Pos.set_y(base.get_y() + 2.0f + StairRise(z6 + 8.5f, z));
            } else if (z <= z6 + 12.5f) {
                puni->m_Pos.set_y(base.get_y() + 1.0f + StairRise(z6 + 10.5f, z));
            } else if (z <= z6 + 14.5f) {
                puni->m_Pos.set_y(base.get_y() + 0.0f + StairRise(z6 + 12.5f, z));
            } else {
                puni->m_Pos.set_y(base.get_y() + 0.0f);
            }
        }
        if (pos.get_x() >= -17.0f && pos.get_x() <= 17.0f &&
            pos.get_z() >= -8.0f && pos.get_z() <= 14.0f) {
            puni->m_Pos.set_y(0.0f);
        }
        if (!pouch::g_Switch->getGswf("GSWF_MRI_09_YUKA00")) {
            if (IsInSquare(3.5f, s_Position6.get_x() + 0.0f, s_Position6.get_z() + 7.5f, pos.get_x(),
                           pos.get_z())) {
                puni->m_Pos.set_y(s_Position6.get_y() + 0.6f);
            } else if (IsInSquare(4.5f, s_Position6.get_x() + 0.0f, s_Position6.get_z() + 8.5f,
                                  pos.get_x(), pos.get_z())) {
                puni->m_Pos.set_y(s_Position6.get_y() + 0.0f);
            }
        }
        break;
    }
    case PUNI_YMODE_MRI_12: {
        puni->m_Pos.set_y(0.0f);
        if (!pouch::g_Switch->getGswf("GSWF_MRI_12_YUKA00")) {
            if (IsInSquare(3.5f, s_Position7.get_x() - 4.5f, s_Position7.get_z() - 6.4f, pos.get_x(),
                           pos.get_z())) {
                puni->m_Pos.set_y(s_Position7.get_y() + 0.6f);
            }
        }
        break;
    }
    case PUNI_YMODE_MRI_14: {
        puni->m_Pos.set_y(0.0f);
        if (IsInCrossArea(9.9f, pos.get_x(), pos.get_z())) {
            puni->m_Pos.set_y(-0.4f - g_SwitchWork->m_Depth);
        } else if (IsInCrossArea(14.9f, pos.get_x(), pos.get_z())) {
            puni->m_Pos.set_y(-0.4f);
        } else if (IsInCrossArea(19.9f, pos.get_x(), pos.get_z())) {
            puni->m_Pos.set_y(-0.2f);
        } else {
            puni->m_Pos.set_y(0.0f);
        }
        break;
    }
    case PUNI_YMODE_MRI_16_00: {
        u32 oldFlags2 = puni->m_Flags2;
        puni->m_Flags2 &= ~PUNI_FLAG2_KAIDANHOSEI;
        if (pos.get_y() <= s_Position9.get_y() - 20.0f && pos.get_y() >= s_Position9.get_y() - 40.0f) {
            if (pos.get_x() <= s_Position9.get_x() + 4.0f && pos.get_x() >= s_Position9.get_x() - 21.0f &&
                pos.get_z() <= s_Position9.get_z() - 7.646314f && pos.get_z() >= s_Position9.get_z() - 20.0f) {
                f32 x9 = s_Position9.get_x();
                f32 y9 = s_Position9.get_y();
                f32 x = pos.get_x();
                f32 y;
                if (x <= x9 - 19.0f) {
                    y = y9 - 32.0f;
                } else if (x <= x9 - 17.0f) {
                    y = y9 - 33.0f + StairRise(x9 - 19.0f, x);
                } else if (x <= x9 - 15.0f) {
                    y = y9 - 34.0f + StairRise(x9 - 17.0f, x);
                } else if (x <= x9 - 13.0f) {
                    y = y9 - 35.0f + StairRise(x9 - 15.0f, x);
                } else if (x <= x9 - 11.0f) {
                    y = y9 - 36.0f + StairRise(x9 - 13.0f, x);
                } else if (x <= x9 - 9.0f) {
                    y = y9 - 37.0f + StairRise(x9 - 11.0f, x);
                } else if (x <= x9 - 7.0f) {
                    y = y9 - 38.0f + StairRise(x9 - 9.0f, x);
                } else if (x <= x9 - 5.0f) {
                    y = y9 - 39.0f + StairRise(x9 - 7.0f, x);
                } else if (x <= x9 - 3.0f) {
                    y = y9 - 40.0f + StairRise(x9 - 5.0f, x);
                } else {
                    y = y9 - 40.0f;
                }
                puni->m_Pos.set_y(y);
                if (y < s_Position9.get_y() - 32.0f && y > s_Position9.get_y() - 40.0f) {
                    puni->m_Flags2 |= PUNI_FLAG2_KAIDANHOSEI;
                }
            }
            if (pos.get_x() <= s_Position9.get_x() + 4.0f && pos.get_x() >= s_Position9.get_x() - 20.0f &&
                pos.get_z() > s_Position9.get_z() - 7.646314f && pos.get_z() < s_Position9.get_z() + 20.0f) {
                puni->m_Pos.set_y(s_Position9.get_y() - 40.0f);
            }
        }
        if (!(puni->m_Flags2 & (PUNI_FLAG2_ENEMY_HIT | PUNI_FLAG2_KAIDANHOSEI)) &&
            (oldFlags2 & PUNI_FLAG2_KAIDANHOSEI)) {
            if (pos.get_z() > s_Position9.get_z() - 7.646314f &&
                puni->m_PrevPos.get_z() <= s_Position9.get_z() - 7.646314f) {
                puni->m_Pos = puni->m_PrevPos;
                puni->m_Pos.set_z(pos.get_z() - 2e-5f);
            }
        }
        break;
    }
    case PUNI_YMODE_MRI_16_01: {
        u32 oldFlags2 = puni->m_Flags2;
        puni->m_Flags2 &= ~PUNI_FLAG2_KAIDANHOSEI;
        if (pos.get_y() <= s_Position9.get_y() + 10.0f && pos.get_y() >= s_Position9.get_y() - 0.001f) {
            if (pos.get_x() <= s_Position9.get_x() + 4.0f && pos.get_x() >= s_Position9.get_x() - 20.0f &&
                pos.get_z() > s_Position9.get_z() - 20.0f && pos.get_z() < s_Position9.get_z() + 20.0f) {
                puni->m_Pos.set_y(s_Position9.get_y() + 0.0f);
            }
            if (pos.get_x() <= s_Position9.get_x() + 4.0f && pos.get_x() >= s_Position9.get_x() - 21.0f &&
                pos.get_z() <= s_Position9.get_z() + 6.000006f && pos.get_z() >= s_Position9.get_z() - 1.000012f) {
                f32 x9 = s_Position9.get_x();
                f32 y9 = s_Position9.get_y();
                f32 x = pos.get_x();
                f32 y;
                if (x <= x9 - 19.0f) {
                    y = y9 + 8.0f;
                } else if (x <= x9 - 17.0f) {
                    y = y9 + 7.0f + StairRise(x9 - 19.0f, x);
                } else if (x <= x9 - 15.0f) {
                    y = y9 + 6.0f + StairRise(x9 - 17.0f, x);
                } else if (x <= x9 - 13.0f) {
                    y = y9 + 5.0f + StairRise(x9 - 15.0f, x);
                } else if (x <= x9 - 11.0f) {
                    y = y9 + 4.0f + StairRise(x9 - 13.0f, x);
                } else if (x <= x9 - 9.0f) {
                    y = y9 + 3.0f + StairRise(x9 - 11.0f, x);
                } else if (x <= x9 - 7.0f) {
                    y = y9 + 2.0f + StairRise(x9 - 9.0f, x);
                } else if (x <= x9 - 5.0f) {
                    y = y9 + 1.0f + StairRise(x9 - 7.0f, x);
                } else if (x <= x9 - 3.0f) {
                    y = y9 + 0.0f + StairRise(x9 - 5.0f, x);
                } else {
                    y = y9 + 0.0f;
                }
                puni->m_Pos.set_y(y);
                if (y < s_Position9.get_y() + 8.0f && y > s_Position9.get_y() - 0.001f) {
                    puni->m_Flags2 |= PUNI_FLAG2_KAIDANHOSEI;
                }
            }
        }
        if (!(puni->m_Flags2 & (PUNI_FLAG2_ENEMY_HIT | PUNI_FLAG2_KAIDANHOSEI)) &&
            (oldFlags2 & PUNI_FLAG2_KAIDANHOSEI)) {
            if (pos.get_z() > s_Position9.get_z() + 6.000006f &&
                puni->m_PrevPos.get_z() <= s_Position9.get_z() + 6.000006f) {
                puni->m_Pos = puni->m_PrevPos;
                puni->m_Pos.set_z(pos.get_z() - 2e-5f);
            }
            if (pos.get_z() < s_Position9.get_z() - 1.000012f &&
                puni->m_PrevPos.get_z() >= s_Position9.get_z() - 1.000012f) {
                puni->m_Pos = puni->m_PrevPos;
                puni->m_Pos.set_z(pos.get_z() + 2e-5f);
            }
        }
        break;
    }
    case PUNI_YMODE_MRI_17: {
        if (pouch::g_Switch->getGswf("GSWF_MRI_17_YUKA00")) {
            puni->m_Pos.set_y(0.0f);
        } else {
            if (pos.get_y() == 0.0f) {
                if (IsInSquare(3.5f, 14.0f, -3.5f, pos.get_x(), pos.get_z())) {
                    puni->m_Pos.set_y(0.6f);
                }
            } else {
                if (!IsInSquare(3.6f, 14.0f, -3.5f, pos.get_x(), pos.get_z())) {
                    puni->m_Pos.set_y(0.0f);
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
    case PUNI_YMODE_MRI_17: {
        math::Vec3 diff = puni->m_PrevPos - puni->m_Pos;
        if (fabsf(diff.get_y()) > 1.1f) {
            puni->m_Pos.set_y(puni->m_PrevPos.get_y());
        }
        break;
    }
    case PUNI_YMODE_MRI_16_00:
    case PUNI_YMODE_MRI_16_01:
        if (fabsf(puni->m_PrevPos.get_y() - pos.get_y()) > 1.1f) {
            puni->m_Pos = puni->m_PrevPos;
        }
        break;
    default:
        break;
    }
}

static u32 s_MarioPosChangeCount;
static Puni* s_ActivePuni;

// Updates m_AwayTarget / m_MassTarget and their squared distances within vertical reach.
static inline void UpdatePuniTargets(Puni& cur) {
    cur.m_MassTarget = -1;
    cur.m_MassTargetDistance = PUNI_BATTLE_SEARCH_MAX;
    cur.m_AwayTarget = -1;
    cur.m_AwayTargetDistance = PUNI_BATTLE_SEARCH_MAX;
    f32 bestMass = PUNI_BATTLE_SEARCH_MAX;
    f32 bestAway = PUNI_BATTLE_SEARCH_MAX;
    const PuniTarget* targets = g_PuniSystem->m_Targets;
    for (s32 j = 0; j < PUNI_TAR_NUM; j++, targets++) {
        const PuniTarget& target = *targets;
        if (!(target.m_Flags & PUNI_TARFLAG_Active)) {
            continue;
        }
        math::Vec3 diff = cur.m_Pos - target.m_Pos;
        if (fabsf(diff.get_y()) > PUNI_SAME_HIGH) {
            continue;
        }
        if (target.m_Flags & PUNI_TARFLAG_Hate) {
            f32 distSq = diff.LengthSquared();
            if (isnan(distSq)) {
                distSq = 0.0f;
            }
            if (bestAway > distSq) {
                cur.m_AwayTarget = j;
                cur.m_AwayTargetDistance = distSq;
                bestAway = distSq;
            }
        }
        if (target.m_Flags & PUNI_TARFLAG_Favarite) {
            f32 distSq = (cur.m_Pos - target.m_Pos).LengthSquared();
            if (isnan(distSq)) {
                distSq = 0.0f;
            }
            if (bestMass > distSq) {
                cur.m_MassTarget = j;
                cur.m_MassTargetDistance = distSq;
                bestMass = distSq;
            }
        }
    }
}

// Updates m_MarioDistance, clamping to PUNI_NONE_PARAM when vertically out of range.
static inline void UpdateMarioDistance(Puni& cur, const math::Vec3& guidePos) {
    math::Vec3 marioDiff = cur.m_Pos - guidePos;
    if (!(fabsf(marioDiff.get_y()) > PUNI_SAME_HIGH)) {
        f32 dist = marioDiff.Length();
        cur.m_MarioDistance = isnan(dist) ? 0.0f : dist;
    } else {
        cur.m_MarioDistance = PUNI_NONE_PARAM;
    }
}

// Advances frame and wrapped retrace counters once per UpdatePuniCallback tick.
static inline void AdvanceRetraceCounters() {
    f32 retrace = g_PuniRetraceCount + 1.0f;
    if (retrace >= 99999.0f) {
        retrace += -99999.0f;
    }
    g_PuniFrame++;
    wld::fld::sentai::puni::g_FrameCount++;
    g_PuniRetraceCount = retrace;
}

// The same step with the frame counter last: the branch of UpdatePuniCallback where the player
// moved (main keeps the two branches apart by this order).
static inline void AdvanceRetraceCountersMoved() {
    f32 retrace = g_PuniRetraceCount + 1.0f;
    if (retrace >= 99999.0f) {
        retrace += -99999.0f;
    }
    g_PuniFrame++;
    g_PuniRetraceCount = retrace;
    wld::fld::sentai::puni::g_FrameCount++;
}

// Returns the territory spacing multiplier based on active puni count and intro state.
static inline f32 GetTerritoryScale(s32 count, bool allowRival) {
    if (count == 0) {
        if (allowRival && strcmp(pouch::g_PouchData->mapName.c_str(), "mri_01") == 0) {
            wld::fld::player::StopWait* stop = wld::fld::g_Manager->m_PlayerManager->find("mario")->m_StopWait.get();
            if (stop->isStop()) {
                return strcmp(stop->name.c_str(), "rival_nakama") == 0 ? 1.5f : 1.0f;
            }
        }
        return 1.0f;
    }
    if (count < 12) {
        return 1.5f;
    }
    if (count < 21) {
        return 1.4f;
    }
    if (count < 41) {
        return 1.3f;
    }
    if (count < 61) {
        return 1.2f;
    }
    if (count < 81) {
        return 1.1f;
    }
    return 1.0f;
}

// The way from `to` to `from` as a unit vector; two characters in one place part along +X, as if one
// apart.
static inline math::Vec3 CalcRepelDir(const math::Vec3& from, const math::Vec3& to, f32& dist) {
    math::Vec3 dir;
    dir = from - to;
    if (SafeLength(dir) == 0.0f) {
        dir.set_x(1.0f);
        dist = 1.0f;
    }
    dir.Normalize();
    math::Vec3 unit;
    unit = dir;
    return unit;
}

// The modes a character keeps the plain spacing in.
static inline bool IsPlainTerritoryMode(s32 mode) {
    switch (mode) {
    case PUNI_MODE_HAGURE:
    case PUNI_MODE_TRAP:
    case PUNI_MODE_CUSTOM:
        return true;
    default:
        return false;
    }
}

// Whether a character waits for the other frame: they take turns by their number's parity.
static inline bool IsOtherTurn(u32 frame, s32 index) {
    if ((frame & 1) && !(index & 1)) {
        return true;
    }
    return !(frame & 1) && (index & 1);
}

// How far a character moves away in a frame from one at `dist` of the `range` it wants free.
static inline f32 HanareSpeed(f32 range, f32 dist) {
    return ((range - dist) / range) * PUNI_HANARE_SPEED * PUNI_HANARE_SPEEDDOWN_RATE +
           PUNI_HANARE_SPEED * (1.0f - PUNI_HANARE_SPEEDDOWN_RATE);
}

// Ends a frame of UpdateTerritory for `cur`: whether it parted, and the speed limit.
static inline void LimitTerritoryVelocity(Puni* cur) {
    if ((cur->m_Flags & (PUNI_FLAG_Active | PUNI_FLAG_Option)) != (PUNI_FLAG_Active | PUNI_FLAG_Option)) {
        return;
    }
    if (!(cur->m_Flags & PUNI_FLAG_OptHanareOff)) {
        cur->m_Flags &= ~PUNI_FLAG_OptHanare;
    }
    if (SafeLength(cur->m_Velocity) >= PUNI_MAXMAX_SPEED) {
        math::Vec3 dir = math::Vec3Static::Normalize(cur->m_Velocity);
        dir._v = nn::util::neon::VectorZeroW(dir._v);
        cur->m_Velocity = dir * PUNI_MAXMAX_SPEED;
    }
}

// Rebuilds the lines and keeps the characters apart, outside the battle area (110 of them).
// External and called once: it is inlined at the link, after the unit's own passes, which decides main's
// loop pointers and the two copies of g_Punis it keeps.
void UpdateTerritory() {
    wld::fld::g_Manager->m_PuniManager->buildLines();
    u32 frame = g_PuniFrame;
    s32 puniCount = *reinterpret_cast<s32*>(g_PuniSystem->pad_848);
    s32 maxNow = pouch::g_Switch->getGsw("GSW_MRI_PUNI_MAX_NOW");
    f32 scale = GetTerritoryScale(puniCount, true);

    Puni* cur = g_Punis;
    s32 i = 0;
    for (; cur <= &g_Punis[109]; cur++, i++) {
        // Main keeps the scale of 1 for the characters after this one too.
        if (IsPlainTerritoryMode(cur->m_Mode)) {
            scale = 1.0f;
        }
        cur->m_Flags &= ~PUNI_FLAG_OptHanareOff;
        if ((cur->m_Flags & (PUNI_FLAG_Active | PUNI_FLAG_Option)) !=
            (PUNI_FLAG_Active | PUNI_FLAG_Option)) {
            continue;
        }
        if (cur->m_Mode != PUNI_MODE_MASS && maxNow <= 11 &&
            cur != g_Punis->m_Follower && cur != g_Punis->m_Target) {
            if (((frame & 1) && !(i & 1))) {
                continue;
            }
            if ((!(frame & 1) && (i & 1))) {
                continue;
            }
        }
        if (cur->m_Mode == PUNI_MODE_ENTER || cur->m_Mode == PUNI_MODE_EXIT) {
            scale = 1.0f;
        }
        s32 j = 0;
        for (Puni* other = g_Punis; other <= &g_Punis[109]; other++, j++) {
            if ((other->m_Flags & (PUNI_FLAG_Active | PUNI_FLAG_Option)) !=
                    (PUNI_FLAG_Active | PUNI_FLAG_Option) ||
                other == cur) {
                continue;
            }
            if (other == cur->m_Leader || other->m_Leader == cur) {
                continue;
            }
            if (maxNow >= 12) {
                if (((frame & 1) && !(j & 1))) {
                    continue;
                }
                if ((!(frame & 1) && (j & 1))) {
                    continue;
                }
            }
            f32 dist = ((cur->m_Pos + cur->m_Velocity) - (other->m_Pos + other->m_Velocity)).Length();
            if (isnan(dist)) {
                dist = 0.0f;
            }
            f32 range = cur->m_Weight + (cur->m_Height + scale * (cur->m_Radius + other->m_Radius));
            f32 near = scale * (cur->m_Radius + other->m_Radius);
            if (other->m_Flags2 & PUNI_FLAG2_Dokan) {
                if (!(dist < near)) {
                    continue;
                }
                math::Vec3 dir = CalcRepelDir(cur->m_Pos, other->m_Pos, dist);
                dir.set_y(0.0f);
                f32 speed = near - dist;
                math::Vec3 push;
                push = dir * speed;
                cur->m_Velocity = cur->m_Velocity + push;
            } else {
                if (!(dist <= range)) {
                    continue;
                }
                if (dist < range - cur->m_Height) {
                    cur->m_Flags |= PUNI_FLAG_OptHanareOff;
                }
                if (!(cur->m_Flags & PUNI_FLAG_OptHanare)) {
                    if (!(dist < scale * (cur->m_Radius + other->m_Radius))) {
                        continue;
                    }
                    cur->m_Flags |= PUNI_FLAG_OptHanare;
                }
                cur->m_Rolling = false;
                other->m_Rolling = false;
                math::Vec3 dir = CalcRepelDir(cur->m_Pos, other->m_Pos, dist);
                dir.set_y(0.0f);
                f32 speed = HanareSpeed(range, dist);
                math::Vec3 push;
                push = dir * speed;
                cur->m_Velocity = cur->m_Velocity + push;
            }
        }
    }

    for (Puni* cur = g_Punis; cur <= &g_Punis[109]; cur++) {
        LimitTerritoryVelocity(cur);
    }
}

// The same in the battle area: the punis (the first 110) and the jabbies part among themselves, both
// of a pair moving.
void UpdateTerritoryBattle() {
    wld::fld::g_Manager->m_PuniManager->buildLines();
    u32 frame = g_PuniFrame;
    s32 puniCount = *reinterpret_cast<s32*>(g_PuniSystem->pad_848);
    s32 maxNow = pouch::g_Switch->getGsw("GSW_MRI_PUNI_MAX_NOW");
    f32 scale = GetTerritoryScale(puniCount, false);

    s32 i = 0;
    for (Puni* cur = g_Punis; cur < &g_Punis[0xd3]; cur++, i++) {
        if (IsPlainTerritoryMode(cur->m_Mode)) {
            scale = 1.0f;
        }
        cur->m_Flags &= ~PUNI_FLAG_OptHanareOff;
        if ((cur->m_Flags & (PUNI_FLAG_Active | PUNI_FLAG_Option)) !=
            (PUNI_FLAG_Active | PUNI_FLAG_Option)) {
            continue;
        }
        Puni* rangeEnd;
        Puni* rangeStart;
        if (cur < &g_Punis[110]) {
            rangeStart = g_Punis;
            rangeEnd = &g_Punis[109];
        } else {
            rangeStart = &g_Punis[110];
            rangeEnd = &g_Punis[209];
        }
        if (maxNow <= 11 && cur != rangeStart->m_Follower && cur != rangeStart->m_Target) {
            if (((frame & 1) && !(i & 1))) {
                continue;
            }
            if ((!(frame & 1) && (i & 1))) {
                continue;
            }
        }
        if (cur->m_Mode == PUNI_MODE_ENTER || cur->m_Mode == PUNI_MODE_EXIT) {
            scale = 1.0f;
        }
        s32 j = 0;
        for (Puni* other = rangeStart; other <= rangeEnd; other++, j++) {
            if ((other->m_Flags & (PUNI_FLAG_Active | PUNI_FLAG_Option)) !=
                    (PUNI_FLAG_Active | PUNI_FLAG_Option) ||
                other == cur) {
                continue;
            }
            if (other == cur->m_Leader || other->m_Leader == cur) {
                continue;
            }
            if (maxNow >= 12) {
                if (((frame & 1) && !(j & 1))) {
                    continue;
                }
                if ((!(frame & 1) && (j & 1))) {
                    continue;
                }
            }
            f32 dist = (cur->m_Pos - other->m_Pos).Length();
            if (isnan(dist)) {
                dist = 0.0f;
            }
            f32 range = cur->m_Weight + (cur->m_Height + scale * (cur->m_Radius + other->m_Radius));
            f32 near = scale * (cur->m_Radius + other->m_Radius);
            if (other->m_Flags2 & PUNI_FLAG2_Dokan) {
                if (dist < near) {
                    math::Vec3 dir = CalcRepelDir(cur->m_Pos, other->m_Pos, dist);
                    math::Vec3 push;
                    push = dir * (near - dist);
                    cur->m_Velocity = cur->m_Velocity + push;
                }
            } else {
                if (dist <= range) {
                    if (dist < range - cur->m_Height) {
                        cur->m_Flags |= PUNI_FLAG_OptHanareOff;
                    }
                    if (!(cur->m_Flags & PUNI_FLAG_OptHanare)) {
                        if (!(dist < scale * (cur->m_Radius + other->m_Radius))) {
                            continue;
                        }
                        cur->m_Flags |= PUNI_FLAG_OptHanare;
                    }
                    if (g_PuniSystem->m_Attack != 3) {
                        cur->m_Rolling = false;
                        other->m_Rolling = false;
                    }
                    math::Vec3 dir = CalcRepelDir(cur->m_Pos, other->m_Pos, dist);
                    dir.set_y(0.0f);
                    math::Vec3 push;
                    push = dir * (HanareSpeed(range, dist) * 0.5f);
                    cur->m_Velocity = cur->m_Velocity + push;
                    other->m_Velocity = other->m_Velocity - push;
                }
            }
        }
    }

    for (Puni* cur = g_Punis; cur < &g_Punis[0xd3]; cur++) {
        LimitTerritoryVelocity(cur);
    }
}

// FAKE: main passes a 1.0 in s0 too, which GetCloudWindRate does not take.
static inline f32 CloudWindRate(const math::Vec3& pos, f32 rate) {
    return reinterpret_cast<f32 (*)(const math::Vec3&, f32)>(&GetCloudWindRate)(pos, rate);
}

// Steps movement and animations for active characters in [1, End).
template <s32 End>
static inline void MoveAndAnimatePunis() {
    Puni* cur = &g_Punis[1];
    PuniScriptWork::Entry* entry = g_PuniScriptWork.m_Entries;
    for (s32 i = 1; i < End; i++, cur++, entry++) {
        if (cur->m_Flags & PUNI_FLAG_Active) {
            if (!(cur->m_Flags & PUNI_FLAG_NoMove)) {
                cur->m_PrevPos = cur->m_Pos;
                puniMoveMain(cur);
            }
            puniAnimation(cur, reinterpret_cast<PuniPose*>(entry));
        }
    }
}

// The update callback CreatePunis gives every character (0x7100840b30).
// 0x7100840b30
void UpdatePuniCallback(Puni* puni) {
    (void)puni;

    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    Puni* first = static_cast<Puni*>(g_PuniSystem->m_KururinFloor);
    math::Vec3 marioPos = mario->m_Position;
    u32 prevPosChangeCount = s_MarioPosChangeCount;
    u32 posChangeCount = mario->m_PosChangeCount;
    s_MarioPosChangeCount = posChangeCount;

    u32 sysFlags = sys::GetActiveSystemFlags();
    g_PuniTurnEnabledA = (sysFlags & sys::SYSTEM_FLAG_STOP) != 0;
    g_PuniTurnEnabledB = (sysFlags & sys::SYSTEM_FLAG_BERO) == 0;
    g_PuniTurnMario = wld::fld::g_Manager->m_CinemaIsOut;

    const char* mapName = pouch::g_PouchData->mapName.c_str();
    g_PuniLongReach = strcmp(mapName, "mri_01") == 0;
    g_PuniTurnIdle = strcmp(mapName, "mri_03") == 0;
    g_PuniFallCheckA = strcmp(mapName, "mri_05") == 0;
    g_PuniFallCheckB = strcmp(mapName, "mri_06") == 0;
    g_PuniTurnByCameraA = strcmp(mapName, "mri_08") == 0;
    g_PuniTurnByCameraB = strcmp(mapName, "mri_11") == 0;
    g_PuniSpotMap = strcmp(mapName, "mri_12") == 0;
    g_PuniMoveAreaA = strcmp(mapName, "mri_14") == 0;
    g_PuniFallCheckC = strcmp(mapName, "mri_16") == 0;
    g_PuniMoveAreaB = strcmp(mapName, "mri_17") == 0;

    wld::fld::player::StopWait* stopWait = wld::fld::player::g_Manager->find("mario")->m_StopWait.get();
    if (std::string_view(stopWait->name) == "time_bomb" && (stopWait->isStop() || stopWait->request)) {
        g_PuniTurnWin = true;
    } else {
        g_PuniTurnWin = false;
    }

    math::Vec3 floorPos;
    floorPos._v = nn::util::neon::VectorZeroW(marioPos._v);
    // Both branches match the original binary (an identical counter step in each).
    if (posChangeCount == prevPosChangeCount) {
        AdvanceRetraceCounters();
        first->m_Pos = floorPos;
    } else {
        first->m_Pos = floorPos;
        AdvanceRetraceCountersMoved();
    }

    first = static_cast<Puni*>(g_PuniSystem->m_KururinFloor);
    math::Vec3 firstPos = first->m_Pos;
    mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario->m_Flags->action & 2) {
        *reinterpret_cast<f32*>(g_PuniSystem->pad_840) += pouch::g_PouchData->fieldTimeStep;
    } else {
        *reinterpret_cast<f32*>(g_PuniSystem->pad_840) = 0.0f;
    }
    // FAKE: noescape, for puniSound's tail call at the end.
    reinterpret_cast<void (*)(__attribute__((noescape)) const math::Vec3&)>(&puniMapFindbuff)(math::Vec3(first->m_Pos));
    if (g_PuniSystem->m_Attack == 2) {
        puniModeChangeAway();
    } else if (g_PuniSystem->m_Attack == 3) {
        puniModeChangeAttack();
    }

    if (!(g_PuniSystem->m_MapFlags & PUNIGP_FLAG_BATTLEAREA)) {
        Puni* cur = &g_Punis[1];
        for (s32 i = 1; i < 0xd3; i++, cur++) {
            math::Vec3 moved;
            moved = cur->m_Pos - cur->m_PrevPos;
            cur->m_MoveDistance = SafeLength(moved);
        }
    } else {
        s32 i = 1;
        for (Puni* punis = &g_Punis[1]; i < 0xd3; i++, punis++) {
            Puni& cur = *punis;
            math::Vec3 moved;
            moved = cur.m_Pos - cur.m_PrevPos;
            cur.m_MoveDistance = SafeLength(moved);
            if (!(cur.m_Flags & PUNI_FLAG_Active)) {
                continue;
            }
            cur.m_DamageCount = 0;
            cur.m_Flags &= ~(PUNI_FLAG_SyoriEnd | PUNI_FLAG_SyoriReEntry);
            cur.m_Flags2 &= ~PUNI_FLAG2_ENEMY_HIT;
            s_ActivePuni = &cur;
            f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
            if (cur.m_Hp > cur.m_Damage && !(cur.m_MoveDistance > 0.000100000005f) &&
                cur.m_Mode != PUNI_MODE_WIND) {
                if (cur.m_Mode == PUNI_MODE_PIYORI) {
                    cur.m_HpTimer = static_cast<f32>(cur.m_HpCount);
                    continue;
                }
                cur.m_HpTimer -= step;
                if (cur.m_HpTimer <= 0.0f) {
                    if (cur.m_Hp < cur.m_MaxHp) {
                        s32 oldHp = cur.m_Hp;
                        s32 newHp = cur.m_Hp + cur.m_HpAdd;
                        if (newHp > cur.m_MaxHp) {
                            newHp = cur.m_MaxHp;
                        }
                        cur.m_Hp = newHp;
                        if (newHp > oldHp) {
                            cur.m_Flags2 |= PUNI_FLAG2_HPUP;
                            cur.m_HpUpTime = 0;
                        }
                    }
                    cur.m_HpTimer = static_cast<f32>(cur.m_HpCount);
                }
            } else {
                cur.m_HpTimer = static_cast<f32>(cur.m_HpCount);
            }
        }
    }

    if (!(g_PuniSystem->m_MapFlags & PUNIGP_FLAG_BATTLEAREA)) {
        math::Vec3 head = mario->m_SystemCtrl->hammerHeadPos;
        u32 action = mario->m_Flags->action;
        math::Vec3 hammerPos(head.get_x(), head.get_y(), head.get_z());
        Puni* cur = &g_Punis[1];
        for (s32 i = 1; i < 110; i++, cur++) {
            if (!(cur->m_Flags & PUNI_FLAG_Active)) {
                continue;
            }
            cur->m_Wind = 0.0f;
            if (g_PuniSystem->m_WindDisp == 0) {
                cur->m_Wind = CloudWindRate(cur->m_Pos, 1.0f);
            }
            if (action & 2) {
                f32 dist = (cur->m_Pos - hammerPos).Length();
                cur->m_SearchDistance = isnan(dist) ? 0.0f : dist;
            } else {
                cur->m_SearchDistance = 999.0f;
            }
            UpdateMarioDistance(*cur, firstPos);
            UpdatePuniTargets(*cur);
            puniModeMain(cur);
        }
        UpdateTerritory();
    } else {
        for (bool attackPass = true;; attackPass = false) {
            Puni* cur = &g_Punis[1];
            for (s32 i = 1; i < 0xd3; i++, cur++) {
                if (!(cur->m_Flags & PUNI_FLAG_Active)) {
                    continue;
                }
                if (attackPass) {
                    if (cur->m_Mode != PUNI_MODE_ATTACK) {
                        continue;
                    }
                } else if (cur->m_Flags & PUNI_FLAG_SyoriEnd) {
                    continue;
                }
                cur->m_Flags |= PUNI_FLAG_SyoriEnd;
                if (cur->m_Flags & PUNI_FLAG_SyoriReEntry) {
                    puniModeMain(cur);
                    continue;
                }
                cur->m_Flags |= PUNI_FLAG_SyoriReEntry;
                if (cur->m_Flags2 & PUNI_FLAG2_DeadTrg) {
                    cur->m_Flags2 &= ~PUNI_FLAG2_DeadTrg;
                    cur->m_SubMode = 0;
                    cur->m_Mode = PUNI_MODE_DEAD;
                }
                cur->m_Wind = 0.0f;
                if (g_PuniSystem->m_WindDisp == 0) {
                    cur->m_Wind = CloudWindRate(cur->m_Pos, 1.0f);
                }
                if (g_PuniSystem->m_Attack == 3 && cur->m_Random >= DUMMY_NUM &&
                    cur->m_Mode != PUNI_MODE_DAMAGE && cur->m_Mode != PUNI_MODE_DAMAGE_POSE &&
                    cur->m_Mode != PUNI_MODE_DEAD && (mario->m_Flags->action & 2) &&
                    *reinterpret_cast<f32*>(g_PuniSystem->pad_840) > 10.0f) {
                    f32 angle = fmodf(mario->m_Dir - 90.0f + wld::GetCamDir(), 360.0f);
                    if (isnan(angle)) {
                        angle = 0.0f;
                    }
                    if (angle < 0.0f) {
                        angle += 360.0f;
                        if (angle >= 360.0f) {
                            angle = 0.0f;
                        }
                    }
                    f32 rad = (angle * 6.2831855f) / 360.0f;
                    f32 tx = firstPos.get_x() + 3.5f * nn::util::SinEst(rad);
                    f32 tz = firstPos.get_z() + -3.5f * nn::util::CosEst(rad);
                    f32 px = cur->m_Pos.get_x();
                    f32 pz = cur->m_Pos.get_z();
                    f32 dx = tx - px;
                    f32 dz = tz - pz;
                    if (sqrtf(dx * dx + dz * dz) < 3.5f) {
                        cur->m_Mode = PUNI_MODE_PIYORI;
                        cur->m_Roll = 0.0f;
                        cur->m_RollScale = 0.0f;
                        cur->m_RollSpeed = 0.0f;
                        // FAKE: the zero velocity stored as two 64-bit halves, for main's registers.
                        *reinterpret_cast<uint64x2_t*>(&cur->m_Velocity) = vdupq_n_u64(0);
                        cur->m_SubMode = 0;
                        *reinterpret_cast<f32*>(g_PuniSystem->pad_840) = -100.0f;
                    }
                }
                UpdateMarioDistance(*cur, firstPos);
                UpdatePuniTargets(*cur);
                puniModeMain(cur);
            }
            if (!attackPass) {
                break;
            }
        }
        UpdateTerritoryBattle();
    }

    if (!(g_PuniSystem->m_MapFlags & PUNIGP_FLAG_BATTLEAREA)) {
        MoveAndAnimatePunis<110>();
    } else {
        MoveAndAnimatePunis<0xd3>();
    }

    if (g_PuniSystem->m_Attack == 2 && *reinterpret_cast<s32*>(g_PuniSystem->pad_764) == 2) {
        g_PuniSystem->m_Attack = 0;
    }
    *reinterpret_cast<s32*>(g_PuniSystem->pad_764) = g_PuniSystem->m_Attack;
    puniSound();
}

// 0x7100842850
void InitPuniMemory() {
    g_PuniSystem = static_cast<PuniSystem*>(g_ScriptAllocator.Allocate(sizeof(PuniSystem), 0x20));
    std::memset(g_PuniSystem, 0, sizeof(PuniSystem));
    g_PuniSystem->m_FollowSe.Invalidate();
    g_PuniSystem->m_DokanSe.Invalidate();
    g_PuniSystem->m_SurpriseSe.Invalidate();
    g_PuniSystem->m_Talk1Event.reset();
    g_PuniSystem->m_Talk2Event.reset();
    g_Punis = static_cast<Puni*>(g_ScriptAllocator.Allocate(0xd3 * sizeof(Puni), 0x20));
    for (s32 i = 0; i < 0xd3; i++) {
        new (&g_Punis[i]) Puni();
    }
    g_PuniTexEntries = static_cast<PuniTexEntry*>(g_ScriptAllocator.Allocate(200 * sizeof(PuniTexEntry), 0x20));
    new (g_PuniTexEntries) PuniTexEntry[200]();
    g_SwitchWork = static_cast<SwitchWork*>(g_ScriptAllocator.Allocate(sizeof(SwitchWork), 0x20));
    new (g_SwitchWork) SwitchWork();
}

// The init callback CreatePunis gives every character (0x7100842a50).
// 0x7100842a50
void InitPuniCallback(Puni* puni) {
    (void)puni;
    PuniScriptWork::Entry* pe = g_PuniScriptWork.m_Entries;
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    const char* mapName = pouch::g_PouchData->mapName.c_str();
    g_PuniFallCheckA = strcmp(mapName, "mri_05") == 0;
    g_PuniSpotMap = strcmp(mapName, "mri_12") == 0;

    s32 seed = static_cast<s32>(RandRange(0.0f, 100000000.0f));
    g_PuniSystem->m_RandA = static_cast<s32>(pouch::g_PouchData->fieldTime) + seed + 0x3a3b01f9;
    g_PuniSystem->m_RandB = 0x21708331;
    Puni* punis = g_Punis;
    g_PuniSystem->m_KururinFloor = punis;
    punis[0].m_Flags |= 0x180404;
    math::Vec3 pos(mario->m_Position);
    punis[0].m_Pos = pos;

    punis[0].m_PrevPos = pos;

    s_MarioPosChangeCount = mario->m_PosChangeCount;
    punis[0].m_Radius = 1.0f;
    punis[0].m_Random = 0;
    punis[0].m_Side = 0;
    punis[0].m_Mode = 0x22;
    Puni* pp = &punis[1];
    for (s32 i = 1; i < 0xd3; i++, pp++, pe++) {
        Puni& cur = *pp;
        PuniScriptWork::Entry& entry = *pe;
        *reinterpret_cast<u64*>(&entry) = 3;
        { math::Mtx43* m = entry.m_Matrix; *m = math::Mtx43::Identity(); }
        reinterpret_cast<math::Vec3&>(entry.m_Matrix->_m.val[3]).set_x(0.0f);
        reinterpret_cast<math::Vec3&>(entry.m_Matrix->_m.val[3]).set_y(-1000.0f);
        reinterpret_cast<math::Vec3&>(entry.m_Matrix->_m.val[3]).set_z(0.0f);
        entry.m_RotY = 0.0f;
        cur.m_AttackRange = 1.0f;
        cur.m_Random = i;
        // FAKE: the three volatile stores, and the addresses of 0x70, m_Flags and m_Side taken before
        // the store ahead of them.
        u32& zero70 = *reinterpret_cast<u32*>(reinterpret_cast<u8*>(&cur) + 0x70);
        *const_cast<PuniModel* volatile*>(&cur.m_Model) = reinterpret_cast<PuniModel*>(&entry);
        cur.m_Dir = 0.0f;
        *reinterpret_cast<u32*>(reinterpret_cast<u8*>(&cur) + 0xc0) = 0;
        *reinterpret_cast<u32*>(reinterpret_cast<u8*>(&cur) + 0x7c) = 0;
        zero70 = 0;
        cur.m_Scale = 1.0f;
        cur.m_RollScale = 0.0f;
        u32& flags = cur.m_Flags;
        // FAKE: a volatile access, so that it stays where it is.
        *reinterpret_cast<volatile u32*>(reinterpret_cast<u8*>(&cur) + 0x78) = 0;
        flags = 0;
        s32& side = cur.m_Side;
        *const_cast<volatile f32*>(&cur.m_RollSpeed) = 0.0f;
        side = -1;
        cur.m_Speed = 0.3f;
        if (g_PuniFallCheckA && i <= 0x66) {
            wld::fld::mobj::EntryParam param;
            param.pos[1] = 0.0f;
            param.rot[1] = 0.0f;
            param.pos[0] = 0.0f;
            param.rot[0] = 0.0f;
            param.pos[2] = 0.0f;
            param.rot[2] = 0.0f;
            param.words[0] = -1;
            param.index = -1;
            param.words[1] = -1;
            param.kind = "Mobj_BubbleSoap";
            param.extra = 0;
            param.pad_40 = false;
            param.dispos = nullptr;
            param.isAobj = false;
            param.name = "Mobj_BubbleSoap";
            wld::fld::mobj::Manager* mobjMgr = wld::fld::g_Manager->m_MobjManager;
            wld::fld::mobj::Mobj* mobj = new (mobjMgr->m_MobjAlloc.Alloc()) wld::fld::mobj::Mobj(mobjMgr);
            mobj->init(param);
            mobjMgr->m_ChrList.push_back(*mobj);
            ::util::HandlePtr* ho = nullptr;
            u64 hs = 0;
            u32 hi = ::util::HANDLE_INDEX_NONE;
            u32 ht = ::util::HANDLE_TYPE_NONE;
            {
                ::util::HandlePtr* p = static_cast<wld::chr::Chr*>(mobj);
                if (p != nullptr) {
                    u32 index = p->m_Index;
                    if (index != ::util::HANDLE_INDEX_NONE) {
                        ::util::HandleSlot& slot = ::util::g_HandleSlots[p->m_Type][index];
                        if (slot.object == p) {
                            hi = index;
                            hs = slot.serial;
                            ht = p->m_Type;
                            ho = p;
                        }
                    }
                }
            }
            cur.m_Chr.m_Serial = hs;
            cur.m_Chr.m_Index = hi;
            cur.m_Chr.m_Type = ht;
            cur.m_Chr.m_Object = ho;
            // FAKE: keeps a Handle<Chr> temporary in the unit.
            { wld::Handle<wld::chr::Chr> keep; }
            if (wld::chr::Chr* chr = cur.m_Chr.get()) {
                chr->hide();
                cur.m_Chr->m_ModelLoads.m_Model.operator->()->disableSoundSignal(true, true);
                wld::chr::Chr* c = cur.m_Chr.operator->();
                c->m_HitShape->enabled = false;
                c->setCheckToHitMap(false);
                if (cur.m_Random == 4) {
                    cur.m_Chr->m_Scale = cur.m_Chr->m_Scale * 1.4f;
                } else {
                    cur.m_Chr->m_Scale = cur.m_Chr->m_Scale * 1.1f;
                }
            }
        }
    }

    g_PuniSystem->m_PuniNumDisp = 1;
    g_PuniSystem->m_PuniNumAlpha = 0xff;
    g_PuniSystem->m_FollowSeWait = 0.0f;
    *reinterpret_cast<u32*>(g_PuniSystem->pad_848) = 0;
    g_PuniSystem->m_PuniNumMode = 0;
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
        // FAKE: the annotation hides `&puni.m_Flags2` from the optimiser.
        u32* flags2Ptr = reinterpret_cast<u32*>(__builtin_annotation(reinterpret_cast<u64>(&puni.m_Flags2), "fake"));
        u32 flags2 = *flags2Ptr;
        const u8* posAddr = reinterpret_cast<const u8*>(
            __builtin_annotation(reinterpret_cast<u64>(flags2Ptr) + 0x44, "fake"));
        if (flags2 & PUNI_FLAG2_HPUP) {
            if (puni.m_HpUpTime++ >= 30) {
                puni.m_HpUpTime = 0;
                flags2 &= ~PUNI_FLAG2_HPUP;
                *flags2Ptr = flags2;
            }
        }
        if (flags2 & PUNI_FLAG2_PIYOPIYO) {
            eft::Effect* effect;
            if (!puni.m_Effect.isValid()) {
                eft::Handle h = eft::g_Manager->entry(
                    "Eff_chTGE_FLD_Star", math::Vec3(0.0f, -1000.0f, 0.0f), nn::util::Vector3f::ConstantZero, 1.0f, false);
                // FAKE: the annotation hides `&puni.m_Effect` from the optimiser.
                eft::Handle* effPtr =
                    reinterpret_cast<eft::Handle*>(__builtin_annotation(reinterpret_cast<u64>(&puni.m_Effect), "fake"));
                effPtr->assignInPieces(h);
                effect = *reinterpret_cast<eft::Effect* volatile*>(&puni.m_Effect.m_Effect);
                if (effect == nullptr || effect->m_Id != puni.m_Effect.m_Id) {
                    continue;
                }
            } else {
                effect = puni.m_Effect.m_Effect;
            }
            // Every emitter of the effect is moved to the character's position, one higher.
            if (effect->m_EmitterCount != 0) {
                math::Vec3 top = math::Vec3(0.0f, 1.0f, 0.0f) + *reinterpret_cast<const math::Vec3*>(posAddr);
                for (u32 j = 0; j < static_cast<u32>(effect->m_EmitterCount); j++) {
                    s32 index = j;
                    if (effect->m_EmitterCount > index && effect->m_Emitters[index] != nullptr) {
                        effect->m_Emitters[index]->m_Translate->set(top);
                    }
                }
            }
        } else {
            if (puni.m_Effect.isValid()) {
                eft::g_Manager->killEffect(puni.m_Effect.m_Effect);
                puni.m_Effect.m_Effect = nullptr;
            }
        }
    }
}

// Whether (`x`, `z`) is in both the square of half-size `size` around (35, 0) and the same
// square turned by 45 degrees (0x7100843430). The callers test
// the whole register, so the result is not a bool.
// 0x7100843430
s32 IsInCrossArea(f32 size, f32 x, f32 z) {
    bool inX1 = !(35.0f - size > x);
    bool inX2 = !(size + 35.0f < x);
    bool inX = inX2 & inX1;
    bool inZ1 = !(0.0f - size > z);
    bool inZ2 = !(size + 0.0f < z);
    bool inZ = inZ2 & inZ1;
    f32 dx = x - 35.0f;
    f32 angle = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180 * 45.0f;
    f32 s = sinf(angle);
    f32 c = cosf(angle);
    f32 rx = dx * c - s * z;
    f32 rz = dx * s + c * z;
    rx += 35.0f;
    rz += 0.0f;
    bool inRotX1 = !(35.0f - size > rx);
    bool inRotX2 = !(size + 35.0f < rx);
    bool inRotX = inRotX2 & inRotX1;
    bool inRotZ1 = !(0.0f - size > rz);
    bool inRotZ2 = !(size + 0.0f < rz);
    bool inRotZ = inRotZ2 & inRotZ1;
    bool inRot = inRotZ & inRotX;
    bool res = inRot && inZ;
    return res && inX;
}

// `numbers` is 64-bit in main (`mov x19, x1`).
// 0x71008432a0
void DispPuniNum(s32 kind, u64 numbers) {
    (void)kind;
    if (std::strcmp(pouch::g_PouchData->mapName.c_str(), shop::g_ShopMapName) == 0 &&
        shop::g_ShopWork.m_Flags != 0) {
        return;
    }

    s32 max = numbers & 0xffff;
    s32 next = static_cast<s32>(numbers) >> 16;
    s32 mode = g_PuniSystem->m_PuniNumMode;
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
        count = next;
        *reinterpret_cast<s32*>(g_PuniSystem->pad_848) = count;
    }
    ui::g_Manager->m_PuniCounter->dispNum(count, max, change);
}

}  // namespace mri
