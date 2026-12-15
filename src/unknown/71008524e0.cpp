// The changes PuniSystem::m_Attack asks for (the battle start and the flight start) and the
// return of the stray punis to the line.

#include <random>

#include "as/context.h"
#include "as/manager.h"
#include "math/random.h"
#include "wld/fld/map/mri.h"

namespace mri {

// The nearest of the `count` characters from `first` that `puni` can fight, within reach on the
// XZ plane, or null.
static inline Puni* SearchBattle(Puni* puni, Puni* first, s32 count) {
    f32 nearest = PUNI_BATTLE_SEARCH_MAX;
    Puni* found = nullptr;
    Puni* other = first;
    for (s32 i = 0; i < count; i++, other++) {
        if ((other->m_Flags & (PUNI_FLAG_Active | PUNI_FLAG_Dead)) != PUNI_FLAG_Active) {
            continue;
        }
        if (other->m_Mode == PUNI_MODE_DAMAGE || other->m_Mode == PUNI_MODE_DAMAGE_POSE ||
            other->m_Mode == PUNI_MODE_WIND) {
            continue;
        }
        // Two XZ vectors subtracted (VectorSet keeps the lanes scalar): one Vec3 of two scalar
        // differences lets VectorCombine fold the lane subtracts into one vector fsub.
        f32 distance = (math::Vec3(puni->m_Pos.get_x(), 0.0f, puni->m_Pos.get_z()) -
                        math::Vec3(other->m_Pos.get_x(), 0.0f, other->m_Pos.get_z())).Length();
        if (isnan(distance)) {
            distance = 0.0f;
        }
        // FAKE: branch weight (docs/FAKES.md): main branches over the update (CodeGenPrepare turns
        // the two selects back into a branch only for a strongly predicted condition).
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

// 0x71008524e0
void puniModeChangeAttack() {
    Puni* next = &g_Punis[1];
    for (s32 i = 1; i <= PUNI_MAX; i++, next++) {
        Puni* puni = next;
        if (!(puni->m_Flags & PUNI_FLAG_Active)) {
            continue;
        }
        switch (puni->m_Mode) {
        case PUNI_MODE_NORMAL:
        case PUNI_MODE_PARENT:
        case PUNI_MODE_PARENT_MAIN:
        case PUNI_MODE_CUSTOM: {
            Puni* opponent;
            if (puni->m_Flags & PUNI_FLAG_Mikata) {
                // FAKE: PuniNo (docs/FAKES.md): with &g_Punis[MIKATA_NUM] InstCombine sinks the
                // start's `+1` GEP below the loop phi and LSR then steps the pointer after the count.
                opponent = SearchBattle(puni, &PuniNo(TEKI_NUM), TEKI_KAZU);
            } else {
                opponent = SearchBattle(puni, &PuniNo(MIKATA_NUM), MIKATA_KAZU);
            }
            if (opponent != nullptr) {
                puni->m_Opponent = opponent;
                puni->m_Mode = PUNI_MODE_ATTACK;
                puni->m_SubMode = 0;
                puni->m_Order = 0;
                puni->m_Flags |= PUNI_FLAG_Option;
                ResetPuni(puni);
                StartPuniMode(puni);
            }
            break;
        }
        default:
            break;
        }
    }
}

// 0x7100852730
void puniModeChangeAway() {
    Puni& mario = g_Punis[MARIO_NUM];
    mario.m_SavedLeader = mario.m_Leader;
    mario.m_SavedFollower = mario.m_Follower;
    mario.m_SavedTarget = mario.m_Target;
    std::uniform_int_distribution<s32> pattern(0, 1);
    g_PuniSystem->m_TalkPattern = pattern(math::g_RandomEngine) == 1;
    for (s32 i = MIKATA_NUM; i <= MIKATA_KAZU; i++) {
        Puni* puni = &g_Punis[i];
        if (!(puni->m_Flags & PUNI_FLAG_Active)) {
            continue;
        }
        if (puni->m_AwayTargetDistance == PUNI_BATTLE_SEARCH_MAX) {
            continue;
        }
        if (!(puni->m_Mode < PUNI_MODE_AWAY_JUMP || puni->m_Mode == PUNI_MODE_HAGURE)) {
            continue;
        }
        ResetPuni(puni);
        puni->m_SubMode = 0;
        puni->m_PrevMode = puni->m_Mode;
        puni->m_Mode = PUNI_MODE_AWAY_JUMP;
        StartPuniMode(puni);

        // One of the two talks starts with the flight, unless both are running.
        PuniSystem* system = g_PuniSystem;
        as::Context* talk = system->m_Talk1Event.get();
        if (talk == nullptr || talk->m_State != as::Context::STATE_RUNNING) {
            system->m_Talk1Event = as::g_Manager->createNamedContext(
                "puni_talk1", as::g_Manager->findScript("evt_puni"), "void puni::puni_talk1()", 0, 0x8000, 2);
            Puni* follower = g_Punis[MARIO_NUM].m_Follower;
            system->m_Talk1Id = follower != nullptr ? follower->m_Random : puni->m_Random;
            continue;
        }
        talk = system->m_Talk2Event.get();
        if (talk != nullptr && talk->m_State == as::Context::STATE_RUNNING) {
            continue;
        }
        system->m_Talk2Event = as::g_Manager->createNamedContext(
            "puni_talk2", as::g_Manager->findScript("evt_puni"), "void puni::puni_talk2()", 0, 0x8000, 2);
        Puni* target = g_Punis[MARIO_NUM].m_Target;
        system->m_Talk2Id = target != nullptr ? target->m_Random : puni->m_Random;
    }
}

// 0x7100852b40
void puniFukki(Puni* puni) {
    Puni* other = &g_Punis[MIKATA_NUM];
    s32 i = 0;
    while (i < MIKATA_KAZU) {
        Puni* cur = other;
        other++;
        i++;
        if (!(cur->m_Flags & PUNI_FLAG_Active) || cur->m_Mode != PUNI_MODE_HAGURE) {
            continue;
        }
        math::Vec3 offset = puni->m_Pos - cur->m_Pos;
        if (std::fabs(offset.get_y()) > PUNI_FUKKI_SAME_HIGH) {
            continue;
        }
        f32 distSq = offset.LengthSquared();
        if (std::isnan(distSq)) {
            distSq = 0.0f;
        }
        if (distSq < PUNI_FUKKI_RENSA_DIST * PUNI_FUKKI_RENSA_DIST) {
            cur->m_Mode = PUNI_MODE_PARENT;
            puniFukki(cur);
            StartPuniMode(cur);
        }
    }
}

}  // namespace mri
