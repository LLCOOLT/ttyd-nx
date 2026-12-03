// The attack of one puni system character on another: the hit or the counter, by the attacker's
// hit rate against the target's (its escape rate while it runs away).

#include "snd/snd.h"
#include "wld/fld/map/mri.h"

namespace mri {

// 0x7100858540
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
    if (!(target->m_Flags & PUNI_FLAG_Piyori) && roll % range >= hit) {
        if (target->m_DamageCount == 0) {
            attacker->m_Damage = target->m_Str - attacker->m_Def;
            attacker->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
            attacker->m_Opponent = target;
            attacker->m_Mode = PUNI_MODE_DAMAGE;
            attacker->m_Flags = (attacker->m_Flags & ~PUNI_FLAG_Piyori) | PUNI_FLAG_Damage;
            attacker->m_Flags2 &= ~PUNI_FLAG2_PIYOPIYO;
            snd::se::PlayPos("SE_EVT_mri_PuniToge_Attack", "", attacker->m_Pos.get_x(), attacker->m_Pos.get_y(),
                             attacker->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
            attacker->m_SubMode = 0;
            attacker->m_Flags &= ~PUNI_FLAG_SyoriEnd;
        }
    } else if (attacker->m_DamageCount == 0) {
        target->m_Damage = attacker->m_Str - target->m_Def;
        target->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        target->m_Opponent = attacker;
        target->m_SubMode = 0;
        target->m_Flags2 &= ~PUNI_FLAG2_PIYOPIYO;
        target->m_Mode = PUNI_MODE_DAMAGE;
        target->m_Flags =
            (target->m_Flags & ~(PUNI_FLAG_Damage | PUNI_FLAG_SyoriEnd | PUNI_FLAG_Piyori)) | PUNI_FLAG_Damage;
    }
    attacker->m_DamageCount = 1;
    target->m_DamageCount = 1;
}

}  // namespace mri
