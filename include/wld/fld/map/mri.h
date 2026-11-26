#pragma once

// The Great Tree (mri) and its puni minigames. Every unit that includes this header gets its own
// copy of the data below (internal linkage), which its static initialiser builds: the maze origin
// of each mri map and the names of the field characters the puni system spawns. The puni system
// itself (the units at 0x7100a8d3b8 onward and wld::fld::sentai::puni) is not decompiled yet.
// Names are invented (docs/NAME_PROVENANCE.md).

#include <cmath>
#include <string>

#include "math/random.h"
#include "math/vector.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace mri {

// Positions of the puni system's map scripts. Position4 and Position5 bound the area the punis
// are placed in (Setup); SetMaze takes the floor height of a maze from Position4, Position5,
// Position8 or Position9. The two areas are quadrilaterals on the XZ plane.
// FAKE: `used` keeps each of them in the units that never read them, as every unit of the game
// does.
__attribute__((used)) static math::Vec3 s_Position1(24.6f, 0.0f, 2.5f);
__attribute__((used)) static math::Vec3 s_Position2(-24.0f, 0.0f, -1.0f);
__attribute__((used)) static math::Vec3 s_Position3(21.0f, 14.0f, 13.0f);
__attribute__((used)) static math::Vec3 s_Position4(-30.0f, 0.0f, 12.0f);
__attribute__((used)) static math::Vec3 s_Position5(27.0f, -10.0f, -7.7f);
__attribute__((used)) static math::Vec3 s_Position6(-14.0f, 0.0f, 0.0f);
__attribute__((used)) static math::Vec3 s_Position7(35.0f, 0.0f, 0.0f);
__attribute__((used)) static math::Vec3 s_Position8(25.0f, -8.0f, 12.5f);
__attribute__((used)) static math::Vec3 s_Position9(14.0f, 0.0f, 0.0f);
__attribute__((used)) static math::Vec3 s_AreaA[4] = {
    math::Vec3(66.5f, 0.0f, -10.0f), math::Vec3(72.5f, 0.0f, 20.0f),
    math::Vec3(-5.5f, 0.0f, 20.0f), math::Vec3(-2.5f, 0.0f, -10.0f),
};
__attribute__((used)) static math::Vec3 s_AreaB[4] = {
    math::Vec3(-1.0f, 0.0f, -10.0f), math::Vec3(6.0f, 0.0f, 20.0f),
    math::Vec3(-72.0f, 0.0f, 20.0f), math::Vec3(-67.0f, 0.0f, -10.0f),
};

// The names the puni system gives its characters (registered by mri_puni): for each kind, the
// NPC name (xxxSTRING), the character data (xxxGROUP) and its motions, one per pose (POSE_*_NUM).
// Names without a registration are invented (docs/NAME_PROVENANCE.md).
const std::string PUNISTRING = "プニsp";
const std::string PUNIGROUP = "プニ族ライト";
const std::string PUNIGROUP_HAGURE = "はぐれプニ族ライト";
const std::string PUNIANIM_NOM = "N_WaitA1";
const std::string PUNIANIM_NOM2 = "N_WaitA2";
const std::string PUNIANIM_WLK = "N_WalkA1";
const std::string PUNIANIM_WLK2 = "N_WalkA2";
const std::string PUNIANIM_RUN = "N_RunA1";
const std::string PUNIANIM_RUN2 = "N_RunA2";
const std::string PUNIANIM_DMG = "N_DamageA2";
const std::string PUNIANIM_DWN = "N_DownC1";
const std::string PUNIANIM_ROL = "N_DownA1";
const std::string PUNIANIM_END = "N_EndureA1";
const std::string PUNIANIM_HAG = "N_WaitA1";
const std::string PUNIANIM_JPU = "N_JumpA1";
const std::string PUNIANIM_JPD = "N_JumpA2";
const std::string PUNIANIM_WON = "N_SurpriseA1";
const std::string PUNIANIM_BUB = "N_BubbleA1";

const std::string TOGESTRING = "トゲsp";
const std::string TOGEGROUP = "トゲ族ライト";
const std::string TOGEANIM_NOM = "N_WaitA1";
const std::string TOGEANIM_WLK = "N_WalkA1";
const std::string TOGEANIM_RUN = "N_RunA1";
const std::string TOGEANIM_DMG = "N_DamageA1";
const std::string TOGEANIM_ROL = "N_DownA1";
const std::string TOGEANIM_CNF = "N_ConfuseA1";
const std::string TOGEANIM_DWN = "N_DeadA1";
const std::string TOGEANIM_HAG = "N_WaitA1";

