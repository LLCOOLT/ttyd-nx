// The attack of one Puni system character on another: the hit or the counter, by the attacker's
// hit rate against the target's (its escape rate while it runs away).

#include "snd/snd.h"
#include "wld/fld/map/mri.h"

namespace mri {

/** `attacker` hits `target`, or is hit back; the loser takes the damage in PUNI_MODE_DAMAGE. */
void puniParaAttack(Puni* attacker, Puni* target) {
    if (target->m_DamageCount == 0 && target->m_Mode == PUNI_MODE_DAMAGE) {
        return;
    }
    s32 hit;
    s32 range;
    if (target->m_Mode == PUNI_MODE_ESCAPE) {
        hit = attacker->m_EscapeHit;
        range = attacker->m_EscapeHit - target->m_EscapeHit + 100;
    } else {
        hit = attacker->m_Hit;
        range = attacker->m_Hit + target->m_Hit;
    }
    s32 roll = g_PuniSystem->Random();
    // FAKE: the empty statement and the hint keep the absolute value before the branch and put the
    // counterattack first.
    FAKE_VALUE(roll);
    if (__builtin_expect_with_probability(!(target->m_Flags & PUNI_FLAG_Piyori) && roll % range >= hit, 1, 0.6)) {
        if (target->m_DamageCount == 0) {
            attacker->m_Damage = target->m_Str - attacker->m_Def;
            attacker->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
            attacker->m_Opponent = target;
            attacker->m_Flags = (attacker->m_Flags & ~PUNI_FLAG_Piyori) | PUNI_FLAG_Damage;
            attacker->m_Flags2 &= ~PUNI_FLAG2_PIYOPIYO;
            attacker->m_Mode = PUNI_MODE_DAMAGE;
            snd::se::PlayPos("", "SE_EVT_mri_PuniToge_Attack", attacker->m_Pos.get_x(), attacker->m_Pos.get_y(),
                             attacker->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
            attacker->m_SubMode = 0;
            attacker->m_Flags &= ~PUNI_FLAG_SyoriEnd;
        }
    } else if (attacker->m_DamageCount == 0) {
        target->m_Damage = attacker->m_Str - target->m_Def;
        target->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        target->m_Opponent = attacker;
        target->m_Flags2 &= ~PUNI_FLAG2_PIYOPIYO;
        target->m_SubMode = 0;
        target->m_Mode = PUNI_MODE_DAMAGE;
        target->m_Flags =
            (target->m_Flags & ~(PUNI_FLAG_Damage | PUNI_FLAG_SyoriEnd | PUNI_FLAG_Piyori)) | PUNI_FLAG_Damage;
    }
    attacker->m_DamageCount = 1;
    target->m_DamageCount = 1;
}

}  // namespace mri
