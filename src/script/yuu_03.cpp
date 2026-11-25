// The script namespace `yuu_03`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/handle_ptr.h"
#include "snd/snd.h"
#include "wld/fld/nannpc.h"
#include "pouch/pouch.h"
#include <string>

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace yuu_03_native {
HIDDEN void restart();
HIDDEN void setFanPow();
HIDDEN void setAIpattern();
}  // namespace yuu_03_native

using namespace yuu_03_native;
using pouch::g_PouchData;


namespace yuu_03 {

// The race (0x7102608720). Hidden: the race's update, not decompiled yet, is in this file in main.
struct Race {
    bool m_Playing;   // setPlaying
    bool m_Finished;  // setFinish
    u8 pad_2[0x10 - 0x2];
    s32 m_Ranking;     // the final place (getRanking)
    s32 m_NowRanking;  // the place during the race (getNowRanking)
};

extern __attribute__((visibility("hidden"))) Race g_Race;
// The sound effects of the race (0x7102608270), brought back to full volume when it starts.
extern __attribute__((visibility("hidden"))) snd::Handle g_RaceVoices[3];

// How many runners of each kind run (0x7102608770).
struct Runners {
    s32 m_Kino;
    s32 m_Chu;
    s32 m_Bom;
    s32 m_L;
    s32 m_N;
    s32 m_J;
};

extern __attribute__((visibility("hidden"))) Runners g_Runners;
// The name of the fan the race follows (0x7102608320).
extern __attribute__((visibility("hidden"))) std::string g_FanName;

}  // namespace yuu_03

const s32 SENSYU_NUM = 700;  // 0x7100d4fcd8
const s32 EXT_NUM = 700;  // 0x7100d4fcdc

namespace yuu_03 {

// The race's hooks of the crowd (not decompiled yet; hidden: they are in this file in main).
HIDDEN void updateRunners();  // 0x7100a252d0
HIDDEN void updateRace();     // 0x7100a25520

}  // namespace yuu_03