const std::string GUIDESTRING = "ガイドsp";
const std::string GUIDEGROUP = "ガイド";
const std::string GUIDEANIM_NOM = "N_WaitA1";
const std::string GUIDEANIM_NOM2 = "N_WaitA2";
const std::string GUIDEANIM_WLK = "N_WalkA1";
const std::string GUIDEANIM_WLK2 = "N_WalkA2";
const std::string GUIDEANIM_RUN = "N_RunA1";
const std::string GUIDEANIM_RUN2 = "N_RunA2";
const std::string GUIDEANIM_DMG = "N_DamageA2";
const std::string GUIDEANIM_DWN = "N_DownC1";
const std::string GUIDEANIM_END = "N_EndureA1";
const std::string GUIDEANIM_ROL = "N_DownA1";
const std::string GUIDEANIM_HAG = "N_WaitA1";
const std::string GUIDEANIM_JPU = "N_JumpA1";
const std::string GUIDEANIM_JPD = "N_JumpA2";
const std::string GUIDEANIM_WON = "N_SurpriseA1";
const std::string GUIDEANIM_BUB = "N_BubbleA1";

const std::string GUIDESISSTRING = "ガイド妹sp";
const std::string GUIDESISGROUP = "ガイド妹";
const std::string GUIDESISANIM_NOM = "N_WaitA1";
const std::string GUIDESISANIM_NOM2 = "N_WaitA2";
const std::string GUIDESISANIM_WLK = "N_WalkA1";
const std::string GUIDESISANIM_WLK2 = "N_WalkA2";
const std::string GUIDESISANIM_RUN = "N_RunA1";
const std::string GUIDESISANIM_RUN2 = "N_RunA2";
const std::string GUIDESISANIM_DMG = "N_DamageA2";
const std::string GUIDESISANIM_DWN = "N_DownC1";
const std::string GUIDESISANIM_ROL = "N_DownA1";
const std::string GUIDESISANIM_END = "N_EndureA1";
const std::string GUIDESISANIM_HAG = "N_WaitA1";
const std::string GUIDESISANIM_JPU = "N_JumpA1";
const std::string GUIDESISANIM_JPD = "N_JumpA2";
const std::string GUIDESISANIM_WON = "N_SurpriseA1";
const std::string GUIDESISANIM_BUB = "N_BubbleA1";

const std::string CHIBITOGESTRING = "ちびトゲsp";
const std::string CHIBITOGEGROUP = "ちびトゲ";
const std::string CHIBITOGEANIM_NOM = "N_WaitA1";
const std::string CHIBITOGEANIM_WLK = "N_WalkA1";
const std::string CHIBITOGEANIM_RUN = "N_RunA1";
const std::string CHIBITOGEANIM_DMG = "N_DamageA1";
const std::string CHIBITOGEANIM_DWN = "N_DeadA1";
const std::string CHIBITOGEANIM_END = "N_EndureA1";
const std::string CHIBITOGEANIM_ROL = "N_FallA1";
const std::string CHIBITOGEANIM_HAG = "N_WaitA1";
const std::string CHIBITOGEANIM_JPU = "N_JumpA1";
const std::string CHIBITOGEANIM_JPD = "N_JumpA2";
const std::string CHIBITOGEANIM_WON = "N_SurpriseA1";
const std::string CHIBITOGEANIM_BUB = "N_BubbleA1";

const std::string RIVALSTRING = "ライバルsp";
const std::string RIVALGROUP = "ライバル";
const std::string RIVALANIM_NOM = "N_WaitA1";
const std::string RIVALANIM_NOM2 = "N_WaitA2";
const std::string RIVALANIM_WLK = "N_WalkA1";
const std::string RIVALANIM_WLK2 = "N_WalkA2";
const std::string RIVALANIM_RUN = "N_RunA1";
const std::string RIVALANIM_RUN2 = "N_RunA2";
const std::string RIVALANIM_DMG = "N_DamageA2";
const std::string RIVALANIM_DWN = "N_DownC1";
const std::string RIVALANIM_END = "N_EndureA1";
const std::string RIVALANIM_ROL = "N_DownA1";
const std::string RIVALANIM_HAG = "N_WaitA1";
const std::string RIVALANIM_JPU = "N_JumpA1";
const std::string RIVALANIM_JPD = "N_JumpA2";
const std::string RIVALANIM_WON = "N_SurpriseA1";
const std::string RIVALANIM_BUB = "N_BubbleA1";

