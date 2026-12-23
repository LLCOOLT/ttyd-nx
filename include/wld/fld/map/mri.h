#pragma once

// The Great Tree (mri) and its puni minigames. Every unit that includes this header gets its own
// copy of the data below (internal linkage), which its static initialiser builds: the maze origin
// of each mri map and the names of the field characters the puni system spawns. The puni system
// itself (the units at 0x7100a8d3b8 onward and wld::fld::sentai::puni) is not decompiled yet.
// Names are invented (docs/NAME_PROVENANCE.md).

#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "math/random.h"
#include "math/vector.h"
#include "as/context.h"
#include "as/handle.h"
#include "as/script.h"
#include "eft/handle.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "snd/handle_ptr.h"
#include "types.h"
#include "wld/handle.h"

namespace wld {
namespace chr {
class Chr;
}
}  // namespace wld
namespace fs {
class File;
}
namespace gfx {
struct ModelAnimSet;
namespace models {
class ExtObj;
}
}  // namespace gfx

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
    u8 pad_4[0x34 - 0x4];
    bool m_Visible;  // 0x34: set from Puni::m_Chr->isVisible()
};
static_assert(offsetof(PuniModel, m_Visible) == 0x34, "PuniModel layout");

// m_Flags of a PuniModel.
const u32 PUNI_MODEL_FLAG_PERA = 2;  // drawn flat (PeraOn, PeraOff)
const u32 PUNI_MODEL_FLAG_HIDE = 4;  // not drawn (inside a pipe, gone)

// Puni::m_HitKind: what the character's move or fall touched.
const s32 PUNI_HIT_NONE = 0;
const s32 PUNI_HIT_FLOOR = 1;
const s32 PUNI_HIT_UPDRAFT = 2;
const s32 PUNI_HIT_WATER = 3;

// The modes the Switch version adds after PUNI_MODE_DOKAN (no script constant names them): a
// small hop the way it faces, a jump and a high jump in place, each back to PUNI_MODE_PARENT.
const s32 PUNI_MODE_HOP = 30;
const s32 PUNI_MODE_JUMP = 31;
const s32 PUNI_MODE_HIGH_JUMP = 32;

