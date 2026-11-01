// The script namespace `btl::unit::mario`: natives for Mario's battle unit. None of them is decompiled yet; this
// file holds the namespace's registration records.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/mario/constants.h"

// FAKE: natives not decompiled yet. They are declared with external linkage and hidden
// visibility, with stand-in definitions from data/lto_symbols.txt (`direct`), so that the
// records below take their addresses with adrp/add as in main.
__attribute__((visibility("hidden"))) void JumpParam(s32, f32, f32, f32, f32&);
__attribute__((visibility("hidden"))) void JumpPosition(s32, f32, f32, f32, f32, s32, s32);
__attribute__((visibility("hidden"))) void _dictionary(s32, s32);

static as::RegisterNamespace s_Namespace("btl::unit::mario");
static as::RegisterGlobalProperty s_BATTLE_MARIO_JUMP_MODE_NORMAL("btl::unit::mario", "const as_s32 BATTLE_MARIO_JUMP_MODE_NORMAL", &wld::btl::unit::mario::BATTLE_MARIO_JUMP_MODE_NORMAL);
static as::RegisterGlobalProperty s_BATTLE_MARIO_JUMP_MODE_STEP("btl::unit::mario", "const as_s32 BATTLE_MARIO_JUMP_MODE_STEP", &wld::btl::unit::mario::BATTLE_MARIO_JUMP_MODE_STEP);
static as::RegisterGlobalProperty s_BATTLE_MARIO_JUMP_MODE_HIGH("btl::unit::mario", "const as_s32 BATTLE_MARIO_JUMP_MODE_HIGH", &wld::btl::unit::mario::BATTLE_MARIO_JUMP_MODE_HIGH);
static as::RegisterGlobalProperty s_BATTLE_MARIO_JUMP_MODE_VERTICAL("btl::unit::mario", "const as_s32 BATTLE_MARIO_JUMP_MODE_VERTICAL", &wld::btl::unit::mario::BATTLE_MARIO_JUMP_MODE_VERTICAL);
static as::RegisterGlobalProperty s_BATTLE_MARIO_JUMP_MODE_VERTICAL_HIGH("btl::unit::mario", "const as_s32 BATTLE_MARIO_JUMP_MODE_VERTICAL_HIGH", &wld::btl::unit::mario::BATTLE_MARIO_JUMP_MODE_VERTICAL_HIGH);
static as::RegisterGlobalFunction s_JumpParam("btl::unit::mario", asFUNCTION(JumpParam), "void JumpParam(as_s32 id, as_f32 x, as_f32 y, as_f32 z, as_f32& count)");
static as::RegisterGlobalFunction s_JumpPosition("btl::unit::mario", asFUNCTION(JumpPosition), "void JumpPosition(int id, float ex, float ey, float ez, float count, int mode, int se_mode=0)");
static as::RegisterGlobalFunction s__dictionary("btl::unit::mario", asFUNCTION(_dictionary), "void _dictionary(as_s32 targetId, as_s32 targetPartsId)");
