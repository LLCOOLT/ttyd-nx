// The Bakugame (Clock Out) special move (after the GameCube release's sac_bakugame.c): a lit bomb is thrown between
// Mario's side, the enemies and the audience, and the side that holds it when it goes off is stopped.

#include "wld/btl/ui/ui_bakugame.h"

#include <math.h>
#include <random>
#include <stdio.h>
#include <string.h>

#include "fake.h"

#include "gfx/scene_obj.h"
#include "math/interp.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "wld/base/model.h"
#include "wld/base/srt.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/audience.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/effect.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/sac/steps.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/work.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res_model.h"

// Instantiated in src/wld/fld/mobj/mobj.cpp.
// Kept (possibly original): instantiated in another file, as in the original.
extern template class gfx::Handle<wld::base::Model>;

namespace wld {
namespace btl {
namespace ui {

template <>
UIBakugame* Manager::getUI<UIBakugame>() {
    return DynamicCast<UIBakugame>(m_UIs[UI_INDEX_BAKUGAME].get());
}

}  // namespace ui

namespace unit {

/** RunUnitEvent for a unit whose kind's script module is shared. */
as::ContextHandle RunUnitEvent(const char* kind, u32 id, const char* event, const char* func, s32 arg);

}  // namespace unit

namespace sac {

using unit::BTLUNIT;
using unit::UNITPARTS;

namespace {

// The member the black Shy Guy of the action-command master mode is: the fourth guest after the
// seats.
const s32 BAKU_BLACK_HEIHO_MEMBER = AUDIENCE_MAX + 3;

// The flags of a member in the audience that is not the second seat of a large one (with ENABLE alone set), and the
// AUDIENCE_FLAG_FREE_MASK flags of a member that the event of the bomb controls.
const u32 MEMBER_SEAT_MASK = audience::BATTLE_AUDIENCE_FLAG_ENABLE | audience::BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED;
const u32 MEMBER_IN_EVENT = audience::BATTLE_AUDIENCE_FLAG_ENABLE | audience::BATTLE_AUDIENCE_FLAG_EVTCTRL;

/** The transform of a world model, with its fixed orders. */
inline base::Srt& ModelSrt(base::Model* model) {
    return model->getSrt();
}

/**
 * The camera's vertical shake by `amount` for `frames` frames, `count` times, unless a camera
 * request holds it.
 */
inline void ShakeCameraH(f32 amount, s32 frames, f32 count) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit < 1) {
        camera->m_ShakeTypeH = math::MOVE_TYPE_DECEL;
        u32 flags = camera->m_Flags;
        camera->m_Flags = flags | CAMERA_FLAG_SHAKE_H;
        camera->m_ShakeH1 = 0.0f;
        camera->m_ShakeH0 = amount;
        camera->m_ShakeFrameH = frames;
        camera->m_ShakeCountH = count;
        if (!(flags & CAMERA_FLAG_KEEP_POUCH_SHAKE)) {
            pouch::g_PouchData->cameraShake[0] = 0;
        }
    }
}

/**
 * Plays animation `anime` of the member's kind on its model, unless it plays already, and starts
 * its timers anew.
 */
inline void SetMemberAnime(s32 no, s32 anime) {
    AudienceMember& member = g_BattleWork->m_Audience->m_Members[no];
    const char* name = member.m_Anims[anime];
    if (name != nullptr) {
        if (base::Model* model = member.m_Model.get()) {
            if (member.m_Anime != anime) {
                model->changeAnime(name, 0, 0);
            }
            member.m_Anime = anime;
        }
    }
    member.m_Timer = 0.0f;
    member.m_AnimeWork[0] = 0.0f;
    member.m_AnimeWork[1] = 0.0f;
    member.m_AnimeWork[2] = 0.0f;
    member.m_AnimeWork[3] = 0.0f;
}

/**
 * True for the seats whose members throw the bomb back: the middle four (8 to 11) of each of the first three rows
 * (the GameCube release's bakuGameAudienceCanThrowPos).
 */
inline bool IsThrowSeat(s32 no) {
    // The number of the first seat of the four that `no` is in.
    switch (no & 0x7ffffffc) {
    case 8:
    case AUDIENCE_COLUMNS + 8:
    case AUDIENCE_COLUMNS * 2 + 8:
        return true;
    default:
        return false;
    }
}

/** Lets the body's animation run again at normal speed. */
inline void ResumeBodyAnime(BTLUNIT* unit) {
    UNITPARTS* body = unit->getBodyParts();
    body->m_AnimeFlags = (body->m_AnimeFlags & ~unit::ANIME_FLAGS_TABLE_MASK) | disp::BTL_ANMFLG_CHANGE_TRG;
    body->m_MotionSpeed = 1.0f;
}

/** Advances one frame of Mario's or the partner's occasional hop while Mario's side holds the bomb. */
// FAKE: always_inline: without it the two calls in the rarely run hop loop stay calls.
__attribute__((always_inline)) static inline void HopUnit(ACWork* ac, BTLUNIT* unit, math::Vec4& unitVel, f32 step) {
    math::Vec3 pos = unit->m_Position;
    f32 y = pos.get_y();
    f32 home = unit->m_HomePosition.get_y();
    bool moved = false;
    if (y == home) {
        if (ac->m_BakuPhase < SAC_BAKU_PHASE_EXPLODE) {
            if (std::uniform_int_distribution<s32>(0, 79)(math::g_RandomEngine) == 0) {
                unitVel.set_y(10.0f);
                y += 0.1f;
                moved = true;
            }
        }
    } else {
        s32 phase = ac->m_BakuPhase;
        math::Vec4& vref = unitVel;
        math::Vec4 vel = vref;
        if (phase > 11) {
            ac->m_BakuPhase = SAC_BAKU_PHASE_EXPLODE;
        }
        f32 vy = vel.get_y();
        y += step * vy;
        vel.set_y(vy - (step + step));
        vref._v = vel._v;
        if (y < home) {
            y = home;
        }
        moved = true;
    }
    if (moved) {
        unit->m_Position = math::Vec3(pos.get_x(), y, pos.get_z());
    }
}

/**
 * Runs the event `event` (function `func`) of every unit whose base kind is `kind`; with `once`
 * only the first one's.
 */
inline void RunKindEvent(const char* kind, const char* event, const char* func, bool shared, bool once) {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        // FAKE: an empty asm here and one at the end of the body make the compiler read g_BattleWork again for
        // every unit.
        FAKE_CLOBBER();
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr) {
            continue;
        }
        if (shared && (unit->m_UnitFlags & unit::UNITFLAG_NoOutFieldBySAC)) {
            continue;
        }
        if (unit->m_KindBase != kind) {
            continue;
        }
        as::ContextHandle handle =
            shared ? unit::RunUnitEvent(unit->m_UnitData->m_ScriptName, unit->m_Id, event, func, 0)
                   : unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, event,
                                        func, 0);
        handle->m_BattleUnitId = unit->m_Id;
        if (once) {
            return;
        }
        // FAKE: see the start of the body.
        FAKE_CLOBBER();
    }
}

}  // namespace

void RunEnemySlideEvent(const char* event, const char* func) {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && !(unit->m_UnitFlags & unit::UNITFLAG_NoOutFieldBySAC) &&
            unit->m_Belong == unit::BTL_BELONG_MONSTER) {
            as::ContextHandle handle = unit::RunUnitEvent(unit->m_UnitData->m_ScriptName, unit->m_Id, event, func, 0);
            handle.get()->m_BattleUnitId = unit->m_Id;
        }
    }
}

/** Runs an event of the shell that guards Mario. */
void RunKouraEvent(const char* event, const char* func) {
    BTLUNIT** units = g_BattleWork->m_Units;
    while (*units == nullptr || (*units)->m_KindId != UNITKIND_MARIO ||
           (*units)->m_Belong != unit::BTL_BELONG_PLAYER) {
        units++;
    }
    BTLUNIT* koura = (*units)->getGuardKoura();
    if (koura != nullptr) {
        as::ContextHandle handle = unit::RunUnitEvent(koura->m_UnitData->m_ScriptName, koura->m_Id, event, func, 0);
        handle.get()->m_BattleUnitId = koura->m_Id;
    }
}

/** Hides the Bob-ombs of the Bomb Squad that wait on the stage. */
void BomzouHide() {
    RunKindEvent("UNITKIND_NPC_BOMZOU", "bomzou_hide", "bomzou_hide_evt", true, false);
}

/** Shows the Bob-ombs of the Bomb Squad again. */
void BomzouShow() {
    RunKindEvent("UNITKIND_NPC_BOMZOU", "bomzou_show", "bomzou_show_evt", true, false);
}

/** Hides the bumps (*tankobu*) of Whacka. */
void TankobuHide() {
    RunKindEvent("UNITKIND_ENEMY_KOBURON", "tankobu_hide", "tankobu_hide_evt", false, true);
}

/** Shows the bumps of Whacka again. */
void TankobuShow() {
    RunKindEvent("UNITKIND_ENEMY_KOBURON", "tankobu_show", "tankobu_show_evt", false, true);
}

// The frames the bomb burns at the least (SAC_BAKUGAME_BASE_BOMB_TIME; read by BakuGameInit).
static s32 s_BaseBombTime = 600;

/**
 * The star stone's rise over Mario's head (main_star): it appears and grows as it rises and spins, then flies
 * up out of sight; in the action-command master mode the black Shy Guy comes into the audience.
 */
s32 MainStar() {
    ACWork* ac = g_BattleWork->m_AC;
    BTLUNIT* mario = g_BattleWork->getMario();
    switch (ac->m_BakuStarStone.m_Step) {
    case SAC_STAR_STONE_RISE_START: {
        ac->m_BakuStarStone.m_Step = SAC_STAR_STONE_RISE;
        ac->m_BakuStarStone.m_Frame = 0.0f;
        ac->m_BakuStarStone.m_Star = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, 1, false);
        ac->m_BakuStarStone.m_Pos = mario->m_Position;
        ac->m_BakuStarStone.m_Pos.set_y(ac->m_BakuStarStone.m_Pos.get_y() + (mario->m_StatusMg * mario->m_Height + 37.0f));
        ac->m_BakuStarStone.m_Scale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        ac->m_BakuStarStone.m_Rot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        f32 x = ac->m_BakuStarStone.m_Pos.get_x();
        f32 y = ac->m_BakuStarStone.m_Pos.get_y();
        f32 z = ac->m_BakuStarStone.m_Pos.get_z();
        ac->m_BakuStarStone.m_Start = ac->m_BakuStarStone.m_Pos;
        ac->m_BakuStarStone.m_End = math::Vec3(x + 0.0f, y + 50.0f, z - 1.0f);
    }
        // fall through
    case SAC_STAR_STONE_RISE: {
        f32 frame = pouch::g_PouchData->fieldTimeStep + ac->m_BakuStarStone.m_Frame;
        ac->m_BakuStarStone.m_Frame = frame;
        s32 time = static_cast<s32>(frame);
        if (time <= 100) {
            ac->m_BakuStarStone.m_Pos.set_x(IntplValue(ac->m_BakuStarStone.m_Start.get_x(), ac->m_BakuStarStone.m_End.get_x(), math::MOVE_TYPE_LINEAR, time, 100, false));
            ac->m_BakuStarStone.m_Pos.set_y(IntplValue(ac->m_BakuStarStone.m_Start.get_y(), ac->m_BakuStarStone.m_End.get_y(), math::MOVE_TYPE_LINEAR,
                                                       static_cast<s32>(ac->m_BakuStarStone.m_Frame), 100, false));
            ac->m_BakuStarStone.m_Pos.set_z(IntplValue(ac->m_BakuStarStone.m_Start.get_z(), ac->m_BakuStarStone.m_End.get_z(), math::MOVE_TYPE_LINEAR,
                                                       static_cast<s32>(ac->m_BakuStarStone.m_Frame), 100, false));
            f32 scale = IntplValue(0.0f, 2.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(ac->m_BakuStarStone.m_Frame), 100, false);
            // FAKE: the scale is copied from the vector's z into x and y instead of being set three times; the
            // original has the extra vector step.
            float32x4_t zv = nn::util::neon::VectorSet(0.0f, 0.0f, scale);
            ac->m_BakuStarStone.m_Scale._v = __builtin_shufflevector(zv, zv, 2, 2, 2, 3);
            time = static_cast<s32>(ac->m_BakuStarStone.m_Frame);
        } else {
            ac->m_BakuStarStone.m_Pos = ac->m_BakuStarStone.m_End;
            ac->m_BakuStarStone.m_Scale = math::Vec4(2.0f, 2.0f, 2.0f, 0.0f);
        }
        ac->m_BakuStarStone.m_Rot.set_y(IntplValue(0.0f, 2160.0f, math::MOVE_TYPE_DECEL, time, 120, false));
        if (static_cast<s32>(ac->m_BakuStarStone.m_Frame) >= 120) {
            // It rises out of sight.
            f32 x = ac->m_BakuStarStone.m_Pos.get_x();
            f32 z = ac->m_BakuStarStone.m_Pos.get_z();
            ac->m_BakuStarStone.m_Step = SAC_STAR_STONE_LEAVE;
            ac->m_BakuStarStone.m_Frame = 0.0f;
            f32 scale = ui::g_DispScale;
            ac->m_BakuStarStone.m_End.set_y(300.0f);
            ac->m_BakuStarStone.m_Start = math::Vec3(x, ac->m_BakuStarStone.m_Pos.get_y(), z);
            math::Vec3 sePos = ac->m_BakuStarStone.m_Pos * scale;
            ac->m_BakuStarStone.m_Se = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Jikan_Star_Up", sePos.get_x(), sePos.get_y(),
                                                        sePos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
            if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
                ac->m_BakuHeihoEvent = g_BattleWork->m_Audience->runMemberEvent(
                    BAKU_BLACK_HEIHO_MEMBER, true, "black_heiho", "btl_audience_kinopio_audience_in");
            }
        }
        break;
    }
    case SAC_STAR_STONE_LEAVE: {
        f32 frame = pouch::g_PouchData->fieldTimeStep + ac->m_BakuStarStone.m_Frame;
        ac->m_BakuStarStone.m_Frame = frame;
        ac->m_BakuStarStone.m_Pos.set_y(
            IntplValue(ac->m_BakuStarStone.m_Start.get_y(), ac->m_BakuStarStone.m_End.get_y(), math::MOVE_TYPE_ACCEL, static_cast<s32>(frame), 60, false));
        if (static_cast<s32>(ac->m_BakuStarStone.m_Frame) >= 60) {
            ac->m_BakuStarStone.m_Step = SAC_STAR_STONE_AWAY;
            ac->m_BakuStarStone.m_Frame = 0.0f;
        }
        break;
    }
    }

    // The star model follows the star.
    item::Item* star = ac->m_BakuStarStone.m_Star.get();
    if (star != nullptr) {
        f32 scale = ui::g_DispScale;
        star->m_Position = ac->m_BakuStarStone.m_Pos * scale;
        star->m_2ndRot.set_x(ac->m_BakuStarStone.m_Rot.get_x());
        star->m_2ndRot.set_y(ac->m_BakuStarStone.m_Rot.get_y());
        star->m_2ndRot.set_z(ac->m_BakuStarStone.m_Rot.get_z());
        f32 size = ac->m_BakuStarStone.m_Scale.get_x() * 1.5f;
        star->m_Scale = math::Vec3(size, size, size);
    }
    if (ac->m_BakuStarStone.m_Se.isValid()) {
        f32 scale = ui::g_DispScale;
        math::Vec3 pos = ac->m_BakuStarStone.m_Pos * scale;
        snd::se::SetPos(ac->m_BakuStarStone.m_Se, pos.get_x(), pos.get_y(), pos.get_z());
    }
    return 0;
}

