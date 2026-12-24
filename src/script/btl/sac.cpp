// The script namespace `btl::sac`: natives for special moves (star powers), and the namespace's registration
// records.

#include <cstring>
#include <random>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/cam/viewproj.h"
#include "gfx/manager.h"
#include "gfx/models/prim_obj.h"
#include "math/random.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/ui_deka.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/sac/constants.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/sac/steps.h"

using namespace wld::btl;

/** Mario's unit (the search runs until it is found). */
static inline unit::BTLUNIT* FindMario() {
    unit::BTLUNIT** units = g_BattleWork->m_Units;
    while (*units == nullptr || (*units)->m_KindId != UNITKIND_MARIO ||
           (*units)->m_Belong != unit::BTL_BELONG_PLAYER) {
        units++;
    }
    return *units;
}

/** Deletes the star item a game left in `handle`. */
static inline void DeleteHandleObject(util::HandleBase& handle) {
    if (util::HandlePtr* object = handle.get()) {
        // Unknown: the call is the item's `attach`, although the item goes away here.
        static_cast<item::Item*>(object)->attach();
        handle.reset();
    }
}

// The cheering and clapping of the audience: the frames to the next beat, the
// frames between beats (60 at first, down to 20 by 4 a beat), whether the claps and the cheers
// run, and the loudness (up to 100 by 5 a beat).
static s32 s_CheerTimer;
static s32 s_CheerInterval;
static bool s_HandbeatActive;
static u8 s_CheerLevel;
static bool s_CheerActive;

/**
 * A beat: the next one comes after the interval (or one frame more), the interval shortens and the audience
 * gets louder.
 */
static inline void UpdateCheer() {
    s_CheerTimer = s_CheerInterval;
    s_CheerTimer += math::Randi(0, 1);
    if (s_CheerInterval < 25) {
        s_CheerInterval = 24;
    }
    s_CheerInterval -= 4;
    u8 level = s_CheerLevel + 5;
    s_CheerLevel = level;
    if (level > 99) {
        s_CheerLevel = 100;
    }
}

/** Does nothing in this version. */
static void sac_wao() {
    as::Context::current()->done();
}

/** Opens the help text of a special move's action command. */
static void sac_ac_help_on() {
    if (g_ACHelpDisp.m_State != ACHELP_STATE_SHOWN) {
        g_ACHelpDisp.m_Closing = false;
        g_ACHelpDisp.m_State = ACHELP_STATE_SHOWN;
        g_ACHelpDisp.m_Speed = 10.0f;
    }
    as::Context::current()->done();
}