const std::string DAI3STRING = "第三勢力部下sp";
const std::string DAI3GROUP = "c_zako_n";
const std::string DAI3ANIM_NOM = "S_1";
// The puni system's constants, registered by mri_puni (the names are the script's).
const s32 PUNI_MODE_NORMAL = 0;
const s32 PUNI_MODE_PARENT = 1;
const s32 PUNI_MODE_PARENT_MAIN = 2;
const s32 PUNI_MODE_SEARCH = 3;
const s32 PUNI_MODE_MASS = 4;
const s32 PUNI_MODE_AWAY_JUMP = 5;
const s32 PUNI_MODE_AWAY = 6;
const s32 PUNI_MODE_ATTACK = 7;
const s32 PUNI_MODE_ESCAPE = 8;
const s32 PUNI_MODE_DAMAGE = 9;
const s32 PUNI_MODE_DAMAGE_POSE = 10;
const s32 PUNI_MODE_PIYORI = 11;
const s32 PUNI_MODE_RECOVER = 12;
const s32 PUNI_MODE_DEAD = 13;
const s32 PUNI_MODE_WIND = 14;
const s32 PUNI_MODE_STOP = 15;
const s32 PUNI_MODE_PREHAGURE = 16;
const s32 PUNI_MODE_HAGURE = 17;
const s32 PUNI_MODE_FALL = 18;
const s32 PUNI_MODE_AWAY_FALL = 19;
const s32 PUNI_MODE_PREUPDRAFT = 20;
const s32 PUNI_MODE_UPDRAFT = 21;
const s32 PUNI_MODE_WONDER = 22;
const s32 PUNI_MODE_FUNBARI = 23;
const s32 PUNI_MODE_WATER = 24;
const s32 PUNI_MODE_TRAP = 25;
const s32 PUNI_MODE_ENTER = 26;
const s32 PUNI_MODE_EXIT = 27;
const s32 PUNI_MODE_POINT = 28;
const s32 PUNI_MODE_DOKAN = 29;
const s32 PUNI_MODE_CUSTOM = 33;
const s32 PUNI_MODE_FREE = 34;
const s32 PUNI_MODE_MAX = 35;
const s32 PUNI_MODEALL_NORMAL = 0;
const s32 PUNI_MODEALL_MASS = 1;
const s32 PUNI_MODEALL_AWAY = 2;
const s32 PUNI_MODEALL_ATTACK = 3;
const s32 PUNI_MODEALL_FALL = 4;
const s32 PUNI_MODEALL_EXIT = 5;
const s32 POSE_NOM_NUM = 0;
const s32 POSE_NOM2_NUM = 1;
const s32 POSE_WLK_NUM = 2;
const s32 POSE_WLK2_NUM = 3;
const s32 POSE_RUN_NUM = 4;
const s32 POSE_RUN2_NUM = 5;
const s32 POSE_DMG_NUM = 6;
const s32 POSE_DWN_NUM = 7;
const s32 POSE_ROL_NUM = 8;
const s32 POSE_HAG_NUM = 10;
const s32 POSE_JPU_NUM = 11;
const s32 POSE_JPD_NUM = 12;
const s32 POSE_WON_NUM = 13;
const s32 POSE_MAX_NUM = 15;
const s32 POSE_XXX_NUM = 1000;
const s32 PUNI_YMODE_NORMAL = 0;
const s32 PUNI_YMODE_MRI_02 = 1;
const s32 PUNI_YMODE_MRI_09 = 2;
const s32 PUNI_YMODE_MRI_12 = 3;
const s32 PUNI_YMODE_MRI_14 = 4;
const s32 PUNI_YMODE_MRI_16_00 = 5;
const s32 PUNI_YMODE_MRI_16_01 = 6;
const s32 PUNI_YMODE_MRI_17 = 7;
const s32 PUNI_MAZEMODE_NORMAL = 0;
const s32 PUNI_MAZEMODE_MRI_06 = 1;
const s32 PUNI_MAZEMODE_MRI_09 = 2;
const s32 PUNI_MAZEMODE_MRI_16 = 3;
const s32 PUNI_MAZEMODE_MRI_17 = 4;
const s32 PUNI_SYSTEMMODE_INIT = 0;
const s32 PUNI_SYSTEMMODE_SETSTART = 1;
const s32 PUNI_SYSTEMMODE_SETEND = 2;
const s32 PUNI_SYSTEMMODE_BEROEND = 3;
const s32 MIKATA_KAZU = 102;
const s32 DUMMY_KAZU = 7;
const s32 TEKI_KAZU = 100;
const s32 TEKI_KAZU_SMALL = 10;
const s32 PUNI_KAZU = 98;
const s32 TOGE_KAZU = 100;
const s32 PUNI_MAX = 210;
const s32 MARIO_NUM = 0;
const s32 GUIDE_NUM = 1;
const s32 GUIDESIS_NUM = 2;
const s32 CHIBITOGE_NUM = 3;
const s32 RIVAL_NUM = 4;
const s32 PUNI_NUM = 5;
const s32 TOGE_NUM = 110;
const s32 MIKATA_NUM = 1;
const s32 DUMMY_NUM = 103;
const s32 TEKI_NUM = 110;
const s32 MIKATA_END = 102;
const s32 DUMMY_END = 109;
const s32 TEKI_END = 209;
const s32 PUNI_FLAG_Mikata = 0x1;
const s32 PUNI_FLAG_Teki = 0x2;
const s32 PUNI_FLAG_Mario = 0x4;
const s32 PUNI_FLAG_Puni = 0x8;
const s32 PUNI_FLAG_Toge = 0x10;
const s32 PUNI_FLAG_Guide = 0x20;
const s32 PUNI_FLAG_GuideSis = 0x40;
const s32 PUNI_FLAG_ChibiToge = 0x80;
const s32 PUNI_FLAG_Rival = 0x100;
const s32 PUNI_FLAG_Punidrv = 0x18;
const s32 PUNI_FLAG_Animdrv = 0x1e0;
const s32 PUNI_FLAG_NoMove = 0x200;
const s32 PUNI_FLAG_Active = 0x400;
const s32 PUNI_FLAG_NoDisp = 0x800;
const s32 PUNI_FLAG_Atari = 0x1000;
const s32 PUNI_FLAG_Damage = 0x2000;
const s32 PUNI_FLAG_Dead = 0x4000;
const s32 PUNI_FLAG_Hagure = 0x8000;
const s32 PUNI_FLAG_HagureAnim = 0x10000;
const s32 PUNI_FLAG_AnimOff = 0x20000;
const s32 PUNI_FLAG_DispcntOff = 0x40000;
const s32 PUNI_FLAG_Parent = 0x80000;
const s32 PUNI_FLAG_Option = 0x100000;
const s32 PUNI_FLAG_Trap = 0x200000;
const s32 PUNI_FLAG_Collision = 0x400000;
const s32 PUNI_FLAG_Event = 0x800000;
const s32 PUNI_FLAG_PoseCount = 0x1000000;
const s32 PUNI_FLAG_SyoriEnd = 0x2000000;
const s32 PUNI_FLAG_SyoriReEntry = 0x4000000;
const s32 PUNI_FLAG_Piyori = 0x8000000;
const s32 PUNI_FLAG_OptHanare = 0x10000000;
const s32 PUNI_FLAG_OptHanareOff = 0x20000000;
const s32 PUNI_FLAG_NoExit = 0x40000000;
const s32 PUNI_FLAG_NoEventControl = static_cast<s32>(0x80000000);
const s32 PUNI_FLAG2_HPUP = 0x1;
const s32 PUNI_FLAG2_PIYOPIYO = 0x2;
const s32 PUNI_FLAG2_ENEMY_HIT = 0x4;
const s32 PUNI_FLAG2_KAIDANHOSEI = 0x8;
const s32 PUNI_FLAG2_DeadTrg = 0x10;
const s32 PUNI_FLAG2_Dokan = 0x20;
const s32 PUNI_TAR_NUM = 10;
const s32 PUNI_TAR_HATE_STA = 2;
const s32 PUNI_TARFLAG_Active = 0x1;
const s32 PUNI_TARFLAG_Favarite = 0x2;
const s32 PUNI_TARFLAG_Hate = 0x4;
const s32 PUNI_TARFLAG_Dodai = 0x8;
const s32 PUNIGP_FLAG_PIPE = 0xf;
const s32 PUNIGP_FLAG_PIPE_YOKO = 0x3;
const s32 PUNIGP_FLAG_PIPE_LEFT = 0x1;
const s32 PUNIGP_FLAG_PIPE_RIGHT = 0x2;
const s32 PUNIGP_FLAG_PIPE_UP = 0x4;
const s32 PUNIGP_FLAG_PIPE_DOWN = 0x8;
const s32 PUNIGP_FLAG_NOMAPCHANGE = 0x10;
const s32 PUNIGP_FLAG_BATTLEAREA = 0x20;
const s32 PUNI_EXIT_MAX = 4;
const s32 PUNI_DEBUG_INFO = 1;
const f32 PUNI_WALK_SPEED = 0.1f;
const f32 PUNI_WALK_MAX_SPEED = 0.3f;
const f32 PUNI_RUN_SPEED = 0.14f;
const f32 PUNI_RUN_MAX_SPEED = 0.42f;
const f32 PUNI_AWAY_SPEED = 0.080000006f;
const f32 PUNI_AWAY_MAX_SPEED = 0.24000001f;
const f32 PUNI_SAME_HIGH = 4.0f;
const f32 PUNI_FUKKI_SAME_HIGH = 4.0f;
const f32 PUNI_NONE_PARAM = 1e+03f;
const f32 PUNI_ANIME_KANKAKU = 8.0f;
const f32 PUNI_FUKKI_DIST = 15.0f;
const f32 PUNI_FUKKI_RENSA_DIST = 3.0f;
const f32 PUNI_RATE_OF_DECREASE = 0.6f;
const f32 PUNI_YURE_ASOBI = 0.010000001f;
const f32 PUNI_SEARCH_END = 2.0f;
const f32 PUNI_PARENT_HAGURE_DIST = 15.0f;
const f32 PUNI_PARENT_HAGURE_TIME = 3e+01f;
const f32 PUNI_DANGER_DIST = 1e+02f;
const f32 PUNI_MASS_DIST = 1.0f;
const f32 PUNI_MASS_SPEED = 0.5f;
const f32 PUNI_MASS_DIST_REV = 36.0f;
const f32 PUNI_MASS_SPEED_REV = 0.15f;
const f32 PUNI_MASS_MOGAKI_HANDAN = 1.2e+02f;
const f32 PUNI_MASS_MOGAKI_TIME = 3e+01f;
const f32 PUNI_AWAY_JUMP_HIGH = 1.8000001f;
const f32 PUNI_AWAY_JUMP_TIME = 2e+02f;
const f32 PUNI_AWAY_DIST = 9e+02f;
const f32 PUNI_BATTLE_SEARCH_MAX = 1e+06f;
const f32 PUNI_BATTLE_SEARCH_DIST = 25.0f;
const f32 PUNI_ATTACK_END_DIST = 1.0f;
const f32 PUNI_ATTACK_END_WAIT = 1.0f;
const f32 PUNI_DAMAGE_XZSPEED = 0.3f;
const f32 PUNI_DAMAGE_YSPEED = 0.5f;
const f32 PUNI_DAMAGE_ADD_YSPEED = 0.05f;
const f32 PUNI_PIYORI_TIME = 6e+02f;
const f32 PUNI_RECOVER_DANGER_DIST = 8.0f;
const f32 PUNI_ESCAPE_END_DIST = 12.0f;
const f32 PUNI_WIND_INC_XZSPEED = 0.006f;
const f32 TOGE_WIND_INC_XZSPEED = 0.060000002f;
const f32 PUNI_WIND_DEC_XZSPEED = 0.003f;
const f32 TOGE_WIND_DEC_XZSPEED = 0.0003f;
const f32 PUNI_WIND_END_WAIT = 1.0f;
const f32 PUNI_WIND_HOSEI_X = 0.15f;
const f32 PUNI_WIND_HOSEI_Z = 0.05f;
const f32 PUNI_ENTER_BASEWAIT = 2e+02f;
const f32 PUNI_ENTER_TATEWAIT = 1.5e+03f;
const f32 PUNI_ENTER_DIST = 1.0f;
const f32 PUNI_ENTER_SPEED = 0.1f;
const f32 PUNI_EXIT_DIST = 0.1f;
const f32 PUNI_EXIT_SPEED = 0.15f;
const f32 PUNI_EXIT_DIST2 = 0.1f;
const f32 PUNI_EXIT_SPEED2 = 0.2f;
const f32 PUNI_FALL_YSPEED = 0.080000006f;
const f32 PUNI_FALL_ADD_YSPEED = 0.044999998f;
const f32 PUNI_UPDRAFT_YSPEED = 0.094000004f;
const f32 PUNI_UPDRAFT_YSPEED2 = 0.06600001f;
const f32 PUNI_UPDRAFT_XSPEED = 0.120000005f;
const s32 PUNI_YURE_SYUKI = 127;
const f32 PUNI_YURE_SCALE = 0.25f;
const f32 PUNI_FUNBARI_SPEED = 0.080000006f;
const f32 PUNI_FUNBARI_TIME = 68.0f;
const f32 PUNI_DODAI_END_DIST = 1.0f;
const f32 PUNI_DODAI_SPOT = 5.0f;
const f32 PUNI_WATER_TAME = 6e+01f;
const f32 PUNI_WATER_HIGH = 2.0f;
const f32 PUNI_WATER_TIME = 3e+01f;
const f32 PUNI_OPTION_STAY_WALK_SEP = 0.15f;
const f32 PUNI_OPTION_STAY_WALK_ERR = 8.0f;
const f32 MARIO_HANKEI = 1.0f;
const f32 PUNI_HANKEI = 0.6f;
const f32 DOKAN_HANKEI = 2.5f;
const f32 PUNI_TERRITORY = 0.2f;
const f32 PUNI_TERRITORY_PARENT = 0.3f;
const f32 PUNI_HANARE_SPEED = 0.030000001f;
const f32 PUNI_HANARE_SPEEDDOWN_RATE = 0.85f;
const f32 PUNI_MAXMAX_SPEED = 0.8f;
const s32 PUNI_PARA_HP = 60;
const s32 PUNI_PARA_HPADD = 10;
const s32 PUNI_PARA_HPCNT = 60;
const s32 PUNI_PARA_STR = 20;
const s32 PUNI_PARA_DEF = 10;
const s32 PUNI_PARA_AGI = 10;
const s32 PUNI_PARA_HIT = 50;
const s32 PUNI_PARA_ESCAPEHIT = 70;
const s32 TOGE_PARA_HP = 60;
const s32 TOGE_PARA_HPADD = 10;
const s32 TOGE_PARA_HPCNT = 60;
const s32 TOGE_PARA_STR = 20;
const s32 TOGE_PARA_DEF = 10;
const s32 TOGE_PARA_AGI = 10;
const s32 TOGE_PARA_HIT = 50;
const s32 TOGE_PARA_ESCAPEHIT = 70;
const s32 PUNI_DANGER_RATE = 30;
const s32 PUNI_SAFE_RATE = 80;