// The runners and the fans of the race (0x7100efb9d0), the entries of the crowd.
static const wld::fld::nannpc::Entry s_RaceEntries[] = {
    {"キノピオ", "N_WaitA1", 0.0f},
    {"キノピオ", "N_WaitA1", 4.0f},
    {"キノピオ", "N_WaitA1", 8.0f},
    {"キノピオ", "N_WaitA1", 12.0f},
    {"キノピオ", "N_WaitA1", 16.0f},
    {"キノピオ", "N_WaitA1", 20.0f},
    {"キノピオ", "N_WaitA1", 14.0f},
    {"キノピオ", "N_WaitA1", 28.0f},
    {"キノピオ", "N_RunA1", 0.0f},
    {"キノピオ", "N_RunA1", 4.0f},
    {"キノピオ", "N_RunA1", 8.0f},
    {"キノピオ", "N_RunA1", 12.0f},
    {"キノピオ", "N_RunA1", 16.0f},
    {"キノピオ", "N_RunA1", 20.0f},
    {"NPCボム兵", "N_WaitA1", 0.0f},
    {"NPCボム兵", "N_WaitA1", 4.0f},
    {"NPCボム兵", "N_WaitA1", 8.0f},
    {"NPCボム兵", "N_WaitA1", 12.0f},
    {"NPCボム兵", "N_WaitA1", 16.0f},
    {"NPCボム兵", "N_WaitA1", 20.0f},
    {"NPCボム兵", "N_WaitA1", 24.0f},
    {"NPCボム兵", "N_WaitA1", 28.0f},
    {"NPCボム兵", "N_RunA1", 0.0f},
    {"NPCボム兵", "N_RunA1", 4.0f},
    {"NPCボム兵", "N_RunA1", 8.0f},
    {"NPCボム兵", "N_RunA1", 12.0f},
    {"NPCボム兵", "N_RunA1", 16.0f},
    {"チューさん", "N_WaitA1", 0.0f},
    {"チューさん", "N_WaitA1", 4.0f},
    {"チューさん", "N_WaitA1", 8.0f},
    {"チューさん", "N_WaitA1", 12.0f},
    {"チューさん", "N_WaitA1", 16.0f},
    {"チューさん", "N_WaitA1", 20.0f},
    {"チューさん", "N_WaitA1", 24.0f},
    {"チューさん", "N_WaitA1", 28.0f},
    {"チューさん", "N_RunA1", 0.0f},
    {"チューさん", "N_RunA1", 4.0f},
    {"チューさん", "N_RunA1", 8.0f},
    {"チューさん", "N_RunA1", 12.0f},
    {"ルイージ", "N_WaitA2", 40.0f},
    {"ルイージ", "N_RunA2", 20.0f},
    {"ノコリン", "N_WaitA1", 40.0f},
    {"ノコリン", "N_RunA1", 20.0f},
    {"情報屋ケチ", "N_WaitA1", 60.0f},
    {"情報屋ケチ", "N_RunA1", 24.0f},
    {"選手_キノピオ2", "KNP_N_StartA1", 0.0f},
    {"選手_キノピオ2", "KNP_N_StartA1", 8.0f},
    {"選手_キノピオ2", "KNP_N_StartA1", 16.0f},
    {"選手_キノピオ2", "KNP_N_StartA1", 24.0f},
    {"選手_キノピオ2", "KNP_N_EndA1", 0.0f},
    {"選手_キノピオ2", "KNP_N_EndA1", 8.0f},
    {"選手_キノピオ2", "KNP_N_EndA1", 16.0f},
    {"選手_キノピオ2", "KNP_N_EndA1", 24.0f},
    {"選手_キノピオ", "KNP_N_RunA1", 0.0f},
    {"選手_キノピオ", "KNP_N_RunA1", 6.0f},
    {"選手_キノピオ", "KNP_N_RunA1", 12.0f},
    {"選手_キノピオ", "KNP_N_RunA1", 18.0f},
    {"選手_ボム兵2", "BOMN_N_StartA1", 0.0f},
    {"選手_ボム兵2", "BOMN_N_StartA1", 8.0f},
    {"選手_ボム兵2", "BOMN_N_StartA1", 16.0f},
    {"選手_ボム兵2", "BOMN_N_StartA1", 24.0f},
    {"選手_ボム兵2", "BOMN_N_EndA1", 0.0f},
    {"選手_ボム兵2", "BOMN_N_EndA1", 8.0f},
    {"選手_ボム兵2", "BOMN_N_EndA1", 16.0f},
    {"選手_ボム兵2", "BOMN_N_EndA1", 24.0f},
    {"選手_ボム兵", "BOMN_N_RunA1", 0.0f},
    {"選手_ボム兵", "BOMN_N_RunA1", 6.0f},
    {"選手_ボム兵", "BOMN_N_RunA1", 12.0f},
    {"選手_ボム兵", "BOMN_N_RunA1", 18.0f},
    {"選手_チューさん2", "TYUS_N_StartA1", 0.0f},
    {"選手_チューさん2", "TYUS_N_StartA1", 8.0f},
    {"選手_チューさん2", "TYUS_N_StartA1", 16.0f},
    {"選手_チューさん2", "TYUS_N_StartA1", 24.0f},
    {"選手_チューさん2", "TYUS_N_EndA1", 0.0f},
    {"選手_チューさん2", "TYUS_N_EndA1", 8.0f},
    {"選手_チューさん2", "TYUS_N_EndA1", 16.0f},
    {"選手_チューさん2", "TYUS_N_EndA1", 24.0f},
    {"選手_チューさん", "TYUS_N_RunA1", 0.0f},
    {"選手_チューさん", "TYUS_N_RunA1", 6.0f},
    {"選手_チューさん", "TYUS_N_RunA1", 12.0f},
    {"選手_チューさん", "TYUS_N_RunA1", 18.0f},
    {"選手_ルイージ2", "LUG_N_StartA1", 0.0f},
    {"選手_ルイージ2", "LUG_N_EndA1", 0.0f},
    {"選手_ルイージ", "LUG_N_RunA1", 0.0f},
    {"選手_ノコリン2", "NOKR_N_StartA1", 0.0f},
    {"選手_ノコリン2", "NOKR_N_EndA1", 0.0f},
    {"選手_ノコリン", "NOKR_N_RunA1", 0.0f},
    {"選手_情報屋ケチ2", "JHK_N_StartA1", 0.0f},
    {"選手_情報屋ケチ2", "JHK_N_EndA1", 0.0f},
    {"選手_情報屋ケチ", "JHK_N_RunA1", 0.0f},
};

static void evt_ext_entry() {
    wld::fld::nannpc::SetupWithCount(EXT_NUM, s_RaceEntries, yuu_03::updateRunners, yuu_03::updateRace, nullptr);
    as::Context::current()->done();
}

static void setFanName(const as::string& fanName) {
    as::Context::current()->done();
    const as::basic_string& text = fanName;
    yuu_03::g_FanName.assign(text.data(), text.size());
}