// One character of the puni system (punis, jabbis and the others): 0x290 bytes. Only the members
// the natives use are mapped.
struct Puni {
    // main sets the members one by one and leaves the rest (the gaps and the places marked
    // below) as they are.
    Puni()
        : m_Model(nullptr), m_Flags(0), m_Flags2(0), m_Mode(0), m_PrevMode(0), m_SubMode(0), m_Random(0), m_Side(0),
          m_LinkIndex(-1), m_Order(0), m_Anim(0), m_AnimTime(0), m_AnimHold(0), m_HpUpTime(0), m_JumpFrame(0),
          m_ModeWait(0), m_Pos(), m_PrevPos(), m_Sway(0), m_RollSpeed(0), pad_78(), m_SafePos(), m_Velocity(),
          m_LastVelocity(), m_Speed(0), m_YSpeed(0), pad_b8(), m_Dir(0), pad_c0(), m_Roll(0), m_RollScale(0),
          m_Scale(0), m_Radius(0), m_Height(0), m_Weight(0), m_AttackRange(0), m_Wind(0), m_SearchDistance(0),
          m_MarioDistance(0), m_LeaderDistance(0), m_MoveDistance(0), m_PrevLeaderDistance(0), m_MassTarget(0),
          m_MassTargetDistance(0), m_AwayTarget(0), m_AwayTargetDistance(0), m_Leader(nullptr),
          m_Follower(nullptr), m_Target(nullptr), m_SavedLeader(nullptr), m_SavedFollower(nullptr),
          m_SavedTarget(nullptr), m_Floor(nullptr), m_RouteIndex(0), m_RouteEnd(0), pad_158(), m_JumpBaseY(0),
          m_JumpA(0), m_JumpB(0), m_FallSpeedZ(0), m_MoveStart(), m_MoveEnd(), m_HitKind() {
        // FAKE: the two handles are never constructed (they sit in unions): main sets their fields
        // but stores no vtable pointer, and leaves the effect's id unset.
        m_Chr.m_Serial = 0;
        m_Chr.m_Index = util::HANDLE_INDEX_NONE;
        m_Chr.m_Type = util::HANDLE_TYPE_NONE;
        m_Chr.m_Object = nullptr;
        m_BalloonSe.Invalidate();
        m_EffectPtr = nullptr;
        m_StateFunc = nullptr;
        m_MoveFunc = nullptr;
        m_WindSe.Invalidate();
        m_DokanOutSe.Invalidate();
        m_DokanInSe.Invalidate();
        m_FallSe.Invalidate();
        m_SurpriseSe.Invalidate();
        m_ExtraSe.Invalidate();
        m_DokanOutCount = 0;
        m_DokanInCount = 0;
        m_Hp = 0;
        m_MaxHp = 0;
        m_HpAdd = 0;
        m_HpTimer = 0;
        m_HpCount = 0;
        m_Str = 0;
        m_Def = 0;
        m_Agi = 0;
        m_Damage = 0;
        m_DamageCount = 0;
        m_Hit = 0;
        m_EscapeHit = 0;
        m_HitCount = 0;
        m_Dash = false;
        m_DokanEnabled = false;
        m_ExitShrink = false;
    }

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
    f32 m_AnimHold;  // how long a changed motion is held off (puniModeParent)
    s32 m_HpUpTime;  // the frames the HP-up mark has been shown (DrawPuniCallback ends it at 30)
    s32 m_JumpFrame;
    union {
        // A mode's countdown or wait: the dizzy time (PUNI_PIYORI_TIME), the wait before an entry
        // (PUNI_ENTER_BASEWAIT), the rise of an updraft.
        f32 m_ModeWait;
        f32 m_StrayTime;  // puniModeParent: the time out of reach of the leader (0x40 in main)
    };
    u8 pad_44[0x50 - 0x44];
    math::Vec3 m_Pos;
    math::Vec3 m_PrevPos;
    f32 m_Sway;  // puniModeUpdraft: the side-to-side drift, also the frame's x offset
    f32 m_RollSpeed;
    u8 pad_78[0x80 - 0x78];
    math::Vec3 m_SafePos;  // puniModeWind_sub: where it stood before the wind moved it
    math::Vec3 m_Velocity;
    // The way it last moved: puniModeAway keeps it to step off an edge, the wind its push.
    math::Vec3 m_LastVelocity;
    f32 m_Speed;
    f32 m_YSpeed;  // the rise of a rebound or a wind jump, less PUNI_DAMAGE_ADD_YSPEED a frame
    u8 pad_b8[0xbc - 0xb8];
    f32 m_Dir;  // GetDir, SetDir
    u8 pad_c0[0xc4 - 0xc0];
    f32 m_Roll;
    f32 m_RollScale;
    f32 m_Scale;  // the exit through a side link shrinks it to 0
    f32 m_Radius;
    f32 m_Height;
    f32 m_Weight;
    f32 m_AttackRange;  // a character this near its attacker is hit (puniModeAttack)
    f32 m_Wind;  // DummySetKaze
    f32 m_SearchDistance;  // set to PUNI_NONE_PARAM as a jump ends (puniModeJump)
    f32 m_MarioDistance;  // PUNI_NONE_PARAM when the player is out of reach
    f32 m_LeaderDistance;
    f32 m_MoveDistance;  // how far it moved last frame: walks from 0.15
    f32 m_PrevLeaderDistance;
    // The target it gathers at (PuniSystem::m_Targets, -1 for none) and the one it runs from, and
    // their distances (squared for the second).
    s32 m_MassTarget;
    f32 m_MassTargetDistance;
    s32 m_AwayTarget;
    f32 m_AwayTargetDistance;  // 1e6 when nothing is near
    bool m_Rolling;  // cleared with the roll speed and scale (AllDamagePose)
    u8 pad_109[0x110 - 0x109];
    u64 m_StartTime;  // pouch::PouchData::fieldTime when a timed move started
    // The character it follows in a line, and the one following it.
    Puni* m_Leader;
    Puni* m_Follower;
    Puni* m_Target;
    // m_Leader, m_Follower and m_Target as they were when the punis ran away (character 0 only).
    Puni* m_SavedLeader;
    Puni* m_SavedFollower;
    Puni* m_SavedTarget;
    union {
        void* m_Floor;  // the floor that turns it (KururinFloorHop, KururinFloorJump)
        Puni* m_Opponent;  // the character it attacks or was hit by
    };
    // The point of a route the character walks to, and the last one (see mri_03); a jump uses
    // m_RouteEnd as its landed flag.
    union {
        s32 m_RouteIndex;
        s32 m_NextMode;   // puniModeFall: the mode it takes once down
        u32 m_WindRight;  // puniModeWind: the wind blows it to +x
    };
    s32 m_RouteEnd;
    u8 pad_158[0x15c - 0x158];
    // A jump: y = m_JumpBaseY + t * (t * m_JumpA + m_JumpB).
    // The modes' timers share them (puniModeExit, puniModeMass).
    union {
        f32 m_JumpBaseY;
        f32 m_ModeTimer;
    };
    union {
        f32 m_JumpA;
        f32 m_ModeTimer2;
    };
    f32 m_JumpB;
    // puniModeBubbleFall: the z step a frame towards the target the bubble sinks to.
    f32 m_FallSpeedZ;  // 0x168
    u8 pad_16c[0x170 - 0x16c];
    // A timed move from m_MoveStart to m_MoveEnd.
    math::Vec3 m_MoveStart;
    math::Vec3 m_MoveEnd;
    // What wld::fld::sentai::puni::Manager::move and fall last touched, along each of their two
    // tests: PUNI_HIT_*.
    s32 m_HitKind[2];
    union {
        wld::Handle<wld::chr::Chr> m_Chr;  // the character drawn for it
    };
    snd::Handle m_BalloonSe;  // puniModePreupdraft: SE_EVT_mri_Bubble_Move1 at the balloon
    // The effect over it (the balloon before an updraft; StartPuniMode kills it).
    union {
        eft::Handle m_Effect;  // 0x1c8
        eft::Effect* m_EffectPtr;
    };
    // What the character does each frame, and how it moves.
    void (*m_StateFunc)(Puni* puni);
    void (*m_MoveFunc)(Puni* puni);
    // The voice played when the wind takes it (SE_EVT_mri_Bubble_Voice1) and when it falls
    // (SE_EVT_mri_Bubble_FallDown).
    snd::Handle m_WindSe;
    // On the first character only (puniSound; provisional names): the pipe sounds out of and
    // into a pipe, the surprise jump's, and how many punis the pipe sounds were last played for.
    // Its m_WindSe is the follow loop.
    snd::Handle m_DokanOutSe;  // 0x200
    snd::Handle m_DokanInSe;   // 0x210
    snd::Handle m_FallSe;
    snd::Handle m_SurpriseSe;  // 0x230
    snd::Handle m_ExtraSe;  // 0x240
    s32 m_DokanOutCount;  // 0x250
    s32 m_DokanInCount;   // 0x254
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
    bool m_Dash;  // walking to a link from afar (puniModeExit)
    bool m_DokanEnabled;  // index 0 only: SetDokanOn, SetDokanOff
    bool m_ExitShrink;  // set when the map has pipes as it starts its exit
    u8 pad_28f;
};
static_assert(sizeof(Puni) == 0x290, "Puni layout");