// The display of a puni system character. Only the members the natives use are mapped.
struct PuniModel {
    u32 m_Flags;  // PUNI_MODEL_FLAG_*
};

// m_Flags of a PuniModel.
const u32 PUNI_MODEL_FLAG_PERA = 2;  // drawn flat (PeraOn, PeraOff)

// One character of the puni system (punis, jabbis and the others): 0x290 bytes. Only the members
// the natives use are mapped.
struct Puni {
    PuniModel* m_Model;
    u32 m_Flags;     // PUNI_FLAG_*
    u32 m_Flags2;    // PUNI_FLAG2_*
    s32 m_Mode;      // PUNI_MODE_*: GetMode, SetMode
    s32 m_PrevMode;  // the mode it had before the script changed it
    s32 m_SubMode;   // GetSubMode: the step of the mode
    s32 m_Random;    // a per-character random number
    s32 m_Side;      // the line or side the character belongs to
    s32 m_LinkIndex;  // a pipe's map link (the dummies DUMMY_NUM to DUMMY_END)
    s32 m_Order;     // the place in its line
    s32 m_Anim;      // POSE_*_NUM: GetAnim, SetAnim
    s32 m_AnimTime;  // SetAnim sets 1000
    u8 pad_34[0x3c - 0x34];
    s32 m_JumpFrame;
    u8 pad_40[0x50 - 0x40];
    math::Vec3 m_Pos;
    math::Vec3 m_PrevPos;
    u8 pad_70[0x74 - 0x70];
    f32 m_RollSpeed;
    u8 pad_78[0x90 - 0x78];
    math::Vec3 m_Velocity;
    u8 pad_a0[0xb0 - 0xa0];
    f32 m_Speed;
    u8 pad_b4[0xbc - 0xb4];
    f32 m_Dir;  // GetDir, SetDir
    u8 pad_c0[0xc4 - 0xc0];
    f32 m_Roll;
    f32 m_RollScale;
    u8 pad_cc[0xd0 - 0xcc];
    f32 m_Radius;
    f32 m_Height;
    f32 m_Weight;
    u8 pad_dc[0xe0 - 0xdc];
    f32 m_Wind;  // DummySetKaze
    u8 pad_e4[0xec - 0xe4];
    f32 m_LeaderDistance;
    u8 pad_f0[0x108 - 0xf0];
    bool m_Rolling;  // cleared with the roll speed and scale (AllDamagePose)
    u8 pad_109[0x110 - 0x109];
    u64 m_StartTime;  // pouch::PouchData::fieldTime when a timed move started
    // The character it follows in a line, and the one following it.
    Puni* m_Leader;
    Puni* m_Follower;
    Puni* m_Target;
    u8 pad_130[0x148 - 0x130];
    void* m_Floor;  // the floor that turns it (KururinFloorHop, KururinFloorJump)
    // The point of a route the character walks to, and the last one (see mri_03); a jump uses
    // m_RouteEnd as its landed flag.
    s32 m_RouteIndex;
    s32 m_RouteEnd;
    u8 pad_158[0x15c - 0x158];
    // A jump: y = m_JumpBaseY + t * (t * m_JumpA + m_JumpB).
    f32 m_JumpBaseY;
    f32 m_JumpA;
    f32 m_JumpB;
    u8 pad_168[0x170 - 0x168];
    // A timed move from m_MoveStart to m_MoveEnd.
    math::Vec3 m_MoveStart;
    math::Vec3 m_MoveEnd;
    u8 pad_190[0x1e0 - 0x190];
    // What the character does each frame, and how it moves.
    void (*m_StateFunc)(Puni* puni);
    void (*m_MoveFunc)(Puni* puni);
    u8 pad_1f0[0x258 - 0x1f0];
    // The battle parameters (PUNI_PARA_*, TOGE_PARA_*).
    s32 m_Hp;
    s32 m_MaxHp;
    s32 m_HpAdd;
    f32 m_HpTimer;
    s32 m_HpCount;
    s32 m_Str;
    s32 m_Def;
    s32 m_Agi;
    s32 m_Damage;
    s32 m_DamageCount;
    s32 m_Hit;
    s32 m_EscapeHit;
    s32 m_HitCount;
    u8 pad_28c;
    bool m_DokanEnabled;  // index 0 only: SetDokanOn, SetDokanOff
    u8 pad_28e[0x290 - 0x28e];
};
static_assert(sizeof(Puni) == 0x290, "Puni layout");

