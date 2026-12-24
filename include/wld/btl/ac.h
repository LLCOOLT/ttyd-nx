#pragma once

// The battle's action command (no RTTI): the work object behind BattleWork::m_AC that the
// btl::ac natives start, read and change. Members are named after those natives.

#include <stddef.h>

#include "as/handle.h"
#include "gfx/handle.h"
#include "math/vector.h"
#include "snd/handle_ptr.h"
#include "types.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/handle.h"
#include "wld/btl/sac/steps.h"
#include "wld/btl/unit/model.h"
#include "wld/res/res.h"

namespace gfx {
class SceneObj;
namespace models {
class PrimObj;
}  // namespace models
}  // namespace gfx

namespace wld {
namespace base {
class Model;
}  // namespace base
namespace btl {

namespace unit {
class BTLUNIT;
}  // namespace unit
namespace data {
struct WEAPON;
}  // namespace data

// Beside the ac::ACCOMMONFLAG_*, ac::ACPROPERTY_*, ac::ACSTATUS_*, ac::ACRESULT_* and ac::DFACRESULT_* of
// wld/btl/ac/constants.h.

// ACWork::m_Step, the step of a command: the first three are the same in every command, which goes on to
// steps of its own (its AC*_STEP_* from 1000 on). Names invented.
const s32 AC_STEP_INIT = 0;     // reads the parameters and opens the display
const s32 AC_STEP_READY = 99;   // waits for the script's btl::ac::Start
const s32 AC_STEP_START = 100;  // set by it

namespace ac {
// ACWork::m_Result of a command that failed (beside ACSTATUS_WAIT and ACSTATUS_SUCCESS). Name invented.
const s32 ACSTATUS_FAILED = 0;
}  // namespace ac

/**
 * The action command's help display (HelpDispOn/HelpDispOff): the state it moves to and the
 * speed of the move.
 */
struct ACHelpDisp {
    // The message shown (the weapon's m_MsgAc, set by HelpSet and ACHelpSetHelp; UIHelpAC::draw
    // reads it and m_State from one base).
    const char* m_Message;  // 0x0
    // ACHELP_STATE_*
    s32 m_State;  // 0x8
    // m_Closing as BattleAcHelpMain last applied it to the audience's window.
    bool m_ClosingApplied;
    bool m_Closing;
    u8 pad_e[0x10 - 0xe];
    f32 m_Speed;
};
static_assert(sizeof(ACHelpDisp) == 0x18, "ACHelpDisp layout");
static_assert(offsetof(ACHelpDisp, m_State) == 0x8, "ACHelpDisp layout");

// ACHelpDisp::m_State (0, 2 and 3 are the scripts' ac::ACHELPDISPTYPE_*; ui.h has those of the command menu's
// lists).
const s32 ACHELP_STATE_HIDDEN = 0;
const s32 ACHELP_STATE_STOPPED = 1;
const s32 ACHELP_STATE_HALF = 2;
const s32 ACHELP_STATE_SHOWN = 3;

// The help display.
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its
// own file.
extern __attribute__((visibility("hidden"))) ACHelpDisp g_ACHelpDisp;
// Whether the action command's help window is open (BattleAcHelpMain).
extern __attribute__((visibility("hidden"))) bool g_ACHelpOpen;

class ACWork;
/**
 * One frame of the action command's help display: opens or closes the help window and shows or hides the
 * audience's window by g_ACHelpDisp.
 */
void BattleAcHelpMain();
/** One frame of Mario's and the partner's guard windows. */
void BattleActionCommandGuardMain(ACWork* ac);
/** Reopens a window of the unit's guard that is open to its full length. */
void BattleACResetGuardWait(ACWork* ac, unit::BTLUNIT* unit);
/**
 * ac::DFACRESULT_FAILED_LATE, or ac::DFACRESULT_FAILED_EARLY (restarting the mash time) while a press too
 * early keeps one of the unit's windows shut: BattleACCheckGuardMash leaves a guard or a counter,
 * BattleACResetGuardResult does not.
 */
void BattleACCheckGuardMash(ACWork* ac, unit::BTLUNIT* unit);
void BattleACResetGuardResult(ACWork* ac, unit::BTLUNIT* unit);

/**
 * A pair the games keep without a starting value: BattleWork::init's new ACWork leaves it to the
 * memory's zero fill, where a math::Vec2 would clear itself.
 */
struct SacVec2 {
    f32 x;
    f32 y;