// The default m_MoveFunc (0x710083f150): the puni squad manager turns the character.
void MovePuniDefault(Puni* puni);
// Takes the character out of its line, the ones behind it moving up (0x710083ec60).
void ResetPuni(Puni* puni);
// The lines of the punis: the followers stray (0x710083ebf0); the ones behind move up a place
// (0x7100843240).
void puniHagureFollows(Puni* puni);
void puniShiftOrderAfter(Puni* puni);
// Whether the character is near enough to Mario to join his line (0x710083ed80).
bool puniCheckJoin(Puni* puni);
// Puts the character back at PuniSystem::m_HamariPos (0x710083f040).
void puniReturnHamari(Puni* puni);
// The character's mode, its move and the floors of the map (0x710083f170, 0x710083f7b0,
// 0x710083fcb0).
void puniModeMain(Puni* puni);
void puniMoveMain(Puni* puni);
void puniMapCheck(Puni* puni);
// Whether (x, z) is in the turning cross of half-size `size` around (35, 0) (0x7100843430).
s32 IsInCrossArea(f32 size, f32 x, f32 z);
// The HUD's puni counter (0x71008432a0).
void DispPuniNum(s32 kind, u64 numbers);
// The puni system's memory and the callbacks CreatePunis takes (0x7100842850, 0x7100842a50,
// 0x7100840b30, 0x7100842fc0).
void InitPuniMemory();
void InitPuniCallback(Puni* puni);
void UpdatePuniCallback(Puni* puni);
void DrawPuniCallback(Puni* puni);
// Clears what the last mode left over a character as a new mode starts: kills its effect, hides
// its character and stops the balloon's sound (0x71008060f0; the GameCube game's
// puniDeleteEffect, which SetMode calls after the reset).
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
    static const s32 PATH_TABLE_COUNT = 15;

    s32 m_SystemMode;  // PUNI_SYSTEMMODE_*
    u8 pad_4[0x8 - 0x4];
    // A set of point lists of the punis' paths, by pose (Init copies g_PuniPathsA and
    // g_PuniPathsB): each list, the number of its points and the end marker (0xfffffffe or
    // 0xffffffff) that closes it.
    struct PathTable {
        const u32* m_Paths[PATH_TABLE_COUNT];  // 0x00
        s32 m_Lengths[PATH_TABLE_COUNT];       // 0x78
        u32 m_Ends[PATH_TABLE_COUNT];          // 0xb4
    };
    PathTable m_PathTables[2];  // 0x008: without and with PUNI_FLAG_Toge
    // The animation names of the special characters (the guide, its sister, the little jabbi
    // and the rival), by pose; InitPuniSystem copies them in (the GameCube game's animNames).
    static const s32 ANIM_SET_COUNT = 4;
    static const s32 ANIM_NAME_COUNT = 15;
    char m_AnimNames[ANIM_SET_COUNT][ANIM_NAME_COUNT][0x10];  // 0x1e8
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
    s32 m_PuniNumMode;   // 1 while the counter blinks (punis missing), else 0
    s32 m_PuniNumAlpha;  // PuiNumAlpha
    // The state of the system's random numbers (Random).
    s32 m_RandA;
    s32 m_RandB;
    u8 pad_77c[0x780 - 0x77c];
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
    nn::util::Vector3f m_WinStart;  // main leaves them to the clearing of the whole system
    nn::util::Vector3f m_WinEnd;
    u8 pad_800[0x820 - 0x800];
    f32 m_WinStartSpeed;
    f32 m_WinEndSpeed;
    u8 pad_828[0x830 - 0x828];
    // The jabbi fight sounds of a rebound played this frame (SFX_STG2_FIGHT_TOGE1, _TOGE2; at
    // most six of each).
    s32 m_FightSeCount1;
    s32 m_FightSeCount2;
    u8 pad_838[0x83c - 0x838];
    s32 m_WindDisp;  // WindDispOn, WindDispOff
    u8 pad_840[0x844 - 0x840];
    f32 m_FollowSeWait;  // puniModeMass sets 4 when a puni joins a line
    u8 pad_848[0x84c - 0x848];
    bool m_TalkPattern;
    u8 pad_84d[0x850 - 0x84d];
    // The talks the punis run when they run away (puni_talk1, puni_talk2 of evt_puni).
    as::ContextHandle m_Talk1Event;
    s32 m_Talk1Id;
    u8 pad_86c[0x870 - 0x86c];
    as::ContextHandle m_Talk2Event;
    s32 m_Talk2Id;

    // The floor height nearest to `y`.
    f32 nearestFloor(f32 y) const {
        f32 distance = std::fabs(y - m_FloorY[0]);
        f32 floor = m_FloorY[0];
        for (s32 i = 1; i < 4; i++) {
            f32 d = std::fabs(y - m_FloorY[i]);
            if (distance > d) {
                floor = m_FloorY[i];
                distance = d;
            }
        }
        return floor;
    }

    // Steps the generator and returns its new value (src/script/mri_puni.cpp).
    s32 Next();
    // The next random number of the system, from 0 up.
    s32 Random() { return std::abs(Next()); }
};
static_assert(offsetof(PuniSystem, m_AnimNames) == 0x1e8, "PuniSystem layout");
static_assert(sizeof(PuniSystem::PathTable) == 0xf0, "PuniSystem::PathTable layout");
static_assert(offsetof(PuniSystem::PathTable, m_Ends) == 0xb4, "PuniSystem::PathTable layout");