/** Clears the bakugame's work and reads the bomb's base time. */
void BakuGameInit() {
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_BakuFlags = 0;
    ac->m_BakuState = SAC_BAKU_STATE_WAIT;
    ac->m_BakuShuffleFrame = 0.0f;
    // Kept (possibly original): the fields are cleared block by block, so that they are cleared before the weapon.
    for (s32 i = 0; i < SAC_BAKU_BUTTON_MAX; i++) {
        SacBakuButton& button = ac->m_BakuButtons[i];
        memset(&button.m_State, 0, offsetof(SacBakuButton, m_Hp) + sizeof(button.m_Hp));
        memset(&button.m_Pos, 0, sizeof(button.m_Pos) + sizeof(button.m_Scale));
    }
    memset(&ac->reserved_2920, 0,
           offsetof(ACWork, m_BakuFrameTotal) + sizeof(ac->m_BakuFrameTotal) - offsetof(ACWork, reserved_2920));
    memset(&ac->m_BakuBombPos, 0,
           offsetof(ACWork, m_BakuGaugeDrain) + sizeof(ac->m_BakuGaugeDrain) - offsetof(ACWork, m_BakuBombPos));
    memset(&ac->m_BakuGaugePos.x, 0,
           offsetof(ACWork, m_BakuPressWait) + sizeof(ac->m_BakuPressWait) - offsetof(ACWork, m_BakuGaugePos));
    memset(&ac->m_BakuWeapon, 0, sizeof(ac->m_BakuWeapon));
    ac->m_BakuBombSe.clear();
    ac->m_BakuHeihoAnime = audience::AUDIENCE_POSE_WAIT_FRONT;
    ac->m_BakuHeihoAnimeShown = -1;
    ac->m_BakuHeihoState = SAC_BAKU_HEIHO_ENTER_START;
    ac->m_BakuHeihoFrame = 0.0f;
    ac->m_BakuHeihoFrames = 0;
    ac->m_BakuHeihoMirror = 0;
    ac->m_BakuHeihoPos = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuHeihoFrom = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuHeihoTo = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuHeihoVel = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuHeihoRes.m_Index = util::HANDLE_INDEX_NONE;
    ac->m_BakuHeihoRes.m_Type = util::HANDLE_TYPE_NONE;
    ac->m_BakuHeihoRes.m_Serial = 0;
    ac->m_BakuHeihoRes.m_Object = nullptr;
    ac->m_BakuHeiho.m_Index = util::HANDLE_INDEX_NONE;
    ac->m_BakuHeiho.m_Type = util::HANDLE_TYPE_NONE;
    ac->m_BakuHeiho.m_Serial = 0;
    ac->m_BakuHeiho.m_Object = nullptr;
    ac->m_BakuHeihoScene = nullptr;
    ac->m_BakuHeihoSceneIndex = 5;
    ac->m_BakuStarStone.m_Step = SAC_STAR_STONE_NONE;
    ac->m_BakuStarStone.m_Frame = 0.0f;
    ac->m_BakuStarStone.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
    ac->m_BakuStarStone.m_Start = math::Vec3(0.0f, 0.0f, 0.0f);
    ac->m_BakuStarStone.m_End = math::Vec3(0.0f, 0.0f, 0.0f);
    ac->m_BakuStarStone.m_Vel = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuStarStone.m_Scale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuStarStone.m_Rot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuStarStone.m_Star.m_Index = util::HANDLE_INDEX_NONE;
    ac->m_BakuStarStone.m_Star.m_Type = util::HANDLE_TYPE_NONE;
    ac->m_BakuStarStone.m_Star.m_Serial = 0;
    ac->m_BakuStarStone.m_Star.m_Object = nullptr;
    ac->m_BakuStarStone.m_Se.Invalidate();
    ac->m_BakuMarioFrom = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuMarioTo = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuMarioVel = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuPartyFrom = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuPartyTo = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuPartyVel = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuAudiencePos = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuAudienceVel = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_BakuHeihoEvent.reset();
    ac->m_BakuGaugeSe.Invalidate();
    ac->m_BakuFuseSe.Invalidate();
    s_BaseBombTime = static_cast<s32>(GetParam("SAC_BAKUGAME_BASE_BOMB_TIME"));
}

/** Deletes the star model and releases the stand-in's model resource. */
void BakuGameEnd() {
    ACWork* ac = g_BattleWork->m_AC;
    DeleteModel(ac->m_BakuStarStone.m_Star);
    if (res::Res* heiho = ac->m_BakuHeihoRes.get()) {
        g_Wld->m_ResManager->release(res::ResHandle(heiho));
        ac->m_BakuHeihoRes.assign(nullptr);
    }
}

/** True for a partner that lives and can act. */
static bool bakuGamePartyExist(BTLUNIT* unit) {
    if (unit == nullptr) {
        return false;
    }
    {
        s32 turn, power;
        unit->getStatus(STATUS_DEAD, &turn, &power);
        if (turn != 0) {
            return false;
        }
    }
    return unit->canAct();
}

/** Lets Mario's and the partner's bodies move again after their surprise. */
// FAKE: `used` keeps the compiler from passing Mario's parts instead of Mario.
__attribute__((used)) static void bakuGameMarioSurpriseReset(BTLUNIT* mario, BTLUNIT* party) {
    ResumeBodyAnime(mario);
    if (bakuGamePartyExist(party)) {
        ResumeBodyAnime(party);
    }
}

/** Lets the living enemies move again after their surprise; the Shadow Queen's head goes back to waiting. */
static void bakuGameEnemySurpriseReset() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr || unit->m_Belong != unit::BTL_BELONG_MONSTER ||
            (unit->m_Attribute & unit::UNITATTR_Corpse)) {
            continue;
        }
        s32 turn, power;
        unit->getStatus(STATUS_DEAD, &turn, &power);
        if (turn != 0) {
            continue;
        }
        UNITPARTS* body = unit->getBodyParts();
        body->m_AnimeFlags = (body->m_AnimeFlags & ~unit::ANIME_FLAGS_TABLE_MASK) | disp::BTL_ANMFLG_CHANGE_TRG;
        body->m_MotionSpeed = 1.0f;
        if (unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_QUEEN" && g_BattleWork->m_Units[i] != nullptr) {
            UNITPARTS* head = g_BattleWork->m_Units[i]->getParts(2);
            if (head != nullptr) {
                // FAKE: the pose name (14 bytes with its end) is copied as two overlapping 8-byte pieces. The
                // annotation hides the part's address from the optimiser, so that both pieces are stored apart.
                struct __attribute__((packed, may_alias)) UnalignedU64 {
                    u64 v;
                };
                char* head_bytes = reinterpret_cast<char*>(
                    __builtin_annotation(reinterpret_cast<uintptr_t>(head), "fake"));
                // FAKE: hides the string's address, so that the string is read and not turned into constants.
                const char* pose = reinterpret_cast<const char*>(
                    __builtin_annotation(reinterpret_cast<uintptr_t>("N_Head_WaitA1"), "fake"));
                UnalignedU64 lo = *reinterpret_cast<const UnalignedU64*>(pose);
                UnalignedU64 hi = *reinterpret_cast<const UnalignedU64*>(pose + 6);
                *reinterpret_cast<UnalignedU64*>(head->m_PoseName) = lo;
                *reinterpret_cast<UnalignedU64*>(head_bytes + offsetof(UNITPARTS, m_PoseName) + 6) = hi;
                // FAKE: keeps the copy before the stores below.
                FAKE_BARRIER();
                head->m_Unit->m_AnimeAutoBlend = false;
                head->m_Unit->m_AnimeAutoBlendCount = 0;
                head->m_PoseBlend = 0.0f;
                head->m_PoseSpeedRate = 1.0f;
                head->m_PoseFrameRate = 1.0f;
                head->m_MotionSpeed = 1.0f;
                head->m_MotionFrame = 0.0f;
                head->m_AnimeFlags = (head->m_AnimeFlags & ~unit::ANIME_FLAGS_POSE_MASK) | unit::ANIME_FLAGS_SET_POSE;
                head->changePoseCh(1, "N_Face_WaitA1", false);
            }
        }
    }
}

/** Sends the audience members that were surprised back to their seats. */
static void bakuGameAudienceSurpriseReset() {
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        AudienceMember& member = g_BattleWork->m_Audience->m_Members[i];
        if ((member.m_Flags & AUDIENCE_FLAG_SEATED_MASK) != audience::BATTLE_AUDIENCE_FLAG_ENABLE) {
            continue;
        }
        member.m_Dir = 90.0f;
        AudienceMember& now = g_BattleWork->m_Audience->m_Members[i];
        if ((now.m_Flags & AUDIENCE_FLAG_SEATED_MASK) == audience::BATTLE_AUDIENCE_FLAG_ENABLE &&
            now.m_Status == audience::AUDIENCE_STATUS_EVENT) {
            member.m_Flags &= ~audience::BATTLE_AUDIENCE_FLAG_EVTCTRL;
            g_BattleWork->m_Audience->changeStatus(i, audience::AUDIENCE_STATUS_WAIT);
        }
    }
}