    SacVec2& operator=(const SacVec2& v) {
        x = v.x;
        y = v.y;
        return *this;
    }
    SacVec2& operator=(const math::Vec2& v) {
        x = v.x;
        y = v.y;
        return *this;
    }
};

/**
 * One star of the genki game (0xb0 bytes): its state, interpolation positions/velocity, scale,
 * rotation, orbit radius/phase, model and sound handle.
 */
struct SacGenkiStar {
    s32 m_Active;       // 0x00: SAC_GENKI_STAR_*
    f32 m_Frame;        // 0x04
    s32 m_IsStarStone;  // 0x08: the first star becomes the star stone
    u8 pad_c[0x10 - 0xc];
    math::Vec3 m_Pos;     // 0x10
    math::Vec3 m_Start;   // 0x20
    math::Vec3 m_End;     // 0x30
    math::Vec4 m_Vel;     // 0x40
    math::Vec4 m_Scale;   // 0x50
    math::Vec4 m_Rot;     // 0x60
    f32 m_Radius;         // 0x70
    f32 m_Phase;          // 0x74
    f32 m_PhaseSpeed;     // 0x78
    u8 pad_7c[0x80 - 0x7c];
    item::ItemHandle m_Model;  // 0x80
    snd::VoiceHandle m_Se;      // 0xa0
};
static_assert(sizeof(SacGenkiStar) == 0xb0, "SacGenkiStar layout");

const s32 SAC_GENKI_STAR_MAX = 7;

/** One reticle/shot flash slot of the genki game (0x30 bytes). */
struct SacGenkiMark {
    s32 m_Timer;  // 0x00
    u8 pad_4[0x10 - 0x4];
    math::Vec3 m_Pos;  // 0x10
    f32 m_Angle;       // 0x20
    u8 pad_24[0x30 - 0x24];
};
static_assert(sizeof(SacGenkiMark) == 0x30, "SacGenkiMark layout");

/** One falling heart/flower/poison mushroom target of the genki game (0x30 bytes). */
struct SacGenkiObject {
    s32 m_State;  // 0x00
    f32 m_Frame;  // 0x04
    s32 m_Type;   // 0x08
    u8 pad_c[0x10 - 0xc];
    math::Vec3 m_Pos;  // 0x10
    SacVec2 m_Vel;     // 0x20
    u8 pad_28[0x30 - 0x28];
};
static_assert(sizeof(SacGenkiObject) == 0x30, "SacGenkiObject layout");

const s32 SAC_GENKI_OBJECT_MAX = 10;

/**
 * One shot slot of the genki game (0xf0 bytes; the GameCube release's GenkiWeapon): its state
 * (SAC_GENKI_WEAPON_*), the frames before it flies, positions, velocity, the star thrown and its trail.
 */
struct SacGenkiWeapon {
    s32 m_State;  // 0x00
    f32 m_Timer;  // 0x04
    u8 pad_8[0x10 - 0x8];
    math::Vec3 m_Pos;           // 0x10
    math::Vec3 m_TrailPos[3];   // 0x20
    math::Vec3 m_Vel;           // 0x50
    item::ItemHandle m_Model;      // 0x60
    item::ItemHandle m_Trails[3];  // 0x80
    snd::VoiceHandle m_Se;          // 0xe0
};
static_assert(sizeof(SacGenkiWeapon) == 0xf0, "SacGenkiWeapon layout");

const s32 SAC_GENKI_WEAPON_MAX = 7;

// The deka game's wave buffer (0x4c0 bytes, from a slot of the battle's pool): 38 points across
// the screen, now and as they were (the quake's ground line).
const s32 SAC_DEKA_WAVE_POINT_MAX = 0x26;
/** The points of the deka game's wave. */
struct SacDekaWave {
    math::Vec4 m_Points[SAC_DEKA_WAVE_POINT_MAX];      // 0x000
    math::Vec4 m_PrevPoints[SAC_DEKA_WAVE_POINT_MAX];  // 0x260
};
static_assert(sizeof(SacDekaWave) == 0x4c0, "SacDekaWave layout");
static_assert(offsetof(SacDekaWave, m_PrevPoints) == 0x260, "SacDekaWave layout");

/**
 * One button timing of the deka game (0x50 bytes; the GameCube release's DekaTiming): its state
 * (SAC_DEKA_TIMING_*), its type (SAC_DEKA_TIMING_TYPE_*), its
 * place on the gauge, display offsets/alpha and whether it was hit (SAC_DEKA_TIMING_HIT_*).
 */
struct SacDekaTiming {
    s32 m_State;        // 0x00
    s32 m_SubState;     // 0x04
    s32 m_Type;         // 0x08
    f32 m_Pos;          // 0x0c
    // Added to the button's place on the display (UIDeka::draw).
    f32 m_DispOffset = 0.0f;   // 0x10
    f32 m_DispOffset1 = 0.0f;  // 0x14
    f32 m_DispOffset2 = 0.0f;  // 0x18
    f32 m_DispOffset3 = 0.0f;  // 0x1c
    math::Vec4 m_DispPos;    // 0x20
    math::Vec4 m_DispScale;  // 0x30
    u8 m_Alpha;         // 0x40
    u8 pad_41[0x44 - 0x41];
    s32 m_Hit;          // 0x44
    u8 pad_48[0x50 - 0x48];
};
static_assert(sizeof(SacDekaTiming) == 0x50, "SacDekaTiming layout");
static_assert(offsetof(SacDekaTiming, m_DispScale) == 0x30, "SacDekaTiming layout");
static_assert(offsetof(SacDekaTiming, m_Hit) == 0x44, "SacDekaTiming layout");

const s32 SAC_DEKA_TIMING_MAX = 8;
const s32 SAC_DEKA_ENEMY_MAX = 15;
// The suki game's attack points: MainSuki sets six, and their images follow them.
const s32 SAC_SUKI_ATTACK_POINT_MAX = 6;
// The scissor game's hit table (ACWork::m_ScissorUnitIds, m_ScissorDamages).
const s32 SAC_SCISSOR_UNIT_MAX = 16;
// The scissor game's stroke (ACWork::m_ScissorPoints; 0x1000 bytes) and triangles (0x3000 bytes).
const s32 SAC_SCISSOR_POINT_MAX = 0x200;
const s32 SAC_SCISSOR_TRI_MAX = 0x200;

/** One triangle of the scissor game's closed loop: its corners' x, then their y. */
struct SacScissorTri {
    f32 m_X[3];
    f32 m_Y[3];
};

/**
 * One piece of the zubastar's drawing that flies off when the bomb goes (0x70 bytes):
 * SAC_ZUBASTAR_PIECE_* state, its corners, where it is, the middle of its corners, the start and
 * end of its move, its spin, spin speed and rise, the frame of the move, the frame before and
 * the move's length.
 */
struct SacZubaStarPiece {
    s32 m_State;            // 0x00
    s32 m_PointCount;       // 0x04
    math::Vec4* m_Points;   // 0x08
    math::Vec4 m_Pos;       // 0x10
    math::Vec4 m_Center;    // 0x20
    math::Vec4 m_Start;     // 0x30
    math::Vec4 m_End;       // 0x40
    f32 m_Rot;              // 0x50
    f32 m_RotSpeed;         // 0x54
    f32 m_RiseSpeed;        // 0x58
    f32 m_Frame;            // 0x5c
    f32 m_PrevFrame;        // 0x60
    s32 m_Duration;         // 0x64
};
static_assert(sizeof(SacZubaStarPiece) == 0x70, "SacZubaStarPiece layout");
static_assert(offsetof(SacZubaStarPiece, m_End) == 0x40, "SacZubaStarPiece layout");
static_assert(offsetof(SacZubaStarPiece, m_Duration) == 0x64, "SacZubaStarPiece layout");

// SacZubaStarPiece::m_State: waiting, flying, gone.
const s32 SAC_ZUBASTAR_PIECE_WAIT = 0;
const s32 SAC_ZUBASTAR_PIECE_FLY = 5;
const s32 SAC_ZUBASTAR_PIECE_END = 10;

// ACWork::m_ZubaStarPieces.
const s32 SAC_ZUBASTAR_PIECE_MAX = 200;

// ACWork::m_ScissorFlags: the closed loop was drawn to the offscreen buffer.
const u32 SAC_SCISSOR_FLAG_REGION_DRAWN = 1;

// ACWork::m_ScissorTimerStep: the timer slides in, counts down, slides out when a second is
// left, and runs out.
const s32 SAC_SCISSOR_TIMER_START = 0;
const s32 SAC_SCISSOR_TIMER_SLIDE_IN = 5;
const s32 SAC_SCISSOR_TIMER_COUNT = 10;
const s32 SAC_SCISSOR_TIMER_SLIDE_OUT = 15;
const s32 SAC_SCISSOR_TIMER_END = 20;

// The frames of keys ACGuardInput::m_KeyHistory holds.
const s32 AC_GUARD_KEY_HISTORY_MAX = 15;

/** The guard's input record (ACWork::m_GuardInput). */
struct ACGuardInput {
    u8 pad_0[0x48 - 0x0];
    union {
        // The key OverrideDefenseCommand sets.
        s32 m_OverrideKey;
        // The keys (BTLPAD_*) pressed in the last frames, the newest first
        // (BattleActionCommandCheckDefence).
        u32 m_KeyHistory[AC_GUARD_KEY_HISTORY_MAX];
    };
    u8 pad_84[0x5e8 - 0x84];
};

/**
 * The guard's windows of one unit (0x18 bytes): the frames left of its two windows and their
 * lengths (guard and counter by the natives' names; not confirmed by a reader).
 */
struct ACGuardWindow {
    f32 m_GuardTime;      // 0x00
    f32 m_CounterTime;    // 0x04
    // The frames a press too early keeps each window from opening (BattleACCheckGuardMash
    // fails the guard while they run).
    f32 m_GuardMashTime;    // 0x08
    f32 m_CounterMashTime;  // 0x0c
    f32 m_GuardFrames;    // 0x10
    f32 m_CounterFrames;  // 0x14
};
static_assert(sizeof(ACGuardWindow) == 0x18, "ACGuardWindow layout");
static_assert(offsetof(ACGuardWindow, m_CounterFrames) == 0x14, "ACGuardWindow layout");

const s32 AC_TARGET_POSITION_MAX = 32;
// The number of buttons ui::UIButtonDown shows (its layers; the work's arrays have room for more).
const s32 AC_BUTTON_DOWN_MAX = 7;
// The length of ACWork::m_StickGaugeLog.
const s32 AC_STICK_GAUGE_LOG_MAX = 10;

/** Where the bakugame's gauge is drawn: a vector whose x and y the game writes one at a time. */
struct SacGaugePos {
    union {
        float32x4_t m_Vector;
        struct {
            f32 x;
            f32 y;
            f32 z;
            f32 w;
        };
    };
    SacGaugePos() : m_Vector(nn::util::neon::VectorZero()) {}
};

/**
 * One button of the bakugame (Clock Out; the GameCube release's BakuBtn): its state
 * (SAC_BAKU_BUTTON_*), the frame of its grow-in, its BTLPAD_* key, the side it throws the bomb to
 * (SAC_BAKU_SIDE_*), its gauge (100 after each throw; the bomb is thrown when it runs out), where
 * its icon is over that side and the icon's scale.
 */
struct SacBakuButton {
    s32 m_State;   // 0x00
    f32 m_Frame;   // 0x04
    u32 m_Key;     // 0x08
    s32 m_Target;  // 0x0c
    f32 m_Hp;      // 0x10
    u8 pad_14[0x20 - 0x14];
    math::Vec4 m_Pos;  // 0x20
    f32 m_Scale;       // 0x30
    u8 pad_34[0x40 - 0x34];
};
static_assert(sizeof(SacBakuButton) == 0x40, "SacBakuButton layout");
static_assert(offsetof(SacBakuButton, m_Scale) == 0x30, "SacBakuButton layout");

// SacBakuButton::m_State: waiting for the game, ready, about to appear, growing in (nothing sets it), pressed
// by the player, hidden.
const s32 SAC_BAKU_BUTTON_WAIT = 0;
const s32 SAC_BAKU_BUTTON_READY = 1;
const s32 SAC_BAKU_BUTTON_SHOW = 2;
const s32 SAC_BAKU_BUTTON_GROW = 3;
const s32 SAC_BAKU_BUTTON_PLAY = 4;
const s32 SAC_BAKU_BUTTON_HIDE = 5;
// ACWork::m_BakuButtons.
const s32 SAC_BAKU_BUTTON_MAX = 3;

// The sides the bomb is thrown between (SacBakuButton::m_Target, ACWork::m_BakuHolder).
const s32 SAC_BAKU_SIDE_MARIO = 0;
const s32 SAC_BAKU_SIDE_ENEMY = 1;
const s32 SAC_BAKU_SIDE_AUDIENCE = 2;

// ACWork::m_BakuFlags: a big or ceiling enemy party, whose bomb the Shy Guy stand-in catches;
// no audience seat that throws is waiting, so the crowd cannot throw the bomb back.
const u32 SAC_BAKU_FLAG_STAND_IN = 1;
const u32 SAC_BAKU_FLAG_NO_AUDIENCE_THROWER = 2;

/**
 * One target star panel of the muki game (0x70 bytes): its state
 * (SAC_MUKI_PANEL_*), its timer, its kind (SAC_MUKI_KIND_*, also the icon's frame),
 * its position/scale/rotation, model handle, alpha, the display panel it uses, and the target
 * point it stands on.
 */
struct SacMukiPanel {
    s32 m_State;  // 0x00
    f32 m_Timer;  // 0x04
    s32 m_Kind;   // 0x08
    u8 pad_c[0x10 - 0xc];
    math::Vec3 m_Pos;     // 0x10
    math::Vec3 m_Scale;   // 0x20
    math::Vec3 m_Rot;     // 0x30
    item::ItemHandle m_Model;  // 0x40
    u8 m_Alpha;           // 0x60
    u8 pad_61[0x64 - 0x61];
    s32 m_DispPanel;      // 0x64
    s32 m_Point;          // 0x68
    u8 pad_6c[0x70 - 0x6c];
};
static_assert(sizeof(SacMukiPanel) == 0x70, "SacMukiPanel layout");
static_assert(offsetof(SacMukiPanel, m_Rot) == 0x30, "SacMukiPanel layout");
static_assert(offsetof(SacMukiPanel, m_Point) == 0x68, "SacMukiPanel layout");

// SacSukiWork::m_Keys: the buttons of a round of the suki game.
const s32 SAC_SUKI_KEY_MAX = 7;
// ACWork::m_MukiPanels, m_MukiHits.
const s32 SAC_MUKI_PANEL_MAX = 9;
const s32 SAC_MUKI_HIT_MAX = 9;
// ACWork::m_MukiFlags: the cursor is weak.
const u32 SAC_MUKI_FLAG_WEAK = 1;

/**
 * The star stone that rises over Mario's head and flies off (the bakugame's, the scissor game's, the suki
 * game's and the zubastar's).
 */
struct SacStarStone {
    s32 m_Step;                // 0x00: SAC_STAR_STONE_*
    f32 m_Frame;               // 0x04
    u8 pad_8[0x10 - 0x08];
    math::Vec3 m_Pos;          // 0x10
    math::Vec3 m_Start;        // 0x20
    math::Vec3 m_End;          // 0x30
    math::Vec4 m_Vel;          // 0x40
    math::Vec4 m_Scale;        // 0x50
    math::Vec4 m_Rot;          // 0x60
    item::ItemHandle m_Star;   // 0x70
    snd::VoiceHandle m_Se;     // 0x90
};
static_assert(sizeof(SacStarStone) == 0xa0);

// The zubastar: a cut across the screen (its state SAC_ZUBASTAR_LINE_*), the frames it has been shown
// and its ends.
const s32 SAC_ZUBASTAR_LINE_MAX = 16;
const s32 SAC_ZUBASTAR_TRAIL_MAX = 4;
/** A cut of the zubastar game across the screen. */
struct SacZubaStarLine {
    s32 m_State;         // 0x00
    s32 reserved_4;             // 0x04
    f32 m_Frame;         // 0x08
    SacVec2 m_Start;     // 0x0c
    SacVec2 m_End;       // 0x14
};
static_assert(sizeof(SacZubaStarLine) == 0x1c);

/**
 * The zubastar's cutting cursor (off screen at the start), where it was in the last frames, and the
 * ends of the cut being drawn. A struct of its own: its constructor clears it before the star stone.
 */
struct SacZubaStarCut {
    math::Vec3 m_Cursor;                          // 0x00
    math::Vec3 m_Trail[SAC_ZUBASTAR_TRAIL_MAX];  // 0x10
    math::Vec3 m_Start;                           // 0x50
    math::Vec3 m_End;                             // 0x60
};
static_assert(sizeof(SacZubaStarCut) == 0x70);

/** The speed of the bakugame's Shy Guy. */
// FAKE: a Vec4 with its constructor in another file (seq_phase.cpp), which gives the original's order in
// which BattleWork::init clears the work.
struct SacHeihoVel : public math::Vec4 {
    __attribute__((visibility("hidden"))) SacHeihoVel();
    using math::Vec4::operator=;
};

/**
 * The muki game's cursor (its position, the ends of its move and its scale), a struct so that they are
 * cleared together.
 */
struct SacMukiCursor {
    math::Vec3 m_Pos;    // 0x00
    math::Vec3 m_Start;  // 0x10
    math::Vec3 m_End;    // 0x20
    math::Vec3 m_Scale;  // 0x30
};
static_assert(sizeof(SacMukiCursor) == 0x40, "SacMukiCursor layout");
static_assert(offsetof(SacMukiCursor, m_Scale) == 0x30, "SacMukiCursor layout");

/** The suki game's work (MainSuki; ACWork::m_Suki). */
struct SacSukiWork {
    s32 m_Step;   // 0x00: SAC_SUKI_STEP_*
    f32 m_Timer;  // 0x04
    // main_suki's argument.
    s32 m_Arg;     // 0x08
    s32 m_Result;  // 0x0c: wait_game_end_suki returns it plus one
    // The buttons of the round pressed so far (UISuki::draw checks the ones before it).
    s32 m_Input;      // 0x10
    s32 m_PrevInput;  // 0x14
    s32 m_KeyNum;     // 0x18
    f32 m_Time;       // 0x1c
    f32 m_Scroll;     // 0x20
    u8 pad_24[0x30 - 0x24];
    // The points the star stone attacks (star_stone_get_attack_point).
    math::Vec3 m_AttackPoints[SAC_SUKI_ATTACK_POINT_MAX];  // 0x30
    // The images the star stone's attacks show ("sac_suki_img0" to 5).
    char m_ImageNames[SAC_SUKI_ATTACK_POINT_MAX][0x10];  // 0x90
    math::Vec3 m_Cursor;                                 // 0xf0
    /**
     * The buttons of the round (0x20 bytes each): their state (SAC_SUKI_KEY_*)
     * and their BTLPAD_* key.
     */
    struct Key {
        s32 m_State;
        s32 reserved_4;
        u32 m_Key;
        u8 pad_c[0x10 - 0xc];
        math::Vec3 m_Pos;
    };
    Key m_Keys[SAC_SUKI_KEY_MAX];      // 0x100
    Key m_PrevKeys[SAC_SUKI_KEY_MAX];  // 0x1e0
    // Its flight to the attack point is star_stone_attack_suki's; end_suki deletes the star.
    SacStarStone m_StarStone;  // 0x2c0
    s32 m_Alpha;               // 0x360
    u8 pad_364[0x370 - 0x364];
    u8 reserved_370[0x288];
    bool m_FirstRound;  // 0x5f8
    u8 pad_5f9[0x5fc - 0x5f9];
    s32 m_PrevCount;  // 0x5fc
    u32 m_PrevKey;    // 0x600
    u8 pad_604[0x610 - 0x604];
};
static_assert(sizeof(SacSukiWork) == 0x610);
static_assert(sizeof(SacSukiWork::Key) == 0x20, "SacSukiWork::Key layout");

/**
 * The work of the action commands and of the special moves' games (BattleWork::m_AC): the command that runs,
 * its parameters, its result and each command's own state.
 */
class ACWork {
public:
    // The unit that performs the action.
    unit::BTLUNIT* m_Unit;
    // ac::ACPROPERTY_*
    u32 m_Flags;  // 0x8
    // With ac::ACPROPERTY_CONFUSE_ACT_WAIT: the frames the command waits before a confused unit's result.
    f32 m_Delay;  // 0xc
    // The step of the command (AC_STEP_* and its own from 1000 on; Stop moves it to a closing one).
    s32 m_Step;
    u8 pad_14[0x18 - 0x14];
    // The command's setup, main, result and display, from its entry of the action command
    // table (Setup; main and result are cleared with m_StopFunc when TimingAMain ends, and the
    // display is left null for a confused unit).
    void (*m_SetupFunc)();  // 0x18
    s32 (*m_MainFunc)();    // 0x20
    s32 (*m_ResultFunc)();  // 0x28
    void (*m_DispFunc)();   // 0x30
    // Called by Stop (null for none).
    void (*m_StopFunc)();
    s32 m_ResultAC;
    s32 m_ResultACDefence;
    s32 m_ResultCountAC;
    s32 m_AttackAC;
    // ac::ACSTATUS_* (ACSTATUS_WAIT while the command runs)
    s32 m_Result;
    // The level SetDifficulty was given; m_Difficulty is it with the unit's badges.
    s32 m_DifficultyLv;  // 0x54
    s32 m_Difficulty;
    // ac::ACCOMMONFLAG_*
    u32 m_DispFlags;
    s32 m_Flag;
    s32 m_Params[10];
    s32 m_OutputParams[8];
    s32 m_GaugeParams[4];
    // Successes still to grant without input (the held stick takes one for each press it
    // skips).
    s32 m_AutoSuccessCount;  // 0xbc
    u8 pad_c0[0xc4 - 0xc0];
    // The guard's input record, cleared by GuardOn and GuardOff.
    ACGuardInput m_GuardInput;
    u8 pad_6ac[0x88c - 0x6ac];
    s32 m_GuardInputCount;
    u64 m_GuardInputTime;
    u8 pad_898[0x8a0 - 0x898];
    // Unknown: only cleared (BattleWork::init).
    u64 reserved_8a0[4];
    nn::util::Vector3f reserved_8c0;
    u64 reserved_8d0;
    u32 reserved_8d8;
    u8 pad_8dc[0x8e0 - 0x8dc];
    // The weapon the command is for (TimingASetup reads its "%s_%d" WeaponAC rows).
    data::WEAPON* m_Weapon;  // 0x8e0
    u8 pad_8e8[0x8f0 - 0x8e8];
    math::Vec4 m_TargetPositions[AC_TARGET_POSITION_MAX];
    // How many of m_TargetPositions are set, and whether the target is given by them.
    s32 m_TargetPositionCount;
    bool m_TargetPositionSet;
    // TimingA closes after 10 frames instead of 60 (TimingAMain).
    bool m_ShortEndWait;  // 0xaf5
    bool m_GuardLectureMode;
    bool m_CounterLectureMode;
    bool m_GuardButtonMode;
    bool m_CounterButtonMode;
    u8 pad_afa[0xb00 - 0xafa];
    u32 m_TimingFlags;
    // TimingA: the time left before the command closes (TimingAMain).
    f32 m_EndWait;  // 0xb04
    // The wide timing (TimingWideMain): the key to press and how (-1 let go, 1 held, else
    // pressed), the time the command has run, the step its display is at (1 to 6) and the time
    // the display stays after the end.
    u32 m_TimingWideKey;       // 0xb08
    s32 m_TimingWideKeyMode;   // 0xb0c
    f32 m_TimingWideTime;      // 0xb10
    s32 m_TimingWideDisp;      // 0xb14
    f32 m_TimingWideEndWait;   // 0xb18
    u8 pad_b1c[0xb20 - 0xb1c];
    // The held stick (KeepLeftMain): the frames left of the current wait.
    f32 m_KeepLeftTime;  // 0xb20
    // The held stick (ui::UIKeepLeft): the star lights while this has not passed m_Params[5].
    f32 m_KeepLeftStarTime;  // 0xb24
    // The held stick (ui::UIKeepLeft): how many of the lights are lit.
    s32 m_KeepLeftLights;  // 0xb28
    // The held stick: the frames the display stays after the end, the sound of each light, and
    // the step of the last frame and whether it changed since.
    f32 m_KeepLeftEndWait;  // 0xb2c
    snd::Handle m_KeepLeftSounds[12];  // 0xb30
    s32 m_KeepLeftPrevStep;  // 0xbf0
    bool m_KeepLeftStepChanged;  // 0xbf4
    u8 pad_bf5[0xbf8 - 0xbf5];
    // The mashed buttons (ui::UIRepeatDly): the button to press now, the two pressed in turn,
    // the button to hold before mashing, the gauge's goal, its speed, the gauge, its decay,
    // the press count, switch timer, fill base, time left, sound delay, whether full, toggle,
    // and end wait.
    u32 m_MashKey;         // 0xbf8
    u32 m_MashKeys[2];     // 0xbfc
    u32 m_MashWaitKey;     // 0xc04
    f32 m_MashGoal;        // 0xc08
    f32 m_MashGoalSpeed;   // 0xc0c
    f32 m_MashGauge;       // 0xc10
    f32 m_MashDecay;       // 0xc14
    s32 m_MashPressCount;  // 0xc18
    f32 m_MashSwitchTime;  // 0xc1c
    s32 m_MashFillBase;    // 0xc20
    f32 m_MashTimeLeft;    // 0xc24
    s32 m_MashSoundDelay;  // 0xc28
    s32 m_MashFull;        // 0xc2c
    s32 m_MashToggle;      // 0xc30
    f32 m_MashEndWait;     // 0xc34
    // The mashed buttons by levels (ui::UIRepeatDlyLv): the key to press now (A or B, L or R),
    // the alternating keys, wait key, decay, gauge, pressed flag, level, fill base, press count,
    // time left, grace time, max level, full state, step size, mode, end wait, and last key.
    u32 m_RepeatLvKey;         // 0xc38
    u32 m_RepeatLvKeys[2];     // 0xc3c
    u32 m_RepeatLvWaitKey;     // 0xc44
    f32 m_RepeatLvDecay;       // 0xc48
    f32 m_RepeatLvGauge;       // 0xc4c
    bool m_RepeatLvPressed;    // 0xc50
    u8 pad_c51[0xc54 - 0xc51];
    s32 m_RepeatLvLevel;       // 0xc54
    s32 m_RepeatLvFillBase;    // 0xc58
    s32 m_RepeatLvCount;       // 0xc5c
    f32 m_RepeatLvTimeLeft;    // 0xc60
    f32 m_RepeatLvGraceTime;   // 0xc64
    s32 m_RepeatLvMaxLevel;    // 0xc68
    s32 m_RepeatLvFull;        // 0xc6c
    s32 m_RepeatLvStepSize;    // 0xc70
    s32 m_RepeatLvMode;        // 0xc74
    u8 pad_c78[0xc80 - 0xc78];
    f32 m_RepeatLvEndWait;     // 0xc80
    u32 m_RepeatLvLastKey;     // 0xc84
    u8 pad_c88[0xc90 - 0xc88];
    // The bomb shot game (ui::UIShot): wait timer, current target, power/angle bounds, current
    // power/angle/time, origin, end wait, per-shot angles/times/powers, charge sound, angle step,
    // parity, and which shots were good.
    // A struct of their own: ShotMain addresses the per-shot arrays from 0xc90.
    struct {
        f32 m_ShotWaitTimer;          // 0xc90
        u8 pad_c94[0xc98 - 0xc94];
        s32 m_ShotIndex;              // 0xc98
        f32 m_ShotPowerMin;           // 0xc9c
        f32 m_ShotPowerMax;           // 0xca0
        f32 m_ShotAngleMin;           // 0xca4
        f32 m_ShotAngleMax;           // 0xca8
        f32 m_ShotPower;              // 0xcac
        f32 m_ShotPowerStart;         // 0xcb0
        f32 m_ShotAngle;              // 0xcb4
        f32 m_ShotAngleSpeed;         // 0xcb8
        f32 m_ShotTime;               // 0xcbc
        math::Vec4 m_ShotOrigin;      // 0xcc0
        f32 m_ShotCloseWait;          // 0xcd0
        f32 m_ShotAngles[3];          // 0xcd4
        f32 m_ShotTimes[3];           // 0xce0
        f32 m_ShotPowers[3];          // 0xcec
        snd::Handle m_ShotChargeSound;  // 0xcf8
        f32 m_ShotAngleStep;          // 0xd08
        u32 m_ShotParity;             // 0xd0c
        bool m_ShotGood[3];           // 0xd10
        u8 pad_d13[0xd20 - 0xd13];
    };
    // The aimed shot (ShotTargetMain): the frames left to aim (m_Params[2]) and the frames the
    // display stays after the end.
    f32 m_ShotTimeLeft;  // 0xd20
    f32 m_ShotEndWait;   // 0xd24
    u8 pad_d28[0xd30 - 0xd28];
    // The aimed shot (ui::UIShotTarget): where the target and the cursor are in the battle, and
    // whether the cursor is on the target.
    math::Vec4 m_ShotTargetPos;  // 0xd30
    math::Vec4 m_ShotCursorPos;  // 0xd40
    bool m_ShotOnTarget;  // 0xd50
    u8 pad_d51[0xd54 - 0xd51];
    f32 reserved_d54;
    // The cursor's sway on each axis (x, y): the length of a swing, its frames left and its
    // amplitude (25 either way, times m_Params[3] percent, times 0.6), drawn anew after each
    // swing; and the cursor's sound.
    f32 m_ShotSwayPeriodX;  // 0xd58
    f32 m_ShotSwayFrameX;   // 0xd5c
    f32 m_ShotSwayAmpX;     // 0xd60
    f32 m_ShotSwayPeriodY;  // 0xd64
    f32 m_ShotSwayFrameY;   // 0xd68
    f32 m_ShotSwayAmpY;     // 0xd6c
    snd::VoiceHandle m_ShotSe;  // 0xd70
    // The buttons pressed in order (ui::UIButtonDown): the time left, the one to press now,
    // each button (a BTLPAD_* key, 0 for none), whether each was pressed right (1) or wrongly,
    // and the end wait. A struct of their own: ButtonDownMain addresses a key as (0xd80 + i * 4) + 8.
    struct {
        f32 m_ButtonDownTimeLeft;  // 0xd80
        u32 m_ButtonDownIndex;     // 0xd84
        u32 m_ButtonDownKeys[13];  // 0xd88
        s32 m_ButtonDownResults[13];  // 0xdbc
        f32 m_ButtonDownEndWait;      // 0xdf0
    };
    u8 pad_df4[0xe00 - 0xdf4];
    // The pendulum (ui::UIPendulumCraneTiming): key, timer, target/origin positions,
    // scale/speed/angle/phase/elapsed/offset/swing, frame, sound, side, and end wait.
    // A struct of their own: PendulumCraneTimingMain stores m_PendulumElapsed as 0xe00 + 0x44.
    struct {
        u32 m_PendulumKey;            // 0xe00
        f32 m_PendulumTime;           // 0xe04
        u8 pad_e08[0xe10 - 0xe08];
        math::Vec3 m_PendulumTarget;  // 0xe10
        math::Vec3 m_PendulumOrigin;  // 0xe20
        f32 m_PendulumScale;          // 0xe30
        u8 pad_e34[0xe38 - 0xe34];
        f32 m_PendulumSpeed;          // 0xe38
        f32 m_PendulumAngle;          // 0xe3c
        f32 m_PendulumPhase;          // 0xe40
        s32 m_PendulumElapsed;        // 0xe44
        s32 m_PendulumPhaseOffset;    // 0xe48
        s32 m_PendulumSwing;          // 0xe4c
        f32 m_PendulumFrame;          // 0xe50
        u8 pad_e54[0xe58 - 0xe54];
        snd::Handle m_PendulumSound;  // 0xe58
        s32 m_PendulumSide;           // 0xe68
        f32 m_PendulumEndWait;        // 0xe6c
    };
    // The air gauge (AirGaugeMain): the time it has run, how full it is (0 to 100), the presses of A, and the frames
    // the display stays after the end.
    f32 m_AirTime;       // 0xe70
    f32 m_AirGauge;      // 0xe74
    s32 m_AirPressCount; // 0xe78
    f32 m_AirHoldTime;   // 0xe7c: how long A has been held
    bool m_AirHoldOk;    // 0xe80: A has not been held for too long
    u8 pad_e81[0xe84 - 0xe81];
    f32 m_AirEndWait;    // 0xe84
    // The held gauge (ui::UIPowerGauge): the time it has run, how full it is (0 to 100 and
    // past it), the fill time, the max frames, the confused auto result, the step of the hold
    // (2 once the button is down), whether the gauge is held rather than released at the mark,
    // the buttons that hold it, and the end wait.
    struct {
        f32 m_PowerTime;       // 0xe88
        f32 m_PowerGauge;      // 0xe8c
        f32 m_PowerFillTime;   // 0xe90
        s32 m_PowerMaxFrames;  // 0xe94
    };
    s32 m_PowerAutoResult;  // 0xe98
    s32 m_PowerStep;        // 0xe9c
    s32 m_PowerHoldMode;    // 0xea0
    u32 m_PowerKeys;        // 0xea4
    f32 m_PowerEndWait;     // 0xea8
    // The two-level power gauge (ui::UIPowerGaugeLv2): the time it has run, its duration, the
    // gauge in percent, the key to hold, the fill and decay rates, whether it has filled to 100,
    // whether the key is held, whether the command reads it, the three pause windows and the end
    // wait.
    f32 m_PowerLv2Time;       // 0xeac
    s32 m_PowerLv2MaxFrames;  // 0xeb0
    f32 m_PowerLv2Gauge;      // 0xeb4
    u32 m_PowerLv2Key;        // 0xeb8
    f32 m_PowerLv2FillRate;   // 0xebc
    f32 m_PowerLv2DecayRate;  // 0xec0
    bool m_PowerLv2HasMax;    // 0xec4
    bool m_PowerLv2Held;      // 0xec5
    bool m_PowerLv2Active;    // 0xec6
    u8 pad_ec7[0xec8 - 0xec7];
    s32 m_PowerLv2PauseStart[3];  // 0xec8
    f32 m_PowerLv2EndWait;        // 0xed4
    // The signal timing (ui::UISignalTiming): hit/miss counts, current step, the signal the
    // command is at, the time it has run, window bounds, whether judged, next frame, difficulty,
    // whether in window, current key, each signal's key, each one's result (1 hit, -1 missed),
    // and end wait.
    s32 m_SignalHits;           // 0xed8
    s32 m_SignalMisses;         // 0xedc
    s32 m_SignalStep;           // 0xee0
    s32 m_SignalIndex;          // 0xee4
    f32 m_SignalTime;           // 0xee8
    s32 m_SignalEarlyStart;     // 0xeec
    s32 m_SignalLateEnd;        // 0xef0
    s32 m_SignalWindowStart;    // 0xef4
    s32 m_SignalWindowEnd;      // 0xef8
    s32 m_SignalJudged;         // 0xefc
    s32 m_SignalNextFrame;      // 0xf00
    s32 m_SignalDifficulty;     // 0xf04
    bool m_SignalInWindow;      // 0xf08
    u8 pad_f09[0xf0c - 0xf09];
    u32 m_SignalCurrentKey;     // 0xf0c
    u32 m_SignalKeys[5];        // 0xf10
    s32 m_SignalResults[5];     // 0xf24
    f32 m_SignalEndWait;        // 0xf38
    u8 pad_f3c[0xf40 - 0xf3c];
    // The stick gauge (ui::UIGaugeTiming): the time it has run, how full it is, fill time,
    // max frames, whether the stick is held, whether it has been let go early, auto result,
    // step, hold mode, key, pause timer, loop count, sound, end wait, and the gauge's last 10
    // values (newest last).
    f32 m_StickTime;            // 0xf40
    f32 m_StickGauge;           // 0xf44
    f32 m_StickFillTime;        // 0xf48
    s32 m_StickMaxFrames;       // 0xf4c
    bool m_StickHeld;           // 0xf50
    bool m_StickReleasedEarly;  // 0xf51
    u8 pad_f52[0xf54 - 0xf52];
    s32 m_StickAutoResult;      // 0xf54
    s32 m_StickStep;            // 0xf58
    s32 m_StickReleased;        // 0xf5c
    u32 m_StickKey;             // 0xf60
    f32 m_StickPauseTime;       // 0xf64
    s32 m_StickLoopCount;       // 0xf68
    u8 pad_f6c[0xf70 - 0xf6c];
    snd::Handle m_StickSound;   // 0xf70
    f32 m_StickEndWait;         // 0xf80
    f32 m_StickGaugeLog[AC_STICK_GAUGE_LOG_MAX];    // 0xf84
    u8 pad_fac[0xfb0 - 0xfac];
    // The timed gauge (GaugeTiming2Main): the frames the command has run, how far the gauge has
    // run (0 to 100), the frames it has run for and the frames it takes (m_Params[1]), whether a
    // button's window is open now, and the button to press.
    struct {
        f32 m_TimingFrame;     // 0xfb0
        f32 m_TimingGauge;     // 0xfb4
        f32 m_TimingTime;      // 0xfb8
        s32 m_TimingDuration;  // 0xfbc
    };
    bool m_TimingInWindow;  // 0xfc0
    u8 pad_fc1[0xfc4 - 0xfc1];
    u32 m_TimingKey;  // 0xfc4
    // The place on the gauge where each button is to be pressed, and whether each press was
    // made in time (1), wrongly (-1) or missed, and whether it was pressed early.
    f32 m_TimingKeyPos[8];     // 0xfc8
    s32 m_TimingKeyResult[8];  // 0xfe8
    s32 m_TimingKeyMissed[8];  // 0x1008
    snd::Handle m_TimingSounds[8];  // 0x1028
    // The timed gauge: 60 frames for each button (not read here), whether a confused unit's
    // command succeeds, and the frames the display stays after the end.
    s32 m_TimingTotalTime;  // 0x10a8
    s32 m_TimingAutoSuccess;  // 0x10ac
    f32 m_TimingEndWait;      // 0x10b0
    u8 pad_10b4[0x10c0 - 0x10b4];
    // Tattle's aim (MonosiriTargetMain; the GameCube release's MonosiriTargetWork): the frame of
    // the cursor's sweep and its length (m_Params[2]), and the target part's hit position.
    f32 m_MonosiriFrame;      // 0x10c0
    s32 m_MonosiriMaxFrames;  // 0x10c4
    u8 pad_10c8[0x10d0 - 0x10c8];
    math::Vec4 m_MonosiriHitPos;  // 0x10d0
    // Tattle's aim (ui::UIMonosiriTarget): where the cursor and the target are in the battle,
    // and whether the target shows its effect (the cursor is in range).
    math::Vec4 m_MonosiriCursorPos;  // 0x10e0
    math::Vec4 m_MonosiriTargetPos;  // 0x10f0
    f32 m_MonosiriAngle;          // 0x1100
    bool m_MonosiriTargetEffect;  // 0x1104
    u8 pad_1105[0x1108 - 0x1105];
    // The frames the cursor has been in range, the cursor's sound and the frames left before
    // the command closes.
    f32 m_MonosiriInRangeFrame;      // 0x1108
    u8 pad_110c[0x1110 - 0x110c];
    snd::VoiceHandle m_MonosiriSe;   // 0x1110
    f32 m_MonosiriEndWait;           // 0x1120
    u8 pad_1124[0x1130 - 0x1124];
    u32 m_GuardFlags;
    u8 pad_1134[0x1140 - 0x1134];
    // The Genki game's fields form one unnamed sub-object (0x1140-0x2050): MainGenki reaches the
    // objects and the stars from its base (ac + 0x1140). The steps and kinds are in wld/btl/sac/steps.h.
    struct {
        s32 m_GenkiFlags;  // 0x1140
    // The special moves' games (the btl::sac natives). Each game has a step its natives set and
    // wait for (SAC_GENKI_STEP_*).
        s32 m_GenkiStep;  // 0x1144
    // GENKI_TYPE_* (main_genki's mode: 0 Sweet Treat, 1 Sweet Feast).
        s32 m_GenkiMode;  // 0x1148
    // get_score_genki's results.
        s32 m_GenkiHp;    // 0x114c
        s32 m_GenkiPhp;   // 0x1150
        s32 m_GenkiFp;    // 0x1154
    // The totals shown (a step of 1 a frame toward the scores), and 60 while each changes.
        f32 m_GenkiHpDisp;    // 0x1158
        f32 m_GenkiPhpDisp;   // 0x115c
        f32 m_GenkiFpDisp;    // 0x1160
        f32 m_GenkiHpBlink;   // 0x1164
        f32 m_GenkiPhpBlink;  // 0x1168
        f32 m_GenkiFpBlink;   // 0x116c
    // The time left for new drops (SAC_GENKIGENKI_TIME_LIMIT at the start).
        f32 m_GenkiTimeLeft;  // 0x1170
        s32 m_GenkiMarioState;   // 0x1174: SAC_GENKI_MARIO_*
        f32 m_GenkiMarioTimer;   // 0x1178
        f32 m_GenkiObjectTimer;  // 0x117c
    // The partner's unit (-1 for none).
        s32 m_GenkiPartyId;  // 0x1180
        f32 m_GenkiRepeatTimer;  // 0x1184
    // The shot slots in use (3; 7 for Sweet Feast) and the shuffled deck of drops.
        s32 m_GenkiWeaponNum;  // 0x1188
        u8 pad_118c[0x1190 - 0x118c];
        s32* m_GenkiTable;  // 0x1190
    // The next card of m_GenkiTable.
        s32 m_GenkiTableIndex;  // 0x1198
        s32 m_GenkiHitCount;    // 0x119c
    // The throwing arrow's step (SAC_GENKI_ARROW_*); UIGenki::update follows the stick while it swings.
        s32 m_GenkiPhase;             // 0x11a0
        f32 m_GenkiCursorRot;         // 0x11a4
        f32 m_GenkiArrowAngle;        // 0x11a8
        f32 m_GenkiArrowSpeed;        // 0x11ac
        math::Vec3 m_GenkiCursorPos;  // 0x11b0
        SacGenkiMark m_GenkiMarks[SAC_GENKI_WEAPON_MAX];      // 0x11c0
        SacGenkiWeapon m_GenkiWeapons[SAC_GENKI_WEAPON_MAX];  // 0x1310
        SacGenkiObject m_GenkiObjects[SAC_GENKI_OBJECT_MAX];  // 0x19a0
        SacGenkiStar m_GenkiStars[SAC_GENKI_STAR_MAX];        // 0x1b80
    };
    // The deka game's fields form one unnamed sub-object too (0x2050-0x2850): DekaMain reaches the
    // enemies' arrays from its base (ac + 0x2050).
    struct {
        // The deka game's wave buffer: the pool slot that holds it (DekaMain returns 2 at once
        // while it holds none).
        SacDekaWave** m_DekaWave;  // 0x2050
        s32 m_DekaStep;    // 0x2058: SAC_DEKA_STEP_*
    // The frames DekaMain waits before the next step.
        f32 m_DekaWait;  // 0x205c
    // The gauge's length (SAC_DEKA_TOTAL_TIME), how far it has run, the round (more buttons
    // each round) and its timings (the GameCube release's DekaWork; the last round's are kept
    // in m_DekaPrevTimings).
        f32 m_DekaGaugeLen;  // 0x2060
        f32 m_DekaGauge;     // 0x2064
        s32 m_DekaRound;   // 0x2068
        s32 m_DekaResult;  // 0x206c (get_result)
    // main_deka's argument, and the gauge's drop as it slides in (-40 to 0).
        s32 m_DekaArg;      // 0x2070
        f32 m_DekaGaugeDY;  // 0x2074
        u8 pad_2078[0x2080 - 0x2078];
        // The gauge's display: its step (SAC_DEKA_DISP_*),
        // the frame of the step, its width, where it is and whether it is shown (0 or 0xff), and the
        // sound of the running gauge (its pitch rises with the gauge and the round).
        s32 m_DekaDispStep;   // 0x2080
        f32 m_DekaDispFrame;  // 0x2084
        f32 m_DekaDispWidth;  // 0x2088
        u8 pad_208c[0x2090 - 0x208c];
        math::Vec4 m_DekaDispPos;  // 0x2090
        u8 m_DekaDispAlpha;        // 0x20a0
        u8 pad_20a1[0x20a8 - 0x20a1];
        snd::VoiceHandle m_DekaGaugeSe;  // 0x20a8
        u8 pad_20b8[0x20c0 - 0x20b8];
        SacDekaTiming m_DekaTimings[SAC_DEKA_TIMING_MAX];      // 0x20c0
        SacDekaTiming m_DekaPrevTimings[SAC_DEKA_TIMING_MAX];  // 0x2340
    // The star stone's part is a sub-object of its own (0x25c0; DekaMain stores a field at +0x8c).
        struct {
            s32 m_DekaStarStoneStep;   // 0x25c0: SAC_STAR_STONE_*, SAC_DEKA_STAR_STONE_*
            f32 m_DekaStarStoneFrame;  // 0x25c4
            s32 m_DekaQuakeCount;      // 0x25c8
            s32 m_DekaStarGrowCount;   // 0x25cc
    // The star stone of the deka game: where it is, its motion, scale and rotation (get_ride_pos
    // reads pos and scale), and its model, which yuka_end and end_deka delete.
            math::Vec3 m_DekaStarStonePos;    // 0x25d0
            math::Vec3 m_DekaStarStoneStart;  // 0x25e0
            math::Vec3 m_DekaStarStoneEnd;    // 0x25f0
            math::Vec3 m_DekaStarStoneVel;    // 0x2600
            math::Vec3 m_DekaStarStoneScale;  // 0x2610
            math::Vec3 m_DekaStarStoneRot;    // 0x2620
            f32 m_DekaStarScaleStart;         // 0x2630
            f32 m_DekaStarScaleEnd;           // 0x2634
            item::ItemHandle m_DekaStar;     // 0x2638
            snd::VoiceHandle m_DekaStarSe;      // 0x2658
            snd::VoiceHandle m_DekaStarGrowSe;  // 0x2668
            u8 pad_2678[0x2680 - 0x2678];
        };
        s32 m_DekaHitUnits[SAC_DEKA_ENEMY_MAX];         // 0x2680
        u8 pad_26bc[0x26c0 - 0x26bc];
        math::Vec4 m_DekaEnemyVel[SAC_DEKA_ENEMY_MAX];  // 0x26c0
        bool m_DekaEnemyBounce[SAC_DEKA_ENEMY_MAX];     // 0x27b0
        bool m_DekaEnemyHit[SAC_DEKA_ENEMY_MAX];        // 0x27bf
        u8 pad_27ce[0x27d0 - 0x27ce];
        f32 m_DekaEnemyIdleTime[SAC_DEKA_ENEMY_MAX];    // 0x27d0
        f32 m_DekaEnemyRotVel[SAC_DEKA_ENEMY_MAX];      // 0x280c
        u8 pad_2848[0x2850 - 0x2848];
    };
    // The bakugame's fields form one unnamed sub-object (0x2850-0x2e90): BakuGameMain reaches
    // the flags and the throw target from its base (ac + 0x2850).
    struct {
        // The bakugame (Clock Out; the GameCube release's BakuWork). SAC_BAKU_FLAG_*, the step of
        // BakuGameMain (SAC_BAKU_STATE_*) and the frames since the buttons were last shuffled.
        u32 m_BakuFlags;         // 0x2850
        s32 m_BakuState;         // 0x2854
        f32 m_BakuShuffleFrame;  // 0x2858
        u8 pad_285c[0x2860 - 0x285c];
        // The A, B and X buttons.
        SacBakuButton m_BakuButtons[SAC_BAKU_BUTTON_MAX];  // 0x2860
        s32 reserved_2920;                                 // 0x2920
    // The step of the bomb's move (SAC_BAKU_PHASE_*), the frame of the step and the length of a timed step.
        s32 m_BakuPhase;       // 0x2924
        f32 m_BakuFrame;       // 0x2928
        f32 m_BakuPrevFrame;   // 0x292c
        s32 m_BakuFrameTotal;  // 0x2930
        u8 pad_2934[0x2940 - 0x2934];
        // The bomb: where it is, the start and end of its drop, lift or throw, its speed (y falls
        // as it flies), its tilt (z), and where it lands on the enemies' side.
        math::Vec4 m_BakuBombPos;    // 0x2940
        math::Vec4 m_BakuBombFrom;   // 0x2950
        math::Vec4 m_BakuBombTo;     // 0x2960
        math::Vec4 m_BakuBombVel;    // 0x2970
        math::Vec4 m_BakuBombRot;    // 0x2980
        math::Vec4 m_BakuEnemyPos;   // 0x2990
    // The bomb's scale and the camera's shake (2 to 6 as the fuse burns), written together.
        f32 m_BakuBombScale;   // 0x29a0
        f32 m_BakuBombScale2;  // 0x29a4
    // The side that holds the bomb and the side of the button whose gauge ran out
    // (SAC_BAKU_SIDE_*; BakuGameMain returns the holder).
        s32 m_BakuHolder;       // 0x29a8
        s32 m_BakuThrowTarget;  // 0x29ac
    // The mashed gauge (0 to 110; its value at the end sets the Stop), its rise per frame
    // (SAC_BAKUGAME_POWER_UP_VALUE on a press, less SAC_BAKUGAME_POWER_UP_DOWN_VALUE a frame)
    // and its drain (SAC_BAKUGAME_POWER_DOWN_VALUE, negated).
        f32 m_BakuGauge;       // 0x29b0
        f32 m_BakuGaugeSpeed;  // 0x29b4
        f32 m_BakuGaugeDrain;  // 0x29b8
        u8 pad_29bc[0x29c0 - 0x29bc];
        // Where the gauge is drawn (it slides in from -1000 to 50) and how full it is drawn (the
        // gauge over 100, at most 1).
        SacGaugePos m_BakuGaugePos;  // 0x29c0
        f32 m_BakuGaugeRate;  // 0x29d0
        f32 reserved_29d4;    // 0x29d4
    // The frames until the bomb goes off and their number at the start
    // (SAC_BAKUGAME_BASE_BOMB_TIME, -60 to +59), and the frames before a press counts again.
        f32 m_BakuFuse;       // 0x29d8
        f32 m_BakuFuseStart;  // 0x29dc
        f32 m_BakuPressWait;  // 0x29e0
        u8 pad_29e4[0x29e8 - 0x29e4];
        // A copy of MARIO_WEAPON_BAKUGAME; the gauge sets its Stop.
        data::WEAPON m_BakuWeapon;  // 0x29e8
    // The gauge's loop (its pitch follows the gauge), the fuse's loop and the bomb's fall and
    // throws (which follow it).
        snd::VoiceHandle m_BakuGaugeSe;  // 0x2c70
        snd::VoiceHandle m_BakuFuseSe;   // 0x2c80
        snd::VoiceHandle m_BakuBombSe;   // 0x2c90
    // The Shy Guy stand-in: its step (SAC_BAKU_HEIHO_*), the frame
    // of the walk, the walk's length, its facing (1 walking off), where it is, the start and end
    // of the walk, its speed (y: the hop), its animation (an index of the audience's) and the one
    // shown, its model's resource and model, and the scene the model is in.
        s32 m_BakuHeihoState;       // 0x2ca0
        f32 m_BakuHeihoFrame;       // 0x2ca4
        s32 m_BakuHeihoFrames;      // 0x2ca8
        s32 m_BakuHeihoMirror;      // 0x2cac
        math::Vec4 m_BakuHeihoPos;   // 0x2cb0
        math::Vec4 m_BakuHeihoFrom;  // 0x2cc0
        math::Vec4 m_BakuHeihoTo;    // 0x2cd0
        SacHeihoVel m_BakuHeihoVel;  // 0x2ce0
        s32 m_BakuHeihoAnime;       // 0x2cf0
        s32 m_BakuHeihoAnimeShown;  // 0x2cf4
        res::ResHandle m_BakuHeihoRes;           // 0x2cf8
        gfx::Handle<base::Model> m_BakuHeiho;    // 0x2d18
        gfx::SceneObj* m_BakuHeihoScene = nullptr;  // 0x2d38
        u32 m_BakuHeihoSceneIndex = 5;              // 0x2d40
        u8 pad_2d44[0x2d50 - 0x2d44];
        // The star stone (laid out as the zubastar's, the deka's and the muki's).
        SacStarStone m_BakuStarStone;  // 0x2d50
    // Mario's walk to the bomb and back (its start and end) and his hops while his side holds
    // the bomb (y: the speed); the partner's hops; the hop of the audience seats that throw.
        math::Vec4 m_BakuMarioFrom;  // 0x2df0
        math::Vec4 m_BakuMarioTo;    // 0x2e00
        math::Vec4 m_BakuMarioVel;   // 0x2e10
        math::Vec4 m_BakuPartyFrom;  // 0x2e20
        math::Vec4 m_BakuPartyTo;    // 0x2e30
        math::Vec4 m_BakuPartyVel;   // 0x2e40
        math::Vec4 m_BakuAudiencePos;  // 0x2e50
        math::Vec4 m_BakuAudienceVel;  // 0x2e60
    // The black Shy Guy's event in the audience (btl_audience_kinopio_audience_in, _out).
        as::ContextHandle m_BakuHeihoEvent;  // 0x2e70
        u8 pad_2e88[0x2e90 - 0x2e88];
    };
    /**
     * A square of the muki game's 3x3 grid: its state (SAC_MUKI_SQUARE_*) and the arrow or mushroom on it.
     */
    struct MukiHit {
        s32 m_State;         // 0x00
        f32 m_Timer;         // 0x04
        u8 pad_8[0x10 - 0x08];
        math::Vec3 m_Pos;    // 0x10
        math::Vec3 m_Scale;  // 0x20
        SacMukiPanel* m_Panel;  // 0x30
        u8 pad_38[0x40 - 0x38];
    };
    // The muki game's fields form one unnamed sub-object (0x2e90-0x3890): MainMuki reaches the
    // hits, panels and cursor from its base (ac + 0x2e90).
    struct {
        // SAC_MUKI_FLAG_*
        u32 m_MukiFlags;  // 0x2e90
        s32 m_MukiStep;   // 0x2e94: SAC_MUKI_STEP_*
        f32 m_MukiTimer;     // 0x2e98
        f32 m_MukiTimeLeft;  // 0x2e9c
    // main_muki's argument.
        s32 m_MukiArg;  // 0x2ea0
    // wait_game_end_muki's results and their displayed/blinking values.
        f32 m_MukiPow;       // 0x2ea4
        f32 m_MukiPowDisp;   // 0x2ea8
        f32 m_MukiDef;       // 0x2eac
        f32 m_MukiDefDisp;   // 0x2eb0
        f32 m_MukiPowBlink;  // 0x2eb4
        f32 m_MukiDefBlink;  // 0x2eb8
        f32 m_MukiBaseX;     // 0x2ebc
        f32 m_MukiBaseY;     // 0x2ec0
        f32 m_MukiPoisonTimer;  // 0x2ec4
        u8 pad_2ec8[0x2ed0 - 0x2ec8];
        // The cursor of the muki game: its step (SAC_MUKI_CURSOR_*), timer,
        // the hit point it is on, positions, scale, color, and buffered press flag.
        s32 m_MukiCursorStep;   // 0x2ed0
        f32 m_MukiCursorTimer;  // 0x2ed4
        s32 m_MukiCursorHit;    // 0x2ed8
        u8 pad_2edc[0x2ee0 - 0x2edc];
        SacMukiCursor m_MukiCursor;    // 0x2ee0
        u32 m_MukiCursorColor;         // 0x2f20
        bool m_MukiCursorPressed;      // 0x2f24
        u8 pad_2f25[0x2f30 - 0x2f25];
        // Each target point on the 3x3 board (0x40 bytes apart) and the panel it currently holds.
        MukiHit m_MukiHits[SAC_MUKI_HIT_MAX];  // 0x2f30
        SacMukiPanel m_MukiPanels[SAC_MUKI_PANEL_MAX];  // 0x3170
        s32 m_MukiStarStoneStep;   // 0x3560: SAC_STAR_STONE_*
        f32 m_MukiStarStoneFrame;  // 0x3564
        u8 pad_3568[0x3570 - 0x3568];
        math::Vec3 m_MukiStarStonePos;    // 0x3570
        math::Vec3 m_MukiStarStoneStart;  // 0x3580
        math::Vec3 m_MukiStarStoneEnd;    // 0x3590
        math::Vec3 m_MukiStarStoneVel;    // 0x35a0
        math::Vec3 m_MukiStarStoneScale;  // 0x35b0
        math::Vec3 m_MukiStarStoneRot;    // 0x35c0
    // The star stone's model (end_muki deletes it).
        item::ItemHandle m_MukiStar;   // 0x35d0
        u8 reserved_35f0[0x288];
        s32 m_MukiNoPoisonCount;   // 0x3878
        s32 m_MukiPowerLeft;       // 0x387c
        s32 m_MukiDefenseLeft;     // 0x3880
        s32 m_MukiPoisonLeft;      // 0x3884
        u8 pad_3888[0x3890 - 0x3888];
    };
    // The scissor game's fields form one unnamed sub-object (0x3890-0x3a90): StarControlScissor
    // reaches the trail and the star stone from its base (ac + 0x3890).
    struct {
        // The scissor game (Art Attack; the GameCube release's ScissorWork): SAC_SCISSOR_FLAG_*, a
        // frame count (+2 a frame while the timer runs; the cursor's trail moves every fourth), the
        // loops drawn and the triangles of the loop just closed.
        u32 m_ScissorFlags;  // 0x3890
        u8 pad_3894[0x389c - 0x3894];
        s32 m_ScissorFrame;      // 0x389c
        s32 m_ScissorLoopCount;  // 0x38a0
    // The cursor's blink, on a 60-frame cycle.
        f32 m_ScissorBlinkFrame;  // 0x38a4
        s32 m_ScissorTriCount;   // 0x38a8
    // The units the scissor game hit and the damage each takes (weaponGetPower_Scissor).
        s32 m_ScissorUnitIds[SAC_SCISSOR_UNIT_MAX];   // 0x38ac
        s32 m_ScissorDamages[SAC_SCISSOR_UNIT_MAX];   // 0x38ec
    // The audience's cheer: 20 more for each loop that hurt (at most 100).
        s32 m_ScissorAudienceVolume;  // 0x392c
    // How many of m_ScissorPoints the stroke has.
        s32 m_ScissorPointCount;  // 0x3930
        s32 reserved_3934;
        // The stick last frame.
        f32 m_ScissorPrevStickX;  // 0x3938
        f32 m_ScissorPrevStickY;  // 0x393c
    // The scissor game's stick input, its cursor and the cursor's trail (drawn by ui::UIScissor).
        f32 m_ScissorStickX;      // 0x3940
        f32 m_ScissorStickY;      // 0x3944
        f32 m_ScissorCursorX;     // 0x3948
        f32 m_ScissorCursorY;     // 0x394c
    // The last point added to the stroke.
        f32 m_ScissorLastX;       // 0x3950
        f32 m_ScissorLastY;       // 0x3954
        u8 pad_3958[0x3968 - 0x3958];
        // The cursor's speed.
        f32 m_ScissorVelX;        // 0x3968
        f32 m_ScissorVelY;        // 0x396c
        f32 m_ScissorTrailX[4];   // 0x3970
        f32 m_ScissorTrailY[4];   // 0x3980
    // The drawing's sound while the cursor moves.
        snd::VoiceHandle m_ScissorDrawSe;  // 0x3990
    // The timer's display: its step (SAC_SCISSOR_TIMER_*), the frame of the step, the frames
    // left (59 more than SAC_SCISSOR_PLAY_TIME) and where the timer is shown.
        s32 m_ScissorTimerStep;   // 0x39a0
        f32 m_ScissorTimerFrame;  // 0x39a4
        f32 m_ScissorTimer;  // 0x39a8
        u8 pad_39ac[0x39b0 - 0x39ac];
        math::Vec4 m_ScissorTimerPos;  // 0x39b0
    // The stroke (0x200 points) and the triangles of the closed loop (0x200).
        math::Vec2* m_ScissorPoints;  // 0x39c0
        SacScissorTri* m_ScissorTris;  // 0x39c8
    // The star stone that becomes the drawing's cursor (SAC_SCISSOR_STAR_STONE_*).
        SacStarStone m_ScissorStarStone;  // 0x39d0
    // The stroke's line and the loop's filled triangles.
        gfx::models::PrimObj* m_ScissorLine;  // 0x3a70
        gfx::models::PrimObj* m_ScissorQuad;  // 0x3a78
    // How many strokes were started, and which of the drawing sounds plays next.
        s32 m_ScissorStrokeCount;  // 0x3a80
        s32 m_ScissorSeIndex;      // 0x3a84
        u8 pad_3a88[0x3a90 - 0x3a88];
    };
    // The suki (sac_suki.c).
    SacSukiWork m_Suki;  // 0x3a90
    // The zubastar (Supernova; the GameCube release's ZubaStarWork): ZubaStarMain's step
    // (SAC_ZUBASTAR_STEP_*) and its
    // frame count, the action commands counted, the pieces the screen is cut into, and
    // the cutting cursor's step (SAC_ZUBASTAR_CURSOR_*) and its frame.
    s32 reserved_40a0;       // 0x40a0
    s32 m_ZubaStarMainStep;  // 0x40a4
    f32 m_ZubaStarFrame;     // 0x40a8
    // The frames left to fill the gauge.
    f32 m_ZubaStarTimeLeft;  // 0x40ac
    s32 m_ZubaStarACCount;  // 0x40b0 (zubastar_ac_count)
    s32 m_ZubaStarPieceCount;  // 0x40b4
    u8 pad_40b8[0x40c0 - 0x40b8];
    s32 m_ZubaStarCursorStep;  // 0x40c0
    f32 m_ZubaStarCursorFrame;  // 0x40c4
    u8 pad_40c8[0x40d0 - 0x40c8];
    // The cutting cursor (off screen at the start) and where it was in the last frames.
    SacZubaStarCut m_ZubaStarCut;  // 0x40d0
    f32 m_ZubaStarDrawFrame;        // 0x4140
    s32 m_ZubaStarDrawLine;         // 0x4144
    u8 pad_4148[0x4150 - 0x4148];
    // The gauge's step (SAC_ZUBASTAR_GAUGE_*) and the frames of its slide in or out.
    s32 m_ZubaStarGaugeStep;   // 0x4150
    f32 m_ZubaStarGaugeSlideFrame;  // 0x4154
    // The gauge of the cut, 0 to 100 (UIZubastar::draw), and how much it rises and falls a frame.
    f32 m_ZubaStarGauge;      // 0x4158
    f32 m_ZubaStarGaugeUp;    // 0x415c
    f32 m_ZubaStarGaugeDown;  // 0x4160
    f32 m_ZubaStarPlayTime;   // 0x4164 (set to 200, not read)
    u8 pad_4168[0x4170 - 0x4168];
    math::Vec3 m_ZubaStarGaugePos;  // 0x4170
    u8 m_ZubaStarGaugeAlpha;        // 0x4180 (set to 255, not read)
    u8 pad_4181[0x4184 - 0x4181];
    f32 m_ZubaStarGaugeFrame;  // 0x4184 (0 to 7 while the gauge moves)
    u8 pad_4188[0x4190 - 0x4188];
    SacZubaStarPiece* m_ZubaStarPieces[SAC_ZUBASTAR_PIECE_MAX];  // 0x4190
    SacZubaStarLine m_ZubaStarLines[SAC_ZUBASTAR_LINE_MAX];  // 0x47d0
    // The star stone (as the scissor game's m_ScissorStarStone).
    SacStarStone m_ZubaStarStarStone;  // 0x4990
    // The drawing's line and its filled pieces.
    gfx::models::PrimObj* m_ZubaStarLine;  // 0x4a30
    gfx::models::PrimObj* m_ZubaStarQuad;  // 0x4a38
    // The stylish move (acrobat) in progress (btl::acrobat::Start, GetResult): the frames since
    // its start, the window it must be pressed in, the unit, its result (ACROBAT_*), the frame
    // after which a press fails, and the result the audience reacts to.
    f32 m_AcrobatFrame;          // 0x4a40
    s32 m_AcrobatStart;          // 0x4a44
    s32 m_AcrobatEnd;            // 0x4a48
    s32 m_AcrobatFrameMax;       // 0x4a4c
    s32 m_AcrobatUnit;           // 0x4a50: a unit index (BattleTransID)
    s32 m_AcrobatResult;         // 0x4a54
    s32 m_AcrobatNgFrame;        // 0x4a58
    s32 m_AcrobatResultAcrobat;  // 0x4a5c (IsResultAcrobatSuccess, ResetResultAcrobat)
    // Set by Start; the acrobat's update clears it once the result is known.
    bool m_AcrobatActive;  // 0x4a60
    u8 pad_4a61[0x4a64 - 0x4a61];
    // Mario's and the partner's guard windows, in ACGuardWindow's layout (ExtentionGuard doubles the
    // frames left of a window that is open).
    // FAKE: plain members, not two ACGuardWindow: the members' alignments in the 16-aligned work then
    // differ between the units, so that a unit's load/store pair is not merged with the other unit's.
    f32 m_MarioGuardTime = 0.0f;        // 0x4a64
    f32 m_MarioCounterTime = 0.0f;      // 0x4a68
    f32 m_MarioGuardMashTime = 0.0f;    // 0x4a6c
    f32 m_MarioCounterMashTime = 0.0f;  // 0x4a70
    f32 m_MarioGuardFrames = 0.0f;      // 0x4a74
    f32 m_MarioCounterFrames = 0.0f;    // 0x4a78
    f32 m_PartyGuardTime = 0.0f;        // 0x4a7c
    f32 m_PartyCounterTime = 0.0f;      // 0x4a80
    f32 m_PartyGuardMashTime = 0.0f;    // 0x4a84
    f32 m_PartyCounterMashTime = 0.0f;  // 0x4a88
    f32 m_PartyGuardFrames = 0.0f;      // 0x4a8c
    f32 m_PartyCounterFrames = 0.0f;    // 0x4a90
    u8 pad_4a94[0x4a98 - 0x4a94];
    effect::EffectHandle reserved_4a98[2];
    u8 pad_4ad8[0x4ae0 - 0x4ad8];
};
static_assert(sizeof(ACWork::MukiHit) == 0x40, "ACWork::MukiHit layout");
static_assert(offsetof(ACWork::MukiHit, m_Panel) == 0x30, "ACWork::MukiHit layout");
// The objects the end_* natives of the special moves delete.
static_assert(offsetof(ACWork, m_DekaStar) == 0x2638, "ACWork layout");
static_assert(offsetof(ACWork, m_MukiStar) == 0x35d0, "ACWork layout");
static_assert(offsetof(ACWork, m_Suki) == 0x3a90, "ACWork layout");

/**
 * One entry of the action command table (ended by an m_Type of 0): the command's ACTYPE_* and its functions,
 * which Setup copies into ACWork.
 */
struct ACEntry {
    s32 m_Type;
    void (*m_Setup)();
    s32 (*m_Main)();
    s32 (*m_Result)();
    void (*m_Disp)();
    void (*m_Stop)();
};

extern ACEntry g_ACTable[];

/**
 * Judges `unit`'s guard against `weapon` (the btl::ac native ResultDefence) and returns the result it leaves
 * in ACWork::m_ResultACDefence.
 */
s32 BattleActionCommandCheckDefence(ACWork* ac, unit::BTLUNIT* unit, data::WEAPON* weapon);

/**
 * One frame of the stylish move in progress (the GameCube release's BattleAcrobatMain, called by
 * btl::acrobat::Start): 0 while it waits, 1 once m_AcrobatResult is set.
 */
s32 BattleAcrobatMain();

/**
 * Takes the action command result `result` of `weapon` (-1 a failure; the btl::audience native
 * DeclareACResult).
 */
void BattleActionCommandDeclareACResult(ACWork* ac, data::WEAPON* weapon, s32 result);

/**
 * One step of TimingA's window (the GameCube release's TimingAEntry): up to `count` bounces of
 * the attack, the window is `frames` long. The two values after it are the weapon's
 * WeaponAC parameters 1 and 2 (TimingASetup, level 0's table only).
 */
struct TimingAEntry {
    s32 count;
    s32 frames;
    s32 params[2];
};

/** TimingA's windows, 11 steps for each difficulty. */
extern __attribute__((visibility("hidden"))) TimingAEntry g_TimingATableData[7][11];
/** TimingA's window steps by difficulty (ACWork::m_Difficulty indexes it). */
extern __attribute__((visibility("hidden"))) TimingAEntry* const g_TimingATables[];

namespace ac {

/** The field clock's step this frame (PouchData::fieldTimeStep). Name invented. */
f32 GetFrameStep();

/**
 * The press-A-in-time action command (entry 0 of the action command table): the weapon's window lengths read
 * into g_TimingATables, its main, result and stop.
 */
void TimingASetup();
s32 TimingAMain();
s32 TimingAResult();
void TimingAStop();

}  // namespace ac

namespace acrobat {

/**
 * One frame of the stylish move ACWork::m_Acrobat* describe: 0 while it runs, 1 or 2 once it has ended
 * (btl::acrobat::Start ends its native with NATIVE_SUSPEND or NATIVE_DONE).
 */
s32 Main();

}  // namespace acrobat

}  // namespace btl
}  // namespace wld