extern PuniSystem* g_PuniSystem;
// The point lists Init gives the system (0x7100ee3578, 0x7100ee35f0). Hidden: main reaches
// them directly.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) const u32* const g_PuniPathsA[PuniSystem::PATH_TABLE_COUNT];
extern __attribute__((visibility("hidden"))) const u32* const g_PuniPathsB[PuniSystem::PATH_TABLE_COUNT];

// The modes of the punis (the switch of the mode update, 0x710083f170, calls them), the attack of
// one character on another, the system-wide changes PuniSystem::m_Attack asks for, and the
// return of the stray punis near `puni` to the line. Names from the GameCube game's symbols.
void puniModeNormal(Puni* puni);
void puniModeParent(Puni* puni);
void puniModeSearch(Puni* puni);
void puniModeMass(Puni* puni);
void puniModeExit(Puni* puni);
void puniParaAttack(Puni* attacker, Puni* target);
void puniModeChangeAttack();
void puniModeChangeAway();
void puniFukki(Puni* puni);
void puniModeAwayjump(Puni* puni);
void puniModeAway(Puni* puni);
void puniModeHop(Puni* puni);
void puniModeJump(Puni* puni);
void puniModeHighJump(Puni* puni);
void puniModeAttack(Puni* puni);
void puniModeDamage(Puni* puni);
void puniModeDamagePose(Puni* puni);
void puniModePiyori(Puni* puni);
void puniModeEscape(Puni* puni);
void puniModeRecover(Puni* puni);
void puniModeDead(Puni* puni);
void puniModeWind(Puni* puni);
// The wind's move of `puni`: 0 while it is blown, 1 as it lands, 2 as it hits a wall.
s32 puniModeWind_sub(Puni* puni);
void puniModeEnter(Puni* puni);
void puniModeFall(Puni* puni);
void puniModePreupdraft(Puni* puni);
void puniModeUpdraft(Puni* puni);
void puniModeBubbleBreak(Puni* puni);
void puniModeBubbleFall(Puni* puni);
void puniModeBubbleFloat(Puni* puni);
void puniModeBubbleDrift(Puni* puni);
void puniModeBubble(Puni* puni);
void puniModeBubbleNpc(Puni* puni);
// Whether the player is near enough for `puni` to join it (0x710083ed80).
bool searchMario(Puni* puni);