// The default m_MoveFunc (0x710083f150): the puni squad manager turns the character.
void MovePuniDefault(Puni* puni);
// Resets the character's motion (0x710083ec60).
void ResetPuni(Puni* puni);
// Starts the character's current mode (0x71008060f0).
void StartPuniMode(Puni* puni);

// The characters of the puni system (0x71025e1f68; the system's unit allocates them).
extern Puni* g_Punis;

// The character `offset` bytes into g_Punis.
// FAKE: main walks the characters by a byte offset from g_Punis beside a 64-bit count (the loop
// steps the offset first); indexing g_Punis[i] gives the same loop with the count first.
inline Puni& PuniAt(size_t offset) {
    return *reinterpret_cast<Puni*>(reinterpret_cast<u8*>(g_Punis) + offset);
}

// Character `no` of g_Punis.
// FAKE: the byte offset is computed from the index before the address (main's unrolled pipe
// searches keep the offsets as constants); g_Punis[no] keeps the index and multiplies after.
inline Puni& PuniNo(s32 no) { return PuniAt(no * sizeof(Puni)); }

// A target the punis go for (PUNI_TAR_NUM of them).
struct PuniTarget {
    u32 m_Flags;  // PUNI_TARFLAG_*
    u8 pad_4[0x10 - 0x4];
    math::Vec3 m_Pos;
};

