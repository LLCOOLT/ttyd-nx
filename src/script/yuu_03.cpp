// The script namespace `yuu_03`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/ext_pose.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/handle_ptr.h"
#include "snd/snd.h"
#include "wld/fld/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/player/manager.h"
#include "wld/res/res.h"
#include "fake.h"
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
#include <algorithm>
#include <cfloat>
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "snd/actor.h"
#include "sys/time/manager.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"

#define HIDDEN __attribute__((visibility("hidden")))

using pouch::g_PouchData;

// The runners of the race without Mario, and the crowd's NPCs.
const s32 SENSYU_NUM = 700;
const s32 EXT_NUM = 700;

namespace yuu_03 {

// The kinds of runner (Runner::m_Kind; the order of setRunner and of the "Runner" data).
const s32 RUNNER_KINO = 0;  // a Toad (キノピオ)
const s32 RUNNER_CHU = 1;   // a mouse (チューさん)
const s32 RUNNER_BOM = 2;   // a Bob-omb (ボムへい)
const s32 RUNNER_L = 3;     // Luigi (ルイージ)
const s32 RUNNER_N = 4;     // Koopie Koo (ノコリン)
const s32 RUNNER_J = 5;     // Ishnail, who sells news (情報屋)
const s32 RUNNER_KIND_NUM = 6;
/** The course is a grid of squares of 5 by 5: six lanes side by side, each 78 squares long. */
const s32 COURSE_LANE_NUM = 6;
const s32 COURSE_LENGTH = 78;
/** The height of a hole in g_Course, and of everything off the course. */
const s32 COURSE_HOLE = -50;
/** The characters of one row of s_Course: two for each square. */
const s32 COURSE_ROW_SIZE = COURSE_LENGTH * 2;

// What a runner does with a hole right in front of it (m_Dodge of its pattern has the same numbers).
const s32 DODGE_STOP = 1;  // stops
const s32 DODGE_TURN = 2;  // runs aside

/**
 * The parameters of one kind of runner (data::minigame::paper::s_data of the data module "Runner", 0x28
 * bytes). Unknown: the members without a name; the race does not read them.
 */
struct RunnerData {
    const char* m_Id;  // 0x00: the kind's name (キノピオ, ...)
    f32 m_JumpAhead;   // 0x08: how far ahead a step up makes the runner jump
    f32 m_JumpSpeed;   // 0x0c: the speed of a jump, per second
    f32 m_JumpSpeedY;  // 0x10: the rise of a jump, per frame
    f32 m_Gravity;     // 0x14: per second
    f32 m_MinSpeedY;   // 0x18: the fastest fall, per second
    f32 m_FanPush;     // 0x1c: how much a fan pushes the runner aside
    f32 m_Stamina;     // 0x20: the base of Runner::m_Stamina
    u8 pad_24[0x28 - 0x24];
};

/**
 * One AI pattern of the runners (data::minigame::paper::s_data of the data module "RunnerAI", 0x58 bytes):
 * its name and how many moves it has.
 */
struct RunnerAIData {
    const char* m_Id;      // 0x00
    s32 m_Num;             // 0x08: setupRunner draws a move from 0 to m_Num
    f32 m_SteerLimit;      // 0x0c: the sideways part of a turn the runner takes at most
    bool m_Steer;          // 0x10: it heads for its lane on plain ground
    f32 m_NearDist;        // 0x14: the pace ranges (per second) by how far ahead of Mario it is
    f32 m_NearSpeed[2];    // 0x18
    f32 m_MidDist;         // 0x20
    f32 m_MidSpeed[2];     // 0x24
    u8 pad_2c[0x30 - 0x2c];
    f32 m_FarSpeed[2];     // 0x30
    f32 m_PaceTime[2];     // 0x38: how long (msec) a pace is kept
    f32 m_CalmTime[2];     // 0x40: how long in a fan's box before it cheers
    f32 m_CheerTime[2];    // 0x48: how long out of the boxes before it stops
    s32 m_Dodge;           // 0x50: DODGE_*, what it does at a hole while it cheers
    u8 pad_54[0x58 - 0x54];
};

/** One runner of the race (0x80 bytes; Race::m_Runners holds SENSYU_NUM of them). */
struct Runner {
    s32 m_Index;          // 0x00: the runner's place in the crowd ("sensyu%d")
    s32 m_Kind;           // 0x04: RUNNER_*
    f32 m_Stamina;        // 0x08: 0 to 1
    u8 pad_c[0x10 - 0xc];
    std::string m_Pattern;  // 0x10: the name of its AI pattern (g_AIPatterns)
    s32 m_Move;           // 0x28: the move of the pattern it runs (the step of the course's turns)
    f32 m_Wait;           // 0x2c: msec left of its pace
    f32 m_FanTime;        // 0x30: msec before it starts or stops cheering
    f32 m_TargetSpeed;    // 0x34: the pace it speeds up or slows down to
    f32 m_SpeedTime;      // 0x38: msec left of the change (from 1000)
    s32 m_Tile;           // 0x3c: the course tile it was on
    s32 m_State;          // 0x40: RUNNER_STATE_*
    bool m_Cheer;         // 0x44: cheered on by a fan
    u8 pad_45[0x48 - 0x45];
    f32 m_Excite;         // 0x48: 0 to 30, up while cheering
    u8 pad_4c[0x50 - 0x4c];
    math::Vec3 m_StartPos;  // 0x50
    math::Vec3 m_Pos;       // 0x60
    f32 m_Speed;            // 0x70: per frame
    f32 m_SpeedY;           // 0x74
    u8 pad_78[0x80 - 0x78];
};

// Runner::m_State.
const s32 RUNNER_STATE_START = 0;
const s32 RUNNER_STATE_RUN = 1;
const s32 RUNNER_STATE_JUMP = 2;
const s32 RUNNER_STATE_FALL = 3;
const s32 RUNNER_STATE_FALLEN = 4;  // into a hole
const s32 RUNNER_STATE_GOAL = 5;

/**
 * The share of each AI pattern of the crowd (the data module "AIper"; g_AIPattern names the entry): the per
 * cent and the number of runners of each of the four.
 */
struct AIShare {
    const char* m_Id;  // 0x00
    struct {
        f32 m_Per;
        s32 m_Num;
    } m_Shares[4];  // 0x08: 25 each by default
};

/** The state the race keeps of one fan (g_Fans, 0x90 bytes). */
struct Fan {
    Fan() {}
    // The box of the map's shape, and its rotation turned back (the box's local axes as rows).
    Fan(const collision::shape::OBB& box, const math::Mtx43& local) : m_Box(box), m_Local(local) {}

    /** Whether `pos` is inside the box. */
    bool contains(const math::Vec3& pos) const {
        math::Vec3 local(nn::util::neon::VectorTransformNormal((pos - m_Box.GetCenter())._v, m_Local._m));
        return -m_Box.extent.get_x() < local.get_x() && local.get_x() < m_Box.extent.get_x() &&
               -m_Box.extent.get_y() < local.get_y() && local.get_y() < m_Box.extent.get_y() &&
               -m_Box.extent.get_z() < local.get_z() && local.get_z() < m_Box.extent.get_z();
    }

    collision::shape::OBB m_Box;  // 0x00
    math::Mtx43 m_Local;          // 0x50
};

// Whether the race runs (setPlaying) and whether it has ended (setFinish).
extern HIDDEN bool g_RacePlaying;
extern HIDDEN u8 g_RaceFinished;

/** The race. */
struct Race {
    Runner* m_Runners;  // 0x00: GetMassWork().num of them (initRace)
    s32 m_Ranking;     // the final place (getRanking): m_MarioPlace when Mario passes x 302
    s32 m_NowRanking;  // the place during the race (getNowRanking)
    s32 m_MarioPlace;  // 0x10
};

static Race g_Race;

/** The "Runner" data of each kind (resetRace). */
extern HIDDEN const RunnerData* g_RunnerData[RUNNER_KIND_NUM];

/** How many runners of each kind run. */
struct Runners {
    s32 m_Kino;
    s32 m_Chu;
    s32 m_Bom;
    s32 m_L;
    s32 m_N;
    s32 m_J;