// The maze of the puni maps: a grid of cells, each the distance to the exit (low byte, 0 for
// none), the way out (bits 8-11) and the layer (bits 12-15) (0x71025de7d0).
struct PuniMaze {
    // The heights between which a character searches the maze.
    f32 m_MaxY;  // 0x0
    f32 m_MinY;  // 0x4
    s32 m_Width;
    s32 m_Height;  // 0xc
    s32 m_Size;    // 0x10: the bytes of m_Cells and m_Source
    s32 m_Enabled;  // the map has a maze
    // The maze as the map gives it, copied into m_Cells before each search (puniMapFindbuff).
    u16* m_Source;  // 0x18
    s32 m_Active;   // the punis search the maze
    u8 pad_24[0x28 - 0x24];
    u16* m_Cells;

    // The cell at (`x`, `z`), 0xffff for none.
    u16 cell(s32 x, s32 z) const {
        u16 info = m_Cells[x + m_Width * z];
        return (info & 0xff) == 0 ? 0xffff : info;
    }
};
static_assert(sizeof(PuniMaze) == 0x30, "PuniMaze layout");
static_assert(offsetof(PuniMaze, m_Source) == 0x18, "PuniMaze layout");
// Defined with the maze code (wld/btl/ui/ui_caption.cpp); main reaches it through the GOT from
// every other unit.
extern PuniMaze* g_PuniMaze;
// The cell of the maze under (`x`, `z`) and the centre of a cell (0x71008013d0, 0x7100801a40).
void puniMapPos2Blk(f32 x, f32 z, s32* bx, s32* bz);
void puniMapBlk2Pos(s32 bx, s32 bz, f32* x, f32* z);
// Fills the maze with the walking distances from the cell under `pos` (0x7100801e10).
void puniMapFindbuff(const math::Vec3& pos);

