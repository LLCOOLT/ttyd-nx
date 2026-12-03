// The script namespace `yuu_03`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/handle_ptr.h"
#include "snd/snd.h"
#include "wld/fld/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/player/manager.h"
#include "wld/res/res.h"
#include "fs/elf_file.h"
#include "mem/manager.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/manager.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <unordered_map>

#define HIDDEN __attribute__((visibility("hidden")))

using pouch::g_PouchData;


namespace yuu_03 {

// The kinds of runner (Runner::m_Kind; the order of setRunner and of the "Runner" data).
const s32 RUNNER_KINO = 0;  // キノピオ
const s32 RUNNER_CHU = 1;   // チューさん
const s32 RUNNER_BOM = 2;   // ボムへい
const s32 RUNNER_L = 3;     // ルイージ
const s32 RUNNER_N = 4;     // ノコリン
const s32 RUNNER_J = 5;     // 情報屋
const s32 RUNNER_KIND_NUM = 6;

// The parameters of one kind of runner (data::minigame::paper::s_data of the data module
// "Runner", 0x28 bytes). Only what the race reads is mapped.
struct RunnerData {
    const char* m_Id;  // 0x00: the kind's name (キノピオ, ...)
    u8 pad_8[0x20 - 0x8];
    f32 m_Stamina;     // 0x20: the base of Runner::m_Stamina
    u8 pad_24[0x28 - 0x24];
};

// One AI pattern of the runners (data::minigame::paper::s_data of the data module "RunnerAI",
// 0x58 bytes): its name and how many moves it has.
struct RunnerAIData {
    const char* m_Id;  // 0x00
    s32 m_Num;         // 0x08: setupRunner draws a move from 0 to m_Num
    u8 pad_c[0x58 - 0xc];
};

// One runner of the race (0x80 bytes; Race::m_Runners holds SENSYU_NUM of them).
struct Runner {
    s32 m_Index;          // 0x00: the runner's place in the crowd ("sensyu%d")
    s32 m_Kind;           // 0x04: RUNNER_*
    f32 m_Stamina;        // 0x08: 0 to 1
    u8 pad_c[0x10 - 0xc];
    std::string m_Pattern;  // 0x10: the name of its AI pattern (g_AIPatterns)
    s32 m_Move;           // 0x28: the move of the pattern it runs
    s32 m_MoveTime;       // 0x2c
    u8 pad_30[0x40 - 0x30];
    s32 m_State;          // 0x40
    bool m_Goal;          // 0x44
    u8 pad_45[0x48 - 0x45];
    s32 m_Lap;            // 0x48
    u8 pad_4c[0x50 - 0x4c];
    math::Vec3 m_StartPos;  // 0x50
    math::Vec3 m_Pos;       // 0x60
    u8 pad_70[0x80 - 0x70];
};

// The share of each AI pattern of the crowd (the data module "AIper"; g_AIPattern names the
// entry): the per cent and the number of runners of each of the four (0x7102608b38).
struct AIShare {
    const char* m_Id;  // 0x00
    struct {
        f32 m_Per;
        s32 m_Num;
    } m_Shares[4];  // 0x08: 25 each by default
};

// The state the race keeps of one fan (g_Fans, 0x90 bytes).
struct Fan {
    u8 pad_0[0x90];
};

// The race (0x7102608720).
struct Race {
    bool m_Playing;   // setPlaying
    bool m_Finished;  // setFinish
    u8 pad_2[0x8 - 0x2];
    Runner* m_Runners;  // 0x08: GetMassWork().num of them (initRace)
    s32 m_Ranking;     // the final place (getRanking): m_MarioPlace when Mario passes x 302
    s32 m_NowRanking;  // the place during the race (getNowRanking)
    s32 m_MarioPlace;  // 0x18
    u8 pad_1c[0x20 - 0x1c];
    const RunnerData* m_RunnerData[RUNNER_KIND_NUM];  // 0x20: by kind (resetRace)
};

extern HIDDEN Race g_Race;

// How many runners of each kind run (0x7102608770).
struct Runners {
    s32 m_Kino;
    s32 m_Chu;
    s32 m_Bom;
    s32 m_L;
    s32 m_N;
    s32 m_J;
};

extern HIDDEN Runners g_Runners;
// The course: six lanes of 78 heights the runners follow (0x710260878c; initRace fills them from
// s_Course, -50 where the course has a hole 'X').
extern HIDDEN s16 g_Course[6][78];
// The race's draw of the crowd's AI patterns (0x7102608b38).
extern HIDDEN AIShare g_AIShare;
// The course map of initRace (0x7100c...; digits of the heights, then 'O' and 'X' rows).
extern const char s_Course[];

// 0x7100a2c6c0: the file's globals (the static initialiser, _GLOBAL__sub_I_yuu_03.cpp).
// The loops of the crowd (0x7102608230).
snd::Handle g_RunnerSe[4];
// The voices of the special runners (RUNNER_L, N, J; 0x7102608270), brought back to full
// volume when the race starts, and their actors (0x71026082a0).
snd::Handle g_RaceVoices[3];
snd::Handle g_RaceActors[3];
// The power of each fan by name (setFanName, setFanPow; 0x71026082d0).
std::unordered_map<std::string, f32> g_FanPow;
// The AI patterns of the "RunnerAI" data by name (0x71026082f8).
std::unordered_map<std::string, const RunnerAIData*> g_AIPatterns;
// The name of the "AIper" entry the crowd's patterns are drawn by (setAIpattern; 0x7102608320).
std::string g_AIPattern = "デフォルト";
// The state of each fan (0x7102608338).
std::unordered_map<std::string, Fan> g_Fans;

}  // namespace yuu_03