/** Mario and the partner, if it can act, jump in surprise when the bomb lands on their side. */
// FAKE: `used` keeps the compiler from passing Mario's parts instead of Mario.
// FAKE: the null test here and the branch hint below decide which of the kind comparisons the compiler writes out in
// place and which stay calls; a plain __builtin_expect or no hint gives another mix.
__attribute__((used)) static void bakuGameMarioSurprise(BTLUNIT* mario, BTLUNIT* party) {
    unit::ChangePose(mario->getBodyParts(), "M_N_7", 0.0f, unit::ANIME_FLAGS_SET_POSE, false);
    if (party == nullptr) {
        return;
    }
    // FAKE: the hint makes the partner's absence unlikely, but not rare, which decides how the kinds are compared below.
    if (__builtin_expect_with_probability(!bakuGamePartyExist(party), 0, 0.9)) {
        return;
    }
    const char* pose;
    if (party->m_KindBase == "UNITKIND_PARTY_CHRISTINE") {
        pose = "PKR_D_1";
    } else if (party->m_KindBase == "UNITKIND_PARTY_NOKOTAROU") {
        pose = "PNK_T_2";
    } else if (party->m_KindBase == "UNITKIND_PARTY_CLAUDA") {
        pose = "PWD_D_1";
    } else if (party->m_KindBase == "UNITKIND_PARTY_YOSHI") {
        pose = "PYS_D_1";
    } else if (party->m_KindBase == "UNITKIND_PARTY_VIVIAN") {
        pose = "PTR_H_1";
    } else if (party->m_KindBase == "UNITKIND_PARTY_BARREL") {
        pose = "D_1";
    } else if (party->m_KindBase == "UNITKIND_PARTY_CHUCHURINA") {
        pose = "N_AttackD2";
    } else {
        return;
    }
    unit::ChangePose(party->getBodyParts(), pose, 0.0f, unit::ANIME_FLAGS_SET_POSE, false);
}

/**
 * The living enemies jump in surprise when the bomb lands on their side, but for the untouchable final bosses,
 * the iron Clefts and the stand-ins; the Shadow Queen's head takes its damage pose.
 */
static void bakuGameEnemySurprise() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr || unit->m_Belong != unit::BTL_BELONG_MONSTER ||
            (unit->m_Attribute & unit::UNITATTR_Corpse)) {
            continue;
        }
        s32 turn, power;
        unit->getStatus(STATUS_DEAD, &turn, &power);
        if (turn != 0) {
            continue;
        }
        UNITPARTS* body = unit->findBodyParts();
        if ((unit->m_KindBase == "UNITKIND_ENEMY_BLACK_PEACH" ||
             unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_QUEEN_MUTEKI" ||
             unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG1_MUTEKI" ||
             unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG2_MUTEKI" ||
             unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_SMALL_MUTEKI") &&
            body->m_DefenceAttr[unit::DEFENCE_NORMAL] == unit::DEFENCE_ATTR_IMMUNE) {
            continue;
        }
        if (unit->m_KindBase == "UNITKIND_ENEMY_IRON_SINEMON" || unit->m_KindBase == "UNITKIND_ENEMY_IRON_SINEMON2" ||
            unit->m_KindBase == "UNITKIND_ENEMY_FAKER_MARIO_GRA") {
            continue;
        }
        if (unit->m_KindBase == "UNITKIND_ENEMY_PRINCE_MASH" && body->m_DefenceAttr[unit::DEFENCE_NORMAL] == unit::DEFENCE_ATTR_IMMUNE) {
            continue;
        }
        if (unit->m_KindBase == "UNITKIND_ENEMY_BATTEN_LEADER" && body->m_DefenceAttr[unit::DEFENCE_NORMAL] == unit::DEFENCE_ATTR_IMMUNE) {
            continue;
        }
        if (unit->m_KindBase == "UNITKIND_ENEMY_PRINCE_MASH_BUNSIN") {
            continue;
        }
        if (unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_QUEEN") {
            unit->changePoseType(POSETYPE_DMG_DEFAULT);
            if (g_BattleWork->m_Units[i] != nullptr) {
                UNITPARTS* head = g_BattleWork->m_Units[i]->getParts(2);
                if (head != nullptr) {
                    unit::ChangePose(head, "N_Head_DamageA1", 0.0f, unit::ANIME_FLAGS_SET_POSE, false);
                    head->changePoseCh(1, "N_Face_DamageA1", false);
                }
            }
            continue;
        }
        unit->getStatus(STATUS_FREEZE, &turn, &power);
        if (turn != 0) {
            continue;
        }
        unit->getStatus(STATUS_STAN, &turn, &power);
        if (turn != 0) {
            continue;
        }
        unit->getStatus(STATUS_SLEEP, &turn, &power);
        if (turn != 0) {
            continue;
        }
        unit->changePoseType(POSETYPE_DMG_DEFAULT);
    }
}

/** Sets the member's direction to the angle whose bits are `dirBits`. */
// FAKE: stored as an integer, which keeps the compiler from merging the two directions of
// bakuGameAudienceSurprise into one store.
static inline void SetDirBits(AudienceMember& member, u32 dirBits) {
    *reinterpret_cast<u32*>(&member.m_Dir) = dirBits;
}

/**
 * When the bomb is thrown at the audience, the event takes control of the waiting members: those in the seats that
 * throw jump, facing the stage, and the others run off to the left or right. Not in the action-command master mode.
 */
static void bakuGameAudienceSurprise() {
    if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
        return;
    }
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        AudienceMember& member = g_BattleWork->m_Audience->m_Members[i];
        if ((member.m_Flags & AUDIENCE_FLAG_FREE_MASK) != audience::BATTLE_AUDIENCE_FLAG_ENABLE ||
            member.m_ItemOnIndex != -1 ||
            static_cast<u32>(member.m_Status) >= audience::AUDIENCE_STATUS_JOY_RAISE_ARM) {
            continue;
        }
        member.m_Flags |= audience::BATTLE_AUDIENCE_FLAG_EVTCTRL;
        member.m_WorkCount = 0.0f;
        member.m_WorkFrame = 0.0f;
        member.m_MoveStartX = 0.0f;
        member.m_MoveEndX = 0.0f;
        member.m_MoveStartY = 0.0f;
        member.m_MoveEndY = 0.0f;
        member.m_MoveStartZ = 0.0f;
        member.m_MoveEndZ = 0.0f;
        member.m_MoveDelta = math::Vec3::Zero();
        member.m_MoveGravity = 0.0f;
        member.m_MoveType = 0;
        g_BattleWork->m_Audience->changeStatus(i, audience::AUDIENCE_STATUS_EVENT);
        if (!IsThrowSeat(i)) {
            if ((g_BattleWork->m_Audience->m_Members[i].m_Flags & MEMBER_SEAT_MASK) ==
                audience::BATTLE_AUDIENCE_FLAG_ENABLE) {
                SetMemberAnime(i, audience::AUDIENCE_POSE_RUN_FRONT);
            }
            std::uniform_int_distribution<s32> dist(0, 1);
            if (dist(math::g_RandomEngine) == 0) {
                member.m_Dir = 90.0f;
            } else {
                SetDirBits(member, __builtin_bit_cast(u32, 270.0f));
            }
        } else {
            if ((g_BattleWork->m_Audience->m_Members[i].m_Flags & MEMBER_SEAT_MASK) ==
                audience::BATTLE_AUDIENCE_FLAG_ENABLE) {
                SetMemberAnime(i, audience::AUDIENCE_POSE_JUMP_BACK);
            }
        }
    }
}

/** The Shy Guy's model, or null once it is gone, with its animation `index` in `anime`. */
// FAKE: gfx::Handle::operator-> written out, so that the animation's name is read before the handle is checked; not
// static, so that the compiler does not pass the handle's fields one by one.
inline base::Model* HeihoWithAnime(const gfx::Handle<base::Model>& model, s32 index, const char*& anime) {
    u32 slotIndex = model.m_Index;
    ::util::HandleSlot* slots = ::util::g_HandleSlots[model.m_Type];
    ::util::HandleSlot& slot = slots[slotIndex];
    base::Model* object = static_cast<base::Model*>(slot.object);
    u64 serial = slot.serial;
    u64 expected = model.m_Serial;
    anime = g_AudienceKindParams[audience::AUDIENCE_KIND_HEIHO].m_Anims[index];
    return serial == expected ? object : nullptr;
}

/**
 * The Shy Guy stand-in drops to the floor and walks off to the right (bakuGameHeihoReturn); 2 once it has
 * gone, or at once without a stand-in.
 */
s32 BakuGameHeihoReturn(bool first) {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_BakuFlags & SAC_BAKU_FLAG_STAND_IN)) {
        return 2;
    }
    ac->m_BakuHeiho->m_Visible = true;
    base::Model* heiho = ac->m_BakuHeiho.operator->();
    math::Vec3 pos((ac->m_BakuHeihoPos * ui::g_DispScale)._v);
    ModelSrt(heiho).m_Pos->set(pos);
    if (ac->m_BakuHeihoAnimeShown != ac->m_BakuHeihoAnime) {
        ac->m_BakuHeihoAnimeShown = ac->m_BakuHeihoAnime;
        const char* anime;
        base::Model* model = HeihoWithAnime(ac->m_BakuHeiho, ac->m_BakuHeihoAnime, anime);
        model->changeAnime(anime, 0, 0);
    }
    if (first) {
        ac->m_BakuHeihoState = SAC_BAKU_HEIHO_LEAVE_FALL;
    }
    switch (ac->m_BakuHeihoState) {
    case SAC_BAKU_HEIHO_LEAVE_FALL: {
        // It falls to the floor, in steps of at most a frame.
        f32 y = ac->m_BakuHeihoPos.get_y();
        if (y != 0.0f) {
            f32 time = pouch::g_PouchData->fieldTimeStep;
            if (time > 0.0f) {
                do {
                    f32 step = fminf(time, 1.0f);
                    f32 vel = ac->m_BakuHeihoVel.get_y();
                    f32 fall = step * vel;
                    ac->m_BakuHeihoPos.set_y(ac->m_BakuHeihoPos.get_y() + fall);
                    ac->m_BakuHeihoVel.set_y(vel - (step + step));
                    time -= step;
                } while (time > 0.0f);
            }
            y = ac->m_BakuHeihoPos.get_y();
        }
        if (y <= 0.0f) {
            ac->m_BakuHeihoState = SAC_BAKU_HEIHO_LEAVE_START;
            ac->m_BakuHeihoPos.set_y(0.0f);
        }
        ac->m_BakuHeihoAnime = audience::AUDIENCE_POSE_WAIT_FRONT;
        return 0;
    }
    case SAC_BAKU_HEIHO_LEAVE_START:
        // It turns and starts its walk off.
        ac->m_BakuHeihoFrame = 0.0f;
        ac->m_BakuHeihoMirror = 1;
        ac->m_BakuHeihoFrom = ac->m_BakuHeihoPos;
        ac->m_BakuHeihoFrom.set_w(0.0f);
        ac->m_BakuHeihoState = SAC_BAKU_HEIHO_LEAVE_WALK;
        ac->m_BakuHeihoFrames = 30;
        ac->m_BakuHeihoTo = math::Vec4(300.0f, 0.0f, 0.0f, 0.0f);
        ac->m_BakuHeihoTo.set_z(ac->m_BakuHeihoPos.get_z());
        {
            gfx::SrtOrderVec3* mirror = ModelSrt(ac->m_BakuHeiho.operator->()).m_Scale;
            mirror->setX(-mirror->m_Vec[0]);
        }
        // fall through
    case SAC_BAKU_HEIHO_LEAVE_WALK:
        ac->m_BakuHeihoPos.set_x(IntplValue(ac->m_BakuHeihoFrom.get_x(), ac->m_BakuHeihoTo.get_x(), math::MOVE_TYPE_LINEAR,
                                            static_cast<s32>(ac->m_BakuHeihoFrame), ac->m_BakuHeihoFrames,
                                            false));
        ac->m_BakuHeihoAnime = audience::AUDIENCE_POSE_RUN_FRONT;
        ac->m_BakuHeihoFrame += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_BakuHeihoFrame) <= ac->m_BakuHeihoFrames) {
            return 0;
        }
        // It has gone: its model is destroyed.
        if (base::Model* heiho = ac->m_BakuHeiho.get()) {
            heiho->destroy();
            ac->m_BakuHeiho.reset();
        }
        return 2;
    default:
        return 0;
    }
}

/** The orders the A, B and X buttons can aim at the three sides in (SAC_BAKU_SIDE_* each). */
static const s32 s_ButtonOrders[6][SAC_BAKU_BUTTON_MAX] = {
    {0, 1, 2},
    {0, 2, 1},
    {1, 0, 2},
    {1, 2, 0},
    {2, 0, 1},
    {2, 1, 0},
};

/**
 * Shuffles which of A, B and X aims at Mario's side, the enemies and the audience (one of the six orders at
 * random) and moves the icons over the sides (the GameCube release's bakuGameDecideButton).
 */