// The local word data of a puni saved by area (the LSW_MRI_GUIDE_HAGURE words): the area it was
// left in and its position in tenths of a unit. Two words of the group "COURCE" hold it.
struct __attribute__((packed)) LswData {
    u8 m_Area;
    s16 m_X;
    s16 m_Y;
    s16 m_Z;
};
// The name of word `part` of the data `index` of `base` (0x7100803350), and the data itself
// (0x7100803620, 0x7100803780; the GameCube game's puniswGetindex and puniswSetindex).
std::string MakeLswName(const std::string& base, s32 index, s32 part);
void GetLswData(const std::string& base, s32 index, LswData* data);
void SetLswData(const std::string& base, s32 index, const LswData* data);
// How strongly the cloud wind pushes at `pos`, 0 to 100, from the angle between Mario's facing
// and `pos`; 0 outside the wind (0x71008038d0).
f32 GetCloudWindRate(const math::Vec3& pos);
// The number of the map's links before the debug and save ones (0x71008061c0).
s32 CountMapLinks();
// What a puni's drawn character shows (only what puniAnimation writes is mapped; provisional
// names after the GameCube game's PunidrvPose).
struct PuniPose {
    u8 pad_00[0x04];
    f32 m_Dir;    // 0x04: the negated facing
    f32 m_ScaleX;  // 0x08
    f32 m_ScaleY;  // 0x0c
    u8 pad_10[0x14 - 0x10];
    f32 m_Spin;   // 0x14
    math::Mtx43* m_Mtx;  // 0x18: its translation is where the character is drawn
    s32 m_TexId;  // 0x20: the frame of its animation
};
static_assert(offsetof(PuniPose, m_TexId) == 0x20, "PuniPose layout");