static void setRunner(s32 kino, s32 chu, s32 bom, s32 l, s32 n, s32 j) {
    as::Context::current()->done();
    yuu_03::g_Runners.m_Kino = kino;
    yuu_03::g_Runners.m_Chu = chu;
    yuu_03::g_Runners.m_Bom = bom;
    yuu_03::g_Runners.m_L = l;
    yuu_03::g_Runners.m_N = n;
    yuu_03::g_Runners.m_J = j;
}

static void setPlaying(bool playing) {
    yuu_03::g_Race.m_Playing = playing;
    if (playing) {
        for (s32 i = 0; i < 3; i++) {
            if (yuu_03::g_RaceVoices[i].isValid()) {
                snd::se::SetVolume(yuu_03::g_RaceVoices[i], 1.0f, snd::Fade(0.0f));
            }
        }
    }
    as::Context::current()->done();
}

static s32 getPlayCount() {
    as::Context::current()->done();
    return g_PouchData->yuu03PlayCount;
}

static void setPlayCount(s32 v) {
    g_PouchData->yuu03PlayCount = v;
    as::Context::current()->done();
}

static void getRanking(s32 idx, s32& rank, f32& record, s32& monte, as::string& date) {
    as::Context::current()->done();
    rank = g_PouchData->yuu03Ranking[idx].rank;
    record = g_PouchData->yuu03Ranking[idx].record;
    monte = g_PouchData->yuu03Ranking[idx].monte;
    date = as::string(g_PouchData->yuu03Ranking[idx].date.c_str());
}

static s32 getRanking() { return yuu_03::g_Race.m_Ranking; }

static void setRanking(s32 idx, s32 rank, f32 record, s32 monte, as::string date) {
    g_PouchData->yuu03Ranking[idx].rank = rank;
    g_PouchData->yuu03Ranking[idx].record = record;
    g_PouchData->yuu03Ranking[idx].monte = monte;
    g_PouchData->yuu03Ranking[idx].date = std::string(date.c_str());
    as::Context::current()->done();
}

static s32 getNowRanking() { return yuu_03::g_Race.m_NowRanking; }

static void setFinish() {
    yuu_03::g_Race.m_Finished = true;
    as::Context::current()->done();
}


// The script API of namespace `yuu_03`.
static as::RegisterGlobalProperty s_SENSYU_NUM("yuu_03", "as_s32 SENSYU_NUM", &SENSYU_NUM);
static as::RegisterGlobalProperty s_EXT_NUM("yuu_03", "as_s32 EXT_NUM", &EXT_NUM);
static as::RegisterGlobalFunction s_evt_ext_entry("yuu_03", asFUNCTION(evt_ext_entry), "void evt_ext_entry()");
static as::RegisterGlobalFunction s_getPlayCount("yuu_03", asFUNCTION(getPlayCount), "int getPlayCount()");
static as::RegisterGlobalFunction s_setPlayCount("yuu_03", asFUNCTION(setPlayCount), "void setPlayCount(int v)");
static as::RegisterGlobalFunction s_getRanking("yuu_03", asFUNCTIONPR(getRanking, (s32, s32&, f32&, s32&, as::string&), void), "void getRanking(int idx, int& rank, float& record, int& monte, as::string& date)");
static as::RegisterGlobalFunction s_getRanking2("yuu_03", asFUNCTIONPR(getRanking, (), s32), "int getRanking(void)");
static as::RegisterGlobalFunction s_setRanking("yuu_03", asFUNCTION(setRanking), "void setRanking(int idx, int rank, float record, int monte, as::string date)");
static as::RegisterGlobalFunction s_getNowRanking("yuu_03", asFUNCTION(getNowRanking), "int getNowRanking(void)");
static as::RegisterGlobalFunction s_setPlaying("yuu_03", asFUNCTION(setPlaying), "void setPlaying(bool v)");
static as::RegisterGlobalFunction s_setFinish("yuu_03", asFUNCTION(setFinish), "void setFinish()");
static as::RegisterGlobalFunction s_restart("yuu_03", asFUNCTION(restart), "void restart()");
static as::RegisterGlobalFunction s_setFanName("yuu_03", asFUNCTION(setFanName), "void setFanName(as::string fanName)");
static as::RegisterGlobalFunction s_setFanPow("yuu_03", asFUNCTION(setFanPow), "void setFanPow(as::string fanName, float v)");
static as::RegisterGlobalFunction s_setRunner("yuu_03", asFUNCTION(setRunner), "void setRunner(int kino, int chu, int bom, int l, int n, int j)");
static as::RegisterGlobalFunction s_setAIpattern("yuu_03", asFUNCTION(setAIpattern), "void setAIpattern(as::string pattern)");