const s32 SENSYU_NUM = 700;  // 0x7100d4fcd8
const s32 EXT_NUM = 700;  // 0x7100d4fcdc

namespace yuu_03 {

void initRace();
void updateRace();
void resetRace();
void playRunnerSe(const Runner& runner, const std::string& name);
void setupRunner(wld::fld::nannpc::MassNpc* npc, Runner* runner, s32 kind, const std::string& pattern);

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

// FAKE: main has the field manager's getElf here, among the race's code.
// 0x7100a2a884
fs::ElfFile* wld::fld::Manager::getElf(const char* name) {
    if (m_FieldDataElf == nullptr) {
        return nullptr;
    }
    if (m_ExtraElfs.find(name) == m_ExtraElfs.end()) {
        return nullptr;
    }
    return m_ExtraElfs.at(name)->m_File;
}

namespace yuu_03 {

// 0x7100a23f60
// Plays the loop `name` at the actor of `runner` ("sensyu%d") silent; the special runners keep
// the voice and its actor (g_RaceVoices, g_RaceActors) for setPlaying.
void playRunnerSe(const Runner& runner, const std::string& name) {
    snd::Handle actor;
    snd::Handle voice;
    char actorName[32];
    sprintf(actorName, "sensyu%d", runner.m_Index);
    actor = snd::g_Manager->GetActorHandle(actorName, 0, -1);
    voice = snd::se::Play("", name.c_str(), actor, snd::Fade(0.0f), 0.0f, 1.0f);
    snd::se::SetVolume(voice, 0.0f, snd::Fade(0.0f));
    if (runner.m_Kind == RUNNER_L) {
        g_RaceActors[0] = actor;
        g_RaceVoices[0] = voice;
    } else if (runner.m_Kind == RUNNER_N) {
        g_RaceActors[1] = actor;
        g_RaceVoices[1] = voice;
    } else if (runner.m_Kind == RUNNER_J) {
        g_RaceActors[2] = actor;
        g_RaceVoices[2] = voice;
    }
}

// 0x7100a252d0
// The crowd's init hook: the runners' table, the race reset and the six lanes of the course.
void initRace() {
    g_Race.m_Playing = false;
    s32 num = wld::fld::nannpc::GetMassWork().num;
    g_Race.m_Finished = false;
    g_Race.m_Runners = static_cast<Runner*>(g_ScriptAllocator.Allocate(num * sizeof(Runner), 0x20));
    memset(g_Race.m_Runners, 0, num * sizeof(Runner));
    resetRace();
    for (s32 i = 0; i < 78; i++) {
        s16 height = (static_cast<s8>(s_Course[0x9c + i * 2]) * -10 - static_cast<s8>(s_Course[0x9d + i * 2])) + 0x210;
        for (s32 lane = 5; lane >= 0; lane--) {
            g_Course[lane][i] = height;
        }
    }
    for (s32 lane = 0; lane < 6; lane++) {
        const char* row = &s_Course[0x138 + lane * 0x9c];
        for (s32 i = 0; i < 78; i++) {
            if (row[i * 2] == 'X' && row[i * 2 + 1] == 'X') {
                g_Course[lane][i] = -50;
            }
        }
    }
}

// 0x7100a2aa70
// Starts `runner` as a runner of `kind` with the AI pattern `pattern` at the pose `npc`: its
// stamina, a move of the pattern, a free start place in its row and its motion.
void setupRunner(wld::fld::nannpc::MassNpc* npc, Runner* runner, s32 kind, const std::string& pattern) {
    runner->m_Kind = kind;
    f32 stamina = g_Race.m_RunnerData[static_cast<u32>(kind)]->m_Stamina +
                  std::uniform_real_distribution<f32>(-0.1f, 0.1f)(math::g_RandomEngine);
    if (stamina <= 0.0f) {
        stamina = 0.0f;
    }
    runner->m_Stamina = std::fmin(stamina, 1.0f);
    runner->m_Pattern = std::string(pattern);
    runner->m_Move = std::uniform_int_distribution<s32>(0, g_AIPatterns[runner->m_Pattern]->m_Num)(math::g_RandomEngine);
    runner->m_Goal = false;
    runner->m_Lap = 0;
    runner->m_State = 0;
    runner->m_MoveTime = 0;
    s32 row = runner->m_Index % 26;
    f32 x = (runner->m_Index / 26) * -1.44f + 0.0f + (row & 1) * -0.72f;
    npc->pos.set_x(x);
    // Draws a z in the row until no runner before stands within 3 in x and 0.14 in z (at most 100
    // draws).
    const wld::fld::nannpc::MassNpc* table = wld::fld::nannpc::GetMassWork().table;
    for (s32 tries = 0;;) {
        f32 z = row - 12.5f + std::generate_canonical<f32, 24>(math::g_RandomEngine) * 2.0f - 1.0f;
        npc->pos.set_z(z);
        if (runner->m_Index < 1) {
            break;
        }
        s32 i;
        for (i = 0; i < runner->m_Index; i++) {
            f32 dx = table[i].pos.get_x() - npc->pos.get_x();
            if (dx >= -3.0f && dx <= 3.0f) {
                f32 dz = table[i].pos.get_z() - z;
                if (dz >= 0.0f && dz < 0.14f) {
                    break;
                }
            }
        }
        if (i >= runner->m_Index || ++tries == 100) {
            break;
        }
    }
    math::Vec3 start(x + 338.0f + 5.0f, npc->pos.get_y(), npc->pos.get_z());
    runner->m_StartPos = start;
    runner->m_Pos = start;
    npc->setRotate = true;
    npc->angle = 180.0f;
    npc->flags &= ~2;
    s32 texId;
    switch (runner->m_Kind) {
    case RUNNER_KINO:
        texId = std::uniform_int_distribution<s32>(0, 7)(math::g_RandomEngine);
        break;
    case RUNNER_CHU:
        texId = std::uniform_int_distribution<s32>(27, 34)(math::g_RandomEngine);
        break;
    case RUNNER_BOM:
        texId = std::uniform_int_distribution<s32>(14, 21)(math::g_RandomEngine);
        break;
    case RUNNER_L:
        texId = 39;
        break;
    case RUNNER_N:
        texId = 41;
        break;
    case RUNNER_J:
        texId = 43;
        break;
    default:
        return;
    }
    npc->texId = texId;
}

// 0x7100a28740
// Puts the race back to its start: the runners' data and AI patterns from the map's data
// modules, the crowd's kinds and patterns drawn, every loop stopped and the runners set up again.
void resetRace() {
    g_Race.m_Ranking = 0;
    g_Race.m_NowRanking = 1;
    g_Race.m_MarioPlace = 1;
    fs::ElfFile* elf = wld::fld::g_Manager->getElf("Runner");
    const s32* num = static_cast<const s32*>(static_cast<fs::Elf*>(elf)->getSymbol("data::minigame::paper::kNum"));
    if (num != nullptr) {
        for (s32 i = 0; i < *num; i++) {
            const RunnerData* table = static_cast<const RunnerData*>(static_cast<fs::Elf*>(
                wld::fld::g_Manager->getElf("Runner"))->getSymbol("data::minigame::paper::s_data"));
            const RunnerData* data = table != nullptr ? &table[i] : nullptr;
            std::string id(data->m_Id);
            if (id.compare("キノピオ") == 0) {
                g_Race.m_RunnerData[RUNNER_KINO] = data;
            } else if (id.compare("チューさん") == 0) {
                g_Race.m_RunnerData[RUNNER_CHU] = data;
            } else if (id.compare("ボムへい") == 0) {
                g_Race.m_RunnerData[RUNNER_BOM] = data;
            } else if (id.compare("ルイージ") == 0) {
                g_Race.m_RunnerData[RUNNER_L] = data;
            } else if (id.compare("ノコリン") == 0) {
                g_Race.m_RunnerData[RUNNER_N] = data;
            } else if (id.compare("情報屋") == 0) {
                g_Race.m_RunnerData[RUNNER_J] = data;
            }
        }
    }
    g_AIPatterns.clear();
    elf = wld::fld::g_Manager->getElf("RunnerAI");
    num = static_cast<const s32*>(static_cast<fs::Elf*>(elf)->getSymbol("data::minigame::paper::kNum"));
    if (num != nullptr) {
        for (s32 i = 0; i < *num; i++) {
            const RunnerAIData* table = static_cast<const RunnerAIData*>(static_cast<fs::Elf*>(
                wld::fld::g_Manager->getElf("RunnerAI"))->getSymbol("data::minigame::paper::s_data"));
            const RunnerAIData* data = table != nullptr ? &table[i] : nullptr;
            std::string id(data->m_Id);
            if (g_AIPatterns.find(id) == g_AIPatterns.end()) {
                g_AIPatterns[id] = data;
            }
        }
    }
    for (s32 i = 0; i < 4; i++) {
        g_AIShare.m_Shares[i].m_Per = 25.0f;
    }
    if (!g_AIPattern.empty()) {
        const AIShare* data = static_cast<const AIShare*>(static_cast<fs::Elf*>(
            wld::fld::g_Manager->getElf("AIper"))->getSymbol("data::minigame::paper::s_data"));
        if (data != nullptr) {
            for (; data->m_Id != nullptr; data = reinterpret_cast<const AIShare*>(
                                               reinterpret_cast<const char* const*>(data) + 3)) {
                if (strcmp(data->m_Id, g_AIPattern.c_str()) == 0) {
                    // FIXME: the entries are 0x18 bytes (an id and four floats), not AIShare.
                    const f32* per = reinterpret_cast<const f32*>(&data->m_Shares[0]);
                    g_AIShare.m_Shares[0].m_Per = per[0];
                    g_AIShare.m_Shares[1].m_Per = per[1];
                    g_AIShare.m_Shares[2].m_Per = per[2];
                    g_AIShare.m_Shares[3].m_Per = per[3];
                    g_AIShare.m_Id = data->m_Id;
                    break;
                }
            }
        }
    }
    f32 counts[4];
    for (s32 i = 0; i < 4; i++) {
        f32 per = g_AIShare.m_Shares[i].m_Per;
        counts[i] = per > 0.0f ? static_cast<s32>((per / 100.0f) * 700.0f) : 0.0f;
    }
    // The kinds of the 700 runners: the counts of setRunner (all Kinopio unless they add up to
    // 700) laid out in order, the plain runners shuffled.
    if (g_Runners.m_Kino + g_Runners.m_Chu + g_Runners.m_Bom + g_Runners.m_L + g_Runners.m_N + g_Runners.m_J != 700) {
        g_Runners.m_Kino = 700;
        g_Runners.m_Chu = 0;
        g_Runners.m_Bom = 0;
        g_Runners.m_L = 0;
        g_Runners.m_N = 0;
        g_Runners.m_J = 0;
    }
    u8* kinds = static_cast<u8*>(mem::g_Manager->Alloc(700, 0x10, 0));
    s32 n = 0;
    const s32 runnerNum[RUNNER_KIND_NUM] = {g_Runners.m_Kino, g_Runners.m_Chu, g_Runners.m_Bom,
                                            g_Runners.m_L,    g_Runners.m_N,   g_Runners.m_J};
    for (s32 kind = 0; kind < RUNNER_KIND_NUM; kind++) {
        if (runnerNum[kind] > 0) {
            memset(kinds + n, kind, runnerNum[kind]);
            n += runnerNum[kind];
        }
    }
    s32 special = g_Runners.m_L + g_Runners.m_N + g_Runners.m_J;
    s32 last = n - special - 1;
    if (last != 0 && n - special > 0) {
        for (s32 i = 0; i != last; i++) {
            s32 j = std::uniform_int_distribution<s32>(i + 1, last)(math::g_RandomEngine);
            u8 kind = kinds[i];
            kinds[i] = kinds[j];
            kinds[j] = kind;
        }
    }
    // TODO: the special runners' places drawn among the plain ones (ten draws), then the crowd's
    // AI patterns drawn by counts[] and each runner set up (setupRunner on every MassNpc, with
    // playRunnerSe for "SE_EVT_yuu_*_Runnner_*_lp" by kind and size, and the audience loops
    // "Audience_KNP", "Audience_TYUS", "Audience_BOMN" played into g_RunnerSe).
    (void)counts;
    for (s32 i = 0; i < 4; i++) {
        if (g_RunnerSe[i].isValid()) {
            snd::se::Stop(g_RunnerSe[i], snd::Fade(0.0f));
            g_RunnerSe[i] = snd::Handle();
        }
    }
    for (s32 i = 0; i < 3; i++) {
        if (g_RaceVoices[i].isValid()) {
            snd::se::Stop(g_RaceVoices[i], snd::Fade(0.0f));
            g_RaceVoices[i] = snd::Handle();
        }
    }
    for (s32 i = 0; i < 3; i++) {
        if (g_RaceActors[i].isValid()) {
            snd::g_Manager->ReleaseActor(g_RaceActors[i], false);
            g_RaceActors[i] = snd::Handle();
        }
    }
    // TODO: the rest of the reset (about 4 KB) after the loops are stopped.
}

// 0x7100a25520
// The crowd's main hook, each frame of the race: Mario's place (the final one once he passes x
// 302), the motion frames of the start and goal poses (entries 45-48), the fans' states
// (g_Fans, rebuilt from g_FanPow), each runner's run along its lane of g_Course by its AI
// pattern, and the loops' volume and pitch.
void updateRace() {
    Runner* runners = g_Race.m_Runners;
    wld::fld::nannpc::MassNpc* table = wld::fld::nannpc::GetMassWork().table;
    wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
    math::Vec3 marioPos = mario->m_Position;
    if (g_Race.m_Ranking == 0 && marioPos.get_x() >= 302.0f) {
        g_Race.m_Ranking = g_Race.m_MarioPlace;
    }
    f32 frames[4];
    for (s32 i = 0; i < 4; i++) {
        frames[i] = wld::fld::nannpc::GetEntryAnimeFrame(45 + i);
    }
    // TODO: the rest (about 12 KB): the lowest of the four frames picks the pose reset
    // (ResetEntryAnime); g_Fans is rebuilt from g_FanPow; then each runner moves by its AI pattern
    // (g_AIPatterns[m_Pattern]) along its lane, stops at the holes, finishes past x 302 and counts
    // the places; the loops follow the runners near Mario (SetVolume, SetPitch, PlayPos of
    // "VIB_NPC_tou_Touch").
    (void)runners;
    (void)table;
    (void)frames;
}

}  // namespace yuu_03

static void evt_ext_entry() {
    wld::fld::nannpc::SetupWithCount(EXT_NUM, s_RaceEntries, yuu_03::initRace, yuu_03::updateRace, nullptr);
    as::Context::current()->done();
}

// 0x7100a24b30
// Adds the fan `fanName`, with no power yet.
static void setFanName(const as::string& fanName) {
    as::Context::current()->done();
    yuu_03::g_FanPow[std::string(fanName.c_str())] = 0.0f;
}

// 0x7100a24cc0
// Sets the power of the fan `fanName`, if it was added.
static void setFanPow(const as::string& fanName, f32 v) {
    as::Context::current()->done();
    if (yuu_03::g_FanPow.find(std::string(fanName.c_str())) == yuu_03::g_FanPow.end()) {
        return;
    }
    yuu_03::g_FanPow[std::string(fanName.c_str())] = v;
}

static void setAIpattern(const as::string& pattern) {
    as::Context::current()->done();
    const as::basic_string& text = pattern;
    yuu_03::g_AIPattern.assign(text.data(), text.size());
}

// 0x7100a24950
// Starts the race again: the fans cleared, the race stopped and reset.
static void restart() {
    yuu_03::g_FanPow.clear();
    yuu_03::g_Race.m_Playing = false;
    yuu_03::g_Race.m_Finished = false;
    yuu_03::resetRace();
    as::Context::current()->done();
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

// 0x7100a24710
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
    return g_PouchData->yuugijouWork.yuu03PlayCount;
}

static void setPlayCount(s32 v) {
    g_PouchData->yuugijouWork.yuu03PlayCount = v;
    as::Context::current()->done();
}

static void getRanking(s32 idx, s32& rank, f32& record, s32& monte, as::string& date) {
    as::Context::current()->done();
    rank = g_PouchData->yuugijouWork.yuu03Ranking[idx].rank;
    record = g_PouchData->yuugijouWork.yuu03Ranking[idx].record;
    monte = g_PouchData->yuugijouWork.yuu03Ranking[idx].monte;
    date = as::string(g_PouchData->yuugijouWork.yuu03Ranking[idx].date.c_str());
}

static s32 getRanking() { return yuu_03::g_Race.m_Ranking; }

static void setRanking(s32 idx, s32 rank, f32 record, s32 monte, as::string date) {
    g_PouchData->yuugijouWork.yuu03Ranking[idx].rank = rank;
    g_PouchData->yuugijouWork.yuu03Ranking[idx].record = record;
    g_PouchData->yuugijouWork.yuu03Ranking[idx].monte = monte;
    g_PouchData->yuugijouWork.yuu03Ranking[idx].date = std::string(date.c_str());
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