    // The count of `kind` (RUNNER_*).
    s32& operator[](s32 kind) { return (&m_Kino)[kind]; }
};

extern HIDDEN Runners g_Runners;
/**
 * The course: the heights of its squares, lane by lane (initRace fills them from s_Course, COURSE_HOLE where the
 * course has a hole 'X').
 */
extern HIDDEN s16 g_Course[COURSE_LANE_NUM][COURSE_LENGTH];
// Pending controller shakes of runners brushing past Mario (two per brush, one
// played every other frame).
extern HIDDEN s32 g_TouchCount;
// The race's draw of the crowd's AI patterns.
static AIShare g_AIShare;
/**
 * The course map: the tiles of the 78 columns as two digits each (updateRace), their heights as two digits
 * each (initRace), then the six lanes, 'X' where the lane has a hole.
 */
static const char s_Course[] =
    "000000000000000000000000000000001617181929121314152922232902030405112907080910000000000000290000242526272828282828000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000747474747474744949242400000000000000000000000000000000000000000000000000000000"
    "OOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOXXOOOOOOOOOOOOOOXXOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOO"
    "OOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOXXOOOOOOOOOOOOOOXXOOOOOOOOXXXXOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOO"
    "OOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOXXOOOOXXOOOOOOOOXXXXOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOXXXXXXXXXXOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOO"
    "OOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOXXOOOOXXOOOOOOOOXXXXOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOXXXXXXXXXXOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOO"
    "OOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOXXOOOOOOOOXXOOOOOOOOOOOOOOXXXXOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOO"
    "OOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOXXOOOOOOOOXXOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOO";

// The loops of the crowd, then the voices of the special runners (RUNNER_L, N, J) from RACE_VOICE on,
// brought back to full volume when the race starts; their actors follow.
// FAKE: each is built by the constructor from a pointer, so that the file's initialiser stores them; one
// array, because the game reaches the voices from the loops.
const s32 RACE_VOICE = 4;
snd::Handle g_RunnerSe[7] = {
    snd::Handle(static_cast<const snd::HandlePtr*>(nullptr)),
    snd::Handle(static_cast<const snd::HandlePtr*>(nullptr)),
    snd::Handle(static_cast<const snd::HandlePtr*>(nullptr)),
    snd::Handle(static_cast<const snd::HandlePtr*>(nullptr)),
    snd::Handle(static_cast<const snd::HandlePtr*>(nullptr)),
    snd::Handle(static_cast<const snd::HandlePtr*>(nullptr)),
    snd::Handle(static_cast<const snd::HandlePtr*>(nullptr)),
};
snd::Handle g_RaceActors[3] = {
    snd::Handle(static_cast<const snd::HandlePtr*>(nullptr)),
    snd::Handle(static_cast<const snd::HandlePtr*>(nullptr)),
    snd::Handle(static_cast<const snd::HandlePtr*>(nullptr)),
};
// The power of each fan by name (setFanName, setFanPow).
std::unordered_map<std::string, f32> g_FanPow;
// The AI patterns of the "RunnerAI" data by name.
std::unordered_map<std::string, const RunnerAIData*> g_AIPatterns;
// The name of the "AIper" entry the crowd's patterns are drawn by (setAIpattern).
std::string g_AIPattern = "デフォルト";
// The state of each fan.
std::unordered_map<std::string, Fan> g_Fans;

}  // namespace yuu_03

namespace yuu_03 {

void initRace();
void updateRace();
void resetRace();
void playRunnerSe(const Runner& runner, const std::string& name);
void setupRunner(wld::fld::nannpc::MassNpc* npc, Runner* runner, s32 kind, const std::string& pattern);

}  // namespace yuu_03

/**
 * The pictures of the runners and the fans: a character and a frame of one of its animations each. MassNpc::texId
 * is an index of this list, and so are the numbers in setupRunner, SetRunAnime, SetWaitAnime, SetExciteAnime and
 * SetCheerAnime.
 */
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

/** The extra data file `name` of the field, or null when it is not loaded. */
// FAKE: the game has the field manager's getElf here, among the race's code.
fs::ElfFile* wld::fld::Manager::getElf(const char* name) {
    if (m_FieldDataElf == nullptr) {
        return nullptr;
    }
    const auto& elfs = m_ExtraElfs;
    if (elfs.find(name) == elfs.end()) {
        return nullptr;
    }
    return m_ExtraElfs.at(name)->m_File;
}

namespace yuu_03 {

/**
 * Plays the loop `name` at the actor of `runner` ("sensyu%d") silent; the special runners keep the voice and
 * its actor (g_RunnerSe from RACE_VOICE, g_RaceActors) for setPlaying.
 */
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
        g_RunnerSe[RACE_VOICE + 0] = voice;
    } else if (runner.m_Kind == RUNNER_N) {
        g_RaceActors[1] = actor;
        g_RunnerSe[RACE_VOICE + 1] = voice;
    } else if (runner.m_Kind == RUNNER_J) {
        g_RaceActors[2] = actor;
        g_RunnerSe[RACE_VOICE + 2] = voice;
    }
}

/** The crowd's init hook: the runners' table, the race reset and the six lanes of the course. */
void initRace() {
    g_RacePlaying = false;
    g_RaceFinished = false;
    s32 num = wld::fld::nannpc::GetMassWork().num;
    g_Race.m_Runners = static_cast<Runner*>(g_ScriptAllocator.Allocate(num * sizeof(Runner), 0x20));
    memset(g_Race.m_Runners, 0, num * sizeof(Runner));
    resetRace();
    for (s32 i = 0; i < COURSE_LENGTH; i++) {
        s16 height = (static_cast<s8>(s_Course[COURSE_ROW_SIZE + i * 2]) * -10 -
                      static_cast<s8>(s_Course[COURSE_ROW_SIZE + 1 + i * 2])) +
                     '0' * 11;
        for (s32 lane = COURSE_LANE_NUM - 1; lane >= 0; lane--) {
            g_Course[lane][i] = height;
        }
    }
    for (s32 lane = 0; lane < COURSE_LANE_NUM; lane++) {
        const char* row = &s_Course[COURSE_ROW_SIZE * 2 + lane * COURSE_ROW_SIZE];
        for (s32 i = 0; i < COURSE_LENGTH; i++) {
            if (row[i * 2] == 'X' && row[i * 2 + 1] == 'X') {
                g_Course[lane][i] = COURSE_HOLE;
            }
        }
    }
}

/**
 * Starts `runner` as a runner of `kind` with the AI pattern `pattern` at the pose `npc`: its stamina, a move
 * of the pattern, a free start place in its row and its motion.
 */
