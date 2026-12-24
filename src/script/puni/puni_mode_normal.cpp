// The idle mode of the Punies (PUNI_MODE_NORMAL): the wind takes them, or they join the player.

#include "snd/snd.h"
#include "wld/fld/map/mri.h"

namespace mri {

/** One frame of waiting. */
void puniModeNormal(Puni* puni) {
    if (puni->m_Wind > 10.0f) {
        puni->m_PrevMode = puni->m_Mode;
        ResetPuni(puni);
        puni->m_Opponent = g_PuniSystem->m_Mario;
        puni->m_Mode = PUNI_MODE_WIND;
        if (!(puni->m_Flags & PUNI_FLAG_ChibiToge)) {
            puni->m_WindSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_Voice1", puni->m_Pos.get_x(),
                                              puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                                              0.0f, 1.0f);
        }
        puni->m_SubMode = 0;
    } else if (puniCheckJoin(puni)) {
        puni->m_Mode = PUNI_MODE_PARENT;
    }
}

}  // namespace mri