static inline void DecideButtons(bool resetWait = false) {
    ACWork* ac = g_BattleWork->m_AC;
    const math::Vec4 pos[SAC_BAKU_BUTTON_MAX] = {
        math::Vec4(-125.0f, 50.0f, 0.0f, 0.0f),
        math::Vec4(125.0f, 50.0f, 0.0f, 0.0f),
        math::Vec4(0.0f, 10.0f, 150.0f, 0.0f),
    };
    std::uniform_int_distribution<s32> dist(0, 5);
    const s32* order = s_ButtonOrders[dist(math::g_RandomEngine)];
    for (s32 i = 0; i < SAC_BAKU_BUTTON_MAX; i++) {
        SacBakuButton& button = ac->m_BakuButtons[i];
        button.m_Target = order[i];
        button.m_Pos = pos[order[i]];
        button.m_Pos.set_w(0.0f);
    }
    // A reshuffle also holds the buttons for a second.
    if (resetWait) {
        ac->m_BakuPressWait = 60.0f;
    }
}

/**
 * True for the final bosses that are untouchable until their last form (the stand-in catches
 * the bomb for them).
 */
static inline bool IsMutekiBoss(const BTLUNIT* unit) {
    return unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_QUEEN_MUTEKI" ||
           unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG1_MUTEKI" ||
           unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG2_MUTEKI" ||
           unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_SMALL_MUTEKI" ||
           unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_QUEEN";
}

/**
 * Runs a frame of the bakugame (main_bakugame): the bomb drops on Mario's side, the A, B and X buttons, each
 * aimed at a side, are mashed to throw it on (the side whose button's gauge runs out gets it) while the fuse
 * burns, and the side that holds it when it goes off is stopped. 2 when the game is over, with the holder, the
 * gauge and its level; 0 otherwise.
 */