/** Hides the help text of a special move's action command. */
static void sac_ac_help_off() {
    if (g_ACHelpDisp.m_State != ACHELP_STATE_HIDDEN) {
        g_ACHelpDisp.m_State = ACHELP_STATE_HIDDEN;
        g_ACHelpDisp.m_Closing = true;
        g_ACHelpDisp.m_Speed = 10.0f;
    }
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void bakuGameBombEntry() {
    as::Context::current()->done();
}

/** The enemies slide off the stage for the special move, and back. */
static void sac_enemy_slide_go() {
    sac::RunEnemySlideEvent("slide_go", "enemy_slide_go_evt");
    as::Context::current()->done();
}

/** Brings the enemies back onto the stage after a special move. */
static void sac_enemy_slide_return() {
    sac::RunEnemySlideEvent("slide_return", "enemy_slide_return_evt");
    as::Context::current()->done();
}

/** The shell guarding Mario hides and shows again. */
static void sac_koura_hide() {
    sac::RunKouraEvent("koura_hide", "koura_hide_evt");
    as::Context::current()->done();
}

/** Shows the shell that guards Mario again. */
static void sac_koura_show() {
    sac::RunKouraEvent("koura_show", "koura_show_evt");
    as::Context::current()->done();
}

/** Hides the stand-in NPC (UNITKIND_NPC_BOMZOU) for a special move. */
static void sac_bomzou_hide() {
    sac::BomzouHide();
    as::Context::current()->done();
}

/** Shows the stand-in NPC (UNITKIND_NPC_BOMZOU) again. */
static void sac_bomzou_show() {
    sac::BomzouShow();
    as::Context::current()->done();
}

/** Hides a Whacka's bumps for a special move. */
static void sac_tankobu_hide() {
    sac::TankobuHide();
    as::Context::current()->done();
}

/** Shows a Whacka's bumps again. */
static void sac_tankobu_show() {
    sac::TankobuShow();
    as::Context::current()->done();
}

/** The audience cheers faster and louder until sac_cheer_end (the argument is not used). */
static void sac_cheer(s32 unused) {
    // One context call ends the native: wait while the cheer goes on, done once it stopped.
    bool going = true;
    if (as::Context::running()->isFirstCall()) {
        s_CheerInterval = 60;
        s_CheerActive = true;
        s_CheerTimer = 0;
        s_CheerLevel = 0;
    } else if (s_CheerActive) {
        if (s_CheerTimer < 0) {
            UpdateCheer();
        }
    } else {
        going = false;
    }
    if (going) {
        s_CheerTimer--;
    }
    as::Context* context = as::Context::current();
    if (going) {
        context->wait();
        return;
    }
    context->done();
}

/** Ends the cheering that sac_cheer keeps going. */
static void sac_cheer_end() {
    s_CheerActive = false;
    as::Context::current()->done();
}

/** The audience claps along, to sac_cheer's rhythm. */
static void sac_handbeat() {
    // One context call ends the native: wait while the cheer goes on, done once it stopped.
    bool going = true;
    if (as::Context::running()->isFirstCall()) {
        s_CheerInterval = 60;
        s_HandbeatActive = true;
        s_CheerTimer = 0;
        s_CheerLevel = 0;
    } else if (s_HandbeatActive) {
        if (s_CheerTimer < 0) {
            UpdateCheer();
        }
    } else {
        going = false;
    }
    if (going) {
        s_CheerTimer--;
    }
    as::Context* context = as::Context::current();
    if (going) {
        context->wait();
        return;
    }
    context->done();
}

/** Ends the clapping that sac_handbeat keeps going. */
static void sac_handbeat_end() {
    s_HandbeatActive = false;
    as::Context::current()->done();
}

/**
 * Runs the game of Sweet Treat and Sweet Feast until it is over. `party_id` is the partner's unit, `mode`
 * says which of the two it is.
 */
static void main_genki(s32 party_id, s32 mode) {
    s32 result = sac::MainGenki(as::Context::running()->isFirstCall(), party_id, mode);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Ends the game, then waits for the delayed graphics work to be done. */
static void end_genki() {
    s32& step = as::Context::current()->m_NativeWork.refInt();
    if (as::Context::running()->isFirstCall()) {
        step = 0;
    }
    switch (step) {
    case 0:
        sac::GenkiEnd();
        step++;
        break;
    case 1:
        if (gfx::g_Manager->m_DelayQueue.m_List.size() == 0) {
            as::Context::current()->done();
            return;
        }
        break;
    }
    as::Context::current()->wait();
}

/** Starts the game of Sweet Treat after its introduction. */
static void start_game_genki() {
    g_BattleWork->m_AC->m_GenkiStep = SAC_GENKI_STEP_START;
    as::Context::current()->done();
}

/** Waits until the game of Sweet Treat has ended. */
static void wait_game_end_genki() {
    s32 step = g_BattleWork->m_AC->m_GenkiStep;
    as::Context* context = as::Context::current();
    if (step != SAC_GENKI_STEP_END) {
        context->wait();
        return;
    }
    context->done();
}

/** What the player won in Sweet Treat: HP for Mario, FP, and HP for the partner (`php`). */
static void get_score_genki(s32& hp, s32& fp, s32& php) {
    ACWork* ac = g_BattleWork->m_AC;
    hp = ac->m_GenkiHp;
    php = ac->m_GenkiPhp;
    fp = ac->m_GenkiFp;
    as::Context::current()->done();
}

/** Shows the stars that Mario throws in Sweet Treat. */
static void star_appear_genki() {
    ACWork* ac = g_BattleWork->m_AC;
    for (s32 i = 0; i < SAC_GENKI_STAR_MAX; i++) {
        ac->m_GenkiStars[i].m_Active = 1;
        ac->m_GenkiStars[i].m_IsStarStone = 0;
    }
    as::Context::current()->done();
}

/** Shows the Crystal Star of Sweet Treat in place of the first star to throw. */
static void star_stone_appear_genki() {
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_GenkiStars[0].m_Active = 1;
    ac->m_GenkiStars[0].m_IsStarStone = 1;
    as::Context::current()->done();
}

/**
 * The commands the enemies disabled come back: Mario's jump, hammer and items, the partner's skills and
 * items.
 */
static void recover_cmd_disable_genki() {
    BattleWork* work = g_BattleWork;
    work->m_MarioItemDisableTurn = 0;
    work->m_MarioJumpDisableTurn = 0;
    work->m_MarioHammerDisableTurn = 0;
    for (s32 i = 0; i < 64; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && !(unit->m_UnitFlags & unit::UNITFLAG_NoPartyCharactor) &&
            unit->m_KindId == UNITKIND_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
            unit->m_SkillDisableTurn = 0;
            unit->m_ItemDisableTurn = 0;
            break;
        }
    }
    as::Context::current()->done();
}

/** Prepares the game of Clock Out. */
static void init_bakugame() {
    sac::BakuGameInit();
    as::Context::current()->done();
}

/** Moves the Crystal Star of Clock Out until it has finished. */
static void main_star() {
    s32 finished = sac::MainStar();
    as::Context* context = as::Context::current();
    if (finished == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Makes the Crystal Star of Clock Out appear. */
static void star_stone_appear() {
    g_BattleWork->m_AC->m_BakuStarStone.m_Step = SAC_STAR_STONE_RISE_START;
    as::Context::current()->done();
}

/**
 * Runs the game of Clock Out until the bomb goes off. `holder` gets the side that held it, `gauge` how full
 * the gauge was, `level` the level reached (-1 for none).
 */
static void bakuGameMain(s32& holder, s32& gauge, s32& level) {
    as::Context::current();
    u32 mario = FindMario()->m_Id;
    u32 party = 0xffffffff;
    for (s32 i = 0; i < 64; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && !(unit->m_UnitFlags & unit::UNITFLAG_NoPartyCharactor) &&
            unit->m_KindId == UNITKIND_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
            party = unit->m_Id;
            break;
        }
    }
    s32 result = sac::BakuGameMain(as::Context::running()->isFirstCall(), mario, party, holder, gauge, level);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Cleans up after the game of Clock Out. */
static void end_bakugame() {
    sac::BakuGameEnd();
    as::Context::current()->done();
}

/** Has the Shy Guy of Clock Out drop to the floor and walk off, and waits until it is gone. */
static void bakuGameHeihoReturn() {
    s32 result = sac::BakuGameHeihoReturn(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/**
 * The bomb's weapon: it stops the enemies for `turn` - 1 turns (always with a full gauge), or not at all for
 * -1.
 */
static as::string bakuGameDecideWeapon(s32 unused, s32 turn) {
    ACWork* ac = g_BattleWork->m_AC;
    data::WEAPON* weapon = data::g_WeaponTable.Find("MARIO_WEAPON_BAKUGAME");
    weapon->m_StopRate = 100;
    if (turn == -1) {
        weapon->m_StopRate = 0;
        weapon->m_StopTurn = 0;
    } else {
        weapon->m_StopRate = !(ac->m_BakuGauge >= 100.0f) ? 100 : 127;
        weapon->m_StopTurn = turn - 1;
    }
    as::Context::current()->done();
    return as::string("MARIO_WEAPON_BAKUGAME");
}

/** The result of the game of Earth Tremor. */
static s32 get_result() {
    s32 value = g_BattleWork->m_AC->m_DekaResult;
    as::Context::current()->done();
    return value;
}

/** Waits until the Crystal Star of Earth Tremor has been taken. */
static void wait_star_stone_take_on() {
    s32 step = g_BattleWork->m_AC->m_DekaStarStoneStep;
    as::Context* context = as::Context::current();
    if (step != SAC_DEKA_STAR_STONE_ARRIVED) {
        context->wait();
        return;
    }
    context->done();
}

/** Starts the game of Earth Tremor after its introduction. */
static void start_game_deka() {
    g_BattleWork->m_AC->m_DekaStep = SAC_DEKA_STEP_START;
    as::Context::current()->done();
}

/** Waits until the game of Earth Tremor has ended. */
static void wait_game_end() {
    s32 step = g_BattleWork->m_AC->m_DekaStep;
    as::Context* context = as::Context::current();
    if (step != SAC_DEKA_STEP_END) {
        context->wait();
        return;
    }
    context->done();
}

/** Starts the quake of the Crystal Star of Earth Tremor and waits until the star is gone. */
static void star_stone_attack_deka() {
    bool first = as::Context::running()->isFirstCall();
    ACWork* ac = g_BattleWork->m_AC;
    bool waiting;
    if (first) {
        ac->m_DekaStarStoneStep = SAC_DEKA_STAR_STONE_QUAKE_START;
        waiting = true;
    } else {
        waiting = ac->m_DekaStarStoneStep != SAC_DEKA_STAR_STONE_GONE;
    }
    as::Context* context = as::Context::current();
    if (waiting) {
        context->wait();
        return;
    }
    context->done();
}

/** Closes the display of Earth Tremor and frees its waves, then waits for the delayed graphics work. */
static void yuka_end() {
    s32& step = as::Context::current()->m_NativeWork.refInt();
    if (as::Context::running()->isFirstCall()) {
        step = 0;
    }
    if (step == 0) {
        ACWork* ac = g_BattleWork->m_AC;
        wld::btl::ui::UIDeka* deka = g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIDeka>();
        deka->hide();
        deka->m_State = wld::btl::ui::DEKA_STATE_END;
        if (deka->isDeleteRequested()) {
            deka->release();
        }
        SacDekaWave** waves = ac->m_DekaWave;
        // operator delete itself, not a delete expression: the pointer is not tested.
        operator delete(*waves);
        *waves = nullptr;
        *reinterpret_cast<s32*>(waves + 1) = 0;
        *ac->m_DekaWave = nullptr;
        step++;
    } else if (step == 1) {
        if (gfx::g_Manager->m_DelayQueue.m_List.size() == 0) {
            as::Context::current()->done();
            return;
        }
    }
    as::Context::current()->wait();
}

/** Runs the game of Earth Tremor for unit `id` until it is over. */
static void main_deka(s32 id) {
    u32 unit = BattleTransID(as::Context::current(), id);
    s32 result = sac::DekaMain(as::Context::running()->isFirstCall(), unit);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Removes the floor that Earth Tremor laid over the stage. */
static void end_deka() {
    DeleteHandleObject(g_BattleWork->m_AC->m_DekaStar);
    as::Context::current()->done();
}

/** Where Mario (0) or the partner (1) stands on the star stone: on either side of its top. */
static void get_ride_pos(s32 side, f32& x, f32& y, f32& z) {
    ACWork* ac = g_BattleWork->m_AC;
    f32 posX = ac->m_DekaStarStonePos.get_x();
    f32 half = ac->m_DekaStarStoneScale.get_x() * 64.0f * 0.25f * 0.5f;
    if (side != 0) {
        half = -half;
    }
    x = posX + half;
    y = ac->m_DekaStarStonePos.get_y() + ac->m_DekaStarStoneScale.get_y() * 64.0f * 0.25f * 0.25f;
    z = ac->m_DekaStarStonePos.get_z() + 5.0f + ac->m_DekaStarStoneScale.get_z() * 4.0f;
    as::Context::current()->done();
}

/** Makes the Crystal Star of Earth Tremor appear. */
static void star_stone_appear_deka() {
    g_BattleWork->m_AC->m_DekaStarStoneStep = 1;
    as::Context::current()->done();
}

/** Makes the Crystal Star of Power Lift appear. */
static void star_stone_appear_muki() {
    g_BattleWork->m_AC->m_MukiStarStoneStep = 1;
    as::Context::current()->done();
}

/** Starts the game of Power Lift after its introduction. */
static void start_game_muki() {
    g_BattleWork->m_AC->m_MukiStep = SAC_MUKI_STEP_START;
    as::Context::current()->done();
}

/** Waits until the game of Power Lift has ended and gives the attack and defence won. */
static void wait_game_end_muki(s32& pow, s32& def) {
    ACWork* ac = g_BattleWork->m_AC;
    s32 step = ac->m_MukiStep;
    if (step == SAC_MUKI_STEP_END) {
        pow = ac->m_MukiPow;
        def = ac->m_MukiDef;
    }
    as::Context* context = as::Context::current();
    if (step != SAC_MUKI_STEP_END) {
        context->wait();
        return;
    }
    context->done();
}

/**
 * The muki weapon raises the attack (0) or the defence (1) by `power` for three turns. A weapon's attack or
 * defence change (the two arms of set_weapon share these stores).
 */
static inline void SetChange(s32& rate, s32& turn, s32& strength, s32 power) {
    rate = 100;
    turn = 3;
    strength = power;
}

/**
 * Prepares the weapon that raises attack (`type` 0) or defence (1) by `power` after Power Lift, and returns
 * its name.
 */
static as::string set_weapon(s32 type, s32 power) {
    data::WEAPON* weapon = data::g_WeaponTable.Find("MARIO_WEAPON_MUKI");
    weapon->m_AttackChangeRate = 0;
    weapon->m_AttackChangeTurn = 0;
    weapon->m_AttackChangeStrength = 0;
    weapon->m_DefenceChangeRate = 0;
    weapon->m_DefenceChangeTurn = 0;
    weapon->m_DefenceChangeStrength = 0;
    if (type == 0) {
        SetChange(weapon->m_AttackChangeRate, weapon->m_AttackChangeTurn, weapon->m_AttackChangeStrength, power);
    } else if (type == 1) {
        SetChange(weapon->m_DefenceChangeRate, weapon->m_DefenceChangeTurn, weapon->m_DefenceChangeStrength, power);
    }
    as::Context::current()->done();
    return as::string("MARIO_WEAPON_MUKI");
}

/** Removes the model that Power Lift used. */
static void end_muki() {
    DeleteHandleObject(g_BattleWork->m_AC->m_MukiStar);
    as::Context::current()->done();
}

/** Runs the game of Power Lift for unit `id` until it is over. */
static void main_muki(s32 id) {
    u32 unit = BattleTransID(as::Context::current(), id);
    s32 result = sac::MainMuki(as::Context::running()->isFirstCall(), unit);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Prepares the game of Supernova. */
static void zubastar_init() {
    sac::ZubaStarInit();
    as::Context::current()->done();
}

/** Moves the Crystal Star of Supernova until it has finished. */
static void main_star_zubastar() {
    s32 finished = sac::MainStarZubaStar();
    as::Context* context = as::Context::current();
    if (finished == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Makes the Crystal Star of Supernova appear. */
static void star_stone_appear_zubastar() {
    g_BattleWork->m_AC->m_ZubaStarStarStone.m_Step = SAC_STAR_STONE_RISE_START;
    as::Context::current()->done();
}

/** Waits until the Crystal Star of Supernova has risen and left the picture. */
static void wait_star_stone_up() {
    s32 step = g_BattleWork->m_AC->m_ZubaStarStarStone.m_Step;
    as::Context* context = as::Context::current();
    if (step != SAC_STAR_STONE_AWAY) {
        context->wait();
        return;
    }
    context->done();
}

/** Runs the game of Supernova until it is over. */
static void zubastar_main() {
    s32 result = sac::ZubaStarMain(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** How many of the timed presses of Supernova succeeded. */
static s32 zubastar_ac_count() {
    s32 value = g_BattleWork->m_AC->m_ZubaStarACCount;
    as::Context::current()->done();
    return value;
}

/** Shows the explosion of Supernova and waits until it is over. */
static void zubastar_bomb() {
    s32 result = sac::ZubaStarBomb(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Cleans up after the game of Supernova. */
static void zubastar_end() {
    sac::ZubaStarEnd();
    as::Context::current()->done();
}

/** Prepares the game of Art Attack. */
static void scissor_init() {
    sac::ScissorInit();
    as::Context::current()->done();
}

/** Moves the Crystal Star of Art Attack until it has finished. */
static void star_control_scissor() {
    s32 finished = sac::StarControlScissor();
    as::Context* context = as::Context::current();
    if (finished == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Makes the Crystal Star of Art Attack appear. */
static void star_stone_appear_scissor() {
    g_BattleWork->m_AC->m_ScissorStarStone.m_Step = SAC_STAR_STONE_RISE_START;
    as::Context::current()->done();
}

/** Waits until the Crystal Star of Art Attack is ready to draw. */
static void wait_star_standby_scissor() {
    s32 step = g_BattleWork->m_AC->m_ScissorStarStone.m_Step;
    as::Context* context = as::Context::current();
    if (step != SAC_SCISSOR_STAR_STONE_DRAW) {
        context->wait();
        return;
    }
    context->done();
}

/** The time left in Art Attack. Below 60 the Crystal Star starts to leave. */
static s32 scissor_timer_get() {
    ACWork* ac = g_BattleWork->m_AC;
    s32 time = ac->m_ScissorTimer;
    if (time < 60) {
        ac->m_ScissorStarStone.m_Step = SAC_SCISSOR_STAR_STONE_END;
    }
    as::Context::current()->done();
    return time;
}

/** Runs the clock of Art Attack until the time is up. */
static void scissor_timer_main() {
    s32 finished = sac::ScissorTimerMain();
    as::Context* context = as::Context::current();
    if (finished == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Lets the player draw in Art Attack until the drawing ends. */
static void scissor_control() {
    s32 result = sac::ScissorControl(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** The loop just drawn is cut into triangles (on a copy of its points). */
static void scissor_tess() {
    ACWork* ac = g_BattleWork->m_AC;
    math::Vec2* points =
        static_cast<math::Vec2*>(g_BattleAllocator.Allocate(ac->m_ScissorPointCount * sizeof(math::Vec2), 0x20));
    std::memcpy(points, ac->m_ScissorPoints, ac->m_ScissorPointCount * sizeof(math::Vec2));
    ac->m_ScissorTriCount = 0;
    sac::Tess(points, ac->m_ScissorPointCount);
    as::Context::current()->done();
}

/** The corners of the box around the loop drawn in Art Attack, in screen units from -1 to 1. */
static void scissor_offscreen(math::Vec3& min, math::Vec3& max) {
    sac::ScissorOffscreen(min, max);
    as::Context::current()->done();
}

/** The line's mask drops its triangles; whether the loop is closed (flag 1). */
static s32 scissor_ofscreen_ok() {
    ACWork* ac = g_BattleWork->m_AC;
    // The scissor line's triangles go.
    ac->m_ScissorLine->m_MaskTriangles.clear();
    u32 flags = ac->m_ScissorFlags;
    as::Context::current()->done();
    return flags & 1;
}

/** The damage that the loop drawn in Art Attack would do, before the hit. */
static s32 scissor_pre_damage() {
    s32 damage = sac::ScissorDamage(true);
    as::Context::current()->done();
    return damage;
}

/** Hits the enemies inside the loop drawn in Art Attack and returns the damage. */
static s32 scissor_damage() {
    s32 damage = sac::ScissorDamage(false);
    as::Context::current()->done();
    return damage;
}

/** Cleans up after the game of Art Attack. */
static void scissor_end() {
    sac::ScissorEnd();
    as::Context::current()->done();
}

/** Shows the audience, or hides it when `onoff` is 0. */
static void aud_set_draw(s32 onoff) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    audience->m_BaseFlags = (audience->m_BaseFlags & ~audience::BATTLE_AUDIENCEBASE_FLAG_NO_DRAW) |
                            (onoff == 0 ? audience::BATTLE_AUDIENCEBASE_FLAG_NO_DRAW : 0);
    as::Context::current()->done();
}

/** Runs the game of Showstopper until it is over. */
static void main_suki(s32 arg) {
    s32 result = sac::MainSuki(as::Context::running()->isFirstCall(), arg);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Makes the Crystal Star of Showstopper appear. */
static void star_stone_appear_suki() {
    g_BattleWork->m_AC->m_Suki.m_StarStone.m_Step = SAC_STAR_STONE_RISE_START;
    as::Context::current()->done();
}

/** Waits until the Crystal Star of Showstopper has risen and left the picture. */
static void wait_star_stone_up_end() {
    s32 step = g_BattleWork->m_AC->m_Suki.m_StarStone.m_Step;
    as::Context* context = as::Context::current();
    if (step != SAC_STAR_STONE_AWAY) {
        context->wait();
        return;
    }
    context->done();
}

/** Starts the game of Showstopper after its introduction. */
static void start_game_suki() {
    g_BattleWork->m_AC->m_Suki.m_Step = SAC_SUKI_STEP_START;
    as::Context::current()->done();
}

/** Waits until the game of Showstopper has ended. Returns how well it went, 1 or more. */
static s32 wait_game_end_suki() {
    ACWork* ac = g_BattleWork->m_AC;
    s32 step = ac->m_Suki.m_Step;
    s32 rank;
    if (step == SAC_SUKI_STEP_END) {
        rank = ac->m_Suki.m_Result + 1;
    }
    as::Context* context = as::Context::current();
    if (step != SAC_SUKI_STEP_END) {
        context->wait();
        return rank;
    }
    context->done();
    return rank;
}

/** The chance of the weapon `name` to defeat at once, by the number of hits (1 to 6: 50 to 100). */
static const s8 s_SukiKillRates[] = {50, 60, 70, 80, 90, 100};

/**
 * Gives the weapon `name` its chance to defeat an enemy at once in Showstopper: 50% for a `count` of 1, up
 * to 100% for 6. Returns the name.
 */
static as::string set_weapon_suki(s32 count, const as::string& name) {
    const char* id = name.c_str();
    data::WEAPON* weapon = data::g_WeaponTable.Find(id);
    weapon->m_KillRate = s_SukiKillRates[count - 1];
    as::Context::current()->done();
    return as::string(id);
}

/** The point that the Crystal Star of Showstopper attacks for hit `count`. */
static void star_stone_get_attack_point(s32 count, f32& x, f32& y, f32& z) {
    math::Vec3& point = g_BattleWork->m_AC->m_Suki.m_AttackPoints[count];
    x = point.get_x();
    y = point.get_y();
    z = point.get_z();
    as::Context::current()->done();
}

/** The name of picture `index` of Showstopper. */
static as::string get_img_name(s32 index) {
    ACWork* ac = g_BattleWork->m_AC;
    as::Context::current()->done();
    return as::string(ac->m_Suki.m_ImageNames[index]);
}

/** The Crystal Star of Showstopper flies from above the attack point `index` towards the camera. */
static void star_stone_attack_suki(s32 index) {
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_Suki.m_StarStone.m_Step = SAC_SUKI_STAR_STONE_ATTACK;
    ac->m_Suki.m_StarStone.m_Frame = 0.0f;
    ac->m_Suki.m_StarStone.m_Start.set_x(ac->m_Suki.m_AttackPoints[index].get_x());
    ac->m_Suki.m_StarStone.m_Start.set_y(ac->m_Suki.m_AttackPoints[index].get_y());
    ac->m_Suki.m_StarStone.m_Start.set_z(ac->m_Suki.m_AttackPoints[index].get_z());
    ac->m_Suki.m_StarStone.m_Start.set_y(ac->m_Suki.m_StarStone.m_Start.get_y() + 20.0f);
    ac->m_Suki.m_StarStone.m_Pos._v = vsetq_lane_f32(0.0f, ac->m_Suki.m_StarStone.m_Start._v, 3);
    math::Vec3 eye =
        math::Vec3(g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View->m_Eye) / wld::btl::ui::g_DispScale;
    eye.set_y(eye.get_y() + 50.0f);
    eye.set_z(eye.get_z() + 10.0f);
    ac->m_Suki.m_StarStone.m_End = eye;
    as::Context::current()->done();
}

/** Waits until the attack of the Crystal Star of Showstopper has ended. */
static void wait_star_stone_attack_end() {
    s32 step = g_BattleWork->m_AC->m_Suki.m_StarStone.m_Step;
    as::Context* context = as::Context::current();
    if (step != SAC_SUKI_STAR_STONE_ATTACK_WAIT) {
        context->wait();
        return;
    }
    context->done();
}

/** Removes the Crystal Star of Showstopper. */
static void end_suki() {
    DeleteHandleObject(g_BattleWork->m_AC->m_Suki.m_StarStone.m_Star);
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("btl::sac");
static as::RegisterGlobalProperty s_GENKI_TYPE_GenkiGenki("btl::sac", "const as_s32 GENKI_TYPE_GenkiGenki", &wld::btl::sac::GENKI_TYPE_GenkiGenki);
static as::RegisterGlobalProperty s_GENKI_TYPE_SuperGenki("btl::sac", "const as_s32 GENKI_TYPE_SuperGenki", &wld::btl::sac::GENKI_TYPE_SuperGenki);
static as::RegisterGlobalProperty s_SAC_BAKUGAME_TEAM_MARIO("btl::sac", "const as_s32 SAC_BAKUGAME_TEAM_MARIO", &wld::btl::sac::SAC_BAKUGAME_TEAM_MARIO);
static as::RegisterGlobalProperty s_SAC_BAKUGAME_TEAM_ENEMY("btl::sac", "const as_s32 SAC_BAKUGAME_TEAM_ENEMY", &wld::btl::sac::SAC_BAKUGAME_TEAM_ENEMY);
static as::RegisterGlobalProperty s_SAC_BAKUGAME_TEAM_AUDIENCE("btl::sac", "const as_s32 SAC_BAKUGAME_TEAM_AUDIENCE", &wld::btl::sac::SAC_BAKUGAME_TEAM_AUDIENCE);
static as::RegisterGlobalFunction s_sac_enemy_slide_go("btl::sac", asFUNCTION(sac_enemy_slide_go), "void sac_enemy_slide_go()");
static as::RegisterGlobalFunction s_sac_enemy_slide_return("btl::sac", asFUNCTION(sac_enemy_slide_return), "void sac_enemy_slide_return()");
static as::RegisterGlobalFunction s_sac_koura_hide("btl::sac", asFUNCTION(sac_koura_hide), "void sac_koura_hide()");
static as::RegisterGlobalFunction s_sac_koura_show("btl::sac", asFUNCTION(sac_koura_show), "void sac_koura_show()");
static as::RegisterGlobalFunction s_sac_bomzou_hide("btl::sac", asFUNCTION(sac_bomzou_hide), "void sac_bomzou_hide()");
static as::RegisterGlobalFunction s_sac_bomzou_show("btl::sac", asFUNCTION(sac_bomzou_show), "void sac_bomzou_show()");
static as::RegisterGlobalFunction s_sac_tankobu_hide("btl::sac", asFUNCTION(sac_tankobu_hide), "void sac_tankobu_hide()");
static as::RegisterGlobalFunction s_sac_tankobu_show("btl::sac", asFUNCTION(sac_tankobu_show), "void sac_tankobu_show()");
static as::RegisterGlobalFunction s_sac_wao("btl::sac", asFUNCTION(sac_wao), "void sac_wao()");
static as::RegisterGlobalFunction s_sac_ac_help_on("btl::sac", asFUNCTION(sac_ac_help_on), "void sac_ac_help_on()");
static as::RegisterGlobalFunction s_sac_ac_help_off("btl::sac", asFUNCTION(sac_ac_help_off), "void sac_ac_help_off()");
static as::RegisterGlobalFunction s_sac_cheer("btl::sac", asFUNCTION(sac_cheer), "void sac_cheer(as_s32 mode)");
static as::RegisterGlobalFunction s_sac_cheer_end("btl::sac", asFUNCTION(sac_cheer_end), "void sac_cheer_end()");
static as::RegisterGlobalFunction s_sac_handbeat("btl::sac", asFUNCTION(sac_handbeat), "void sac_handbeat()");
static as::RegisterGlobalFunction s_sac_handbeat_end("btl::sac", asFUNCTION(sac_handbeat_end), "void sac_handbeat_end()");
static as::RegisterGlobalFunction s_main_genki("btl::sac", asFUNCTION(main_genki), "void main_genki(as_s32 party_id, as_s32 mode)");
static as::RegisterGlobalFunction s_end_genki("btl::sac", asFUNCTION(end_genki), "void end_genki()");
static as::RegisterGlobalFunction s_start_game_genki("btl::sac", asFUNCTION(start_game_genki), "void start_game_genki()");
static as::RegisterGlobalFunction s_wait_game_end_genki("btl::sac", asFUNCTION(wait_game_end_genki), "void wait_game_end_genki()");
static as::RegisterGlobalFunction s_get_score_genki("btl::sac", asFUNCTION(get_score_genki), "void get_score_genki(as_s32& hp, as_s32& fp, as_s32& php)");
static as::RegisterGlobalFunction s_star_appear_genki("btl::sac", asFUNCTION(star_appear_genki), "void star_appear_genki()");
static as::RegisterGlobalFunction s_star_stone_appear_genki("btl::sac", asFUNCTION(star_stone_appear_genki), "void star_stone_appear_genki()");
static as::RegisterGlobalFunction s_recover_cmd_disable_genki("btl::sac", asFUNCTION(recover_cmd_disable_genki), "void recover_cmd_disable_genki()");
static as::RegisterGlobalFunction s_init_bakugame("btl::sac", asFUNCTION(init_bakugame), "void init_bakugame()");
static as::RegisterGlobalFunction s_main_star("btl::sac", asFUNCTION(main_star), "void main_star()");
static as::RegisterGlobalFunction s_star_stone_appear("btl::sac", asFUNCTION(star_stone_appear), "void star_stone_appear()");
static as::RegisterGlobalFunction s_bakuGameBombEntry("btl::sac", asFUNCTION(bakuGameBombEntry), "void bakuGameBombEntry()");
static as::RegisterGlobalFunction s_bakuGameMain("btl::sac", asFUNCTION(bakuGameMain), "void bakuGameMain(as_s32& team, as_s32& power, as_s32& rank)");
static as::RegisterGlobalFunction s_end_bakugame("btl::sac", asFUNCTION(end_bakugame), "void end_bakugame()");
static as::RegisterGlobalFunction s_bakuGameHeihoReturn("btl::sac", asFUNCTION(bakuGameHeihoReturn), "void bakuGameHeihoReturn()");
static as::RegisterGlobalFunction s_bakuGameDecideWeapon("btl::sac", asFUNCTION(bakuGameDecideWeapon), "string bakuGameDecideWeapon(as_s32 power, as_s32 nice)");
static as::RegisterGlobalFunction s_get_result("btl::sac", asFUNCTION(get_result), "as_s32 get_result()");
static as::RegisterGlobalFunction s_wait_star_stone_take_on("btl::sac", asFUNCTION(wait_star_stone_take_on), "void wait_star_stone_take_on()");
static as::RegisterGlobalFunction s_start_game_deka("btl::sac", asFUNCTION(start_game_deka), "void start_game_deka()");
static as::RegisterGlobalFunction s_wait_game_end("btl::sac", asFUNCTION(wait_game_end), "void wait_game_end()");
static as::RegisterGlobalFunction s_star_stone_attack_deka("btl::sac", asFUNCTION(star_stone_attack_deka), "void star_stone_attack_deka()");
static as::RegisterGlobalFunction s_yuka_end("btl::sac", asFUNCTION(yuka_end), "void yuka_end()");
static as::RegisterGlobalFunction s_main_deka("btl::sac", asFUNCTION(main_deka), "void main_deka(as_s32 party_id)");
static as::RegisterGlobalFunction s_end_deka("btl::sac", asFUNCTION(end_deka), "void end_deka()");
static as::RegisterGlobalFunction s_get_ride_pos("btl::sac", asFUNCTION(get_ride_pos), "void get_ride_pos(as_s32 type, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_star_stone_appear_deka("btl::sac", asFUNCTION(star_stone_appear_deka), "void star_stone_appear_deka()");
static as::RegisterGlobalFunction s_star_stone_appear_muki("btl::sac", asFUNCTION(star_stone_appear_muki), "void star_stone_appear_muki()");
static as::RegisterGlobalFunction s_start_game_muki("btl::sac", asFUNCTION(start_game_muki), "void start_game_muki()");
static as::RegisterGlobalFunction s_wait_game_end_muki("btl::sac", asFUNCTION(wait_game_end_muki), "void wait_game_end_muki(as_s32& pow, as_s32& def)");
static as::RegisterGlobalFunction s_set_weapon("btl::sac", asFUNCTION(set_weapon), "string set_weapon(int mode, int value)");
static as::RegisterGlobalFunction s_end_muki("btl::sac", asFUNCTION(end_muki), "void end_muki()");
static as::RegisterGlobalFunction s_main_muki("btl::sac", asFUNCTION(main_muki), "void main_muki(as_s32 party_id)");
static as::RegisterGlobalFunction s_zubastar_init("btl::sac", asFUNCTION(zubastar_init), "void zubastar_init()");
static as::RegisterGlobalFunction s_main_star_zubastar("btl::sac", asFUNCTION(main_star_zubastar), "void main_star_zubastar()");
static as::RegisterGlobalFunction s_star_stone_appear_zubastar("btl::sac", asFUNCTION(star_stone_appear_zubastar), "void star_stone_appear_zubastar()");
static as::RegisterGlobalFunction s_wait_star_stone_up("btl::sac", asFUNCTION(wait_star_stone_up), "void wait_star_stone_up()");
static as::RegisterGlobalFunction s_zubastar_main("btl::sac", asFUNCTION(zubastar_main), "void zubastar_main()");
static as::RegisterGlobalFunction s_zubastar_ac_count("btl::sac", asFUNCTION(zubastar_ac_count), "int zubastar_ac_count()");
static as::RegisterGlobalFunction s_zubastar_bomb("btl::sac", asFUNCTION(zubastar_bomb), "void zubastar_bomb()");
static as::RegisterGlobalFunction s_zubastar_end("btl::sac", asFUNCTION(zubastar_end), "void zubastar_end()");
static as::RegisterGlobalFunction s_scissor_init("btl::sac", asFUNCTION(scissor_init), "void scissor_init()");
static as::RegisterGlobalFunction s_star_control_scissor("btl::sac", asFUNCTION(star_control_scissor), "void star_control_scissor()");
static as::RegisterGlobalFunction s_star_stone_appear_scissor("btl::sac", asFUNCTION(star_stone_appear_scissor), "void star_stone_appear_scissor()");
static as::RegisterGlobalFunction s_wait_star_standby_scissor("btl::sac", asFUNCTION(wait_star_standby_scissor), "void wait_star_standby_scissor()");
static as::RegisterGlobalFunction s_scissor_timer_get("btl::sac", asFUNCTION(scissor_timer_get), "as_s32 scissor_timer_get()");
static as::RegisterGlobalFunction s_scissor_timer_main("btl::sac", asFUNCTION(scissor_timer_main), "void scissor_timer_main()");
static as::RegisterGlobalFunction s_scissor_control("btl::sac", asFUNCTION(scissor_control), "void scissor_control()");
static as::RegisterGlobalFunction s_scissor_tess("btl::sac", asFUNCTION(scissor_tess), "void scissor_tess()");
static as::RegisterGlobalFunction s_scissor_offscreen("btl::sac", asFUNCTION(scissor_offscreen), "void scissor_offscreen(math::Vec3& min, math::Vec3& max)");
static as::RegisterGlobalFunction s_scissor_ofscreen_ok("btl::sac", asFUNCTION(scissor_ofscreen_ok), "as_s32 scissor_ofscreen_ok()");
static as::RegisterGlobalFunction s_scissor_pre_damage("btl::sac", asFUNCTION(scissor_pre_damage), "as_s32 scissor_pre_damage()");
static as::RegisterGlobalFunction s_scissor_damage("btl::sac", asFUNCTION(scissor_damage), "as_s32 scissor_damage()");
static as::RegisterGlobalFunction s_scissor_end("btl::sac", asFUNCTION(scissor_end), "void scissor_end()");
static as::RegisterGlobalFunction s_aud_set_draw("btl::sac", asFUNCTION(aud_set_draw), "void aud_set_draw(as_s32 onoff)");
static as::RegisterGlobalFunction s_main_suki("btl::sac", asFUNCTION(main_suki), "void main_suki(as_s32 party)");
static as::RegisterGlobalFunction s_star_stone_appear_suki("btl::sac", asFUNCTION(star_stone_appear_suki), "void star_stone_appear_suki()");
static as::RegisterGlobalFunction s_wait_star_stone_up_end("btl::sac", asFUNCTION(wait_star_stone_up_end), "void wait_star_stone_up_end()");
static as::RegisterGlobalFunction s_start_game_suki("btl::sac", asFUNCTION(start_game_suki), "void start_game_suki()");
static as::RegisterGlobalFunction s_wait_game_end_suki("btl::sac", asFUNCTION(wait_game_end_suki), "as_s32 wait_game_end_suki()");
static as::RegisterGlobalFunction s_set_weapon_suki("btl::sac", asFUNCTION(set_weapon_suki), "string set_weapon_suki(as_s32 result, const string& weapon)");
static as::RegisterGlobalFunction s_star_stone_get_attack_point("btl::sac", asFUNCTION(star_stone_get_attack_point), "void star_stone_get_attack_point(as_s32 count, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_get_img_name("btl::sac", asFUNCTION(get_img_name), "string get_img_name(as_s32 count)");
static as::RegisterGlobalFunction s_star_stone_attack_suki("btl::sac", asFUNCTION(star_stone_attack_suki), "void star_stone_attack_suki(as_s32 count)");
static as::RegisterGlobalFunction s_wait_star_stone_attack_end("btl::sac", asFUNCTION(wait_star_stone_attack_end), "void wait_star_stone_attack_end()");
static as::RegisterGlobalFunction s_end_suki("btl::sac", asFUNCTION(end_suki), "void end_suki()");
