#include "snd/gogo_s.h"

#include "snd/data/data.h"

namespace snd {

void SilentCinemaIn(f32 fade) {
    GogoS* gogo = g_GogoS;
    if (!gogo->m_DisableSilentCinemaIn) {
        GogoS::Silent& silent = gogo->m_SilentCinema;
        silent.m_BGM.m_Target = data::GetDefineData("SND_VOLUME_CINEMA_BGM")->value.f;
        silent.m_Amb.m_Target = data::GetDefineData("SND_VOLUME_CINEMA_AMB")->value.f;
        silent.m_SE.m_Target = data::GetDefineData("SND_VOLUME_CINEMA_SE")->value.f;
        silent.Start(fade);
    }
}

void SilentHouseIn(f32 fade) {
    GogoS::Silent& silent = g_GogoS->m_SilentHouse;
    silent.m_BGM.m_Target = data::GetDefineData("SND_VOLUME_HOUSE_BGM")->value.f;
    silent.m_Amb.m_Target = data::GetDefineData("SND_VOLUME_HOUSE_AMB")->value.f;
    silent.m_SE.m_Target = data::GetDefineData("SND_VOLUME_HOUSE_SE")->value.f;
    silent.Start(fade);
}

}  // namespace snd