// The state of the puni system (0x71025e1f98). Only the members the natives use are mapped.
struct PuniSystem {
    s32 m_SystemMode;  // PUNI_SYSTEMMODE_*
    u8 pad_4[0x5a8 - 0x4];
    u32 m_MapFlags;
    s32 m_AreaCode;  // SetYuka: the area plus one (GSW_MRI_AREA_CODE)
    // SetYuka: the heights of the floors the punis stand on, and how they are placed.
    f32 m_FloorY[4];
    s32 m_YMode;     // PUNI_YMODE_*
    s32 m_MazeMode;  // PUNI_MAZEMODE_*
    u8 pad_5c8[0x5d0 - 0x5c8];
    // SetHamari: where the punis get stuck, and the heights of the two layers around it.
    math::Vec3 m_HamariPos;
    f32 m_Layer00Up;
    f32 m_Layer00Down;
    f32 m_Layer01Up;
    f32 m_Layer01Down;
    void* m_KururinFloor;
    // The special characters, once placed.
    Puni* m_Guide;
    Puni* m_GuideSis;
    Puni* m_ChibiToge;
    Puni* m_Rival;
    u8 pad_618[0x620 - 0x618];
    PuniTarget m_Targets[PUNI_TAR_NUM];
    s32 m_Attack;  // AttackOn, AttackOff
    u8 pad_764[0x768 - 0x764];
    s32 m_PuniNumDisp;   // PuniNumOn, PuniNumOff
    u8 m_PuniNumMode[4];
    s32 m_PuniNumAlpha;  // PuiNumAlpha
    u8 pad_774[0x780 - 0x774];
    // The sounds of the punis: following the player (SE_PNI_FS_Follows_*_lp), going through a pipe
    // (SE_PNI_FS_Dokan_*) and jumping in surprise (SE_PNI_Surprise_Jump_*).
    snd::Handle m_FollowSe;
    u8 pad_790[0x7a0 - 0x790];
    snd::Handle m_DokanSe;
    u8 pad_7b0[0x7c0 - 0x7b0];
    snd::Handle m_SurpriseSe;
    s32 m_WinState;
    u8 pad_7d4[0x7e0 - 0x7d4];
    // Where the winning punis come from and go (PuniWinAttack), and how fast.
    math::Vec3 m_WinStart;
    math::Vec3 m_WinEnd;
    u8 pad_800[0x820 - 0x800];
    f32 m_WinStartSpeed;
    f32 m_WinEndSpeed;
    u8 pad_828[0x83c - 0x828];
    s32 m_WindDisp;  // WindDispOn, WindDispOff
    u8 pad_840[0x84c - 0x840];
    bool m_TalkPattern;
    u8 pad_84d[0x868 - 0x84d];
    s32 m_Talk1Id;
    u8 pad_86c[0x888 - 0x86c];
    s32 m_Talk2Id;

