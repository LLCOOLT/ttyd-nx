#pragma once

// The steps of a battle's sequence, all in one place: which part of the battle runs (BattleWork::m_SeqStage)
// and the step each part is at. CommandWork's seqInit to seqEnd (src/wld/btl/seq_phase.cpp and seq.cpp) run
// them. The numbers are the game's (0x1000000 for the set-up to 0x7000000 for the end, as in GameCube TTYD);
// the phases of a turn (0x4000000) are the script constants seq::BTLSEQ_PHASE_* in wld/btl/seq/constants.h.
// The names of the others are GameCube TTYD's where it has them and invented after what the step does where
// it has not.

#include "types.h"

namespace wld {
namespace btl {

// BattleWork::m_SeqStage: the part of the battle that runs (GameCube TTYD's BATTLE_STAGE_*). Each part has
// its own step below; CommandWork::seqMain runs the part's function each frame.
const s32 BATTLE_STAGE_INIT = 0;
const s32 BATTLE_STAGE_FIRST_ACT = 1;
const s32 BATTLE_STAGE_TURN = 2;
const s32 BATTLE_STAGE_END = 3;
const s32 BATTLE_STAGE_DONE = 4;  // the battle is over and can be taken down

// BattleWork::m_SeqInit (CommandWork::seqInit): the set-up.
const s32 BTLSEQ_INIT_START = 0x1000000;
const s32 BTLSEQ_INIT_UNIT_SETUP = 0x1000001;  // makes the units of the battle set
const s32 BTLSEQ_INIT_WAIT_INIT_EVENT = 0x1000002;  // waits for the units' init events
const s32 BTLSEQ_INIT_STEP_3 = 0x1000003;  // only goes on; the GameCube game loads the animations here
const s32 BTLSEQ_INIT_STEP_4 = 0x1000004;  // only goes on; the GameCube game waits here
// The UI enters its objects (ui::Manager::update), then the first strike starts.
const s32 BTLSEQ_INIT_END = 0x1000005;

// BattleWork::m_SeqFirstAct (CommandWork::seqFirstAct): the curtain, the entries and the first strike.
const s32 BTLSEQ_FIRST_ACT_START = 0x2000000;  // places the units and starts the first strike
const s32 BTLSEQ_FIRST_ACT_CURTAIN_OPEN = 0x2000001;  // waits for the audience, then opens the curtain
const s32 BTLSEQ_FIRST_ACT_BACKGROUND_ENTRY = 0x2000002;  // the background sets come in
const s32 BTLSEQ_FIRST_ACT_UNIT_ENTRY = 0x2000003;  // the units come in
const s32 BTLSEQ_FIRST_ACT_ENTRY_WAIT = 0x2000004;  // waits for the entries or the first strike
const s32 BTLSEQ_FIRST_ACT_CONCLUDE_CHECK = 0x2000005;  // the first strike may have ended the battle
const s32 BTLSEQ_FIRST_ACT_STATUS_MSG = 0x2000006;  // the messages of statuses that changed
const s32 BTLSEQ_FIRST_ACT_PER_ACT = 0x2000007;  // the audience's reaction to the strike
const s32 BTLSEQ_FIRST_ACT_AUDIENCE_WAIT = 0x2000008;  // waits for it, and for the bingo reels
const s32 BTLSEQ_FIRST_ACT_STATUS_MSG_2 = 0x2000009;  // the messages of statuses the audience changed
const s32 BTLSEQ_FIRST_ACT_UI_WAIT = 0x200000a;  // waits for the messages and the Glitz Pit display
const s32 BTLSEQ_FIRST_ACT_CLOSE_WALL_WAIT = 0x200000b;  // the stage closes behind a battle without escape
const s32 BTLSEQ_FIRST_ACT_LUCKY_CHECK = 0x200000c;  // the event of the Lucky Start badge
const s32 BTLSEQ_FIRST_ACT_LUCKY_WAIT = 0x200000d;
const s32 BTLSEQ_FIRST_ACT_NOZZLE_CHECK = 0x200000e;  // the stage's nozzles, unless there was a first strike
const s32 BTLSEQ_FIRST_ACT_NOZZLE_WAIT = 0x200000f;
const s32 BTLSEQ_FIRST_ACT_END = 0x2000010;  // goes on to the first turn

// BattleWork::m_SeqTurn (CommandWork::seqTurn): what happens before the units move. A *_WAIT step waits for
// the events of the step before it and is skipped when that one had nothing to show. The statuses are named
// as STATUS_*.
const s32 BTLSEQ_TURN_START = 0x3000000;
// A turn starts (startTurn); BTLSEQ_TURN_END comes back here.
const s32 BTLSEQ_TURN_FIRST_PROCESS = 0x3000001;
const s32 BTLSEQ_TURN_STEP_2 = 0x3000002;  // only goes on
const s32 BTLSEQ_TURN_RULE_DISP = 0x3000003;  // the match's rule in the Glitz Pit, on the first turn
const s32 BTLSEQ_TURN_RULE_DISP_WAIT = 0x3000004;
const s32 BTLSEQ_TURN_STATUS_DISP = 0x3000005;  // shows the units' status icons for a moment
const s32 BTLSEQ_TURN_STATUS_DISP_WAIT = 0x3000006;
const s32 BTLSEQ_TURN_STEP_7 = 0x3000007;  // only goes on
const s32 BTLSEQ_TURN_POISON_DAMAGE = 0x3000008;  // the damage of the poison
const s32 BTLSEQ_TURN_POISON_DAMAGE_WAIT = 0x3000009;
const s32 BTLSEQ_TURN_FIRE_CHECK = 0x300000a;  // looks for a unit on fire
const s32 BTLSEQ_TURN_FIRE_DAMAGE = 0x300000b;  // the damage of the burns
const s32 BTLSEQ_TURN_REGENERATION_HP = 0x300000c;  // the HP and FP the regenerations give back
const s32 BTLSEQ_TURN_REGENERATION_HP_WAIT = 0x300000d;
const s32 BTLSEQ_TURN_REGENERATION_FP = 0x300000e;
const s32 BTLSEQ_TURN_REGENERATION_FP_WAIT = 0x300000f;
const s32 BTLSEQ_TURN_HAPPY_HEART = 0x3000010;  // the recoveries of the Happy Heart and Happy Flower badges
const s32 BTLSEQ_TURN_HAPPY_HEART_WAIT = 0x3000011;
const s32 BTLSEQ_TURN_HAPPY_FLOWER = 0x3000012;
const s32 BTLSEQ_TURN_HAPPY_FLOWER_WAIT = 0x3000013;
const s32 BTLSEQ_TURN_SLEEP = 0x3000014;  // from here on each status counts down, and its end is shown
const s32 BTLSEQ_TURN_SLEEP_WAIT = 0x3000015;
const s32 BTLSEQ_TURN_STAN = 0x3000016;
const s32 BTLSEQ_TURN_STAN_WAIT = 0x3000017;
const s32 BTLSEQ_TURN_GURUGURU = 0x3000018;
const s32 BTLSEQ_TURN_GURUGURU_WAIT = 0x3000019;
const s32 BTLSEQ_TURN_CONFUSION = 0x300001a;
const s32 BTLSEQ_TURN_CONFUSION_WAIT = 0x300001b;
const s32 BTLSEQ_TURN_BIRIBIRI = 0x300001c;
const s32 BTLSEQ_TURN_BIRIBIRI_WAIT = 0x300001d;
const s32 BTLSEQ_TURN_DODGE = 0x300001e;
const s32 BTLSEQ_TURN_DODGE_WAIT = 0x300001f;
const s32 BTLSEQ_TURN_FIRE = 0x3000020;
const s32 BTLSEQ_TURN_FIRE_WAIT = 0x3000021;
const s32 BTLSEQ_TURN_FREEZE = 0x3000022;
const s32 BTLSEQ_TURN_FREEZE_WAIT = 0x3000023;
const s32 BTLSEQ_TURN_BIG = 0x3000024;
const s32 BTLSEQ_TURN_BIG_WAIT = 0x3000025;
const s32 BTLSEQ_TURN_SMALL = 0x3000026;
const s32 BTLSEQ_TURN_SMALL_WAIT = 0x3000027;
const s32 BTLSEQ_TURN_POISON = 0x3000028;
const s32 BTLSEQ_TURN_POISON_WAIT = 0x3000029;
const s32 BTLSEQ_TURN_TUYOTUYO = 0x300002a;
const s32 BTLSEQ_TURN_TUYOTUYO_WAIT = 0x300002b;
const s32 BTLSEQ_TURN_YOWAYOWA = 0x300002c;
const s32 BTLSEQ_TURN_YOWAYOWA_WAIT = 0x300002d;
const s32 BTLSEQ_TURN_HARD = 0x300002e;
const s32 BTLSEQ_TURN_HARD_WAIT = 0x300002f;
const s32 BTLSEQ_TURN_SOFT = 0x3000030;
const s32 BTLSEQ_TURN_SOFT_WAIT = 0x3000031;
const s32 BTLSEQ_TURN_ALLERGY = 0x3000032;
const s32 BTLSEQ_TURN_ALLERGY_WAIT = 0x3000033;
const s32 BTLSEQ_TURN_REGENERATION_HP_TURN = 0x3000034;
const s32 BTLSEQ_TURN_REGENERATION_HP_TURN_WAIT = 0x3000035;
const s32 BTLSEQ_TURN_REGENERATION_FP_TURN = 0x3000036;
const s32 BTLSEQ_TURN_REGENERATION_FP_TURN_WAIT = 0x3000037;
const s32 BTLSEQ_TURN_TRANS = 0x3000038;
const s32 BTLSEQ_TURN_TRANS_WAIT = 0x3000039;
const s32 BTLSEQ_TURN_QUICK = 0x300003a;
const s32 BTLSEQ_TURN_QUICK_WAIT = 0x300003b;
const s32 BTLSEQ_TURN_SLOW = 0x300003c;
const s32 BTLSEQ_TURN_SLOW_WAIT = 0x300003d;
const s32 BTLSEQ_TURN_COUNTER = 0x300003e;
const s32 BTLSEQ_TURN_COUNTER_WAIT = 0x300003f;
const s32 BTLSEQ_TURN_BOMB_COUNTER = 0x3000040;
const s32 BTLSEQ_TURN_BOMB_COUNTER_WAIT = 0x3000041;
const s32 BTLSEQ_TURN_MARIO_JUMP = 0x3000042;  // the commands taken from Mario and the partner count down
const s32 BTLSEQ_TURN_MARIO_JUMP_WAIT = 0x3000043;
const s32 BTLSEQ_TURN_MARIO_HAMMER = 0x3000044;
const s32 BTLSEQ_TURN_MARIO_HAMMER_WAIT = 0x3000045;
const s32 BTLSEQ_TURN_MARIO_ITEM = 0x3000046;
const s32 BTLSEQ_TURN_MARIO_ITEM_WAIT = 0x3000047;
const s32 BTLSEQ_TURN_PARTY_SKILL = 0x3000048;
const s32 BTLSEQ_TURN_PARTY_SKILL_WAIT = 0x3000049;
const s32 BTLSEQ_TURN_PARTY_ITEM = 0x300004a;
const s32 BTLSEQ_TURN_PARTY_ITEM_WAIT = 0x300004b;
// A charm's rise of the attack, then of the defense, ends.
const s32 BTLSEQ_TURN_MAJINAI_POWER_UP = 0x300004c;
const s32 BTLSEQ_TURN_MAJINAI_POWER_UP_WAIT = 0x300004d;
const s32 BTLSEQ_TURN_MAJINAI_DEFENCE_UP = 0x300004e;
const s32 BTLSEQ_TURN_MAJINAI_DEFENCE_UP_WAIT = 0x300004f;
const s32 BTLSEQ_TURN_RECOVERY_WAIT = 0x3000050;  // a moment after a recovery
const s32 BTLSEQ_TURN_PHASE_START = 0x3000051;
const s32 BTLSEQ_TURN_PHASE = 0x3000052;  // the units move (seqPhase)
const s32 BTLSEQ_TURN_NOZZLE_RETURN = 0x3000053;  // the black Shy Guys turn the stage's nozzles back
const s32 BTLSEQ_TURN_NOZZLE_RETURN_WAIT = 0x3000054;
const s32 BTLSEQ_TURN_END = 0x3000055;  // the audience's events between turns

// BattleWork::m_SeqMove (CommandWork::seqMove): the moves of one phase (seq::BTLSEQ_PHASE_*).
const s32 BTLSEQ_MOVE_START = 0x5000000;
const s32 BTLSEQ_MOVE_STEP_1 = 0x5000001;  // only goes on
// A charm's rise of the defense, before the enemies move.
const s32 BTLSEQ_MOVE_MAJINAI_DEFENCE_UP = 0x5000002;
const s32 BTLSEQ_MOVE_MAJINAI_DEFENCE_UP_WAIT = 0x5000003;
const s32 BTLSEQ_MOVE_UNISON_PHASE_EVENT = 0x5000004;  // the units' events of the phase that run together
const s32 BTLSEQ_MOVE_UNISON_PHASE_EVENT_WAIT = 0x5000005;
const s32 BTLSEQ_MOVE_PHASE_EVENT = 0x5000006;  // the units' events of the phase that run one by one
const s32 BTLSEQ_MOVE_PHASE_EVENT_WAIT = 0x5000007;
const s32 BTLSEQ_MOVE_SELECT_UNIT = 0x5000008;  // the next unit that can move
const s32 BTLSEQ_MOVE_ACT = 0x5000009;  // its act (seqAct)
const s32 BTLSEQ_MOVE_PHASE_END_CHECK = 0x500000a;  // whether another unit can move
const s32 BTLSEQ_MOVE_AUDIENCE_REACTION = 0x500000b;  // the audience after the phase
const s32 BTLSEQ_MOVE_AUDIENCE_WAIT = 0x500000c;
const s32 BTLSEQ_MOVE_END = 0x500000d;  // goes on to the next phase
const s32 BTLSEQ_MOVE_END_2_START = 0x500000e;  // the same again; nothing leads here
const s32 BTLSEQ_MOVE_END_2 = 0x500000f;

// BattleWork::m_SeqAct (CommandWork::seqAct): one act of the unit that moves.
const s32 BTLSEQ_ACT_START = 0x6000000;
const s32 BTLSEQ_ACT_CAMERA_WAIT = 0x6000001;  // waits for the camera to settle
const s32 BTLSEQ_ACT_COMMAND_INPUT = 0x6000002;  // the player chooses (commandInput)
// A unit the player does not command: an enemy, or one that cannot act.
const s32 BTLSEQ_ACT_NO_COMMAND = 0x6000003;
const s32 BTLSEQ_ACT_HIDE_EVENT = 0x6000004;  // a hidden unit comes back
const s32 BTLSEQ_ACT_WAKEUP_EVENT = 0x6000005;  // a unit gets up
const s32 BTLSEQ_ACT_LOAD_SUB_SCRIPT = 0x6000006;  // loads the script the chosen attack is in
const s32 BTLSEQ_ACT_LOAD_SUB_SCRIPT_WAIT = 0x6000007;
const s32 BTLSEQ_ACT_ATTACK = 0x6000008;  // runs the attack event
const s32 BTLSEQ_ACT_ATTACK_WAIT = 0x6000009;
const s32 BTLSEQ_ACT_STATUS_DISP_WAIT = 0x600000a;  // the status icons are shown
const s32 BTLSEQ_ACT_MOVE_END = 0x600000b;  // messages of the statuses, then the move is used up
const s32 BTLSEQ_ACT_EVENT_WAIT = 0x600000c;
const s32 BTLSEQ_ACT_STATUS_DISP_WAIT_2 = 0x600000d;
const s32 BTLSEQ_ACT_STATUS_MSG = 0x600000e;
const s32 BTLSEQ_ACT_PER_ACT = 0x600000f;  // the audience's reaction to the act
const s32 BTLSEQ_ACT_AUDIENCE_WAIT = 0x6000010;
const s32 BTLSEQ_ACT_STATUS_MSG_2 = 0x6000011;
const s32 BTLSEQ_ACT_ACT_END_EVENT = 0x6000012;  // the act-end events of the unit and of the tutorial's teacher
const s32 BTLSEQ_ACT_ACT_END_EVENT_WAIT = 0x6000013;
const s32 BTLSEQ_ACT_END = 0x6000014;

// BattleWork::m_SeqEnd (CommandWork::seqEnd): how the battle ends.
const s32 BTLSEQ_END_START = 0x7000000;
const s32 BTLSEQ_END_JUDGE_RESULT = 0x7000001;  // won, lost, escaped or interrupted
const s32 BTLSEQ_END_LOSE_FADE = 0x7000002;  // the defeat
const s32 BTLSEQ_END_LOSE_FADE_WAIT = 0x7000003;
const s32 BTLSEQ_END_TIME_UP = 0x7000004;  // the countdown ran out
const s32 BTLSEQ_END_TIME_UP_FADE_WAIT = 0x7000005;
const s32 BTLSEQ_END_STEP_6 = 0x7000006;  // does nothing; nothing leads here
const s32 BTLSEQ_END_WIN_START = 0x7000007;  // the victory
const s32 BTLSEQ_END_WIN_REWARD = 0x7000008;  // the star points, raised by a charm
const s32 BTLSEQ_END_MAJINAI_EXP_UP_WAIT = 0x7000009;
const s32 BTLSEQ_END_WIN_CAMERA_WAIT = 0x700000a;
const s32 BTLSEQ_END_PARTY_REBORN = 0x700000b;  // a partner that is down gets up again
const s32 BTLSEQ_END_BONUS_COIN = 0x700000c;  // the coins the battle gives
const s32 BTLSEQ_END_BONUS_COIN_WAIT = 0x700000d;
const s32 BTLSEQ_END_POINTS_INIT = 0x700000e;  // the star points won fly to the counter
const s32 BTLSEQ_END_POINTS_DELAY = 0x700000f;
const s32 BTLSEQ_END_POINTS_SHOW = 0x7000010;
const s32 BTLSEQ_END_POINTS_COUNT = 0x7000011;
const s32 BTLSEQ_END_POINTS_HOLD = 0x7000012;
const s32 BTLSEQ_END_POINTS_HIDE = 0x7000013;
const s32 BTLSEQ_END_MAJINAI_END_START = 0x7000014;  // the charms' effects end
const s32 BTLSEQ_END_MAJINAI_END_WAIT = 0x7000015;
const s32 BTLSEQ_END_LEVEL_UP_CHECK = 0x7000016;  // 100 star points: a level-up
const s32 BTLSEQ_END_LEVEL_UP_CURTAIN = 0x7000017;
const s32 BTLSEQ_END_LEVEL_UP_SELECT = 0x7000018;  // HP, FP or BP
const s32 BTLSEQ_END_LEVEL_UP_CONFIRM = 0x7000019;  // asks again; nothing leads here
const s32 BTLSEQ_END_LEVEL_UP_JUMP_WAIT = 0x700001a;
const s32 BTLSEQ_END_LEVEL_UP_APPLY = 0x700001b;
const s32 BTLSEQ_END_LEVEL_UP_SHOW = 0x700001c;
const s32 BTLSEQ_END_LEVEL_UP_AP_WAIT = 0x700001d;
const s32 BTLSEQ_END_RANK_UP_START = 0x700001e;  // a new rank and a bigger stage
const s32 BTLSEQ_END_RANK_UP_WAIT = 0x700001f;
const s32 BTLSEQ_END_VICTORY_POSE = 0x7000020;
const s32 BTLSEQ_END_VICTORY_POSE_WAIT = 0x7000021;
const s32 BTLSEQ_END_RUN_OFF = 0x7000022;
const s32 BTLSEQ_END_LECTURE_WAIT = 0x7000023;  // the end of a tutorial battle
const s32 BTLSEQ_END_LEAVE = 0x7000024;
const s32 BTLSEQ_END_FADE_OUT = 0x7000025;
const s32 BTLSEQ_END_FADE_OUT_WAIT = 0x7000026;
const s32 BTLSEQ_END_CLEANUP = 0x7000027;  // puts things back and ends the battle

}  // namespace btl
}  // namespace wld