void setupRunner(wld::fld::nannpc::MassNpc* npc, Runner* runner, s32 kind, const std::string& pattern) {
    runner->m_Kind = kind;
    f32 stamina = g_RunnerData[static_cast<u32>(kind)]->m_Stamina +
                  std::uniform_real_distribution<f32>(-0.1f, 0.1f)(math::g_RandomEngine);
    runner->m_Stamina = std::fmin(std::fmax(stamina, 0.0f), 1.0f);
    runner->m_Pattern = std::string(pattern);
    runner->m_Move = std::uniform_int_distribution<s32>(0, g_AIPatterns[runner->m_Pattern]->m_Num)(math::g_RandomEngine);
    runner->m_Cheer = false;
    runner->m_Excite = 0.0f;
    runner->m_State = 0;
    runner->m_Wait = 0.0f;
    s32 row = runner->m_Index % 26;
    f32 x = (runner->m_Index / 26) * -1.44f + 0.0f + (row & 1) * -0.72f;
    npc->pos.set_x(x);
    npc->pos.set_y(0.0f);
    // Draws a z in the row until no runner before stands within 3 in x and 0.14 in z (at most 100
    // draws).
    s32 tries = 0;
    bool overlap;
    do {
        f32 z = (row - 12.5f) + (std::generate_canonical<f32, 24>(math::g_RandomEngine) * 2.0f - 1.0f);
        npc->pos.set_z(z);
        const wld::fld::nannpc::MassNpc* other = wld::fld::nannpc::GetMassWork().table.get();
        overlap = false;
        for (s32 i = 0; i < runner->m_Index; i++, other++) {
            f32 dx = other->pos.get_x() - npc->pos.get_x();
            if (dx >= -3.0f && dx <= 3.0f) {
                f32 dz = other->pos.get_z() - z;
                if (dz >= 0.0f && dz < 0.14f) {
                    overlap = true;
                    break;
                }
            }
        }
    } while (overlap && ++tries != 100);
    math::Vec3 start(x + 338.0f + 5.0f, npc->pos.get_y(), npc->pos.get_z());
    runner->m_StartPos = start;
    runner->m_Pos = start;
    npc->setRotate = true;
    npc->angle = 180.0f;
    npc->flags &= ~EXTPOSE_FLAG_Pera;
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

/** The vibration of a runner touching Mario at `pos`. */
static void PlayTouch(const math::Vec3& pos) {
    snd::se::PlayPos("", "VIB_NPC_tou_Touch", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                     snd::Fade(0.0f), 0.0f, 1.0f);
}

/** Plays the crowd loop `se` silent into `handle` (resetRace). */
static inline void PlayCrowdLoop(snd::Handle& handle, const std::string& se) {
    if (!se.empty()) {
        handle = snd::se::Play("", se.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        snd::se::SetVolume(handle, 0.0f, snd::Fade(0.0f));
    }
}

/** Sets up a plain runner with the AI pattern `pattern`; `name` (its audience loop) is not used. */
static inline void SetupCrowdRunner(wld::fld::nannpc::MassNpc* npc, Runner* runner, s32 kind, std::string name,
                                    std::string pattern) {
    setupRunner(npc, runner, kind, pattern);
}

/** setupRunner, for a special runner. */
static inline void SetupSpecialRunner(wld::fld::nannpc::MassNpc* npc, Runner* runner, s32 kind, std::string pattern) {
    setupRunner(npc, runner, kind, pattern);
}

/** One entry of the data module "AIper": the share of each AI pattern, in per cent. */
struct AIPerData {
    const char* m_Id;
    f32 m_Per[4];
};

/**
 * Puts the race back to its start: the runners' data and AI patterns from the map's data modules, the
 * crowd's kinds and patterns drawn, every loop stopped and the runners set up again.
 */
void resetRace() {
    g_Race.m_Ranking = 0;
    g_Race.m_NowRanking = 1;
    g_Race.m_MarioPlace = 1;
    fs::ElfFile* elf = wld::fld::g_Manager->getElf("Runner");
    const s32* num = static_cast<const s32*>(static_cast<fs::Elf*>(elf)->getSymbol("data::minigame::paper::kNum"));
    if (num != nullptr) {
        s32 count = *num;
        for (s32 i = 0; i < count; i++) {
            const RunnerData* table = static_cast<const RunnerData*>(static_cast<fs::Elf*>(
                                                                         wld::fld::g_Manager->getElf("Runner"))
                                                                         ->getSymbol("data::minigame::paper::s_data"));
            const RunnerData* data = table != nullptr ? &table[i] : nullptr;
            std::string id(data->m_Id);
            if (id.compare("キノピオ") == 0) {
                g_RunnerData[RUNNER_KINO] = data;
            } else if (id.compare("チューさん") == 0) {
                g_RunnerData[RUNNER_CHU] = data;
            } else if (id.compare("ボムへい") == 0) {
                g_RunnerData[RUNNER_BOM] = data;
            } else if (id.compare("ルイージ") == 0) {
                g_RunnerData[RUNNER_L] = data;
            } else if (id.compare("ノコリン") == 0) {
                g_RunnerData[RUNNER_N] = data;
            } else if (id.compare("情報屋") == 0) {
                g_RunnerData[RUNNER_J] = data;
            }
        }
    }
    g_AIPatterns.clear();
    elf = wld::fld::g_Manager->getElf("RunnerAI");
    num = static_cast<const s32*>(static_cast<fs::Elf*>(elf)->getSymbol("data::minigame::paper::kNum"));
    if (num != nullptr) {
        s32 count = *num;
        for (s32 i = 0; i < count; i++) {
            const RunnerAIData* table = static_cast<const RunnerAIData*>(static_cast<fs::Elf*>(
                                                                             wld::fld::g_Manager->getElf("RunnerAI"))
                                                                             ->getSymbol("data::minigame::paper::s_data"));
            const RunnerAIData* data = table != nullptr ? &table[i] : nullptr;
            std::string id(data->m_Id);
            g_AIPatterns[std::move(id)] = data;
        }
    }
    for (s32 i = 3; i >= 0; i--) {
        g_AIShare.m_Shares[i].m_Per = 25.0f;
    }
    if (!g_AIPattern.empty()) {
        elf = wld::fld::g_Manager->getElf("AIper");
        const char* pattern = g_AIPattern.c_str();
        const AIPerData* data = static_cast<const AIPerData*>(static_cast<fs::Elf*>(elf)->getSymbol("data::minigame::paper::s_data"));
        bool found = false;
        if (data != nullptr) {
            for (; data->m_Id != nullptr; data++) {
                if (strcmp(data->m_Id, pattern) == 0) {
                    g_AIShare.m_Id = data->m_Id;
                    for (s32 i = 0; i < 4; i++) {
                        g_AIShare.m_Shares[i].m_Per = data->m_Per[i];
                    }
                    found = true;
                    break;
                }
            }
        }
        if (!found) {
            // FAKE: the game keeps the "not found" ways together in a block of their own.
            FAKE_BARRIER();
        }
    }
    f32 c0 = g_AIShare.m_Shares[0].m_Per > 0.0f ? std::roundf((g_AIShare.m_Shares[0].m_Per / 100.0f) * 700.0f) : 0.0f;
    f32 c1 = g_AIShare.m_Shares[1].m_Per > 0.0f ? std::roundf((g_AIShare.m_Shares[1].m_Per / 100.0f) * 700.0f) : 0.0f;
    f32 c2 = g_AIShare.m_Shares[2].m_Per > 0.0f ? std::roundf((g_AIShare.m_Shares[2].m_Per / 100.0f) * 700.0f) : 0.0f;
    f32 c3 = g_AIShare.m_Shares[3].m_Per > 0.0f ? std::roundf((g_AIShare.m_Shares[3].m_Per / 100.0f) * 700.0f) : 0.0f;
    // The kinds of the runners: the counts of setRunner (all Toads unless they add up to SENSYU_NUM) laid
    // out in order, the plain runners shuffled.
    s32 total = g_Runners.m_Kino + g_Runners.m_Chu + g_Runners.m_Bom + g_Runners.m_L + g_Runners.m_N + g_Runners.m_J;
    if (total != SENSYU_NUM) {
        g_Runners.m_Kino = SENSYU_NUM;
        g_Runners.m_Chu = 0;
        g_Runners.m_Bom = 0;
        g_Runners.m_L = 0;
        g_Runners.m_N = 0;
        g_Runners.m_J = 0;
    }
    s32 luigi = g_Runners.m_L;
    s32 nokorin = g_Runners.m_N;
    s32 joho = g_Runners.m_J;
    s32 chu = g_Runners.m_Chu;
    s32 bom = g_Runners.m_Bom;
    s32 kino = g_Runners.m_Kino;
    u8* kinds = static_cast<u8*>(mem::g_Manager->Alloc(SENSYU_NUM, 0x10, 0));
    s32 n = 0;
    const s32 runnerNum[RUNNER_KIND_NUM] = {kino, chu, bom, luigi, nokorin, joho};
    for (s32 kind = 0; kind < RUNNER_KIND_NUM; kind++) {
        for (s32 i = 0; i < runnerNum[kind]; i++) {
            kinds[n++] = kind;
        }
    }
    s32 special = luigi + nokorin + joho;
    s32 last = n - special - 1;
    if (last > 0) {
        for (s32 i = 0; i != last; i++) {
            s32 j = std::uniform_int_distribution<s32>(i + 1, last)(math::g_RandomEngine);
            u8 kind = kinds[i];
            kinds[i] = kinds[j];
            kinds[j] = kind;
        }
    }
    // The special runners (at the end of kinds) each change places with a plain runner drawn
    // among the first 200 (ten draws at most, the range starting one later each time).
    if (special > 0) {
        for (s32 i = 0; i < special; i++) {
            s32 tries = 0;
            while (tries < 10) {
                s32 j = math::Randi(tries, 199);
                u8 kind = kinds[j];
                if (kind == RUNNER_L || kind == RUNNER_N || kind == RUNNER_J) {
                    tries++;
                    continue;
                }
                s32 at = n - special + i;
                u8 other = kinds[at];
                kinds[at] = kind;
                kinds[j] = other;
                break;
            }
        }
    }
    for (s32 i = 0; i < 7; i++) {
        if (g_RunnerSe[i].isValid()) {
            snd::se::Stop(g_RunnerSe[i], snd::Fade(0.0f));
            g_RunnerSe[i] = snd::Handle();
        }
    }
    for (s32 i = 0; i < 3; i++) {
        if (g_RaceActors[i].isValid()) {
            snd::g_Manager->ReleaseActor(g_RaceActors[i], false);
            g_RaceActors[i] = snd::Handle();
        }
    }
    g_RunnerSe[0] = snd::se::Play("", "SE_EVT_yuu_NPC_Runner_lp", snd::Fade(0.0f), 0.0f, 1.0f);
    snd::se::SetVolume(g_RunnerSe[0], 0.0f, snd::Fade(0.0f));
    // The crowd's loops, louder the bigger the share of each plain kind.
    if (g_Runners.m_Kino > 0) {
        std::string se("");
        f32 share = g_Runners.m_Kino / 700.0f;
        if (share >= 0.7f) {
            se = "SE_EVT_yuu_KNP_Runnner_Large_lp";
        } else if (share >= 0.35f) {
            se = "SE_EVT_yuu_KNP_Runnner_Middle_lp";
        } else if (share >= 0.15f) {
            se = "SE_EVT_yuu_KNP_Runnner_Small_lp";
        } else {
            se = "SE_EVT_yuu_KNP_Runnner_Mini_lp";
        }
        if (!se.empty()) {
            g_RunnerSe[1] = snd::se::Play("", se.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
            snd::se::SetVolume(g_RunnerSe[1], 0.0f, snd::Fade(0.0f));
        }
    }
    if (g_Runners.m_Chu > 0) {
        std::string se("");
        f32 share = g_Runners.m_Chu / 700.0f;
        if (share >= 0.7f) {
            se = "SE_EVT_yuu_TYU_Runnner_Large_lp";
        } else if (share >= 0.35f) {
            se = "SE_EVT_yuu_TYU_Runnner_Middle_lp";
        } else {
            se = "SE_EVT_yuu_TYU_Runnner_Small_lp";
        }
        if (!se.empty()) {
            g_RunnerSe[2] = snd::se::Play("", se.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
            snd::se::SetVolume(g_RunnerSe[2], 0.0f, snd::Fade(0.0f));
        }
    }
    if (g_Runners.m_Bom > 0) {
        std::string se("");
        f32 share = g_Runners.m_Bom / 700.0f;
        if (share >= 0.7f) {
            se = "SE_EVT_yuu_BOMN_Runnner_Large_lp";
        } else if (share >= 0.35f) {
            se = "SE_EVT_yuu_BOMN_Runnner_Middle_lp";
        } else {
            se = "SE_EVT_yuu_BOMN_Runnner_Small_lp";
        }
        if (!se.empty()) {
            g_RunnerSe[3] = snd::se::Play("", se.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
            snd::se::SetVolume(g_RunnerSe[3], 0.0f, snd::Fade(0.0f));
        }
    }
    // Each runner: a plain one gets an AI pattern drawn by the shares left (from a random one
    // on), a special one its own pattern and loop.
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    Runner* runner = g_Race.m_Runners;
    // FAKE: OUT_OF_LINE_ACCESSOR: a call until the link, so that the loop keeps its test at the top.
    for (s32 i = 0; i < wld::fld::nannpc::GetMassWorkOutOfLine().num; i++, npc++, runner++) {
        npc->flags |= EXTPOSE_FLAG_DispOn | EXTPOSE_FLAG_Pera | EXTPOSE_FLAG_ShadowOff;
        memset(runner, 0, sizeof(Runner));
        runner->m_Index = i;
        s32 kind = kinds[i];
        switch (kind) {
        case RUNNER_KINO:
        case RUNNER_CHU:
        case RUNNER_BOM: {
            // The audience loop of the kind.
            std::string name;
            switch (kind) {
            case RUNNER_KINO:
                name = std::string("audience_KNP");
                break;
            case RUNNER_CHU:
                name = std::string("audience_TYUS");
                break;
            case RUNNER_BOM:
                name = std::string("audience_BOMN");
                break;
            default:
                name = std::string("audience_KNP");
                break;
            }
            s32 start = std::uniform_int_distribution<s32>(0, 3)(math::g_RandomEngine);
            s32 j = start;
            do {
                if (j == 0 && c0 > 0.0f) {
                    SetupCrowdRunner(npc, runner, kind, name, "普通");
                    c0 -= 1.0f;
                    break;
                }
                if (j == 1 && c1 > 0.0f) {
                    SetupCrowdRunner(npc, runner, kind, name, "慎重");
                    c1 -= 1.0f;
                    break;
                }
                if (j == 2 && c2 > 0.0f) {
                    SetupCrowdRunner(npc, runner, kind, name, "大胆");
                    c2 -= 1.0f;
                    break;
                }
                if (j == 3 && c3 > 0.0f) {
                    SetupCrowdRunner(npc, runner, kind, name, "おバカ");
                    c3 -= 1.0f;
                    break;
                }
                j = (j + 1) % 4;
            } while (j != start);
            break;
        }
        case RUNNER_L:
            SetupSpecialRunner(npc, runner, RUNNER_L, "ルイージ");
            playRunnerSe(*runner, "SE_EVT_yuu_LUG_Runnner_lp");
            break;
        case RUNNER_N:
            SetupSpecialRunner(npc, runner, RUNNER_N, "ノコリン");
            playRunnerSe(*runner, "SE_EVT_yuu_NOKR_Runnner_lp");
            break;
        case RUNNER_J:
            SetupSpecialRunner(npc, runner, RUNNER_J, "情報屋");
            playRunnerSe(*runner, "SE_EVT_yuu_JHK_Runnner_lp");
            break;
        }
        g_Runners[kind]--;
    }
    if (kinds != nullptr) {
        mem::g_Manager->Free(kinds);
    }
    g_TouchCount = 0;
}

/** The height of the course at (x, z): g_Course's cell, in tenths, or -50 off the course and in its holes. */
static inline f32 GetCourseHeight(f32 x, f32 z) {
    if (x < -43.0f || x >= 347.0f || z < -15.0f || z >= 15.0f) {
        return COURSE_HOLE;
    }
    f32 cell = static_cast<s32>(std::floor((x + 43.0f) / 5.0f)) + static_cast<s32>(std::floor((z + 15.0f) / 5.0f)) * COURSE_LENGTH;
    s16 height = (&g_Course[0][0])[static_cast<s32>(cell)];
    if (height == COURSE_HOLE || height == 0) {
        return height;
    }
    return height * 0.1f;
}

/** The course's tile (the two digits of s_Course) under x, or 0 past the goal. */
static inline u32 GetCourseTile(f32 x) {
    u32 tile = 0;
    if (!(x > 302.0f)) {
        const char* at = &s_Course[static_cast<s32>(std::floor((x + 43.0f) / 5.0f)) << 1];
        tile = static_cast<s8>(at[0]) * 10 + static_cast<s8>(at[1]) - '0' * 11;
    }
    return tile;
}

/** A random motion of the running entries of the runner's kind (the special runners have one). */
static inline void SetRunAnime(wld::fld::nannpc::MassNpc* npc, s32 kind) {
    s32 anime = 40;
    switch (kind) {
    case RUNNER_KINO:
        anime = std::uniform_int_distribution<s32>(8, 13)(math::g_RandomEngine);
        break;
    case RUNNER_CHU:
        anime = std::uniform_int_distribution<s32>(35, 38)(math::g_RandomEngine);
        break;
    case RUNNER_BOM:
        anime = std::uniform_int_distribution<s32>(22, 26)(math::g_RandomEngine);
        break;
    case RUNNER_L:
        break;
    case RUNNER_N:
        anime = 42;
        break;
    case RUNNER_J:
        anime = 44;
        break;
    default:
        return;
    }
    npc->texId = anime;
}

/** A random motion of the waiting entries of the runner's kind. */
static inline void SetWaitAnime(wld::fld::nannpc::MassNpc* npc, s32 kind) {
    s32 anime = 39;
    switch (kind) {
    case RUNNER_KINO:
        anime = std::uniform_int_distribution<s32>(0, 7)(math::g_RandomEngine);
        break;
    case RUNNER_CHU:
        anime = std::uniform_int_distribution<s32>(27, 34)(math::g_RandomEngine);
        break;
    case RUNNER_BOM:
        anime = std::uniform_int_distribution<s32>(14, 21)(math::g_RandomEngine);
        break;
    case RUNNER_L:
        break;
    case RUNNER_N:
        anime = 41;
        break;
    case RUNNER_J:
        anime = 43;
        break;
    default:
        return;
    }
    npc->texId = anime;
}

/** A random motion of the excited entries of the runner's kind. */
static inline void SetExciteAnime(wld::fld::nannpc::MassNpc* npc, s32 kind) {
    s32 anime = 83;
    switch (kind) {
    case RUNNER_KINO:
        anime = std::uniform_int_distribution<s32>(53, 56)(math::g_RandomEngine);
        break;
    case RUNNER_CHU:
        anime = std::uniform_int_distribution<s32>(77, 80)(math::g_RandomEngine);
        break;
    case RUNNER_BOM:
        anime = std::uniform_int_distribution<s32>(65, 68)(math::g_RandomEngine);
        break;
    case RUNNER_L:
        break;
    case RUNNER_N:
        anime = 86;
        break;
    case RUNNER_J:
        anime = 89;
        break;
    default:
        return;
    }
    npc->texId = anime;
}

/**
 * The runner starts (`on`) or stops cheering: the motion of the pose `pose` (0 to 3, the start and goal
 * entries' lowest frame) for the plain kinds, the special runners' own motion from its start.
 */
static inline void SetCheerAnime(wld::fld::nannpc::MassNpc* npc, s32 kind, s32 pose, bool on) {
    switch (kind) {
    case RUNNER_KINO:
        npc->texId = pose + (on ? 45 : 49);
        break;
    case RUNNER_BOM:
        npc->texId = pose + (on ? 57 : 61);
        break;
    case RUNNER_CHU:
        npc->texId = pose + (on ? 69 : 73);
        break;
    case RUNNER_L:
        npc->texId = on ? 81 : 82;
        wld::fld::nannpc::ResetEntryAnime(on ? 81 : 82);
        break;
    case RUNNER_N:
        npc->texId = on ? 84 : 85;
        wld::fld::nannpc::ResetEntryAnime(on ? 84 : 85);
        break;
    case RUNNER_J:
        npc->texId = on ? 87 : 88;
        wld::fld::nannpc::ResetEntryAnime(on ? 87 : 88);
        break;
    }
}

/** Whether `value` is 0, but for the rounding. */
static inline bool IsZero(f32 value) {
    f32 abs = __builtin_fabsf(value);
    return abs <= FLT_EPSILON || abs <= abs * FLT_EPSILON;
}

/** The power (per frame) of the last fan whose box holds `pos`; `any` also takes negative powers. */
static inline f32 GetFanPower(const math::Vec3& pos, bool any) {
    const std::unordered_map<std::string, Fan>& fans = g_Fans;
    f32 power = 0.0f;
    for (auto entry : g_FanPow) {
        const std::string& name = entry.first;
        const f32& pow = entry.second;
        bool on = any ? !IsZero(pow) : pow > 0.0f;
        if (on) {
            const Fan& fan = fans.find(name)->second;
            if (fan.contains(pos)) {
                power = pow / 60.0f;
            }
        }
    }
    return power;
}

/** The direction from `pos` to 5 ahead at the side `side`, its side part scaled by `stamina`. */
static inline math::Vec3 GetSteer(const math::Vec3& pos, f32 side, f32 stamina) {
    math::Vec3 dir = math::Vec3(pos.get_x() + 5.0f, pos.get_y(), side) - pos;
    dir.Normalize();
    dir = math::Vec3(dir.get_x(), dir.get_y(), stamina * dir.get_z());
    dir.Normalize();
    return dir;
}

/** The runner jumps. */
static inline void StartJump(Runner* runner) {
    const RunnerData* data = g_RunnerData[static_cast<u32>(runner->m_Kind)];
    runner->m_State = RUNNER_STATE_JUMP;
    runner->m_Speed = data->m_JumpSpeed / 60.0f;
    runner->m_Wait = 0.0f;
    runner->m_SpeedY = data->m_JumpSpeedY;
}

/** The frames of the field timer this frame, in milliseconds. */
static inline f32 FieldStepMsec() {
    return sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * -16.666666f;
}

/**
 * The crowd's main hook, each frame of the race: Mario's place (the final one once he passes x 302), the
 * motion frames of the start and goal poses (entries 45-48), the fans' boxes (g_Fans, rebuilt from g_FanPow
 * and the map's shapes), each runner's run along its lane of g_Course by its AI pattern, and the loops'
 * volume and pitch.
 */
void updateRace() {
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    Runner* runner = g_Race.m_Runners;
    wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
    math::Vec3 marioPos = mario->m_Position;
    if (g_Race.m_Ranking == 0 && marioPos.get_x() >= 302.0f) {
        g_Race.m_Ranking = g_Race.m_MarioPlace;
    }
    /**
     * By group (0 every running plain runner, 1 to 3 the plain kinds): the nearest distance to Mario and the
     * farthest and nearest x.
     */
    f32 nearest[4];
    f32 maxX[4];
    f32 minX[4];
    for (s32 i = 0; i < 4; i++) {
        nearest[i] = 10000.0f;
        maxX[i] = -10000.0f;
        minX[i] = 10000.0f;
    }
    f32 frame;
    s32 pose;
    {
        f32 frames[4] = {wld::fld::nannpc::GetEntryAnimeFrame(45), wld::fld::nannpc::GetEntryAnimeFrame(46),
                         wld::fld::nannpc::GetEntryAnimeFrame(47), wld::fld::nannpc::GetEntryAnimeFrame(48)};
        f32* lowest = std::min_element(frames, frames + 4);
        frame = *lowest;
        pose = static_cast<s32>(lowest - frames);
    }
    // How near a runner touches Mario: nearer in x when he is a slit.
    math::Vec3 touch = mario->m_Pera->m_Type == wld::chr::PERA_SLIT ? math::Vec3(1.3f, 2.5f, 2.5f)
                                                                    : math::Vec3(2.5f, 2.5f, 2.5f);

    // The fans' boxes, from the map's shapes named after them.
    g_Fans.clear();
    for (auto& entry : g_FanPow) {
        wld::fld::gmap::Manager* gmaps = wld::fld::g_Manager->m_GmapManager;
        s32 count = 0;
        for (auto it = gmaps->m_ChrList.begin(), end = gmaps->m_ChrList.end(); it != end; ++it) {
            count++;
        }
        if (count == 0) {
            continue;
        }
        wld::fld::gmap::Gmap* gmap = gmaps->getGmap();
        if (gmap == nullptr || gmap->m_HitShape == nullptr) {
            continue;
        }
        collision::object::ObjRoot* root = gmap->m_HitShape;
        for (auto& shape : root->m_Shapes) {
            std::string_view name = entry.first;
            auto* obj = shape.get();
            if (std::string_view(obj->m_Name) != name) {
                continue;
            }
            obj->MarkChanged();
            const collision::shape::OBB& src = obj->GetShape<collision::shape::OBB>();
            math::Mtx43 local = math::Mtx43::MakeTranspose(src.matrix);
            // FAKE: the game runs the guard of Zero()'s static here and drops the vector.
            math::Vec3::Zero();
            collision::shape::OBB box(src);
            g_Fans.emplace(entry.first, Fan(box, local));
        }
    }

    {
        f32 cheerExcite = std::fmin(std::fmax(frame, 1.0f), 29.0f);
        f32 calmExcite = std::fmin(std::fmax(30.0f - frame, 1.0f), 29.0f);
        for (s32 i = 0; i < wld::fld::nannpc::GetMassWork().num; i++, npc++, runner++) {
            if (!g_RacePlaying) {
                continue;
            }
            if (runner->m_State == RUNNER_STATE_GOAL) {
                if (runner->m_Cheer) {
                    runner->m_Cheer = false;
                    runner->m_FanTime = 0.0f;
                    runner->m_Excite = calmExcite;
                    SetCheerAnime(npc, runner->m_Kind, pose, false);
                }
                if (runner->m_Excite > 0.0f) {
                    runner->m_Excite = std::fmin(std::fmax(runner->m_Excite - 2.0f, 0.0f), 30.0f);
                    if (runner->m_Excite <= 0.0f) {
                        SetWaitAnime(npc, runner->m_Kind);
                    }
                }
                // Making room at the goal for a runner just behind.
                if (std::uniform_int_distribution<s32>(0, 1000)(math::g_RandomEngine) < 500) {
                    math::Vec3 pos = npc->pos;
                    f32 z = pos.get_z();
                    const wld::fld::nannpc::MassNpc* crowd = wld::fld::nannpc::GetMassWork().table.get();
                    const Runner* other = g_Race.m_Runners;
                    for (s32 j = 0; j < wld::fld::nannpc::GetMassWork().num; j++, other++, crowd++) {
                        if (other->m_State == RUNNER_STATE_GOAL && other != runner) {
                            math::Vec3 diff = crowd->pos - pos;
                            if (diff.get_x() >= -3.0f && diff.get_x() <= 3.0f && diff.get_z() >= 0.0f &&
                                diff.get_z() < 0.14f) {
                                npc->pos.set_z(z - 0.035f);
                                break;
                            }
                        }
                    }
                }
            } else {
                math::Vec3 pos = npc->pos;
                if (runner->m_State == RUNNER_STATE_FALLEN) {
                    if (pos.get_y() > -50.0f) {
                        npc->pos.set_y(pos.get_y() + runner->m_SpeedY);
                    }
                } else {
                    if (runner->m_State == RUNNER_STATE_START) {
                        runner->m_State = RUNNER_STATE_RUN;
                        SetRunAnime(npc, runner->m_Kind);
                    }
                    math::Vec3 now(pos.get_x(), pos.get_y(), pos.get_z());
                    wld::fld::player::Player* player = wld::fld::player::g_Manager->find("mario");
                    const RunnerData* data = g_RunnerData[static_cast<u32>(runner->m_Kind)];
                    const RunnerAIData* ai = g_AIPatterns[runner->m_Pattern];
                    if (runner->m_State == RUNNER_STATE_RUN) {
                        // The pace: a new one drawn by the distance to Mario when the last runs out.
                        if (runner->m_Wait <= 0.0f) {
                            f32 lo;
                            f32 range;
                            f32 ahead = now.get_x() - player->m_Position.get_x();
                            if (ai->m_NearDist > ahead) {
                                range = ai->m_NearSpeed[1] - ai->m_NearSpeed[0];
                                lo = ai->m_NearSpeed[0];
                            } else if (ai->m_MidDist > ahead) {
                                range = ai->m_MidSpeed[1] - ai->m_MidSpeed[0];
                                lo = ai->m_MidSpeed[0];
                            } else {
                                range = ai->m_FarSpeed[1] - ai->m_FarSpeed[0];
                                lo = ai->m_FarSpeed[0];
                            }
                            f32 speed = lo + range * std::generate_canonical<f32, 24>(math::g_RandomEngine);
                            runner->m_SpeedTime = 1000.0f;
                            runner->m_TargetSpeed = speed / 60.0f;
                            runner->m_Wait = math::Randf(ai->m_PaceTime[0], ai->m_PaceTime[1]);
                        } else {
                            runner->m_Wait += FieldStepMsec();
                        }
                        runner->m_SpeedTime += FieldStepMsec();
                        if (runner->m_SpeedTime < 0.0f) {
                            runner->m_SpeedTime = 0.0f;
                        }
                        runner->m_Speed = IntplValue(runner->m_Speed, runner->m_TargetSpeed, 0,
                                                     static_cast<s32>(1000.0f - runner->m_SpeedTime), 1000, false);
                        u32 tile = GetCourseTile(now.get_x());
                        const RunnerAIData* pattern = g_AIPatterns[runner->m_Pattern];
                        f32 side = runner->m_StartPos.get_z();
                        bool left;
                        if (side == 0.0f) {
                            left = std::uniform_int_distribution<s32>(0, 1)(math::g_RandomEngine) == 0;
                        } else {
                            left = side >= 0.0f;
                        }
                        math::Vec3 dir(1.0f, 0.0f, 0.0f);
                        s32 dodge = 0;
                        // The tiles that warn of a hole come in fours, the last one right in front of it; m_Move
                        // is at which of the four the runner turns towards the free lanes.
                        f32 lane = side / 30.0f;
                        switch (tile) {
                        case 0:
                            if (pattern->m_Steer) {
                                dir = GetSteer(now, runner->m_StartPos.get_z() + 0.0f, runner->m_Stamina);
                            }
                            break;
                        case 2:  // the hole leaves the outermost lanes
                        case 3:
                        case 4:
                        case 5:
                            if (static_cast<s32>(tile - 2) >= runner->m_Move) {
                                if (left) {
                                    dir = GetSteer(now, lane * 10.0f + 10.0f - 0.5f, runner->m_Stamina);
                                } else {
                                    dir = GetSteer(now, lane * 10.0f - 10.0f + 0.5f, runner->m_Stamina);
                                }
                            }
                            dodge = DODGE_TURN;
                            break;
                        case 10:  // some runners change their lanes
                        case 29:
                            if (runner->m_Tile != 10 && runner->m_Tile != 29) {
                                s32 pick = std::uniform_int_distribution<s32>(0, 2)(math::g_RandomEngine);
                                f32 off = pick == 0 ? -10.0f : (pick == 2 ? 10.0f : 0.0f);
                                f32 z = lane * 10.0f + off;
                                math::Vec3 start = runner->m_StartPos;
                                start.set_z(std::fmin(std::fmax(z, -14.5f), 14.5f));
                                runner->m_StartPos = start;
                            }
                            break;
                        case 12:  // the way on is on the right
                        case 13:
                        case 14:
                        case 15:
                            if (static_cast<s32>(tile - 12) >= runner->m_Move) {
                                math::Vec3 to = GetSteer(now, lane * 10.0f + -10.0f + 0.0f, runner->m_Stamina);
                                if (!(__builtin_fabsf(to.get_z()) > pattern->m_SteerLimit)) {
                                    dir = to;
                                }
                            }
                            break;
                        case 16:  // the way on is in the middle
                        case 17:
                        case 18:
                        case 19:
                            if (static_cast<s32>(tile - 16) >= runner->m_Move) {
                                math::Vec3 to = GetSteer(now, lane * 10.0f + 0.0f + 0.0f, runner->m_Stamina);
                                if (!(__builtin_fabsf(to.get_z()) > pattern->m_SteerLimit)) {
                                    dir = to;
                                }
                            }
                            break;
                        case 20:  // the way on is on the left
                        case 21:
                        case 22:
                        case 23:
                            if (static_cast<s32>(tile - 20) >= runner->m_Move) {
                                math::Vec3 to = GetSteer(now, lane * 10.0f + 10.0f + 0.0f, runner->m_Stamina);
                                if (!(__builtin_fabsf(to.get_z()) > pattern->m_SteerLimit)) {
                                    dir = to;
                                }
                            }
                            break;
                        case 24:  // the hole leaves the two outer lanes of each side
                        case 25:
                        case 26:
                        case 27:
                            if (static_cast<s32>(tile - 24) >= runner->m_Move) {
                                if (left) {
                                    dir = GetSteer(now, lane * 20.0f + 5.0f + 0.0f, runner->m_Stamina);
                                } else {
                                    dir = GetSteer(now, lane * 20.0f - 5.0f + 0.0f, runner->m_Stamina);
                                }
                            }
                            dodge = DODGE_TURN;
                            break;
                        default:
                            break;
                        }
                        if (dodge == 0 && runner->m_Cheer) {
                            dodge = pattern->m_Dodge == DODGE_STOP ? DODGE_STOP
                                                                   : (pattern->m_Dodge == DODGE_TURN ? DODGE_TURN : 0);
                        }
                        // Off the course or over a hole ahead: stop, or turn aside.
                        math::Vec3 next = now + dir * runner->m_Speed;
                        if (GetCourseHeight(next.get_x(), next.get_z()) <= -10.0f) {
                            math::Vec3 turn;
                            switch (dodge) {
                            case DODGE_STOP:
                                turn = math::Vec3(0.0f, 0.0f, 0.0f);
                                break;
                            case DODGE_TURN:
                                switch (tile) {
                                case 2:
                                case 3:
                                case 4:
                                case 5:
                                case 24:
                                case 25:
                                case 26:
                                case 27:
                                    if (left) {
                                        turn = math::Vec3(0.0f, 0.0f, 1.0f);
                                    } else {
                                        turn = math::Vec3(0.0f, 0.0f, -1.0f);
                                    }
                                    break;
                                case 12:
                                case 13:
                                case 14:
                                case 15:
                                    turn = math::Vec3(0.0f, 0.0f, -1.0f);
                                    break;
                                case 20:
                                case 21:
                                case 22:
                                case 23:
                                    turn = math::Vec3(0.0f, 0.0f, 1.0f);
                                    break;
                                case 16:
                                case 17:
                                case 18:
                                case 19:
                                    if (left) {
                                        turn = math::Vec3(0.0f, 0.0f, -1.0f);
                                    } else {
                                        turn = math::Vec3(0.0f, 0.0f, 1.0f);
                                    }
                                    break;
                                default:
                                    goto keep;
                                }
                                break;
                            default:
                                goto keep;
                            }
                            // FAKE: `_v`, not `=`, which would clear w again.
                            dir._v = turn._v;
                        }
                    keep:
                        runner->m_Tile = tile;
                        if (runner->m_Excite != 0.0f) {
                            now += dir * (runner->m_Speed * 0.5f);
                        } else {
                            now += dir * runner->m_Speed;
                        }

                        // The fans: cheering starts after a while in a fan's box and ends after a
                        // while out of them.
                        f32 power = GetFanPower(now, true);
                        if (IsZero(power)) {
                            if (runner->m_Cheer) {
                                runner->m_FanTime += FieldStepMsec();
                                if (runner->m_FanTime <= 0.0f) {
                                    runner->m_Cheer = false;
                                    runner->m_FanTime = 0.0f;
                                    runner->m_Excite = calmExcite;
                                    SetCheerAnime(npc, runner->m_Kind, pose, false);
                                }
                            } else {
                                runner->m_FanTime = math::Randf(ai->m_CalmTime[0], ai->m_CalmTime[1]);
                            }
                        } else {
                            if (!runner->m_Cheer) {
                                runner->m_FanTime += FieldStepMsec();
                                if (runner->m_FanTime <= 0.0f) {
                                    runner->m_FanTime = 0.0f;
                                    runner->m_Cheer = true;
                                    runner->m_Excite = cheerExcite;
                                    SetCheerAnime(npc, runner->m_Kind, pose, true);
                                }
                            } else {
                                runner->m_FanTime = math::Randf(ai->m_CheerTime[0], ai->m_CheerTime[1]);
                            }
                        }
                        if (!runner->m_Cheer) {
                            now.set_z(power * data->m_FanPush + now.get_z());
                        }
                        // A step up ahead or a drop: the jump or the fall.
                        f32 ahead = GetCourseHeight(now.get_x() + data->m_JumpAhead + 1.0f, now.get_z());
                        if (now.get_y() < ahead) {
                        jump:
                            StartJump(runner);
                        } else if (runner->m_State != RUNNER_STATE_JUMP) {
                            f32 ground = GetCourseHeight(now.get_x(), now.get_z());
                            if (now.get_y() > ground) {
                                if (ground <= -50.0f) {
                                    // FAKE: one copy of the jump's start, as in the game.
                                    goto jump;
                                } else {
                                    runner->m_Wait = 0.0f;
                                    runner->m_State = RUNNER_STATE_FALL;
                                    runner->m_SpeedY = 0.0f;
                                }
                            }
                        }
                        if (runner->m_State == RUNNER_STATE_JUMP || runner->m_State == RUNNER_STATE_FALL) {
                            now.set_y(now.get_y() + runner->m_SpeedY);
                            bool landed = false;
                            if (runner->m_SpeedY < 0.0f) {
                                f32 ground = GetCourseHeight(now.get_x(), now.get_z());
                                if (now.get_y() <= ground && !(__builtin_fabsf(ground - now.get_y()) > 2.0f)) {
                                    runner->m_SpeedY = 0.0f;
                                    now.set_y(ground);
                                    runner->m_State = RUNNER_STATE_RUN;
                                    landed = true;
                                }
                            }
                            if (!landed) {
                                const RunnerData* kindData = g_RunnerData[static_cast<u32>(runner->m_Kind)];
                                runner->m_SpeedY -= kindData->m_Gravity / 60.0f;
                                f32 slowest = kindData->m_MinSpeedY / 60.0f;
                                if (runner->m_SpeedY < slowest) {
                                    runner->m_SpeedY = slowest;
                                }
                            }
                        }
                    } else if (runner->m_State == RUNNER_STATE_JUMP || runner->m_State == RUNNER_STATE_FALL) {
                        now.set_x(now.get_x() +
                                  (runner->m_Excite != 0.0f ? runner->m_Speed * 0.5f : runner->m_Speed));
                        f32 power = GetFanPower(now, false);
                        if (!runner->m_Cheer) {
                            now.set_z(now.get_z() + power * data->m_FanPush);
                        }
                        if (runner->m_State == RUNNER_STATE_JUMP || runner->m_State == RUNNER_STATE_FALL) {
                            now.set_y(now.get_y() + runner->m_SpeedY);
                            bool landed = false;
                            if (runner->m_SpeedY < 0.0f) {
                                f32 ground = GetCourseHeight(now.get_x(), now.get_z());
                                if (now.get_y() <= ground && !(__builtin_fabsf(ground - now.get_y()) > 2.0f)) {
                                    runner->m_SpeedY = 0.0f;
                                    now.set_y(ground);
                                    runner->m_State = RUNNER_STATE_RUN;
                                    landed = true;
                                }
                            }
                            if (!landed) {
                                const RunnerData* kindData = g_RunnerData[static_cast<u32>(runner->m_Kind)];
                                runner->m_SpeedY -= kindData->m_Gravity / 60.0f;
                                f32 slowest = kindData->m_MinSpeedY / 60.0f;
                                if (runner->m_SpeedY < slowest) {
                                    runner->m_SpeedY = slowest;
                                }
                            }
                        }
                    }
                    if (now.get_y() <= -10.0f) {
                        runner->m_State = RUNNER_STATE_FALLEN;
                    } else if (!(now.get_x() < 302.0f) &&
                               now.get_x() > runner->m_Pos.get_x() - math::Randf(2.0f)) {
                        f32 excite = runner->m_Excite;
                        s32 kind = runner->m_Kind;
                        runner->m_State = RUNNER_STATE_GOAL;
                        if (excite <= 0.0f) {
                            SetWaitAnime(npc, kind);
                        }
                        g_Race.m_MarioPlace++;
                    }
                    // The excitement rises while cheering and falls after.
                    f32 excite = runner->m_Excite;
                    if (!runner->m_Cheer) {
                        runner->m_Excite = std::fmin(std::fmax(excite - 2.0f, 0.0f), 30.0f);
                        if (excite > 0.0f && runner->m_Excite <= 0.0f) {
                            if (runner->m_State != RUNNER_STATE_GOAL) {
                                SetRunAnime(npc, runner->m_Kind);
                            } else {
                                SetWaitAnime(npc, runner->m_Kind);
                            }
                        }
                    } else {
                        runner->m_Excite = std::fmin(std::fmax(excite + 2.0f, 0.0f), 30.0f);
                        if (excite < 30.0f && runner->m_Excite >= 30.0f) {
                            SetExciteAnime(npc, runner->m_Kind);
                        }
                    }
                    npc->pos = now;
                }
            }
            math::Vec3 pos = npc->pos;
            f32 y = pos.get_y();
            // The special runners' voices follow them.
            s32 kind = runner->m_Kind;
            snd::Handle actor;
            if (kind == RUNNER_L) {
                actor = g_RaceActors[0];
            } else if (kind == RUNNER_N) {
                actor = g_RaceActors[1];
            } else if (kind == RUNNER_J) {
                actor = g_RaceActors[2];
            }
            if (actor.isValid()) {
                f32 z = pos.get_z();
                static_cast<snd::Actor*>(actor.GetPtr())->SetPos(pos.get_x(), y, z);
            }
            math::Vec3 diff = pos - marioPos;
            if (kind < RUNNER_L) {
                s32 group = kind + 1;
                s32 state = runner->m_State;
                f32 dist = __builtin_fabsf(diff.get_x());
                if (state != RUNNER_STATE_FALLEN) {
                    if (state == RUNNER_STATE_RUN) {
                        if (dist < nearest[0]) {
                            nearest[0] = dist;
                        }
                        if (maxX[0] < pos.get_x()) {
                            maxX[0] = pos.get_x();
                        }
                        if (minX[0] > pos.get_x()) {
                            minX[0] = pos.get_x();
                        }
                    }
                    if (dist < nearest[group]) {
                        nearest[group] = dist;
                    }
                    if (maxX[group] < pos.get_x()) {
                        maxX[group] = pos.get_x();
                    }
                    if (minX[group] > pos.get_x()) {
                        minX[group] = pos.get_x();
                    }
                }
            }
            // A runner brushing past Mario shakes the controller.
            if (__builtin_fabsf(diff.get_x()) <= touch.get_x() && __builtin_fabsf(diff.get_z()) <= touch.get_z()) {
                // FAKE: the tests read into bools first, for the game's blocks.
                bool nearY = __builtin_fabsf(y - marioPos.get_y()) <= touch.get_y();
                bool before = marioPos.get_x() < 302.0f;
                bool above = marioPos.get_y() >= -10.0f;
                bool few = g_TouchCount < 4;
                if (nearY && before && above && few) {
                    g_TouchCount += 2;
                }
            }
        }
    }
    // FAKE: the empty arm: the game tests `count < 1`.
    if (g_TouchCount <= 0) {
    } else {
        if ((g_TouchCount & 1) == 0) {
            wld::fld::player::Player* player = wld::fld::player::g_Manager->find("mario");
            PlayTouch(player->m_Position);
        }
        g_TouchCount--;
        if (g_TouchCount < 0) {
            g_TouchCount = 0;
        }
    }
    // The crowd's loops: louder the nearer the runners, panned between the first and the last.
    if (g_RacePlaying) {
        f32 front = marioPos.get_x() + 30.0f;
        f32 back = marioPos.get_x() - 30.0f;
        for (s32 i = 0; i < 4; i++) {
            if (g_RunnerSe[i].isValid()) {
                f32 near = std::fmax(std::fmin(nearest[i], 30.0f), 10.0f);
                snd::se::SetVolume(g_RunnerSe[i], ((near - 10.0f) / -20.0f + 1.0f) * 0.8f + 0.2f, snd::Fade(0.0f));
                f32 far = std::fmax(std::fmin(maxX[i], front), back);
                f32 at = far;
                if (!(far < marioPos.get_x())) {
                    at = std::fmax(std::fmin(minX[i], front), back);
                    if (!(at > marioPos.get_x())) {
                        at += (far - at) * 0.5f;
                    }
                }
                snd::se::SetPitch(g_RunnerSe[i], ((at - marioPos.get_x()) / 30.0f) * 0.4f, snd::Fade(0.0f));
            }
        }
    }
    if (g_RaceFinished == true) {
        for (s32 i = 0; i < 7; i++) {
            if (g_RunnerSe[i].isValid()) {
                snd::se::Stop(g_RunnerSe[i], snd::Fade(0.0f));
                g_RunnerSe[i] = snd::Handle();
            }
        }
        for (s32 i = 0; i < 3; i++) {
            if (g_RaceActors[i].isValid()) {
                snd::g_Manager->ReleaseActor(g_RaceActors[i], false);
                g_RaceActors[i] = snd::Handle();
            }
        }
    }
    // Mario's place now: one more than the runners ahead of him or at the goal.
    {
        g_Race.m_NowRanking = 1;
        Runner* r;
        wld::fld::nannpc::MassNpc* crowd = wld::fld::nannpc::GetMassWork().table.get();
        r = g_Race.m_Runners;
        wld::fld::player::Player* me = wld::fld::player::g_Manager->find("mario");
        math::Vec3 mePos = me->m_Position;
        for (s32 i = 0; i < wld::fld::nannpc::GetMassWork().num; i++, crowd++, r++) {
            if (r->m_State != RUNNER_STATE_FALLEN &&
                (r->m_State == RUNNER_STATE_GOAL || mePos.get_x() < crowd->pos.get_x())) {
                g_Race.m_NowRanking++;
            }
        }
    }
    g_RaceFinished = false;
}

}  // namespace yuu_03

/** Puts the runners and the crowd of the race on the map. */
static void evt_ext_entry() {
    wld::fld::nannpc::SetupWithCount(EXT_NUM, s_RaceEntries, yuu_03::initRace, yuu_03::updateRace, nullptr);
    as::Context::current()->done();
}

/** Adds the fan `fanName`, with no power yet. */
static void setFanName(const as::string& fanName) {
    as::Context::current()->done();
    yuu_03::g_FanPow[std::string(fanName.c_str())] = 0.0f;
}

/** Sets the power of the fan `fanName`, if it was added. */
static void setFanPow(const as::string& fanName, f32 v) {
    as::Context::current()->done();
    const std::unordered_map<std::string, f32>& fanPow = yuu_03::g_FanPow;
    if (fanPow.find(std::string(fanName.c_str())) == fanPow.end()) {
        return;
    }
    yuu_03::g_FanPow[std::string(fanName.c_str())] = v;
}

/** Sets the pattern the runners run by. */
static void setAIpattern(const as::string& pattern) {
    as::Context::current()->done();
    const as::basic_string& text = pattern;
    yuu_03::g_AIPattern.assign(text.data(), text.size());
}

/** Starts the race again: the fans cleared, the race stopped and reset. */
static void restart() {
    yuu_03::g_FanPow.clear();
    yuu_03::g_RacePlaying = false;
    yuu_03::g_RaceFinished = false;
    yuu_03::resetRace();
    as::Context::current()->done();
}

/** Sets how many runners of each kind run. */
static void setRunner(s32 kino, s32 chu, s32 bom, s32 l, s32 n, s32 j) {
    as::Context::current()->done();
    yuu_03::g_Runners.m_Kino = kino;
    yuu_03::g_Runners.m_Chu = chu;
    yuu_03::g_Runners.m_Bom = bom;
    yuu_03::g_Runners.m_L = l;
    yuu_03::g_Runners.m_N = n;
    yuu_03::g_Runners.m_J = j;
}

/** Sets the voices of the three special runners to full volume. */
void SetRaceVoicesFullVolume() {
    for (s32 i = 0; i < 3; i++) {
        if (yuu_03::g_RunnerSe[yuu_03::RACE_VOICE + i].isValid()) {
            snd::se::SetVolume(yuu_03::g_RunnerSe[yuu_03::RACE_VOICE + i], 1.0f, snd::Fade(0.0f));
        }
    }
}

/** Starts or stops the race. */
static void setPlaying(bool playing) {
    yuu_03::g_RacePlaying = playing;
    if (playing) {
        SetRaceVoicesFullVolume();
    }
    as::Context::current()->done();
}

/** How often the race was played. */
static s32 getPlayCount() {
    as::Context::current()->done();
    return g_PouchData->yuugijouWork.yuu03PlayCount;
}

/** Sets how often the race was played. */
static void setPlayCount(s32 v) {
    g_PouchData->yuugijouWork.yuu03PlayCount = v;
    as::Context::current()->done();
}

/** Entry `idx` of the race's ranking: rank, record, casino medals and the date. */
static void getRanking(s32 idx, s32& rank, f32& record, s32& monte, as::string& date) {
    as::Context::current()->done();
    rank = g_PouchData->yuugijouWork.yuu03Ranking[idx].rank;
    record = g_PouchData->yuugijouWork.yuu03Ranking[idx].record;
    monte = g_PouchData->yuugijouWork.yuu03Ranking[idx].monte;
    date = as::string(g_PouchData->yuugijouWork.yuu03Ranking[idx].date.c_str());
}

/** Mario's place at the finish; 0 while he runs. */
static s32 getRanking() {
    return yuu_03::g_Race.m_Ranking;
}

/** Writes entry `idx` of the race's ranking. */
static void setRanking(s32 idx, s32 rank, f32 record, s32 monte, as::string date) {
    g_PouchData->yuugijouWork.yuu03Ranking[idx].rank = rank;
    g_PouchData->yuugijouWork.yuu03Ranking[idx].record = record;
    g_PouchData->yuugijouWork.yuu03Ranking[idx].monte = monte;
    g_PouchData->yuugijouWork.yuu03Ranking[idx].date = std::string(date.c_str());
    as::Context::current()->done();
}

/** Mario's place at this moment of the race. */
static s32 getNowRanking() {
    return yuu_03::g_Race.m_NowRanking;
}

/** Ends the race. */
static void setFinish() {
    yuu_03::g_RaceFinished = true;
    as::Context::current()->done();
}

/** The script API of namespace `yuu_03`. */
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