    // The floor height nearest to `y`.
    f32 nearestFloor(f32 y) const {
        f32 floor = m_FloorY[0];
        f32 distance = std::fabs(y - m_FloorY[0]);
        for (s32 i = 1; i < 4; i++) {
            if (std::fabs(y - m_FloorY[i]) < distance) {
                distance = std::fabs(y - m_FloorY[i]);
                floor = m_FloorY[i];
            }
        }
        return floor;
    }
};

extern PuniSystem* g_PuniSystem;

// The work of the puni scripts (0x7102611f40; Init clears it). Only the members the natives use
// are mapped. Hidden: main reaches it directly from the natives.
struct PuniScriptWork {
    s32 m_InitState;
    u8 pad_4[0x8 - 0x4];
    void* m_KururinFloor;  // the turning floor of the map, if it has one
    u8 pad_10[0x3c - 0x10];
    s32 m_FadeDisabled;  // FadeOn, FadeOff
};

extern __attribute__((visibility("hidden"))) PuniScriptWork g_PuniScriptWork;
// Set by SetDispInfoUpdate(false): the puni counter keeps the saved numbers (0x7102616540).
extern __attribute__((visibility("hidden"))) bool g_PuniDispInfoFreeze;

// The milliseconds since `start` on the field clock.
inline s32 FieldMsecSince(u64 start) {
    nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - start)};
    return nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
}

// A random number from `min` to `max`.
inline f32 RandRange(f32 min, f32 max) {
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    return min + (max - min) * (dist(math::g_RandomEngine) / 32767.0f);
}
// The floor switch that sinks under the punis' weight (mri_02, mri_14).
struct SwitchWork {
    s32 m_State;   // cleared with the others when the script starts the switch
    f32 m_Weight;  // setPuniWeight: the number of punis on it
    f32 m_Target;  // how deep the weight would push it
    f32 m_Depth;   // how deep it is; getSwitch: on at 1
    f32 m_BaseY;   // the switch object's height at rest
};

// 0x71025e1f38. Hidden: main reaches it directly from the natives.
extern __attribute__((visibility("hidden"))) SwitchWork* g_SwitchWork;

}  // namespace mri
