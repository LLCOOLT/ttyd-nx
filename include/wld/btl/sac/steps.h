#pragma once

// The steps of the special moves' games (the state members of ACWork, wld/btl/ac.h). The script functions set the
// first step of a game and wait for its last one; the games themselves (src/wld/btl/sac) do the rest, and the
// displays (src/wld/btl/ui) follow them. The numbers are the game's, the names are invented after what a step does.
// A step called ..._START sets a move up and goes on to the next one in the same frame.

#include "types.h"

namespace wld {
namespace btl {

// The star stone over Mario's head (SacStarStone::m_Step, ACWork::m_MukiStarStoneStep, m_DekaStarStoneStep):
// it grows and spins as it rises for 120 frames, then flies up out of sight. The games go on differently.
const s32 SAC_STAR_STONE_NONE = 0;
const s32 SAC_STAR_STONE_RISE_START = 1;
const s32 SAC_STAR_STONE_RISE = 2;
const s32 SAC_STAR_STONE_LEAVE = 3;
// Clock Out, Supernova and Showstopper: it is out of sight.
const s32 SAC_STAR_STONE_AWAY = 4;

// Clock Out (sac/bakugame.cpp).

// ACWork::m_BakuState: waiting for the buttons, the bomb and the stand-in; lighting the fuse; the game; the fuse
// has run out; waiting for the blast; the result.
const s32 SAC_BAKU_STATE_WAIT = 0;
const s32 SAC_BAKU_STATE_START = 1;
const s32 SAC_BAKU_STATE_PLAY = 2;
const s32 SAC_BAKU_STATE_FUSE_OUT = 3;
const s32 SAC_BAKU_STATE_BLAST = 4;
const s32 SAC_BAKU_STATE_RESULT = 5;

// ACWork::m_BakuPhase, the bomb: the gauge slides in, the bomb drops on Mario's side and has landed; a side holds
// it, lifts it and throws it; it flies and gets a new holder (then HOLD_START again); it goes off.
const s32 SAC_BAKU_PHASE_GAUGE_START = 0;
const s32 SAC_BAKU_PHASE_GAUGE_IN = 1;
const s32 SAC_BAKU_PHASE_DROP_START = 2;
const s32 SAC_BAKU_PHASE_DROP = 3;
const s32 SAC_BAKU_PHASE_LANDED = 4;
const s32 SAC_BAKU_PHASE_HOLD_START = 5;
const s32 SAC_BAKU_PHASE_HOLD = 6;
const s32 SAC_BAKU_PHASE_LIFT = 7;
const s32 SAC_BAKU_PHASE_THROW = 8;
const s32 SAC_BAKU_PHASE_FLY = 9;
const s32 SAC_BAKU_PHASE_NEW_HOLDER = 10;
const s32 SAC_BAKU_PHASE_EXPLODE = 11;
const s32 SAC_BAKU_PHASE_END = 12;

// ACWork::m_BakuHeihoState, the Shy Guy stand-in in the game: it walks in, stands, holds the bomb, hops as it
// throws it.
const s32 SAC_BAKU_HEIHO_ENTER_START = 0;
const s32 SAC_BAKU_HEIHO_ENTER = 1;
const s32 SAC_BAKU_HEIHO_STAND = 2;
const s32 SAC_BAKU_HEIHO_HOLD = 3;
const s32 SAC_BAKU_HEIHO_THROW = 4;
// The same member in BakuGameHeihoReturn: it falls to the floor, turns and walks off.
const s32 SAC_BAKU_HEIHO_LEAVE_FALL = 0;
const s32 SAC_BAKU_HEIHO_LEAVE_START = 2;
const s32 SAC_BAKU_HEIHO_LEAVE_WALK = 3;

// Earth Tremor (sac/deka.cpp).

// ACWork::m_DekaStep: the gauge comes in; a round of buttons; the pause before the next round; a missed button;
// the game is over (wait_game_end).
const s32 SAC_DEKA_STEP_NONE = 0;
const s32 SAC_DEKA_STEP_START = 1;
const s32 SAC_DEKA_STEP_GAUGE_IN = 2;
const s32 SAC_DEKA_STEP_ROUND = 3;
const s32 SAC_DEKA_STEP_NEXT_ROUND = 4;
const s32 SAC_DEKA_STEP_MISS = 5;
const s32 SAC_DEKA_STEP_END = 6;

// ACWork::m_DekaDispStep, the gauge's display: it slides in, is shown, is changed for the next round's, blinks
// after a miss and slides out.
const s32 SAC_DEKA_DISP_NONE = 0;
const s32 SAC_DEKA_DISP_IN_START = 1;
const s32 SAC_DEKA_DISP_IN = 2;
const s32 SAC_DEKA_DISP_SHOWN = 3;
const s32 SAC_DEKA_DISP_NEXT_ROUND = 4;
const s32 SAC_DEKA_DISP_BLINK = 5;
const s32 SAC_DEKA_DISP_OUT_START = 6;
const s32 SAC_DEKA_DISP_OUT = 7;

// ACWork::m_DekaStarStoneStep after SAC_STAR_STONE_RISE: it flies to its place (wait_star_stone_take_on waits for
// ARRIVED), rests between the rounds, grows after a won round or shrinks back, bounces to make the quake
// (star_stone_attack_deka) and is gone.
const s32 SAC_DEKA_STAR_STONE_MOVE = 3;
const s32 SAC_DEKA_STAR_STONE_ARRIVED = 4;
const s32 SAC_DEKA_STAR_STONE_REST = 5;
const s32 SAC_DEKA_STAR_STONE_GROW_START = 6;
const s32 SAC_DEKA_STAR_STONE_GROW = 7;
const s32 SAC_DEKA_STAR_STONE_SHRINK_START = 8;
const s32 SAC_DEKA_STAR_STONE_SHRINK = 9;
const s32 SAC_DEKA_STAR_STONE_QUAKE_START = 10;
const s32 SAC_DEKA_STAR_STONE_QUAKE = 11;
const s32 SAC_DEKA_STAR_STONE_LEAVE = 12;
const s32 SAC_DEKA_STAR_STONE_GONE = 13;

// SacDekaTiming::m_State: not used in this round, still to be pressed, just pressed, pressed.
const s32 SAC_DEKA_TIMING_NONE = 0;
const s32 SAC_DEKA_TIMING_WAIT = 2;
const s32 SAC_DEKA_TIMING_PRESSED = 3;
const s32 SAC_DEKA_TIMING_DONE = 4;
// SacDekaTiming::m_Type: none, a button to press, a trap that must be let pass (never made on the Switch).
const s32 SAC_DEKA_TIMING_TYPE_NONE = 0;
const s32 SAC_DEKA_TIMING_TYPE_BUTTON = 1;
const s32 SAC_DEKA_TIMING_TYPE_TRAP = 2;
// SacDekaTiming::m_Hit
const s32 SAC_DEKA_TIMING_HIT_NONE = 0;
const s32 SAC_DEKA_TIMING_HIT_GOOD = 1;
const s32 SAC_DEKA_TIMING_HIT_MISS = 2;

// Sweet Treat and Sweet Feast (sac/genki.cpp).

// ACWork::m_GenkiStep
const s32 SAC_GENKI_STEP_NONE = 0;
const s32 SAC_GENKI_STEP_START = 1;
const s32 SAC_GENKI_STEP_PLAY = 2;
const s32 SAC_GENKI_STEP_END = 3;

// ACWork::m_GenkiMarioState: ready, drawing his arm back (the stick held left), hit by a poison mushroom and
// unable to throw, done.
const s32 SAC_GENKI_MARIO_NONE = 0;
const s32 SAC_GENKI_MARIO_READY = 1;
const s32 SAC_GENKI_MARIO_AIM = 2;
const s32 SAC_GENKI_MARIO_POISON_START = 3;
const s32 SAC_GENKI_MARIO_POISON = 4;
const s32 SAC_GENKI_MARIO_END = 5;

// ACWork::m_GenkiPhase, the arrow Mario throws along: it swings between 0 and 60 degrees.
const s32 SAC_GENKI_ARROW_NONE = 0;
const s32 SAC_GENKI_ARROW_START = 1;
const s32 SAC_GENKI_ARROW_UP = 2;
const s32 SAC_GENKI_ARROW_DOWN = 3;
const s32 SAC_GENKI_ARROW_END = 4;

// SacGenkiWeapon::m_State, a star Mario throws: free, leaving his hand after a delay, in the air, gone.
const s32 SAC_GENKI_WEAPON_FREE = 0;
const s32 SAC_GENKI_WEAPON_THROW = 1;
const s32 SAC_GENKI_WEAPON_FLY = 2;
const s32 SAC_GENKI_WEAPON_GONE = 3;

// SacGenkiObject::m_State, a falling item: free, about to drop, falling, hit or on the floor.
const s32 SAC_GENKI_OBJECT_FREE = 0;
const s32 SAC_GENKI_OBJECT_DROP = 1;
const s32 SAC_GENKI_OBJECT_FALL = 2;
const s32 SAC_GENKI_OBJECT_GONE = 3;

// SacGenkiObject::m_Type and the entries of ACWork::m_GenkiTable: Mario's hearts, the partner's hearts, the
// flowers (a large one counts 3) and the poison mushroom.
const s32 SAC_GENKI_KIND_MARIO_HEART = 0;
const s32 SAC_GENKI_KIND_MARIO_HEART_LARGE = 1;
const s32 SAC_GENKI_KIND_PARTY_HEART = 2;
const s32 SAC_GENKI_KIND_PARTY_HEART_LARGE = 3;
const s32 SAC_GENKI_KIND_FLOWER = 4;
const s32 SAC_GENKI_KIND_FLOWER_LARGE = 5;
const s32 SAC_GENKI_KIND_POISON = 6;

// SacGenkiStar::m_Active, a star that drops the items: it rises from Mario, flies to the top of the stage, sways
// there and is gone when the time is up.
const s32 SAC_GENKI_STAR_NONE = 0;
const s32 SAC_GENKI_STAR_RISE_START = 1;
const s32 SAC_GENKI_STAR_RISE = 2;
const s32 SAC_GENKI_STAR_TO_TOP = 3;
const s32 SAC_GENKI_STAR_SWAY = 4;
const s32 SAC_GENKI_STAR_GONE = 5;

// Power Lift (sac/muki.cpp).

// ACWork::m_MukiStep: the squares appear, the gauges slide in, the game, the squares go, the gauges slide out,
// the end (wait_game_end_muki).
const s32 SAC_MUKI_STEP_NONE = 0;
const s32 SAC_MUKI_STEP_START = 1;
const s32 SAC_MUKI_STEP_SQUARES_IN = 2;
const s32 SAC_MUKI_STEP_GAUGES_IN = 3;
const s32 SAC_MUKI_STEP_PLAY = 4;
const s32 SAC_MUKI_STEP_SQUARES_OUT = 5;
const s32 SAC_MUKI_STEP_GAUGES_OUT = 6;
const s32 SAC_MUKI_STEP_END = 7;

// ACWork::m_MukiCursorStep: on a square, moving to the next one, pressed (nothing sets PRESS_WAIT), done.
const s32 SAC_MUKI_CURSOR_NONE = 0;
const s32 SAC_MUKI_CURSOR_START = 1;
const s32 SAC_MUKI_CURSOR_READY = 2;
const s32 SAC_MUKI_CURSOR_MOVE_START = 3;
const s32 SAC_MUKI_CURSOR_MOVE = 4;
const s32 SAC_MUKI_CURSOR_PRESS = 5;
const s32 SAC_MUKI_CURSOR_PRESS_WAIT = 6;
const s32 SAC_MUKI_CURSOR_END = 7;

// ACWork::MukiHit::m_State, a square of the grid: it grows in, waits for the layout, is empty and can be picked,
// rests (the first time or after an icon), holds an icon, shrinks and is gone.
const s32 SAC_MUKI_SQUARE_NONE = 0;
const s32 SAC_MUKI_SQUARE_IN_START = 1;
const s32 SAC_MUKI_SQUARE_IN = 2;
const s32 SAC_MUKI_SQUARE_LAYOUT_WAIT = 3;
const s32 SAC_MUKI_SQUARE_EMPTY = 4;
const s32 SAC_MUKI_SQUARE_FIRST_REST = 5;
const s32 SAC_MUKI_SQUARE_REST = 6;
const s32 SAC_MUKI_SQUARE_ICON = 7;
const s32 SAC_MUKI_SQUARE_OUT_START = 8;
const s32 SAC_MUKI_SQUARE_OUT = 9;
const s32 SAC_MUKI_SQUARE_GONE = 10;

// SacMukiPanel::m_State, an arrow or mushroom: it spins in, is shown, spins out, was hit (nothing sets HIT_WAIT),
// fades at the end of the game.
const s32 SAC_MUKI_PANEL_FREE = 0;
const s32 SAC_MUKI_PANEL_IN_START = 1;
const s32 SAC_MUKI_PANEL_IN = 2;
const s32 SAC_MUKI_PANEL_OUT_START = 3;
const s32 SAC_MUKI_PANEL_OUT = 4;
const s32 SAC_MUKI_PANEL_HIT = 5;
const s32 SAC_MUKI_PANEL_HIT_WAIT = 6;
const s32 SAC_MUKI_PANEL_SHOWN_START = 7;
const s32 SAC_MUKI_PANEL_SHOWN = 8;
const s32 SAC_MUKI_PANEL_FADE = 9;

// SacMukiPanel::m_Kind: a red arrow (attack), a blue arrow (defense), a poison mushroom.
const s32 SAC_MUKI_KIND_NONE = -1;
const s32 SAC_MUKI_KIND_POWER = 0;
const s32 SAC_MUKI_KIND_DEFENSE = 1;
const s32 SAC_MUKI_KIND_POISON = 2;

// ACWork::m_MukiStarStoneStep after SAC_STAR_STONE_LEAVE: it is out of sight.
const s32 SAC_MUKI_STAR_STONE_AWAY = 5;

// Art Attack (sac/scissor.cpp): SacStarStone::m_Step after SAC_STAR_STONE_LEAVE. The star drops back in as the
// cursor, draws (wait_star_standby_scissor waits for it), and is done when the time is up.
const s32 SAC_SCISSOR_STAR_STONE_CURSOR_IN = 4;
const s32 SAC_SCISSOR_STAR_STONE_DRAW = 5;
const s32 SAC_SCISSOR_STAR_STONE_END = 6;

// Showstopper (sac/suki.cpp).

// SacSukiWork::m_Step: a new row of buttons comes in, a wrong button or the time ran out, the row goes, the row is
// pressed, the row is done, the end (wait_game_end_suki).
const s32 SAC_SUKI_STEP_NONE = 0;
const s32 SAC_SUKI_STEP_START = 1;
const s32 SAC_SUKI_STEP_ROW_IN = 2;
const s32 SAC_SUKI_STEP_FAILED = 3;
const s32 SAC_SUKI_STEP_ROW_OUT = 4;
const s32 SAC_SUKI_STEP_INPUT = 5;
const s32 SAC_SUKI_STEP_ROW_DONE = 6;
const s32 SAC_SUKI_STEP_END = 7;

// SacSukiWork::Key::m_State: not in this row, to be picked, picked.
const s32 SAC_SUKI_KEY_NONE = 0;
const s32 SAC_SUKI_KEY_PICK = 1;
const s32 SAC_SUKI_KEY_SHOWN = 2;

// SacStarStone::m_Step after SAC_STAR_STONE_AWAY: it spins over Mario for a finished row and leaves again; it
// waits for the attack, and flies from an attack point to the camera (star_stone_attack_suki).
const s32 SAC_SUKI_STAR_STONE_CHEER_START = 5;
const s32 SAC_SUKI_STAR_STONE_CHEER = 6;
const s32 SAC_SUKI_STAR_STONE_CHEER_LEAVE = 7;
const s32 SAC_SUKI_STAR_STONE_ATTACK_WAIT = 8;
const s32 SAC_SUKI_STAR_STONE_ATTACK = 9;

// Supernova (sac/zubastar.cpp).

// ACWork::m_ZubaStarMainStep: a round brings the cursor and the gauge in and gives the time to fill the gauge by
// mashing A. A full gauge makes three cuts across the screen, and there are up to five rounds; then comes the last
// cut, and the camera shakes.
const s32 SAC_ZUBASTAR_STEP_ROUND_START = 0;
const s32 SAC_ZUBASTAR_STEP_GAUGE_START = 1;
const s32 SAC_ZUBASTAR_STEP_GAUGE_IN = 2;
const s32 SAC_ZUBASTAR_STEP_PLAY_START = 3;
const s32 SAC_ZUBASTAR_STEP_PLAY = 4;
const s32 SAC_ZUBASTAR_STEP_TIME_UP = 5;
const s32 SAC_ZUBASTAR_STEP_FULL = 6;
const s32 SAC_ZUBASTAR_STEP_FULL_CURSOR_OUT = 7;
const s32 SAC_ZUBASTAR_STEP_CUT_START = 8;
const s32 SAC_ZUBASTAR_STEP_CUT = 9;
const s32 SAC_ZUBASTAR_STEP_TIME_UP_CURSOR_START = 10;
const s32 SAC_ZUBASTAR_STEP_TIME_UP_CURSOR_OUT = 11;
const s32 SAC_ZUBASTAR_STEP_ROUND_END = 12;
const s32 SAC_ZUBASTAR_STEP_LAST_CUT_START = 13;
const s32 SAC_ZUBASTAR_STEP_LAST_CUT = 14;
const s32 SAC_ZUBASTAR_STEP_SHAKE = 15;
const s32 SAC_ZUBASTAR_STEP_END = 16;

// ACWork::m_ZubaStarCursorStep: the cursor comes in, waits, leaves, draws a cut.
const s32 SAC_ZUBASTAR_CURSOR_NONE = 0;
const s32 SAC_ZUBASTAR_CURSOR_IN_START = 1;
const s32 SAC_ZUBASTAR_CURSOR_IN = 2;
const s32 SAC_ZUBASTAR_CURSOR_WAIT = 3;
const s32 SAC_ZUBASTAR_CURSOR_OUT_START = 4;
const s32 SAC_ZUBASTAR_CURSOR_OUT = 5;
const s32 SAC_ZUBASTAR_CURSOR_AWAY = 6;
const s32 SAC_ZUBASTAR_CURSOR_CUT_START = 7;
const s32 SAC_ZUBASTAR_CURSOR_CUT = 8;
const s32 SAC_ZUBASTAR_CURSOR_CUT_WAIT = 9;
const s32 SAC_ZUBASTAR_CURSOR_CUT_END = 10;
const s32 SAC_ZUBASTAR_CURSOR_CUT_DONE = 11;

// ACWork::m_ZubaStarGaugeStep: the gauge slides in (the first time, or again for the next round), falls and rises,
// is full and slides out, or slides out because the time is up.
const s32 SAC_ZUBASTAR_GAUGE_NONE = 0;
const s32 SAC_ZUBASTAR_GAUGE_FIRST_START = 1;
const s32 SAC_ZUBASTAR_GAUGE_IN = 2;
const s32 SAC_ZUBASTAR_GAUGE_RUN = 3;
const s32 SAC_ZUBASTAR_GAUGE_FULL = 4;
const s32 SAC_ZUBASTAR_GAUGE_NEXT_START = 5;
const s32 SAC_ZUBASTAR_GAUGE_OUT_START = 6;
const s32 SAC_ZUBASTAR_GAUGE_OUT = 7;

// SacZubaStarLine::m_State
const s32 SAC_ZUBASTAR_LINE_NONE = 0;
const s32 SAC_ZUBASTAR_LINE_DRAWN = 5;

}  // namespace btl
}  // namespace wld