// An entry of the puni counter's texture table (0x44 bytes; MakePuniTexBuf; provisional names).
struct PuniTexEntry {
    char m_Name[0x20];
    char m_Texture[0x20];  // 0x20
    f32 m_Index;           // 0x40
};
static_assert(sizeof(PuniTexEntry) == 0x44, "PuniTexEntry layout");
static_assert(offsetof(PuniTexEntry, m_Index) == 0x40, "PuniTexEntry layout");
// The table (0x71025e1f40) and the names it is filled from: separate std::string globals from
// 0x71025de908 to 0x71025deb30, 0x18 apart (MakePuniTexBuf reaches each by its own address), set
// up by a static initializer not traced; provisional names, numbered in address order.
// FIXME: src/script/mri_puni.cpp declares the same global as g_PuniGroupName (const char*);
// MakePuniTexBuf writes 0x44-byte entries through it, so one of the two is wrong.
extern __attribute__((visibility("hidden"))) PuniTexEntry* g_PuniTexEntries;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName00;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName01;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName02;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName03;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName04;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName05;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName06;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName07;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName08;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName09;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName10;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName11;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName12;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName13;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName14;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName15;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName16;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName17;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName18;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName19;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName20;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName21;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName22;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName23;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName24;
extern __attribute__((visibility("hidden"))) std::string g_PuniTexName25;
// The pose of `puni` for this frame (0x7100803b90) and the sounds of the punis (0x71008062d0);
// the GameCube game's puniAnimation and puniSound.
void puniAnimation(Puni* puni, PuniPose* pose);
void puniSound();
// Copies the animation names into the puni system (0x71008042d0).
void InitPuniSystem();
// Allocates the texture buffer of the puni counter (0x7100804a60).
void MakePuniTexBuf();
// The animation names of the puni characters: 63 separate std::string globals from 0x71025debc0,
// 0x18 apart (each reached at its own address), set up by a static initializer not traced;
// provisional names, numbered in address order.
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName00;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName01;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName02;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName03;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName04;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName05;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName06;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName07;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName08;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName09;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName10;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName11;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName12;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName13;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName14;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName15;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName16;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName17;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName18;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName19;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName20;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName21;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName22;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName23;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName24;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName25;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName26;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName27;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName28;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName29;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName30;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName31;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName32;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName33;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName34;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName35;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName36;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName37;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName38;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName39;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName40;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName41;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName42;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName43;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName44;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName45;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName46;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName47;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName48;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName49;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName50;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName51;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName52;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName53;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName54;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName55;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName56;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName57;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName58;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName59;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName60;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName61;
extern __attribute__((visibility("hidden"))) std::string g_PuniAnimName62;

// The map state of the puni system the modes test (0x71025e1f70-0x71025e1fa8).
// Set by map in UpdatePuniCallback; the names follow how the modes use them. The plain externs are defined
// in 710083ebf0.cpp, and other units reach them through the GOT.
extern bool g_PuniLongReach;  // 0x71025e1f70: a line holds to 30
extern bool g_PuniSpotMap;    // 0x71025e1f74
extern u32 g_PuniFrame;  // 0x71025e1f78 (defined in 710083ebf0.cpp; other units reach it through the GOT)
extern bool g_PuniFallCheckB;  // 0x71025e1f88 (defined in 710083ebf0.cpp; other units reach it through the GOT)
extern bool g_PuniFallCheckA;  // 0x71025e1fa8 (the same)
extern bool g_PuniFallCheckC;  // 0x71025e1f30: the wind holds at an edge (the same)
extern __attribute__((visibility("hidden"))) f32 g_PuniRetraceCount;  // 0x71025e1f48
// The puni squad manager's tests: whether the characters turn by the camera when Mario plays his
// "puni_win" motion (0x71025e1fa0, 0x71025e1fa4); the map areas of move (0x71025e1f8c,
// 0x71025e1f90).
extern bool g_PuniTurnByCameraA;  // 0x71025e1fa0
extern bool g_PuniTurnByCameraB;  // 0x71025e1fa4
extern bool g_PuniMoveAreaA;     // 0x71025e1f8c
extern bool g_PuniMoveAreaB;     // 0x71025e1f90
// Puni::m_HitKind: a hit that is no floor, updraft or water (the squad manager's hit tests).
const s32 PUNI_HIT_OTHER = 4;

// The work of the puni scripts (0x7102611f40; Init clears it). Only the members the natives use
// are mapped. Hidden: main reaches it directly from the natives.
struct PuniScriptWork {
    // One drawn character of the system (0x38 bytes).
    struct Entry {
        u32 m_Flags;            // 0x00: bit 0 visible, bit 1 smooth turn, bit 5 flipped, bit 10 ExtDispOff keep
        f32 m_Dir;              // 0x04
        f32 m_RotZ;             // 0x08
        f32 m_RotY;             // 0x0c
        f32 m_Alpha;            // 0x10
        f32 m_Scale;            // 0x14
        math::Mtx43* m_Matrix;  // 0x18
        s32 m_Model;            // 0x20: the index of its model's name in m_ModelNames
        s32 m_Attach;           // 0x24: -1 (none) from CreatePunis; UNKNOWN: its reader
        f32 m_DispDir;          // 0x28
        f32 m_DispTurn;         // 0x2c: 0 from CreatePunis; UNKNOWN: its reader
        f32 m_TargetDir;        // 0x30
        bool m_SnapDir;         // 0x34
        u8 pad_35[0x38 - 0x35];
    };

