// The core of the Great Tree's puni system (unit unknown/710083ebf0; the file name is not known):
// the lines the punis walk in, the per-map floor checks for mri_01 ... mri_17, the memory of the
// system and the callbacks wld::fld::sentai::puni drives each character with. The unit includes
// wld/fld/map/mri.h, so its static initialiser (0x7100843560) builds the header's name table.
// Names are invented (docs/NAME_PROVENANCE.md).

#include <math.h>

#include "eft/manager.h"
#include "nn/util/util_MathEst.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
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
    // TODO: PUNI_MODE_PARENT (joins the squad manager's list, or starts the jump to its leader),
    // and the other modes (0x710083f170, 1592 bytes; not drafted further).
    default:
        break;
    }
}

// Moves `puni` by its mode (turns it, or moves it against the map with the squad manager),
// then checks the floors of the map (0x710083f7b0).
// 0x710083f7b0
void puniMoveMain(Puni* puni) {
    // TODO: the turns towards Mario of the jumping modes (0x710083f7b0, 1276 bytes).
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
    default:
        // TODO: modes 4, 5, 6, 9, 0xe, 0xf, 0x1e-0x21 move with
        // wld::fld::sentai::puni::Manager::move.
        break;
    }
    puniMapCheck(puni);
}

// The floors of the current map that move the punis: GSWF_MRI_09_YUKA00, GSWF_MRI_12_YUKA00,
// GSWF_MRI_17_YUKA00 and the turning cross of mri_?? (IsInCrossArea) (0x710083fcb0).
// 0x710083fcb0
void puniMapCheck(Puni* puni) {
    // TODO: not drafted (0x710083fcb0, 3708 bytes).
    (void)puni;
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

// The init callback CreatePunis gives every character (0x7100842a50).
// 0x7100842a50
void InitPuniCallback(Puni* puni) {
    // TODO: not drafted (0x7100842a50, 1388 bytes).
    (void)puni;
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
    bool inX = (35.0f - size <= x) & (x <= size + 35.0f);
    bool inZ = (0.0f - size <= z) & (z <= size + 0.0f);
    f32 angle = nn::util::FloatPi / nn::util::detail::FloatDegree180 * 45.0f;
    f32 s = sinf(angle);
    f32 c = cosf(angle);
    f32 rx = (x - 35.0f) * c - s * z + 35.0f;
    f32 rz = (x - 35.0f) * s + c * z + 0.0f;
    bool inRotX = (35.0f - size <= rx) & (rx <= size + 35.0f);
    bool inRotZ = (0.0f - size <= rz) & (rz <= size + 0.0f);
    return inRotX & inRotZ & inZ & inX;
}

// Shows the puni counter of the HUD with the numbers `numbers` (the count in the high half,
// the maximum in the low) (0x71008432a0; `kind` is 8 from DispInfoSub).
// 0x71008432a0
void DispPuniNum(s32 kind, u32 numbers) {
    // TODO: not on the map pair the GOT slots 0x7100f0e5d0 (a map name, compared with the pouch's
    // map name at 0x4830) and 0x7100f0e5d8 (an s16) name; the HUD at 0x7100f0c3d8 + 0x90
    // (0x71009a1884) takes the count held over PuniSystem + 0x844 frames, the maximum and
    // whether Mario is in his hammer or spin state.
    (void)kind;
    (void)numbers;
}

}  // namespace mri