s32 BakuGameMain(bool first, s32 marioId, s32 partyId, s32& holder, s32& gauge, s32& level) {
    ACWork* ac = g_BattleWork->m_AC;
    BTLUNIT* mario = g_BattleWork->getUnit(marioId);
    BTLUNIT* party = g_BattleWork->getUnit(partyId);
    if (first) {
        ac->m_BakuState = SAC_BAKU_STATE_WAIT;
        DecideButtons();
        const char* wepName = "MARIO_WEAPON_BAKUGAME";
        ac->m_BakuButtons[0].m_Key = BTLPAD_A;
        ac->m_BakuButtons[0].m_Hp = 100.0f;
        ac->m_BakuButtons[1].m_Key = BTLPAD_B;
        ac->m_BakuButtons[0].m_Scale = 0.0f;
        ac->m_BakuButtons[1].m_Scale = 0.0f;
        ac->m_BakuButtons[2].m_Scale = 0.0f;
        ac->m_BakuButtons[1].m_Hp = 100.0f;
        ac->m_BakuButtons[2].m_Hp = 100.0f;
        ac->m_BakuButtons[2].m_Key = BTLPAD_X;
        {
            data::WEAPON& dst = ac->m_BakuWeapon;
            u32 hash = snd::fnd::CalcCrc32(wepName, 0);
            snd::fnd::StringFind<data::WEAPON>& table = data::g_WeaponTable;
            memcpy(&dst,
                   (*snd::fnd::StringFind<data::WEAPON>::Search(table.m_Sorted, table.m_Count, hash, wepName, 0))
                       ->m_Data,
                   sizeof(dst));
        }

        // A big enemy, an all-ceiling enemy party or the untouchable final bosses: the Shy Guy
        // stand-in catches the bomb.
        s32 standIn = 1;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            BTLUNIT* unit = g_BattleWork->m_Units[i];
            if (unit == nullptr) {
                continue;
            }
            if (unit->m_Belong == unit::BTL_BELONG_MONSTER && unit->m_Width >= 100) {
                standIn = 1;
                break;
            }
            if (unit->m_Belong == unit::BTL_BELONG_MONSTER && !(unit->m_Attribute & unit::UNITATTR_Ceil)) {
                standIn = 0;
            }
            if (IsMutekiBoss(unit)) {
                standIn = 1;
                break;
            }
        }
        s32 useStandIn = (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) | standIn;
        ac->m_BakuFlags = (ac->m_BakuFlags & ~SAC_BAKU_FLAG_STAND_IN) |
                          (useStandIn != 0
                               ? SAC_BAKU_FLAG_STAND_IN
                               : 0);

        // Where the bomb lands on the enemies' side: by the first Cortez, Magnus or Moamoa, or
        // by the parts of the final battle.
        math::Vec4 enemyPos(200.0f, 0.0f, -50.0f, 0.0f);
        s32 i = 0;
        bool smallHand = false;
        bool bigHandMuteki = false;
        bool bigHand = false;
        bool queen = false;
        bool peach = false;
        for (; i < UNIT_MAX; i++) {
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
            if (unit != nullptr) {
                if (unit->m_KindBase == "UNITKIND_ENEMY_CORTEZ") {
                    enemyPos = math::Vec4(200.0f, 0.0f, -50.0f, 0.0f);
                    ac->m_BakuEnemyPos = enemyPos;
                    break;
                }
                if (unit->m_KindBase == "UNITKIND_ENEMY_BLACK_PEACH") {
                    peach = true;
                }
                if (unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_QUEEN_MUTEKI" ||
                    unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_QUEEN") {
                    queen = true;
                }
                if (unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG1" ||
                    unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG2") {
                    bigHand = true;
                }
                if (unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG1_MUTEKI" ||
                    unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG2_MUTEKI") {
                    bigHandMuteki = true;
                }
                if (unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_SMALL" ||
                    unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_SMALL_MUTEKI") {
                    smallHand = true;
                }
                if (unit->m_KindBase == "UNITKIND_ENEMY_MAGNUM_BATTENDER" ||
                    unit->m_KindBase == "UNITKIND_ENEMY_MAGNUM_BATTENDER_MKII") {
                    enemyPos = math::Vec4(85.0f, 0.0f, 60.0f, 0.0f);
                    ac->m_BakuEnemyPos = enemyPos;
                    break;
                }
                if (unit->m_KindBase == "UNITKIND_ENEMY_MOAMOA") {
                    ac->m_BakuEnemyPos = enemyPos;
                    break;
                }
            }
        }
        if ((queen || peach) && ((bigHand || bigHandMuteki) || smallHand || queen)) {
            if (bigHand || bigHandMuteki) {
                if (bigHand) {
                    ac->m_BakuEnemyPos = math::Vec4(85.0f, 2.0f, 98.0f, 0.0f);
                } else {
                    ac->m_BakuEnemyPos = math::Vec4(50.0f, 0.0f, 60.0f, 0.0f);
                }
            } else {
                ac->m_BakuEnemyPos = math::Vec4(85.0f, 2.0f, 98.0f, 0.0f);
            }
        }

        // Whether an audience member that throws is waiting.
        s32 thrower = 0;
        for (s32 i = 0; i < AUDIENCE_MAX + AUDIENCE_GUEST_MAX; i++) {
            if (!IsThrowSeat(i)) {
                continue;
            }
            AudienceMember& member = g_BattleWork->m_Audience->m_Members[i];
            if ((member.m_Flags & AUDIENCE_FLAG_FREE_MASK) == audience::BATTLE_AUDIENCE_FLAG_ENABLE &&
                member.m_ItemOnIndex == -1 &&
                static_cast<u32>(member.m_Status) < audience::AUDIENCE_STATUS_JOY_RAISE_ARM) {
                thrower = 1;
            }
        }
        s32 anyThrower = (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) | thrower;
        ac->m_ResultAC = ac::ACRESULT_NONE;
        ac->m_BakuFlags = (ac->m_BakuFlags & ~SAC_BAKU_FLAG_NO_AUDIENCE_THROWER) |
                          (anyThrower == 0
                               ? SAC_BAKU_FLAG_NO_AUDIENCE_THROWER
                               : 0);
        g_BattleWork->m_UIManager->getUI<ui::UIBakugame>()->start();

        // The Shy Guy stand-in's model, hidden under the stage.
        ac->m_BakuHeihoSceneIndex = 5;
        res::PushCategory(res::RES_CATEGORY_BATTLE);
        char path[0x80];
        sprintf(path, "contents:/%s.bfres", "character/pera/HEIBL_Audience");
        ac->m_BakuHeihoRes = res::g_ResManager->load<res::ResModel>(path);
        res::g_ResManager->popCategory();
        /**
         * m_Scenes read as ten 0x20-byte camera/scene pairs (as UIModel::loadLayout does); pair 5
         * is the battle's 3D scene.
         */
        struct CameraScene {
            gfx::Camera* m_Camera;
            gfx::SceneObj* m_Scene;
            u8 pad_10[0x20 - 0x10];
        };
        gfx::SceneObj* scene =
            reinterpret_cast<CameraScene*>(g_Wld->m_GfxObj->m_Scenes)[ac->m_BakuHeihoSceneIndex].m_Scene;
        ac->m_BakuHeihoScene = scene;
        base::Model* model = new base::Model(scene);
        scene->addUpdateObj(model);
        ac->m_BakuHeiho = gfx::Handle<base::Model>(model);
        // addObj's option as a local stored before the model is looked up (as UIModel's).
        s32 option = 2;
        base::Model* heiho = ac->m_BakuHeiho.get();
        heiho->addObj("heiho", ac->m_BakuHeihoRes.getAs<res::ResModel>(), 1, option);
        ac->m_BakuHeiho->disableSoundSignal(true, true);
        ac->m_BakuHeiho->m_CurrentObj = 0;
        gfx::SrtOrderRotateVec3* rotate = ModelSrt(ac->m_BakuHeiho.operator->()).m_Rotate1;
        if (rotate->m_AxisOrder != 3) {
            rotate->m_AxisOrder = 3;  // chr::ROTATE_ZXY
            *rotate->m_OwnerDirty = true;
        }
        ModelSrt(ac->m_BakuHeiho.operator->()).m_Pos->set(math::Vec3(0.0f, -1000.0f, 0.0f));
        ModelSrt(ac->m_BakuHeiho.operator->()).update();
        ac->m_BakuHeiho->m_Visible = false;
        const char* anime;
        base::Model* heihoModel = HeihoWithAnime(ac->m_BakuHeiho, audience::AUDIENCE_POSE_WAIT_FRONT, anime);
        heihoModel->changeAnime(anime, 0, 0);
    }

    switch (ac->m_BakuState) {
    case SAC_BAKU_STATE_WAIT:
        // Waits for the buttons, the bomb's landing and the stand-in.
        if (ac->m_BakuButtons[0].m_State == SAC_BAKU_BUTTON_READY &&
            ac->m_BakuButtons[1].m_State == SAC_BAKU_BUTTON_READY &&
            ac->m_BakuButtons[2].m_State == SAC_BAKU_BUTTON_READY && ac->m_BakuPhase == SAC_BAKU_PHASE_LANDED &&
            (!(ac->m_BakuFlags & SAC_BAKU_FLAG_STAND_IN) || ac->m_BakuHeihoState == SAC_BAKU_HEIHO_STAND)) {
            ac->m_BakuState = SAC_BAKU_STATE_START;
        }
        break;
    case SAC_BAKU_STATE_START: {
        // The game starts: the buttons show and the fuse is lit.
        ac->m_BakuState = SAC_BAKU_STATE_PLAY;
        ac->m_BakuShuffleFrame = 0.0f;
        ac->m_BakuButtons[0].m_State = SAC_BAKU_BUTTON_SHOW;
        ac->m_BakuButtons[0].m_Frame = 0.0f;
        ac->m_BakuPhase = SAC_BAKU_PHASE_HOLD_START;
        ac->m_BakuButtons[1].m_State = SAC_BAKU_BUTTON_SHOW;
        ac->m_BakuButtons[1].m_Frame = 0.0f;
        ac->m_BakuButtons[2].m_State = SAC_BAKU_BUTTON_SHOW;
        ac->m_BakuButtons[2].m_Frame = 0.0f;
        s32 baseTime = s_BaseBombTime;
        std::uniform_int_distribution<s32> dist(0, 119);
        f32 fuse = static_cast<f32>(baseTime + dist(math::g_RandomEngine) - 60);
        ac->m_BakuFuse = fuse;
        ac->m_BakuFuseStart = fuse;
    }
        // fall through
    case SAC_BAKU_STATE_PLAY: {
        ac->m_BakuShuffleFrame += pouch::g_PouchData->fieldTimeStep;
        // After SAC_BAKUGAME_BUTTON_RND_START_FRAME the buttons are reshuffled at random
        // (one chance in SAC_BAKUGAME_BUTTON_CHANGE_RATE), and always after
        // SAC_BAKUGAME_BUTTON_CHANGE_FRAME.
        f32 rndStartFrame = GetParam("SAC_BAKUGAME_BUTTON_RND_START_FRAME");
        if (ac->m_BakuShuffleFrame > rndStartFrame) {
            s32 rate = static_cast<s32>(GetParam("SAC_BAKUGAME_BUTTON_CHANGE_RATE"));
            bool shuffle = true;
            if (rate != 0) {
                std::uniform_int_distribution<s32> dist(0, abs(rate) - 1);
                shuffle = dist(math::g_RandomEngine) == 0;
            }
            if (shuffle) {
                ac->m_BakuButtons[0].m_State = SAC_BAKU_BUTTON_SHOW;
                ac->m_BakuButtons[1].m_State = SAC_BAKU_BUTTON_SHOW;
                ac->m_BakuButtons[2].m_State = SAC_BAKU_BUTTON_SHOW;
                DecideButtons(true);
                ac->m_BakuShuffleFrame = 0.0f;
            }
        }
        f32 changeFrame = GetParam("SAC_BAKUGAME_BUTTON_CHANGE_FRAME");
        if (ac->m_BakuShuffleFrame >= changeFrame) {
            ac->m_BakuShuffleFrame = changeFrame;
            ac->m_BakuButtons[0].m_State = SAC_BAKU_BUTTON_SHOW;
            ac->m_BakuButtons[1].m_State = SAC_BAKU_BUTTON_SHOW;
            ac->m_BakuButtons[2].m_State = SAC_BAKU_BUTTON_SHOW;
            DecideButtons(true);
            ac->m_BakuShuffleFrame = 0.0f;
        }
        // While an enemy or the crowd holds the bomb, it throws it on by itself: the button
        // aimed at one of the other two sides (picked anew every frame) loses 2.5 a frame.
        s32 side = -1;
        if (ac->m_BakuHolder == SAC_BAKU_SIDE_ENEMY) {
            std::uniform_int_distribution<s32> dist(0, 1);
            side = dist(math::g_RandomEngine) == 0 ? SAC_BAKU_SIDE_MARIO : SAC_BAKU_SIDE_AUDIENCE;
        }
        if (ac->m_BakuHolder == SAC_BAKU_SIDE_AUDIENCE) {
            std::uniform_int_distribution<s32> dist(0, 1);
            side = dist(math::g_RandomEngine) == 0 ? SAC_BAKU_SIDE_MARIO : SAC_BAKU_SIDE_ENEMY;
        }
        if (side < 0) {
            break;
        }
        for (s32 i = 0; i < SAC_BAKU_BUTTON_MAX; i++) {
            if (ac->m_BakuButtons[i].m_Target == side) {
                ac->m_BakuButtons[i].m_Hp += pouch::g_PouchData->fieldTimeStep * -2.5f;
            }
        }
        break;
    }
    case SAC_BAKU_STATE_FUSE_OUT:
        // The fuse ran out: the buttons hide and the bomb goes off.
        ac->m_BakuButtons[0].m_State = SAC_BAKU_BUTTON_HIDE;
        ac->m_BakuButtons[1].m_State = SAC_BAKU_BUTTON_HIDE;
        ac->m_BakuButtons[2].m_State = SAC_BAKU_BUTTON_HIDE;
        ac->m_BakuPhase = SAC_BAKU_PHASE_EXPLODE;
        ac->m_BakuFrame = 60.0f;
        ac->m_BakuState = SAC_BAKU_STATE_BLAST;
        break;
    case SAC_BAKU_STATE_BLAST: {
        // Waits for the blast; the black Shy Guy leaves the audience.
        ui::UIBakugame* disp = g_BattleWork->m_UIManager->getUI<ui::UIBakugame>();
        disp->m_Base->changeAnime("AC_SpSkill3_Layout_Gauge_Out", 0, 0, 0.0f);
        disp->m_State = ui::BAKUGAME_STATE_END;
        if (ac->m_BakuPhase == SAC_BAKU_PHASE_END) {
            if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
                ac->m_BakuHeihoEvent = g_BattleWork->m_Audience->runMemberEvent(
                    BAKU_BLACK_HEIHO_MEMBER, true, "black_heiho", "btl_audience_kinopio_audience_out");
            }
            ac->m_BakuState = SAC_BAKU_STATE_RESULT;
        }
        break;
    }
    case SAC_BAKU_STATE_RESULT: {
        // The result: the holder, the gauge and its level (1-32, 33-65, 66 and up).
        holder = ac->m_BakuHolder;
        s32 power = static_cast<s32>(ac->m_BakuGauge);
        gauge = power;
        s32 lv = static_cast<u32>(power - 1) < 32 ? 2 : -1;
        if (static_cast<u32>(power - 33) <= 32) {
            lv = 3;
        }
        if (power >= 66) {
            lv = 4;
        }
        level = lv < 4 ? lv : 4;
        ac->m_AttackAC = ac::ACATTACK_SAC_TIME_STOP;
        if (holder == SAC_BAKU_SIDE_ENEMY) {
            if (gauge >= 100) {
                ac->m_ResultAC = ac::ACRESULT_PERFECT;
            } else if (gauge >= 33) {
                ac->m_ResultAC = ac::ACRESULT_SUCCESS;
            } else {
                ac->m_ResultAC = ac::ACRESULT_MISS;
            }
        } else {
            ac->m_ResultAC = ac::ACRESULT_MISS;
        }
        return 2;
    }
    }

    // The buttons: they appear and are pressed (a press empties the button's gauge unless presses wait); a hidden
    // one goes under the stage. Nothing sets the state in which they grow in.
    for (s32 i = 0; i < SAC_BAKU_BUTTON_MAX; i++) {
        SacBakuButton& button = ac->m_BakuButtons[i];
        switch (button.m_State) {
        case SAC_BAKU_BUTTON_WAIT:
            button.m_State = SAC_BAKU_BUTTON_READY;
            break;
        case SAC_BAKU_BUTTON_SHOW:
            button.m_State = SAC_BAKU_BUTTON_PLAY;
            button.m_Scale = 1.0f;
            break;
        case SAC_BAKU_BUTTON_GROW:
            button.m_Scale = IntplValue(0.0f, 1.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(button.m_Frame), 30, false);
            button.m_Frame += pouch::g_PouchData->fieldTimeStep;
            if (button.m_Frame > 30.0f) {
                button.m_State = SAC_BAKU_BUTTON_PLAY;
            }
            break;
        case SAC_BAKU_BUTTON_PLAY:
            if ((button.m_Key & g_BtlPads[0].m_Trigger[0]) && ac->m_BakuPressWait == 0.0f) {
                button.m_Hp += -100.0f;
            }
            break;
        case SAC_BAKU_BUTTON_HIDE:
            button.m_Pos = math::Vec4(0.0f, -1000.0f, 0.0f, 0.0f);
            break;
        }
    }

    // The stand-in follows its position and animation.
    if (ac->m_BakuFlags & SAC_BAKU_FLAG_STAND_IN) {
        ac->m_BakuHeiho->m_Visible = true;
        base::Model* heiho = ac->m_BakuHeiho.operator->();
        math::Vec4 heihoPos = ac->m_BakuHeihoPos * ui::g_DispScale;
        ModelSrt(heiho).m_Pos->set(math::Vec3(heihoPos._v));
        if (ac->m_BakuHeihoAnimeShown != ac->m_BakuHeihoAnime) {
            ac->m_BakuHeihoAnimeShown = ac->m_BakuHeihoAnime;
            const char* anime;
            base::Model* model = HeihoWithAnime(ac->m_BakuHeiho, ac->m_BakuHeihoAnime, anime);
            model->changeAnime(anime, 0, 0);
        }
    }
    // The stand-in walks in to where the bomb lands on the enemies' side, waits, and holds the
    // bomb while the enemies have it.
    math::Vec4 pos(0.0f, 0.0f, 0.0f, 0.0f);
    switch (ac->m_BakuHeihoState) {
    case SAC_BAKU_HEIHO_ENTER_START:
        if (ac->m_BakuFlags & SAC_BAKU_FLAG_STAND_IN) {
            ac->m_BakuHeihoState = SAC_BAKU_HEIHO_ENTER;
            ac->m_BakuHeihoMirror = -1;
            ac->m_BakuHeihoAnime = audience::AUDIENCE_POSE_RUN_FRONT;
            pos = math::Vec4(GetParam("SAC_BAKUGAME_BOMB_POSITION_ENEMY_X") + 0.0f,
                             GetParam("SAC_BAKUGAME_BOMB_POSITION_ENEMY_Y") + 0.0f,
                             GetParam("SAC_BAKUGAME_BOMB_POSITION_ENEMY_Z") + 0.0f, 0.0f);
            math::Vec4 to(0.0f, 0.0f, 0.0f, 0.0f);
            if (ac->m_BakuEnemyPos.get_x() == 0.0f && ac->m_BakuEnemyPos.get_y() == 0.0f &&
                ac->m_BakuEnemyPos.get_z() == 0.0f) {
                to = math::Vec4(GetParam("SAC_BAKUGAME_BOMB_POSITION_HEIHO_X") + 0.0f,
                                GetParam("SAC_BAKUGAME_BOMB_POSITION_HEIHO_Y") + 0.0f,
                                GetParam("SAC_BAKUGAME_BOMB_POSITION_HEIHO_Z") + 0.0f, 0.0f);
            } else {
                to = ac->m_BakuEnemyPos + to;
            }
            to.set_w(0.0f);
            ac->m_BakuHeihoFrame = 0.0f;
            ac->m_BakuHeihoFrames = 30;
            ac->m_BakuHeihoTo._v = to._v;
            ac->m_BakuHeihoFrom._v = to._v;
            ac->m_BakuHeihoFrom.set_x(300.0f);
            ac->m_BakuHeihoPos._v = ac->m_BakuHeihoFrom._v;
        } else {
            break;
        }
        // fall through
    case SAC_BAKU_HEIHO_ENTER:
        ac->m_BakuHeihoPos.set_x(IntplValue(ac->m_BakuHeihoFrom.get_x(), ac->m_BakuHeihoTo.get_x(), math::MOVE_TYPE_LINEAR,
                                            static_cast<s32>(ac->m_BakuHeihoFrame), ac->m_BakuHeihoFrames, false));
        ac->m_BakuHeihoFrame += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<f32>(ac->m_BakuHeihoFrames) < ac->m_BakuHeihoFrame) {
            ac->m_BakuHeihoState = SAC_BAKU_HEIHO_STAND;
            ac->m_BakuHeihoPos = math::Vec4(ac->m_BakuHeihoTo.get_x(), ac->m_BakuHeihoTo.get_y(),
                                            ac->m_BakuHeihoTo.get_z(), 0.0f);
        }
        break;
    case SAC_BAKU_HEIHO_STAND:
        // It stands; the black Shy Guy of the master mode goes back to his stand pose.
        if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
            AudienceMember& member = g_BattleWork->m_Audience->m_Members[BAKU_BLACK_HEIHO_MEMBER];
            if ((member.m_Flags & MEMBER_SEAT_MASK) == audience::BATTLE_AUDIENCE_FLAG_ENABLE) {
                SetMemberAnime(BAKU_BLACK_HEIHO_MEMBER, audience::AUDIENCE_POSE_WAIT_FRONT);
            }
        }
        ac->m_BakuHeihoAnime = audience::AUDIENCE_POSE_WAIT_FRONT;
        break;
    case SAC_BAKU_HEIHO_HOLD:
        // It holds the bomb (and the black Shy Guy jumps while the crowd has it).
        if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
            AudienceMember& member = g_BattleWork->m_Audience->m_Members[BAKU_BLACK_HEIHO_MEMBER];
            if (ac->m_BakuHolder == SAC_BAKU_SIDE_AUDIENCE) {
                if ((member.m_Flags & MEMBER_SEAT_MASK) == audience::BATTLE_AUDIENCE_FLAG_ENABLE) {
                    SetMemberAnime(BAKU_BLACK_HEIHO_MEMBER, audience::AUDIENCE_POSE_JUMP_FRONT);
                }
                ac->m_BakuHeihoAnime = audience::AUDIENCE_POSE_WAIT_FRONT;
                break;
            }
            if ((member.m_Flags & MEMBER_SEAT_MASK) == audience::BATTLE_AUDIENCE_FLAG_ENABLE) {
                SetMemberAnime(BAKU_BLACK_HEIHO_MEMBER, audience::AUDIENCE_POSE_WAIT_FRONT);
            }
            ac->m_BakuHeihoAnime = audience::AUDIENCE_POSE_JUMP_FRONT;
        } else {
            ac->m_BakuHeihoAnime = audience::AUDIENCE_POSE_JUMP_FRONT;
        }
        break;
    }

    // The fuse ran out while the game runs.
    if (static_cast<u32>(ac->m_BakuPhase - SAC_BAKU_PHASE_HOLD_START) <
            SAC_BAKU_PHASE_THROW - SAC_BAKU_PHASE_HOLD_START &&
        ac->m_BakuFuse <= 0.0f) {
        ac->m_BakuState = SAC_BAKU_STATE_FUSE_OUT;
        if (ac->m_BakuHolder == SAC_BAKU_SIDE_AUDIENCE) {
            bakuGameAudienceSurpriseReset();
        } else if (ac->m_BakuHolder == SAC_BAKU_SIDE_ENEMY) {
            bakuGameEnemySurpriseReset();
        }
    }

    // The gauge, while the game runs: a press of A, B or X raises its rise, which falls off.
    if (static_cast<u32>(ac->m_BakuPhase - SAC_BAKU_PHASE_HOLD_START) <
        SAC_BAKU_PHASE_EXPLODE - SAC_BAKU_PHASE_HOLD_START) {
        if (g_BtlPads[0].m_Trigger[0] & (BTLPAD_A | BTLPAD_B | BTLPAD_X)) {
            ac->m_BakuGaugeSpeed = GetParam("SAC_BAKUGAME_POWER_UP_VALUE");
        }
        f32 time = pouch::g_PouchData->fieldTimeStep;
        while (time > 0.0f) {
            f32 drain = GetParam("SAC_BAKUGAME_POWER_DOWN_VALUE");
            f32 step = fminf(time, 1.0f);
            f32 neg = -drain;
            f32 gauge = ac->m_BakuGauge;
            ac->m_BakuGaugeDrain = neg;
            f32 down = step * drain;
            f32 value = gauge + step * ac->m_BakuGaugeSpeed - down;
            if (value > 110.0f) {
                value = 110.0f;
            }
            ac->m_BakuGauge = value;
            if (value < 0.0f) {
                ac->m_BakuGauge = 0.0f;
                if (!ac->m_BakuGaugeSe.isValid()) {
                    snd::se::Stop(ac->m_BakuGaugeSe, snd::Fade(0.0f));
                }
                value = ac->m_BakuGauge;
            }
            if (value > 0.0f) {
                ac->m_BakuGaugeSe.isValid();
            }
            f32 upDown = step * GetParam("SAC_BAKUGAME_POWER_UP_DOWN_VALUE");
            f32 speed = ac->m_BakuGaugeSpeed - upDown;
            time -= step;
            ac->m_BakuGaugeSpeed = speed < 0.0f ? 0.0f : speed;
        }
        if (ac->m_BakuGaugeSe.isValid()) {
            snd::se::SetPitch(ac->m_BakuGaugeSe, ac->m_BakuGauge * 4096.0f / 100.0f * (1.0f / 8192.0f),
                              snd::Fade(0.0f));
        }
        ac->m_BakuGaugeRate = ac->m_BakuGauge >= 100.0f ? 1.0f : ac->m_BakuGauge / 100.0f;
        f32 step = pouch::g_PouchData->fieldTimeStep;
        f32 fuse = ac->m_BakuFuse - step;
        f32 pressWait = ac->m_BakuPressWait;
        ac->m_BakuFuse = fuse;
        f32 wait = pressWait - pouch::g_PouchData->fieldTimeStep;
        ac->m_BakuPressWait = wait < 0.0f ? 0.0f : wait;
    }

    // The bomb's move.
    s32 frame = 0;
    switch (ac->m_BakuPhase) {
    case SAC_BAKU_PHASE_GAUGE_START:
        // The gauge slides in; the bomb waits under the stage.
        ac->m_BakuPhase = SAC_BAKU_PHASE_GAUGE_IN;
        ac->m_BakuFrame = 0.0f;
        ac->m_BakuGaugePos.y = 50.0f;
        ac->m_BakuBombPos = math::Vec4(0.0f, -1000.0f, 0.0f, 0.0f);
        ac->m_BakuFuse = -1.0f;
        ac->m_BakuBombScale = 1.0f;
        ac->m_BakuBombScale2 = 1.0f;
        ac->m_BakuBombRot.set_z(90.0f);
        ac->m_BakuBombRot.set_w(0.0f);
        frame = 0;
        goto slide;
    case SAC_BAKU_PHASE_GAUGE_IN:
        frame = static_cast<s32>(ac->m_BakuFrame);
    slide:
        ac->m_BakuGaugePos.x = IntplValue(-1000.0f, 50.0f, math::MOVE_TYPE_DECEL, frame, 30, false);
        ac->m_BakuFrame += pouch::g_PouchData->fieldTimeStep;
        if (ac->m_BakuFrame > 30.0f) {
            ac->m_BakuPhase = SAC_BAKU_PHASE_DROP_START;
        }
        break;
    case SAC_BAKU_PHASE_DROP_START: {
        // The bomb drops on Mario's side.
        ac->m_BakuPhase = SAC_BAKU_PHASE_DROP;
        ac->m_BakuFrame = 40.0f;
        ac->m_BakuBombPos = math::Vec4(-125.0f, 500.0f, -30.0f, 0.0f);
        ac->m_BakuBombFrom = math::Vec4(-125.0f, 500.0f, -30.0f, 0.0f);
        ac->m_BakuBombTo = math::Vec4(-125.0f, 0.0f, -30.0f, 0.0f);
        ac->m_BakuBombVel.set_y(-2.5f);
        ac->m_BakuFrameTotal = 40;
        math::Vec4 bombPos = ac->m_BakuBombPos * ui::g_DispScale;
        ac->m_BakuBombSe = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Jikan_Bomb_Fall", bombPos.get_x(), bombPos.get_y(),
                                            bombPos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
        // fall through
    case SAC_BAKU_PHASE_DROP: {
        f32 time = pouch::g_PouchData->fieldTimeStep;
        if (time > 0.0f) {
            do {
                f32 step = fminf(time, 1.0f);
                f32 vel = ac->m_BakuBombVel.get_y();
                f32 fall = step * vel;
                ac->m_BakuBombPos.set_y(ac->m_BakuBombPos.get_y() + fall);
                ac->m_BakuBombVel.set_y(vel + step * -0.5f);
                time -= step;
            } while (time > 0.0f);
            time = pouch::g_PouchData->fieldTimeStep;
        }
        ac->m_BakuFrame -= time;
        if (ac->m_BakuFrame < 0.0f) {
            // It lands: Mario's side holds it and jumps.
            ac->m_BakuPhase = SAC_BAKU_PHASE_LANDED;
            ac->m_BakuHolder = SAC_BAKU_SIDE_MARIO;
            ac->m_BakuBombPos.set_y(ac->m_BakuBombTo.get_y());
            bakuGameMarioSurprise(mario, party);
            ShakeCameraH(4.0f, 10, 10.0f);
        }
        break;
    }
    case SAC_BAKU_PHASE_HOLD_START:
        ac->m_BakuPhase = SAC_BAKU_PHASE_HOLD;
        ac->m_BakuFrame = 0.0f;
        ac->m_BakuBombRot.set_z(70.0f);
        ac->m_BakuBombRot.set_w(0.0f);
        // fall through
    case SAC_BAKU_PHASE_HOLD: {
        // The bomb is held; the first button whose gauge runs out throws it to its side.
        s32 out = -1;
        for (s32 i = 0; i < SAC_BAKU_BUTTON_MAX; i++) {
            if (ac->m_BakuButtons[i].m_Hp <= 0.0f) {
                out = i;
                break;
            }
        }
        if (out >= 0) {
            ac->m_BakuPhase = SAC_BAKU_PHASE_LIFT;
            ac->m_BakuFrame = 0.0f;
            ac->m_BakuPrevFrame = 0.0f;
            ac->m_BakuThrowTarget = ac->m_BakuButtons[out].m_Target;
            if (ac->m_BakuHolder == ac->m_BakuThrowTarget) {
                ac->m_BakuPhase = SAC_BAKU_PHASE_NEW_HOLDER;
            }
        }
        if (ac->m_BakuHolder != SAC_BAKU_SIDE_MARIO) {
            break;
        }
        goto hop;
    }
    case SAC_BAKU_PHASE_LIFT: {
        // The side holding the bomb lifts and throws it; A, B or X can still change the target.
        switch (ac->m_BakuHolder) {
        case SAC_BAKU_SIDE_MARIO: {
            if (ac->m_BakuFrame == 0.0f) {
                math::Vec3 marioPos = mario->m_Position;
                math::Vec3 marioHome = mario->m_HomePosition;
                mario->m_Position = marioHome;
                math::Vec4 from(marioPos._v);
                from.set_y(marioHome.get_y());
                from.set_z(marioPos.get_z());
                from.set_w(0.0f);
                ac->m_BakuMarioFrom = from;
                math::Vec4 to(0.0f, 0.0f, 0.0f, 0.0f);
                to.set_x(ac->m_BakuBombPos.get_x());
                to.set_y(marioHome.get_y());
                to.set_z(ac->m_BakuBombPos.get_z() + 7.0f);
                ac->m_BakuMarioTo._v = to._v;
                mario->m_FaceDirection = -1;
                if (bakuGamePartyExist(party)) {
                    party->m_Position = party->m_HomePosition;
                }
                mario->changePose("M_W_1");
            }
            s32 frame = static_cast<s32>(ac->m_BakuFrame);
            if (frame >= 0 && frame <= 7) {
                mario->m_Position = math::Vec3(
                    IntplValue(ac->m_BakuMarioFrom.get_x(), ac->m_BakuMarioTo.get_x(), math::MOVE_TYPE_LINEAR, frame, 7, false),
                    ac->m_BakuMarioFrom.get_y(),
                    IntplValue(ac->m_BakuMarioFrom.get_z(), ac->m_BakuMarioTo.get_z(), math::MOVE_TYPE_LINEAR,
                               static_cast<s32>(ac->m_BakuFrame), 7, false));
            }
            if (static_cast<s32>(ac->m_BakuPrevFrame) <= 7 && static_cast<s32>(ac->m_BakuFrame) >= 8) {
                mario->changePose("M_U_2");
                mario->m_FaceDirection = 1;
                ac->m_BakuBombTo = ac->m_BakuBombPos;
                ac->m_BakuBombTo.set_w(0.0f);
                ac->m_BakuBombFrom = ac->m_BakuBombPos;
                ac->m_BakuBombFrom.set_w(0.0f);
                ac->m_BakuBombTo.set_y(ac->m_BakuBombPos.get_y() + mario->m_StatusMg * 30.0f);
            }
            frame = static_cast<s32>(ac->m_BakuFrame);
            if (frame >= 8 && frame <= 12) {
                ac->m_BakuBombPos.set_y(
                    IntplValue(ac->m_BakuBombFrom.get_y(), ac->m_BakuBombTo.get_y(), math::MOVE_TYPE_DECEL, frame - 8, 4, false));
            }
            if (static_cast<s32>(ac->m_BakuFrame) >= 16) {
                pos = ac->m_BakuBombPos * ui::g_DispScale;
                ac->m_BakuBombSe =
                    snd::se::PlayPos("", "SE_BTL_CMN_Sp_Jikan_Bomb_Throw", pos.get_x(), pos.get_y(), pos.get_z(),
                                     snd::Fade(0.0f), 0.0f, 1.0f);
                ac->m_BakuPhase = SAC_BAKU_PHASE_THROW;
            }
            break;
        }
        case SAC_BAKU_SIDE_ENEMY: {
            if (!(ac->m_BakuFlags & SAC_BAKU_FLAG_STAND_IN)) {
                if (static_cast<s32>(ac->m_BakuPrevFrame) <= 25 && static_cast<s32>(ac->m_BakuFrame) >= 26) {
                    ac->m_BakuHeihoPos.set_y(0.0f);
                    ac->m_BakuHeihoVel.set_y(5.0f);
                }
                if (static_cast<s32>(ac->m_BakuFrame) >= 26) {
                    f32 time = pouch::g_PouchData->fieldTimeStep;
                    if (time > 0.0f) {
                        do {
                            f32 step = fminf(time, 1.0f);
                            f32 vel = ac->m_BakuHeihoVel.get_y();
                            f32 fall = step * vel;
                            ac->m_BakuHeihoPos.set_y(ac->m_BakuHeihoPos.get_y() + fall);
                            ac->m_BakuHeihoVel.set_y(vel - step);
                            time -= step;
                        } while (time > 0.0f);
                    }
                    if (static_cast<s32>(ac->m_BakuFrame) >= 31) {
                        ac->m_BakuBombSe = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Jikan_Bomb_Throw", pos.get_x(),
                                                            pos.get_y(), pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                        ac->m_BakuPhase = SAC_BAKU_PHASE_THROW;
                    }
                }
                for (s32 i = 0; i < UNIT_MAX; i++) {
                    BTLUNIT* unit = g_BattleWork->m_Units[i];
                    if (unit == nullptr || (unit->m_Attribute & unit::UNITATTR_Corpse)) {
                        continue;
                    }
                    s32 turn, power;
                    unit->getStatus(STATUS_DEAD, &turn, &power);
                    if (turn != 0 || unit->m_Belong != unit::BTL_BELONG_MONSTER || !unit->canAct()) {
                        continue;
                    }
                    if (ac->m_BakuFrame == 0.0f) {
                        unit->changePoseType(POSETYPE_TALK);
                    }
                    if (static_cast<s32>(ac->m_BakuPrevFrame) <= 25 && static_cast<s32>(ac->m_BakuFrame) >= 26) {
                        UNITPARTS* body = unit->findBodyParts();
                        bool isQueen = unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_QUEEN";
                        body->m_AnimeFlags = (body->m_AnimeFlags & ~unit::ANIME_FLAGS_TABLE_MASK) |
                                             disp::BTL_ANMFLG_CHANGE_TRG;
                        body->m_MotionSpeed = 1.0f;
                        if (isQueen && g_BattleWork->m_Units[i] != nullptr) {
                            UNITPARTS* head = g_BattleWork->m_Units[i]->getParts(2);
                            if (head != nullptr) {
                                head->changePoseCh(0, "N_Head_WaitA1", false);
                                head->changePoseCh(1, "N_Face_WaitA1", false);
                            }
                        }
                        if (!(unit->m_Attribute & (unit::UNITATTR_Ceil | unit::UNITATTR_Fly))) {
                            unit->m_Position = unit->m_HomePosition;
                        }
                    }
                    if (static_cast<s32>(ac->m_BakuPrevFrame) <= 25 && static_cast<s32>(ac->m_BakuFrame) >= 26 &&
                        !(unit->m_Attribute & (unit::UNITATTR_Ceil | unit::UNITATTR_Fly))) {
                        unit->m_Position = math::Vec3(unit->m_HomePosition.get_x(),
                                                      unit->m_HomePosition.get_y() + ac->m_BakuHeihoPos.get_y(),
                                                      unit->m_HomePosition.get_z());
                    }
                }
            } else {
                ac->m_BakuHeihoState = SAC_BAKU_HEIHO_THROW;
                if (static_cast<s32>(ac->m_BakuPrevFrame) <= 25 && static_cast<s32>(ac->m_BakuFrame) >= 26) {
                    ac->m_BakuHeihoVel.set_y(10.0f);
                }
                if (static_cast<s32>(ac->m_BakuFrame) >= 26) {
                    f32 time = pouch::g_PouchData->fieldTimeStep;
                    if (time > 0.0f) {
                        do {
                            f32 step = fminf(time, 1.0f);
                            f32 vel = ac->m_BakuHeihoVel.get_y();
                            f32 fall = step * vel;
                            ac->m_BakuHeihoPos.set_y(ac->m_BakuHeihoPos.get_y() + fall);
                            ac->m_BakuHeihoVel.set_y(vel - (step + step));
                            time -= step;
                        } while (time > 0.0f);
                    }
                    ac->m_BakuBombPos.set_y(ac->m_BakuHeihoPos.get_y() + 30.0f);
                    if (static_cast<s32>(ac->m_BakuFrame) >= 31) {
                        ac->m_BakuBombSe = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Jikan_Bomb_Throw", pos.get_x(),
                                                            pos.get_y(), pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                        ac->m_BakuPhase = SAC_BAKU_PHASE_THROW;
                    }
                }
            }
            break;
        }
        case SAC_BAKU_SIDE_AUDIENCE: {
            f32 speed = ac->m_BakuThrowTarget == SAC_BAKU_SIDE_ENEMY ? 2.0f : 1.0f;
            if (ac->m_BakuFlags & SAC_BAKU_FLAG_NO_AUDIENCE_THROWER) {
                ac->m_BakuPhase = SAC_BAKU_PHASE_NEW_HOLDER;
                return 0;
            }
            f32 hopStart = 26.0f / speed;
            f32 prevFrame = static_cast<f32>(static_cast<s32>(ac->m_BakuPrevFrame));
            f32 curFrame = static_cast<f32>(static_cast<s32>(ac->m_BakuFrame));
            if (prevFrame < hopStart && curFrame >= hopStart) {
                ac->m_BakuAudiencePos.set_y(0.0f);
                ac->m_BakuAudienceVel.set_y(10.0f);
            }
            if (static_cast<f32>(static_cast<s32>(ac->m_BakuFrame)) >= hopStart) {
                f32 time = pouch::g_PouchData->fieldTimeStep;
                if (time > 0.0f) {
                    do {
                        f32 step = fminf(time, 1.0f);
                        f32 vel = ac->m_BakuAudienceVel.get_y();
                        f32 fall = step * vel;
                        ac->m_BakuAudiencePos.set_y(ac->m_BakuAudiencePos.get_y() + fall);
                        ac->m_BakuAudienceVel.set_y(vel - (step + step));
                        time -= step;
                    } while (time > 0.0f);
                }
            }
            if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
                AudienceMember& member = g_BattleWork->m_Audience->m_Members[BAKU_BLACK_HEIHO_MEMBER];
                f32 y = ac->m_BakuAudiencePos.get_y() - 50.0f;
                member.m_Position.set_y(y);
                ac->m_BakuBombPos.set_y(y + 30.0f);
            } else {
                for (s32 i = 0; i < AUDIENCE_MAX + AUDIENCE_GUEST_MAX; i++) {
                    // FAKE: makes the compiler read g_BattleWork before the seat test, for every seat.
                    BattleWork* work = g_BattleWork;
                    FAKE_VALUE(work);
                    if (!IsThrowSeat(i)) {
                        continue;
                    }
                    AudienceMember& member = work->m_Audience->m_Members[i];
                    if ((member.m_Flags & AUDIENCE_FLAG_FREE_MASK) != MEMBER_IN_EVENT) {
                        continue;
                    }
                    member.m_Position = math::Vec3(member.m_HomePosition.get_x(),
                                                   member.m_HomePosition.get_y() + ac->m_BakuAudiencePos.get_y(),
                                                   member.m_HomePosition.get_z());
                    ac->m_BakuBombPos.set_y(member.m_HomePosition.get_y() + ac->m_BakuAudiencePos.get_y() + 20.0f);
                }
            }
            if (static_cast<f32>(static_cast<s32>(ac->m_BakuFrame)) > 30.0f / speed) {
                ac->m_BakuBombSe =
                    snd::se::PlayPos("", "SE_BTL_CMN_Sp_Jikan_Bomb_Throw", pos.get_x(), pos.get_y(), pos.get_z(),
                                     snd::Fade(0.0f), 0.0f, 1.0f);
                ac->m_BakuPhase = SAC_BAKU_PHASE_THROW;
            }
            break;
        }
        }
        ac->m_BakuPrevFrame = ac->m_BakuFrame;
        ac->m_BakuFrame += pouch::g_PouchData->fieldTimeStep;
        u32 trig = g_BtlPads[0].m_Trigger[0];
        if (trig & BTLPAD_X) {
            ac->m_BakuThrowTarget = ac->m_BakuButtons[2].m_Target;
        }
        if (trig & BTLPAD_B) {
            ac->m_BakuThrowTarget = ac->m_BakuButtons[1].m_Target;
        }
        if (trig & BTLPAD_A) {
            ac->m_BakuThrowTarget = ac->m_BakuButtons[0].m_Target;
        }
        break;
    }
    case SAC_BAKU_PHASE_THROW:
        switch (ac->m_BakuHolder) {
        case SAC_BAKU_SIDE_MARIO:
            ac->m_BakuBombFrom = math::Vec4(-125.0f, 30.0f, -30.0f, 0.0f);
            ac->m_BakuBombPos = ac->m_BakuBombFrom;
            bakuGameMarioSurpriseReset(mario, party);
            mario->changePose("M_C_1");
            break;
        case SAC_BAKU_SIDE_AUDIENCE:
            ac->m_BakuBombFrom = math::Vec4(0.0f, -20.0f, 150.0f, 0.0f);
            ac->m_BakuBombPos = math::Vec4(0.0f, -30.0f, 150.0f, 0.0f);
            bakuGameAudienceSurpriseReset();
            break;
        case SAC_BAKU_SIDE_ENEMY: {
            math::Vec4 enemyPos(data::GetParamData("SAC_BAKUGAME_BOMB_POSITION_ENEMY_X", 0)->m_Value + 0.0f,
                                data::GetParamData("SAC_BAKUGAME_BOMB_POSITION_ENEMY_Y", 0)->m_Value + 0.0f,
                                data::GetParamData("SAC_BAKUGAME_BOMB_POSITION_ENEMY_Z", 0)->m_Value + 0.0f, 0.0f);
            ac->m_BakuBombPos = enemyPos;
            ac->m_BakuBombFrom = enemyPos;
            if (ac->m_BakuFlags & SAC_BAKU_FLAG_STAND_IN) {
                math::Vec4 pos = ac->m_BakuHeihoPos;
                pos.set_y(pos.get_y() + 30.0f);
                pos.set_w(0.0f);
                ac->m_BakuBombPos._v = pos._v;
                ac->m_BakuBombFrom._v = pos._v;
            }
            bakuGameEnemySurpriseReset();
            break;
        }
        }
        switch (ac->m_BakuThrowTarget) {
        case SAC_BAKU_SIDE_MARIO:
            ac->m_BakuBombTo = math::Vec4(-125.0f, 0.0f, -30.0f, 0.0f);
            bakuGameMarioSurprise(mario, party);
            break;
        case SAC_BAKU_SIDE_AUDIENCE:
            ac->m_BakuBombTo = (ac->m_BakuFlags & SAC_BAKU_FLAG_NO_AUDIENCE_THROWER)
                                   ? math::Vec4(0.0f, -50.0f, 150.0f, 0.0f)
                                   : math::Vec4(0.0f, -30.0f, 150.0f, 0.0f);
            bakuGameAudienceSurprise();
            break;
        case SAC_BAKU_SIDE_ENEMY:
            ac->m_BakuBombTo =
                math::Vec4(data::GetParamData("SAC_BAKUGAME_BOMB_POSITION_ENEMY_X", 0)->m_Value + 0.0f,
                           data::GetParamData("SAC_BAKUGAME_BOMB_POSITION_ENEMY_Y", 0)->m_Value + 0.0f,
                           data::GetParamData("SAC_BAKUGAME_BOMB_POSITION_ENEMY_Z", 0)->m_Value + 0.0f, 0.0f);
            if (ac->m_BakuFlags & SAC_BAKU_FLAG_STAND_IN) {
                math::Vec4 to(0.0f, 0.0f, 0.0f, 0.0f);
                if (ac->m_BakuEnemyPos.get_x() == 0.0f && ac->m_BakuEnemyPos.get_y() == 0.0f &&
                    ac->m_BakuEnemyPos.get_z() == 0.0f) {
                    to = math::Vec4(data::GetParamData("SAC_BAKUGAME_BOMB_POSITION_HEIHO_X", 0)->m_Value + 0.0f,
                                    data::GetParamData("SAC_BAKUGAME_BOMB_POSITION_HEIHO_Y", 0)->m_Value + 0.0f,
                                    data::GetParamData("SAC_BAKUGAME_BOMB_POSITION_HEIHO_Z", 0)->m_Value + 0.0f, 0.0f);
                } else {
                    to = ac->m_BakuEnemyPos + to;
                }
                ac->m_BakuBombTo = to;
                ac->m_BakuBombTo.set_y(to.get_y() + 30.0f);
                ac->m_BakuBombTo.set_w(0.0f);
            }
            bakuGameEnemySurprise();
            break;
        }
        ac->m_BakuFrameTotal = 40;
        ac->m_BakuBombVel.set_y(((ac->m_BakuBombTo.get_y() - ac->m_BakuBombFrom.get_y()) * 2.0f + 800.0f) / 80.0f);
        ac->m_BakuPhase = SAC_BAKU_PHASE_FLY;
        ac->m_BakuPrevFrame = ac->m_BakuFrame;
        ac->m_BakuFrame = 40.0f;
        if (ac->m_BakuHolder == SAC_BAKU_SIDE_MARIO) {
            ac->m_BakuMarioFrom = math::Vec4(mario->m_Position._v);
            ac->m_BakuMarioFrom.set_w(0.0f);
            ac->m_BakuMarioTo = math::Vec4(mario->m_HomePosition._v);
            ac->m_BakuMarioTo.set_w(0.0f);
        }
        // fall through
    case SAC_BAKU_PHASE_FLY: {
        ac->m_BakuBombPos.set_x(IntplValue(ac->m_BakuBombFrom.get_x(), ac->m_BakuBombTo.get_x(), math::MOVE_TYPE_LINEAR,
                                           ac->m_BakuFrameTotal - static_cast<s32>(ac->m_BakuFrame),
                                           ac->m_BakuFrameTotal, false));
        ac->m_BakuBombPos.set_z(IntplValue(ac->m_BakuBombFrom.get_z(), ac->m_BakuBombTo.get_z(), math::MOVE_TYPE_LINEAR,
                                           ac->m_BakuFrameTotal - static_cast<s32>(ac->m_BakuFrame),
                                           ac->m_BakuFrameTotal, false));
        ac->m_BakuBombPos.set_w(0.0f);
        f32 time = pouch::g_PouchData->fieldTimeStep;
        if (time > 0.0f) {
            do {
                f32 step = fminf(time, 1.0f);
                f32 vel = ac->m_BakuBombVel.get_y();
                f32 fall = step * vel;
                ac->m_BakuBombPos.set_y(ac->m_BakuBombPos.get_y() + fall);
                ac->m_BakuBombVel.set_y(vel + step * -0.5f);
                time -= step;
            } while (time > 0.0f);
        }
        switch (ac->m_BakuHolder) {
        case SAC_BAKU_SIDE_MARIO: {
            s32 step = ac->m_BakuFrameTotal - static_cast<s32>(ac->m_BakuFrame);
            if (step == 20) {
                mario->changePose("M_W_1");
            }
            step = ac->m_BakuFrameTotal - static_cast<s32>(ac->m_BakuFrame);
            if (step >= 20 && step <= 34) {
                mario->m_Position = math::Vec3(
                    IntplValue(ac->m_BakuMarioFrom.get_x(), ac->m_BakuMarioTo.get_x(), math::MOVE_TYPE_LINEAR, step - 20, 14, false),
                    ac->m_BakuMarioFrom.get_y(),
                    IntplValue(ac->m_BakuMarioFrom.get_z(), ac->m_BakuMarioTo.get_z(), math::MOVE_TYPE_LINEAR,
                               ac->m_BakuFrameTotal - static_cast<s32>(ac->m_BakuFrame) - 20, 14, false));
            }
            if (ac->m_BakuFrameTotal - static_cast<s32>(ac->m_BakuFrame) >= 35) {
                UNITPARTS* body = mario->getBodyParts();
                body->m_AnimeFlags = (body->m_AnimeFlags & ~unit::ANIME_FLAGS_TABLE_MASK) |
                                     disp::BTL_ANMFLG_CHANGE_TRG;
                body->m_MotionSpeed = 1.0f;
            }
            break;
        }
        case SAC_BAKU_SIDE_AUDIENCE: {
            if (ac->m_BakuAudiencePos.get_y() != 0.0f) {
                f32 t = pouch::g_PouchData->fieldTimeStep;
                if (t > 0.0f) {
                    do {
                        f32 step = fminf(t, 1.0f);
                        f32 vel = ac->m_BakuAudienceVel.get_y();
                        f32 fall = step * vel;
                        ac->m_BakuAudiencePos.set_y(ac->m_BakuAudiencePos.get_y() + fall);
                        ac->m_BakuAudienceVel.set_y(vel - (step + step));
                        t -= step;
                    } while (t > 0.0f);
                }
            }
            if (ac->m_BakuAudiencePos.get_y() <= 0.0f) {
                ac->m_BakuAudiencePos.set_y(0.0f);
            }
            if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
                AudienceMember& member = g_BattleWork->m_Audience->m_Members[BAKU_BLACK_HEIHO_MEMBER];
                member.m_Position.set_y(ac->m_BakuAudiencePos.get_y() - 50.0f);
            } else {
                for (s32 i = 0; i < AUDIENCE_MAX + AUDIENCE_GUEST_MAX; i++) {
                    // FAKE: makes the compiler read g_BattleWork before the seat test, for every seat.
                    BattleWork* work = g_BattleWork;
                    FAKE_VALUE(work);
                    if (!IsThrowSeat(i)) {
                        continue;
                    }
                    AudienceMember& member = work->m_Audience->m_Members[i];
                    if ((member.m_Flags & AUDIENCE_FLAG_FREE_MASK) != MEMBER_IN_EVENT) {
                        continue;
                    }
                    member.m_Position = math::Vec3(member.m_HomePosition.get_x(),
                                                   member.m_HomePosition.get_y() + ac->m_BakuAudiencePos.get_y(),
                                                   member.m_HomePosition.get_z());
                }
            }
            break;
        }
        case SAC_BAKU_SIDE_ENEMY: {
            if (ac->m_BakuHeihoPos.get_y() != 0.0f) {
                f32 t = pouch::g_PouchData->fieldTimeStep;
                if (t > 0.0f) {
                    do {
                        f32 step = fminf(t, 1.0f);
                        f32 vel = ac->m_BakuHeihoVel.get_y();
                        f32 fall = step * vel;
                        ac->m_BakuHeihoPos.set_y(ac->m_BakuHeihoPos.get_y() + fall);
                        ac->m_BakuHeihoVel.set_y(vel - step);
                        t -= step;
                    } while (t > 0.0f);
                }
            }
            if (ac->m_BakuHeihoPos.get_y() < 0.0f) {
                ac->m_BakuHeihoPos.set_y(0.0f);
            }
            if (ac->m_BakuFlags & SAC_BAKU_FLAG_STAND_IN) {
                ac->m_BakuHeihoState = SAC_BAKU_HEIHO_THROW;
                if (ac->m_BakuHeihoPos.get_y() != 0.0f) {
                    f32 t = pouch::g_PouchData->fieldTimeStep;
                    if (t > 0.0f) {
                        do {
                            f32 step = fminf(t, 1.0f);
                            f32 vel = ac->m_BakuHeihoVel.get_y();
                            f32 fall = step * vel;
                            ac->m_BakuHeihoPos.set_y(ac->m_BakuHeihoPos.get_y() + fall);
                            ac->m_BakuHeihoVel.set_y(vel - (step + step));
                            t -= step;
                        } while (t > 0.0f);
                    }
                }
                if (ac->m_BakuHeihoPos.get_y() <= 0.0f) {
                    ac->m_BakuHeihoPos.set_y(0.0f);
                    ac->m_BakuHeihoState = SAC_BAKU_HEIHO_STAND;
                }
            } else {
                for (s32 i = 0; i < UNIT_MAX; i++) {
                    BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                    if (unit != nullptr && unit->m_Belong == unit::BTL_BELONG_MONSTER && unit->canAct() &&
                        !(unit->m_Attribute & unit::UNITATTR_Corpse)) {
                        s32 turn, power;
                        unit->getStatus(STATUS_DEAD, &turn, &power);
                        if (turn == 0 && !(unit->m_Attribute & (unit::UNITATTR_Ceil | unit::UNITATTR_Fly))) {
                            unit->m_Position = math::Vec3(unit->m_HomePosition.get_x(),
                                                          unit->m_HomePosition.get_y() + ac->m_BakuHeihoPos.get_y(),
                                                          unit->m_HomePosition.get_z());
                        }
                    }
                }
            }
            break;
        }
        }
        ac->m_BakuPrevFrame = ac->m_BakuFrame;
        ac->m_BakuFrame -= pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_BakuFrame) < 0) {
            ac->m_BakuPhase = SAC_BAKU_PHASE_NEW_HOLDER;
            ac->m_BakuHolder = ac->m_BakuThrowTarget;
            ac->m_BakuBombPos = ac->m_BakuBombTo;
            ac->m_BakuBombPos.set_w(0.0f);
            ShakeCameraH(ac->m_BakuBombScale, 10, 10.0f);
            f32 scale = ui::g_DispScale;
            math::Vec4 bombPos = ac->m_BakuBombPos;
            if (!snd::g_Manager->GetVoiceHandle("SE_BTL_CMN_Sp_Jikan_Bomb_Landing").isValid()) {
                math::Vec4 sePos = bombPos * scale;
                snd::se::PlayPos("SE_BTL_CMN_Sp_Jikan_Bomb_Landing", "SE_BTL_CMN_Sp_Jikan_Bomb_Landing", sePos.get_x(),
                                 sePos.get_y(), sePos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
            }
            if (ac->m_BakuFuseSe.isValid()) {
                snd::se::Stop(ac->m_BakuFuseSe, snd::Fade(0.0f));
            }
        }
        break;
    }
    case SAC_BAKU_PHASE_NEW_HOLDER:
        // A new round: the buttons' gauges fill again.
        ac->m_BakuPhase = SAC_BAKU_PHASE_HOLD_START;
        ac->m_BakuButtons[0].m_Hp = 100.0f;
        ac->m_BakuButtons[1].m_Hp = 100.0f;
        ac->m_BakuButtons[2].m_Hp = 100.0f;
        if (ac->m_BakuHolder == SAC_BAKU_SIDE_ENEMY) {
            if (ac->m_BakuFlags & SAC_BAKU_FLAG_STAND_IN) {
                ac->m_BakuHeihoState = SAC_BAKU_HEIHO_HOLD;
            }
        } else if (ac->m_BakuHolder == SAC_BAKU_SIDE_AUDIENCE) {
            if (ac->m_BakuFlags & SAC_BAKU_FLAG_STAND_IN) {
                ac->m_BakuHeihoState = SAC_BAKU_HEIHO_HOLD;
            }
        }
        break;
    case SAC_BAKU_PHASE_EXPLODE: {
        // The blast.
        math::Vec3 pos((ac->m_BakuBombPos * ui::g_DispScale)._v);
        effect::Entry(g_BattleWork->m_EffectManager, "bomb", "Eff_chBOMB_BTL_Bakuhatu_Hit", pos, 1.0f,
                      math::Vec3(0.0f, 0.0f, 0.0f));
        ShakeCameraH(ac->m_BakuBombScale, 30, 30.0f);
        snd::se::PlayPos("", "SE_BTL_CMN_Sp_Jikan_Bomb_Explosion", pos.get_x(), pos.get_y(), pos.get_z(),
                         snd::Fade(0.0f), 0.0f, 1.0f);
        if (ac->m_BakuGaugeSe.isValid()) {
            snd::se::Stop(ac->m_BakuGaugeSe, snd::Fade(0.0f));
        }
        if (ac->m_BakuFuseSe.isValid()) {
            snd::se::Stop(ac->m_BakuFuseSe, snd::Fade(0.0f));
        }
        ac->m_BakuPhase = SAC_BAKU_PHASE_END;
        // The audience goes back under the system's control; the throwing seats sit back down.
        for (s32 i = 0; i < AUDIENCE_MAX + AUDIENCE_GUEST_MAX; i++) {
            g_BattleWork->m_Audience->m_Members[i].m_Flags &= ~audience::BATTLE_AUDIENCE_FLAG_EVTCTRL;
            if (IsThrowSeat(i)) {
                g_BattleWork->m_Audience->m_Members[i].m_Position =
                    g_BattleWork->m_Audience->m_Members[i].m_HomePosition;
            }
        }
        goto hop;
    }
    default:
        break;
    hop:
        {
            // Mario's side holds the bomb: Mario and the partner hop now and then (one chance in
            // 80 each frame while the game runs).
            f32 time = pouch::g_PouchData->fieldTimeStep;
            while (time > 0.0f) {
                if (ac->m_BakuHolder == SAC_BAKU_SIDE_MARIO) {
                    mario->m_FaceDirection = -1;
                }
                f32 step = fminf(time, 1.0f);
                HopUnit(ac, mario, ac->m_BakuMarioVel, step);
                if (bakuGamePartyExist(party)) {
                    HopUnit(ac, party, ac->m_BakuPartyVel, step);
                }
                time -= step;
            }
            break;
        }
    }

    // The bomb's sound follows it.
    if (ac->m_BakuBombSe.isValid()) {
        math::Vec4 sePos = ac->m_BakuBombPos * ui::g_DispScale;
        snd::se::SetPos(ac->m_BakuBombSe, sePos.get_x(), sePos.get_y(), sePos.get_z());
    }
    return 0;
}

}  // namespace sac

}  // namespace btl
}  // namespace wld
