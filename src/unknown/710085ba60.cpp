// The battle modes of the punis and jabbis: the attack on the nearest opponent (PUNI_MODE_ATTACK),
// the rebound from a hit (PUNI_MODE_DAMAGE), the fall of a burst bubble (PUNI_MODE_DAMAGE_POSE),
// the dizzy spell (PUNI_MODE_PIYORI), the flight and recovery of the weak (PUNI_MODE_ESCAPE,
// PUNI_MODE_RECOVER) and the defeat (PUNI_MODE_DEAD).

#include <algorithm>
#include <cmath>
#include <random>

#include "eft/manager.h"
#include "nn/util/util_VectorZeroW.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/chr/chr.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/sentai/puni/manager.h"

namespace mri {

// The wind takes `puni`: it keeps the mode it had and turns with the turning floor; `reset` stops
// its motion first.
static inline void StartWind(Puni* puni, bool reset = false) {
    puni->m_PrevMode = puni->m_Mode;
    if (reset) {
        ResetPuni(puni);
    }
    puni->m_Floor = g_PuniSystem->m_KururinFloor;
    puni->m_Mode = PUNI_MODE_WIND;
    if (!(puni->m_Flags & PUNI_FLAG_ChibiToge)) {
        puni->m_WindSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_Voice1", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                                          puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    puni->m_SubMode = 0;
}

// The life left in percent.
static inline s32 HpRate(const Puni* puni) {
    return puni->m_MaxHp != 0 ? puni->m_Hp * 100 / puni->m_MaxHp : 0;
}

// Whether `other` can be fought: out, not beaten, and not hit, blown or knocked down.
static inline bool IsFightable(const Puni& other) {
    if ((other.m_Flags & (PUNI_FLAG_Active | PUNI_FLAG_Dead)) != PUNI_FLAG_Active) {
        return false;
    }
    return other.m_Mode != PUNI_MODE_DAMAGE && other.m_Mode != PUNI_MODE_DAMAGE_POSE &&
           other.m_Mode != PUNI_MODE_WIND;
}

// The nearest of the `count` characters from `first` that `puni` can fight, within reach on the
// XZ plane, or null (puniModeChangeAttack's search, 71008524e0.cpp).
static inline Puni* SearchBattle(Puni* puni, Puni* first, s32 count) {
    f32 nearest = PUNI_BATTLE_SEARCH_MAX;
    Puni* found = nullptr;
    Puni* other = first;
    for (s32 i = 0; i < count; i++, other++) {
        if (!IsFightable(*other)) {
            continue;
        }
        f32 distance = (math::Vec3(puni->m_Pos.get_x(), 0.0f, puni->m_Pos.get_z()) -
                        math::Vec3(other->m_Pos.get_x(), 0.0f, other->m_Pos.get_z())).Length();
        if (isnan(distance)) {
            distance = 0.0f;
        }
        // FAKE: branch weight (docs/FAKES.md, as in puniModeChangeAttack).
        if (__builtin_expect(distance < nearest, 0)) {
            nearest = distance;
            found = other;
        }
    }
    if (!(nearest < PUNI_BATTLE_SEARCH_MAX)) {
        return nullptr;
    }
    return found;
}

// The nearest character of the other side on the XZ plane, searched for one character in four each
// frame (by its number); the others keep the last one.
static inline Puni* SearchOpponent(Puni* puni) {
    if (((puni->m_Random ^ static_cast<u32>(g_PuniRetraceCount)) & 3) != 0) {
        return puni->m_Opponent;
    }
    // The same search as puniModeChangeAttack's (71008524e0.cpp).
    Puni* found;
    if (puni->m_Flags & PUNI_FLAG_Mikata) {
        found = SearchBattle(puni, &PuniNo(TEKI_NUM), TEKI_KAZU);
    } else {
        found = SearchBattle(puni, &PuniNo(MIKATA_NUM), MIKATA_KAZU);
    }
    puni->m_Opponent = found;
    return found;
}

// The voice of `puni` named `kind` (Rebound, Down): the guide, her sister, the small jabbi and the
// rival have their own, the punis and the jabbis one each; the dummies have none.
static inline void PlayVoice(Puni* puni, const char* pni, const char* pnig, const char* pnis, const char* tget,
                             const char* pnir, const char* tge) {
    s32 no = puni->m_Random;
    if (no < DUMMY_NUM) {
        if (!(puni->m_Flags & PUNI_FLAG_Active)) {
            return;
        }
        if (no >= PUNI_NUM) {
            snd::se::PlayPos("", pni, puni->m_Pos.get_x(), puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                             0.0f, 1.0f);
        } else if (no == GUIDE_NUM) {
            snd::se::PlayPos("", pnig, puni->m_Pos.get_x(), puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                             0.0f, 1.0f);
        } else if (no == GUIDESIS_NUM) {
            snd::se::PlayPos("", pnis, puni->m_Pos.get_x(), puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                             0.0f, 1.0f);
        } else if (no == CHIBITOGE_NUM) {
            snd::se::PlayPos("", tget, puni->m_Pos.get_x(), puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                             0.0f, 1.0f);
        } else if (no == RIVAL_NUM) {
            snd::se::PlayPos("", pnir, puni->m_Pos.get_x(), puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                             0.0f, 1.0f);
        }
    } else if (no >= TOGE_NUM) {
        if (!(puni->m_Flags & PUNI_FLAG_Active)) {
            return;
        }
        snd::se::PlayPos("", tge, puni->m_Pos.get_x(), puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                         0.0f, 1.0f);
    }
}

// 0x710085ba60
void puniModeAttack(Puni* puni) {
    if (puni->m_SubMode != 1) {
        if (puni->m_SubMode != 0) {
            return;
        }
        puni->m_Anim = POSE_WLK2_NUM;
        puni->m_SubMode = 1;
    }
    if (puni->m_Wind > 10.0f) {
        StartWind(puni, true);
        return;
    }
    Puni* target = SearchOpponent(puni);
    if (target == nullptr) {
        return;
    }
    // Assigned rather than initialised, here and below: Vec3::operator= clears the w lane (main's
    // `mov v.s[3], wzr` after the difference, the normalised direction and the step).
    math::Vec3 offset;
    offset = target->m_Pos - puni->m_Pos;
    f32 dist = (math::Vec3::Zero() - offset).Length();
    if (std::isnan(dist)) {
        dist = 0.0f;
    }
    if (!(dist > puni->m_Opponent->m_AttackRange)) {
        puniParaAttack(puni, puni->m_Opponent);
        return;
    }
    math::Vec3 dir = offset;
    dir.Normalize();
    offset = dir;
    puni->m_Speed = PUNI_WALK_MAX_SPEED;
    offset.set_y(0.0f);
    math::Vec3 step;
    step = offset * PUNI_WALK_SPEED;
    puni->m_Velocity = puni->m_Velocity + step;
}

// The segment test in its own function: inlined, its segment's slot comes first in the frame,
// as in main.
static bool CheckMoveSegment(Puni* puni, CollisionResult* result) {
    CollisionSegment segment;
    math::Vec3 end;
    end = puni->m_Pos + puni->m_Velocity;
    segment.m_Start = puni->m_Pos;
    // FAKE: stored twice for main's doubled w clear (docs/FAKES.md).
    segment.m_End = end;
    segment.m_End = end;
    return g_CollisionScene->checkSegment(result, segment, nullptr, COLLISION_MASK_FLOOR);
}

// 0x710085be80
void puniModeDamage(Puni* puni) {
    switch (puni->m_SubMode) {
    case 0:
        // PlayVoice written out: inlined, its Fade temporaries get lifetimes and share slots, where
        // main gives each of the eight its own.
        {
            s32 no = puni->m_Random;
            if (no < DUMMY_NUM) {
                if (!(puni->m_Flags & PUNI_FLAG_Active)) {
                    return;
                }
                if (no >= PUNI_NUM) {
                    snd::se::PlayPos("", "SE_EVT_mri_PuniToge_PNI_Rebound", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                                     puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                } else if (no == GUIDE_NUM) {
                    snd::se::PlayPos("", "SE_EVT_mri_PuniToge_PNIG_Rebound", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                                     puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                } else if (no == GUIDESIS_NUM) {
                    snd::se::PlayPos("", "SE_EVT_mri_PuniToge_PNIS_Rebound", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                                     puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                } else if (no == CHIBITOGE_NUM) {
                    snd::se::PlayPos("", "SE_EVT_mri_PuniToge_TGET_Rebound", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                                     puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                } else if (no == RIVAL_NUM) {
                    snd::se::PlayPos("", "SE_EVT_mri_PuniToge_PNIR_Rebound", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                                     puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                }
            } else if (no >= TOGE_NUM) {
                if (!(puni->m_Flags & PUNI_FLAG_Active)) {
                    return;
                }
                snd::se::PlayPos("", "SE_EVT_mri_PuniToge_TGE_Rebound", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                                 puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }
        if (g_PuniSystem->m_FightSeCount1++ < 6) {
            snd::se::PlayPos("", "SFX_STG2_FIGHT_TOGE1", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                             puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
        puni->m_SubMode = 1;
        break;
    case 1:
        if (g_PuniSystem->m_FightSeCount2++ < 6) {
            snd::se::PlayPos("", "SFX_STG2_FIGHT_TOGE2", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                             puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
        if (puni->m_Hp <= puni->m_Damage) {
            puni->m_HitCount = 10;  // a beaten character bounces off the walls ten times
        }
        puni->m_SubMode = 2;
        // fallthrough
    case 2: {
        math::Vec3 dir;
        f32 ySpeed;
        if (puni->m_HitCount > 0) {
            // Bounced between the front and the back of the field, lower the farther from z 5.
            f32 z = puni->m_Pos.get_z();
            f32 height = (16.0f - std::fabs(z - 5.0f)) * 0.0625f;
            static_cast<nn::util::Vector3f&>(dir) = z < 5.0f ? math::Vec3(0.0f, 0.0f, -1.0f) : math::Vec3(0.0f, 0.0f, 1.0f);
            CollisionResult result;
            bool wall = false;
            if (CheckMoveSegment(puni, &result) &&
                !(result.m_Hit.m_Attribute & 8) && static_cast<char>(result.m_Hit.m_Word28) != 'c') {
                wall = !(result.m_Hit.m_Attribute & 0x80000000);
            }
            s32 count = 0;
            if (!(height < std::generate_canonical<f32, 24>(math::g_RandomEngine) * 0.15f + 0.05f) && !wall) {
                count = puni->m_HitCount - 1;
            }
            puni->m_HitCount = count;
            ySpeed = std::fmin(height * 3.0f, 1.0f) * 0.5f;
        } else {
            // Thrown back from the opponent.
            math::Vec3 offset;
            offset = puni->m_Pos - puni->m_Opponent->m_Pos;
            if (math::Vec3Static::Distance(math::Vec3::Zero(), offset) == 0.0f) {
                dir = math::Vec3(0.0f, 0.0f, 0.0f);
            } else {
                math::Normalize(offset, &offset);
                dir = offset;
            }
            dir.set_y(0.0f);
            ySpeed = PUNI_DAMAGE_YSPEED;
        }
        puni->m_YSpeed = ySpeed;
        puni->m_Anim = POSE_DMG_NUM;
        puni->m_Velocity = math::Vec3(nn::util::neon::VectorZeroW((dir * PUNI_DAMAGE_XZSPEED)._v));
        puni->m_SubMode = 3;
        break;
    }
    case 3: {
        f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
        // FAKE: ranks the speed's load level with `step`, so the product keeps its operand order (docs/FAKES.md).
        __builtin_assume(step <= 2.0f);
        f32 y = step * puni->m_YSpeed + puni->m_Pos.get_y();
        puni->m_Pos.set_y(y);
        puni->m_YSpeed += step * -PUNI_DAMAGE_ADD_YSPEED;
        if (!(y <= 0.001f)) {
            return;
        }
        if (puni->m_HitCount > 0) {
            puni->m_Pos.set_y(0.0f);
            puni->m_PrevPos = math::Vec3(puni->m_Pos.get_x(), 0.0f, puni->m_Pos.get_z());
            puni->m_YSpeed = 0.0f;
            puni->m_SubMode = 2;
        } else {
            puni->m_YSpeed = 0.0f;
            puni->m_Flags &= ~PUNI_FLAG_Damage;
            puni->m_Hp -= puni->m_Damage;
            puni->m_Damage = 0;
            puni->m_Pos.set_y(0.0f);
            puni->m_PrevPos = math::Vec3(puni->m_Pos.get_x(), 0.0f, puni->m_Pos.get_z());
            if (puni->m_Hp < 1) {
                puni->m_Hp = 0;
                puni->m_Flags |= PUNI_FLAG_Dead;
                puni->m_Flags2 |= PUNI_FLAG2_DeadTrg;
            }
            if (!(puni->m_Hp * 100 / puni->m_MaxHp > PUNI_DANGER_RATE)) {
                puni->m_Mode = PUNI_MODE_ESCAPE;
                puni->m_Anim = POSE_RUN2_NUM;
            } else {
                puni->m_Mode = PUNI_MODE_NORMAL;
                puni->m_Anim = POSE_NOM2_NUM;
            }
            puni->m_SubMode = 0;
        }
        break;
    }
    default:
        break;
    }
}

// 0x710085c620
void puniModeDamagePose(Puni* puni) {
    switch (puni->m_SubMode) {
    case 0: {
        // The bubble it rides bursts first, if it is shown.
        wld::chr::Chr* chr = puni->m_Chr.get();
        if (chr != nullptr && chr->isVisible()) {
            snd::se::PlayPos("", "SE_EVT_mri_Bubble_Break", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                             puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
            eft::g_Manager->entry("Eff_mri_FLD_Balloon_Break", puni->m_Pos, nn::util::Vector3f::ConstantZero,
                                  1.0f, false);
            StartPuniMode(puni);
            puni->m_Anim = POSE_WON_NUM;
            puni->m_JumpFrame = 0;
            puni->m_ModeWait = 20.0f;
            puni->m_Flags |= PUNI_FLAG_PoseCount;
            puni->m_SubMode = 1;
            return;
        }
    }
        // fallthrough
    case 1:
        puni->m_Velocity = math::Vec3(0.0f, -PUNI_FALL_YSPEED, 0.0f);
        puni->m_YSpeed = 0.0f;
        puni->m_Anim = POSE_DMG_NUM;
        puni->m_SubMode = 2;
        break;
    case 2: {
        puni->m_Velocity.set_y(puni->m_Velocity.get_y() - PUNI_FALL_ADD_YSPEED);
        f32 speed = math::Vec3Static::Distance(math::Vec3Static::Zero(), puni->m_Velocity);
        wld::fld::sentai::puni::Manager* puniManager = wld::fld::g_Manager->m_PuniManager;
        math::Vec3 from;
        from = puni->m_Pos + math::Vec3(0.0f, 0.01f, 0.0f);
        puniManager->fall(puni, from, math::Vec3(0.0f, -1.0f, 0.0f), speed);
        if (puni->m_HitKind[0] == PUNI_HIT_NONE && puni->m_HitKind[1] == PUNI_HIT_NONE) {
            if (!(puni->m_Pos.get_y() <= -PUNI_NONE_PARAM)) {
                return;
            }
            puniReturnHamari(puni);
            puni->m_SubMode = 3;
        } else if (puni->m_HitKind[0] == PUNI_HIT_FLOOR || puni->m_HitKind[1] == PUNI_HIT_FLOOR) {
            puni->m_SubMode = 3;
        } else if (puni->m_HitKind[0] == PUNI_HIT_UPDRAFT || puni->m_HitKind[1] == PUNI_HIT_UPDRAFT) {
            puni->m_SubMode = 3;
        } else if (puni->m_HitKind[0] == PUNI_HIT_WATER || puni->m_HitKind[1] == PUNI_HIT_WATER) {
            eft::g_Manager->entryByMap("Eff_CMN_FLD_Water_Drop", puni->m_Pos, math::Vec3::Zero(), 0.4f, true);
            puni->m_SubMode = 3;
        } else {
            puni->m_SubMode = 3;
        }
        break;
    }
    case 3:
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        break;
    default:
        break;
    }
}

// 0x710085c940
void puniModePiyori(Puni* puni) {
    if (puni->m_Wind > 10.0f) {
        puni->m_PrevMode = puni->m_Mode;
        ResetPuni(puni);
        puni->m_Floor = g_PuniSystem->m_KururinFloor;
        u32 flags = puni->m_Flags;
        puni->m_Flags = flags & ~PUNI_FLAG_Piyori;
        puni->m_Flags2 &= ~PUNI_FLAG2_PIYOPIYO;
        puni->m_Mode = PUNI_MODE_WIND;
        if (!(flags & PUNI_FLAG_ChibiToge)) {
            puni->m_WindSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_Voice1", puni->m_Pos.get_x(),
                                              puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                                              0.0f, 1.0f);
        }
        puni->m_SubMode = 0;
        return;
    }
    switch (puni->m_SubMode) {
    case 0:
        if (puni->m_Flags & PUNI_FLAG_Teki) {
            puni->m_ModeWait = PUNI_PIYORI_TIME;
            puni->m_Anim = 9;  // FIXME: the dizzy motion has no POSE_*_NUM name
            puni->m_Flags |= PUNI_FLAG_Piyori | PUNI_FLAG_Option;
            puni->m_Flags2 |= PUNI_FLAG2_PIYOPIYO;
            puni->m_SubMode = 2;
            return;
        }
        puni->m_SubMode = 5;
        return;
    case 2: {
        f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
        puni->m_ModeWait -= step;
        if (puni->m_ModeWait <= 0.0f) {
            puni->m_Flags &= ~PUNI_FLAG_Piyori;
            puni->m_Flags2 &= ~PUNI_FLAG2_PIYOPIYO;
            puni->m_SubMode = 5;
        }
        return;
    }
    case 5:
        // Back to what it did before, or away when it is weak.
        if (puni->m_PrevMode == PUNI_MODE_PIYORI) {
            if (!(puni->m_Hp * 100 / puni->m_MaxHp > PUNI_DANGER_RATE)) {   // the escape arm first, as main
                puni->m_Mode = PUNI_MODE_ESCAPE;
                puni->m_Anim = POSE_RUN2_NUM;
            } else {
                puni->m_Mode = PUNI_MODE_NORMAL;
                puni->m_Anim = POSE_NOM2_NUM;
            }
        } else {
            puni->m_Mode = puni->m_PrevMode;
            puni->m_Anim = POSE_RUN2_NUM;
            if (puni->m_PrevMode == PUNI_MODE_PARENT_MAIN) {
                puni->m_Mode = PUNI_MODE_PARENT;
            }
        }
        puni->m_SubMode = 0;
        return;
    default:
        return;
    }
}

// 0x710085cb40
void puniModeEscape(Puni* puni) {
    if (puni->m_SubMode != 0) {
        return;
    }
    if (puni->m_Wind > 10.0f) {
        // StartWind written out: inlined, its Fade temporary gets a lifetime and takes dir's slot;
        // written here it has none, so dir shares the sound handle's slot instead.
        puni->m_PrevMode = puni->m_Mode;
        puni->m_Floor = g_PuniSystem->m_KururinFloor;
        puni->m_Mode = PUNI_MODE_WIND;
        if (!(puni->m_Flags & PUNI_FLAG_ChibiToge)) {
            puni->m_WindSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_Voice1", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                                              puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
        puni->m_SubMode = 0;
        return;
    }
    if (puni->m_Hp * 100 / puni->m_MaxHp >= PUNI_SAFE_RATE) {
        puni->m_Mode = PUNI_MODE_NORMAL;
        puni->m_SubMode = 0;
        puni->m_Anim = POSE_NOM2_NUM;
        return;
    }
    Puni* opponent = SearchOpponent(puni);
    if (opponent == nullptr) {
        return;
    }
    math::Vec3 dir;
    dir = opponent->m_Pos - puni->m_Pos;
    f32 dist = math::Vec3Static::Distance(math::Vec3::Zero(), dir);
    if (dist >= PUNI_ESCAPE_END_DIST) {
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        puni->m_Mode = PUNI_MODE_NORMAL;
        puni->m_SubMode = 0;
        puni->m_Anim = POSE_NOM2_NUM;
        return;
    }
    if (dist == 0.0f) {
        dir = math::Vec3(0.0f, 0.0f, 0.0f);
    } else {
        math::Normalize(dir, &dir);
    }
    puni->m_Speed = PUNI_AWAY_MAX_SPEED;
    dir.set_y(0.0f);
    // The step as its own assigned vector, so the subtraction stays a vector one.
    math::Vec3 away;
    away = dir * PUNI_AWAY_SPEED;
    puni->m_Velocity = puni->m_Velocity - away;
}

// A character standing on a trap floor is put back at the trap's spot, a little apart (inline in
// puniModeRecover; the character comes by reference, which sets main's frame).
static inline void ReturnFromTrap(Puni*& puni) {
    // The test's segment and result end with their block, before the random draws (main
    // draws in the result's slot).
    bool onTrap;
    {
        math::Vec3 start = puni->m_Pos + math::Vec3(0.0f, 0.1f, 0.0f);
        math::Vec3 end;
        end = start + math::Vec3(0.0f, -0.3f, 0.0f);
        CollisionSegment segment;
        segment.m_Start = start;
        // Lane 3 cleared again on the segment end (main's doubled mov v.s[3], wzr).
        segment.m_End = math::Vec3(nn::util::neon::VectorZeroW(end._v));
        CollisionResult result;
        onTrap = g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR) &&
                 !(result.m_Hit.m_Attribute & 8) && static_cast<char>(result.m_Hit.m_Word28) != 'c' &&
                 (result.m_Hit.m_Attribute & 0x80000000);
    }
    if (onTrap) {
        const math::Vec3& spot = g_PuniSystem->m_HamariPos;
        puni->m_Pos = spot;
        // The offsets are drawn in 0..2 less 1, before the position is read again.
        f32 dx = (RandRange(0.0f, 2.0f) - 1.0f) * 0.1f;
        puni->m_Pos.set_x(puni->m_Pos.get_x() + dx);
        f32 dz = (RandRange(0.0f, 2.0f) - 1.0f) * 0.1f;
        // The final position as a local stored to both (main's stp q1, q1).
        math::Vec3 pos = puni->m_Pos;
        pos.set_z(pos.get_z() + dz);
        puni->m_Pos = pos;
        puni->m_PrevPos = pos;
    }
}

// 0x710085cf30
void puniModeRecover(Puni* puni) {
    // A switch on the sub-mode: case 0 is laid out first, case 1 tested first (main's cmp #1, cbnz).
    switch (puni->m_SubMode) {
    case 0:
        if (g_PuniFallCheckA) {
            ReturnFromTrap(puni);
        }
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        puni->m_SubMode = 1;
        break;
    case 1:
        // The life rate, with no zero check (main divides directly). Written as !(rate < SAFE) with
        // the safe arm first: the branch stays slt 80 to the wind test with the safe block next in
        // order, as in main (cmp #0x50, b.ge).
        if (!(puni->m_Hp * 100 / puni->m_MaxHp < PUNI_SAFE_RATE)) {
            puni->m_Mode = PUNI_MODE_NORMAL;
            puni->m_Anim = POSE_NOM2_NUM;
            puni->m_SubMode = 0;
        } else {
            if (puni->m_Wind > 10.0f) {
                // StartWind written out: its Fade temporary then has no lifetime and keeps a slot
                // of its own (main's Fade at sp+0x10), as in puniModeEscape.
                puni->m_PrevMode = puni->m_Mode;
                puni->m_Floor = g_PuniSystem->m_KururinFloor;
                puni->m_Mode = PUNI_MODE_WIND;
                if (!(puni->m_Flags & PUNI_FLAG_ChibiToge)) {
                    puni->m_WindSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_Voice1", puni->m_Pos.get_x(),
                                                      puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                                                      0.0f, 1.0f);
                }
                puni->m_SubMode = 0;
                return;
            }
            Puni* opponent = SearchOpponent(puni);
            if (opponent == nullptr) {
                return;
            }
            math::Vec3 offset;
            offset = opponent->m_Pos - puni->m_Pos;
            f32 distance = (math::Vec3::Zero() - offset).Length();
            if (isnan(distance)) {
                distance = 0.0f;
            }
            if (!(distance < PUNI_RECOVER_DANGER_DIST)) {
                return;
            }
            puni->m_Mode = PUNI_MODE_ESCAPE;
            puni->m_Anim = POSE_RUN2_NUM;
            puni->m_SubMode = 0;
            return;
        }
        break;
    }
}

// 0x710085d490
void puniModeDead(Puni* puni) {
    if (puni->m_SubMode != 0) {
        return;
    }
    // The Down voice, written out per kind (each call with a sound fade of its own); an inactive puni
    // leaves its state as it is.
    s32 no = puni->m_Random;
    if (no < DUMMY_NUM) {
        if (!(puni->m_Flags & PUNI_FLAG_Active)) {
            return;
        }
        if (no >= PUNI_NUM) {
            snd::se::PlayPos("", "SE_EVT_mri_PuniToge_PNI_Down", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                             puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (no == GUIDE_NUM) {
            snd::se::PlayPos("", "SE_EVT_mri_PuniToge_PNIG_Down", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                             puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (no == GUIDESIS_NUM) {
            snd::se::PlayPos("", "SE_EVT_mri_PuniToge_PNIS_Down", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                             puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (no == CHIBITOGE_NUM) {
            snd::se::PlayPos("", "SE_EVT_mri_PuniToge_TGET_Down", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                             puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (no == RIVAL_NUM) {
            snd::se::PlayPos("", "SE_EVT_mri_PuniToge_PNIR_Down", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                             puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
    } else if (no >= TOGE_NUM) {
        if (!(puni->m_Flags & PUNI_FLAG_Active)) {
            return;
        }
        snd::se::PlayPos("", "SE_EVT_mri_PuniToge_TGE_Down", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                         puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
    puni->m_Anim = POSE_DWN_NUM;
    puni->m_SubMode = 1;
}

}  // namespace mri