    // FIXME: one member under two names (CreatePunis counts the characters in it).
    union {
        s32 m_InitState;  // 0x00
        s32 m_EntryCount;
    };
    s32 m_EntryUsed;  // 0x04: 0 from CreatePunis; UNKNOWN: its reader
    // FIXME: one member under two names (CreatePunis allocates the characters' entries in it).
    union {
        void* m_KururinFloor;  // 0x08: the turning floor of the map, if it has one
        Entry* m_Entries;
    };
    void* m_Matrices;  // 0x10: 0x40 bytes per character
    // CreatePunis points it at g_PuniPattern; UNKNOWN: its reader.
    const u16* m_Pattern;  // 0x18
    void** m_Objects;  // 0x20: one per character
    // The callbacks CreatePunis was given; UpdatePuniSystem calls the first while the game runs
    // and the second every frame.
    void (*m_Update)();  // 0x28
    void (*m_Draw)();    // 0x30
    s32 m_Unk38;         // 0x38: UpdatePuniSystem sets it to -1 at its end; UNKNOWN: its reader
    s32 m_FadeDisabled;  // 0x3c: FadeOn, FadeOff
    // The characters' model names, 0x44 bytes each (CreatePunis's table).
    const char (*m_ModelNames)[0x44];  // 0x40
    std::vector<fs::File*> m_Files;     // 0x48: the models' resource files
    // The crowd model of each name.
    std::map<std::string, gfx::models::ExtObj*> m_Models;  // 0x60
    // The animation set of the last "N_Light_WaitA1" character CreatePunis posed (puniAnimation
    // reads the frame of its channel 1); CreatePunis clears both first. UNKNOWN: m_LightWork's use.
    gfx::ModelAnimSet* m_LightAnimSet;  // 0x78
    void* m_LightWork;                  // 0x80
};
static_assert(offsetof(PuniScriptWork, m_Draw) == 0x30, "PuniScriptWork layout");
static_assert(offsetof(PuniScriptWork, m_LightWork) == 0x80, "PuniScriptWork layout");
static_assert(sizeof(PuniScriptWork::Entry) == 0x38, "PuniScriptWork::Entry layout");
static_assert(offsetof(PuniScriptWork::Entry, m_Matrix) == 0x18, "PuniScriptWork::Entry layout");
static_assert(offsetof(PuniScriptWork::Entry, m_SnapDir) == 0x34, "PuniScriptWork::Entry layout");

extern __attribute__((visibility("hidden"))) PuniScriptWork g_PuniScriptWork;

// The puni system's crowd models (src/unknown/7100a8eadc.cpp): creates `count` characters of the
// model names in `nameTable` (0x44 bytes each, ending with an empty one; 0x7100a8eb40), releases
// them with the map (0x7100a8f6f0), shows and hides them (0x7100a8f840, 0x7100a8fa80) and updates
// them each frame (0x7100a8fcc0).
void CreatePunis(s32 count, const char* nameTable, void (*init)(Puni*), void (*update)(Puni*), void (*draw)(Puni*));
void ReleasePuniSystem();
void ExtDispOn();
void ExtDispOff();
void UpdatePuniSystem();
// Set by SetDispInfoUpdate(false): the puni counter keeps the saved numbers (0x7102616540).
extern __attribute__((visibility("hidden"))) bool g_PuniDispInfoFreeze;

// The milliseconds since `start` on the field clock.
inline s32 FieldMsecSince(u64 start) {
    nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - start)};
    return nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
}

// A random number from `min` to `max`, in steps of 1/32767. Out of line in the puni system's unit
// (710083ebf0.cpp): main's callers get it inlined only at the link, so their own closing call
// stays a tail call and their loads are not narrowed around it.
f32 RandRange(f32 min, f32 max);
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
