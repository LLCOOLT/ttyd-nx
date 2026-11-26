// The script namespace `player`: Mario on the field (what he may do, his hammer, damage, game
// over and the side being played).

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <numeric>
#include <string_view>
#include <vector>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/models/default_obj.h"
#include "gfx/script_targets.h"
#include "math/vector.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "ui/hud/hud.h"
#include "wld/chr/pera_calculator.h"
#include "wld/chr/handle.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/player/handle.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/state.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/res.h"

using wld::fld::player::GetMario;
using wld::fld::player::Player;

#define HIDDEN __attribute__((visibility("hidden")))

// The entry of wld::chr::s_jumpData named `name`, or null.
static const wld::chr::JumpData* FindJumpData(const char* name) {
    const wld::chr::JumpData* data = static_cast<const wld::chr::JumpData*>(
        g_Wld->m_ChrData.getAs<wld::res::ResElf>()->getSymbol("wld::chr::s_jumpData"));
    if (data != nullptr) {
        for (;; data++) {
            if (data->name == nullptr) {
                data = nullptr;
                break;
            }
            if (std::strcmp(data->name, name) == 0) {
                break;
            }
        }
    }
    return data;
}

// Whether no recovery position can be taken at `pos` (0x710064b780; not decompiled).
bool CheckRecoverPos(math::Vec3 pos);

// Whether `pos` gives the player no recovery position: tested only while a fall is counted or in
// the slit or roll mode.
static bool IsNoRecoverPos(Player* player, const math::Vec3& pos) {
    if (player->isCountedFall() || player->m_Pera->m_Type == wld::chr::PERA_SLIT ||
        player->isState(wld::fld::player::STATE_SLIT_MODE_START) ||
        player->isState(wld::fld::player::STATE_SLIT_MODE_END) || player->m_Pera->m_Type == wld::chr::PERA_ROLL ||
        player->isState(wld::fld::player::STATE_ROLL_MODE_START) ||
        player->isState(wld::fld::player::STATE_ROLL_MODE_END)) {
        return CheckRecoverPos(pos);
    }
    return false;
}

// The stop and wait of the player (the names of the code after the natives are not known
// except _StopPlayer's).
void StopPlayer(as::Context* context, const char* name, bool wait_ground, bool no_move, s32 pri, bool wait_state,
                bool no_hit, bool keepui, bool auto_fall, bool ride_off, bool no_reset);  // 0x710064abc0
void StopWaitPlayer(as::Context* context, const char* name, bool wait_ground, bool no_move, s32 pri,
                    bool wait_state, bool no_hit, bool auto_fall, bool ride_off, bool stay_anim);  // 0x710064a030
bool WeakStopWaitPlayer(const as::string& name, bool wait_ground, bool no_move, s32 pri, bool wait_state,
                        bool no_hit, bool keepui, bool auto_fall);  // 0x710063efc0

static bool IsStopRequest() {
    return GetMario()->m_StopWait->request;
}

static void CancelStopWaitLanding() {
    GetMario()->m_StopWait->flags &= ~wld::fld::player::STOP_WAIT_LANDING;
    as::Context::current()->done();
}

static void SetNextNoWaitAccess() {
    GetMario()->m_StopWait->nextNoWaitAccess = true;
}

static void ResetSystemCtrl() {
    GetMario()->m_SystemCtrl->type = wld::fld::player::SYSTEM_CTRL_NONE;
    as::Context::current()->done();
}

static f32 GetSleepMsec() {
    as::Context::current()->done();
    return wld::fld::player::g_Manager->m_SleepMsec;
}

static void DisableGameOver() {
    GetMario()->m_DisableGameOver = true;
    as::Context::current()->done();
}

static void EnableGameOver() {
    GetMario()->m_DisableGameOver = false;
    as::Context::current()->done();
}

static void ResetGameOver() {
    Player* mario = GetMario();
    mario->m_GameOver = false;
    mario->m_StatusFlags &= ~wld::chr::STATUS_NO_CTRL;
    as::Context::current()->done();
}

static void GameOver() {
    GetMario()->m_GameOver = true;
    as::Context::current()->done();
}

static void EnableKeepStar() {
    GetMario()->m_StopWait->keepStar = true;
    as::Context::current()->done();
}

static bool IsGround() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return (mario->m_StatusFlags & wld::chr::STATUS_GROUND) != 0;
}

static void EnableHammerSE() {
    GetMario()->m_HammerSE = true;
    as::Context::current()->done();
}

static void DisableHammerSE() {
    GetMario()->m_HammerSE = false;
    as::Context::current()->done();
}

static void EnableHammerEffect() {
    GetMario()->m_HammerEffect = true;
    as::Context::current()->done();
}

static void DisableHammerEffect() {
    GetMario()->m_HammerEffect = false;
    as::Context::current()->done();
}

static void SetHammerEffectScale(f32 scale) {
    GetMario()->m_HammerEffectScale = scale;
    as::Context::current()->done();
}

static void ResetHammerEffectScale() {
    GetMario()->m_HammerEffectScale = 1.0f;
    as::Context::current()->done();
}

static void DisableMoveStickX(bool disable) {
    GetMario()->setDisableMoveStickX(disable);
    as::Context::current()->done();
}

static void DisableMoveStickY(bool disable) {
    GetMario()->setDisableMoveStickY(disable);
    as::Context::current()->done();
}

static bool IsDisableMoveStickX() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isDisableMoveStickX();
}

static bool IsDisableMoveStickY() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isDisableMoveStickY();
}

static void LockHammerDir(f32 dir) {
    Player* mario = GetMario();
    mario->m_LockHammerDir = true;
    mario->m_HammerDir = dir;
    as::Context::current()->done();
}

static void UnlockHammerDir() {
    GetMario()->m_LockHammerDir = false;
    as::Context::current()->done();
}

static void LockConfettiDir(f32 dir) {
    Player* mario = GetMario();
    mario->m_LockConfettiDir = true;
    mario->m_ConfettiDir = dir;
    as::Context::current()->done();
}

static void UnlockConfettiDir() {
    GetMario()->m_LockConfettiDir = false;
    as::Context::current()->done();
}

static void DisableJump(bool disable) {
    GetMario()->setDisableJump(disable);
    as::Context::current()->done();
}

static void DisableAccess(bool disable) {
    GetMario()->setDisableAccess(disable);
    as::Context::current()->done();
}

static void DisableWalk(bool disable) {
    GetMario()->setDisableWalk(disable);
    as::Context::current()->done();
}

static void DisableHammer(bool disable) {
    GetMario()->setDisableHammer(disable);
    as::Context::current()->done();
}

static void DisableMenu(bool disable, bool with_shortcut, bool release_timer_equip) {
    GetMario()->setDisableMenu(disable, with_shortcut);
    as::Context::current()->done();
}

static void DisableMenuForParty(bool disable) {
    GetMario()->setDisableMenuForParty(disable);
    as::Context::current()->done();
}

static void ForceEnableHelp(bool enabled) {
    GetMario()->setForceEnableHelp(enabled);
    as::Context::current()->done();
}

static void EnableMenuStopSE(bool enabled) {
    GetMario()->setMenuStopSE(enabled);
    as::Context::current()->done();
}

static void EnableShortcutStopSE(bool enabled) {
    GetMario()->setShortcutStopSE(enabled);
    as::Context::current()->done();
}

static void DisableCallParty(bool disable) {
    GetMario()->setDisableCallParty(disable);
    as::Context::current()->done();
}

static void DisableSysAnime(bool disable) {
    GetMario()->setDisableSysAnime(disable);
    as::Context::current()->done();
}

static void DisableFollowItem() {
    GetMario()->m_DisableFollowItem = true;
    as::Context::current()->done();
}

static void EnableFollowItem() {
    GetMario()->m_DisableFollowItem = false;
    as::Context::current()->done();
}

static void StarRequest() {
    GetMario()->m_StarRequest = true;
    as::Context::current()->done();
}

static bool IsStar() {
    as::Context::current()->done();
    return GetMario()->isStar();
}

static bool IsBlink() {
    as::Context::current()->done();
    return GetMario()->m_Blink.enabled;
}

static s32 GetDamageType() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_DamageType;
}

static void DamageOnlyHP(s32 damage, bool hpLimit1) {
    GetMario()->damageOnlyHP(damage, hpLimit1);
    as::Context::current()->done();
}

static bool IsSystemCtrlTypeDamage() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_SystemCtrl->type == wld::fld::player::SYSTEM_CTRL_DAMAGE;
}

static bool EventFlgCheck(u32 flg) {
    as::Context::current()->done();
    return (GetMario()->m_Flags->event & flg) != 0;
}

static void EventOn(u32 flg) {
    GetMario()->m_Flags->event |= flg;
    as::Context::current()->done();
}

static void EventOff(u32 flg) {
    GetMario()->m_Flags->event &= ~flg;
    as::Context::current()->done();
}

static f32 GetWalkSpeed() {
    f32 speed = GetMario()->getWalkSpeed();
    as::Context::current()->done();
    return speed * 0.5f;
}

static f32 GetRunSpeed() {
    f32 speed = GetMario()->getRunSpeed();
    as::Context::current()->done();
    return speed * 0.5f;
}

static void SetMovePowerY(f32 y) {
    GetMario()->m_MovePowerY = y;
    as::Context::current()->done();
}

static void SetStickMoveScale(f32 scale) {
    GetMario()->m_StickMoveScale = scale;
    as::Context::current()->done();
}

static void SetDisableMoveX(bool negative, bool positive) {
    GetMario()->setDisableMoveX(negative, positive);
    as::Context::current()->done();
}

static void NoStickUp_ForCameraFlip() {
    GetMario()->m_NoStickUpAngle = 20.0f;
    as::Context::current()->done();
}

static void SetCheckToHitMapSide(bool enable) {
    GetMario()->setCheckToHitMapSide(enable);
    as::Context::current()->done();
}

static void SetCheckToHitMapLower(bool enable) {
    GetMario()->setCheckToHitMapLower(enable);
    as::Context::current()->done();
}

static bool IsStay() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    s32 state = mario->m_StateManager->m_Current->m_Id;
    as::Context::current()->done();
    return state == wld::fld::player::STATE_STAY;
}

static bool IsKaitenHammerStart() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    s32 state = mario->m_StateManager->m_Current->m_Id;
    as::Context::current()->done();
    return state == wld::fld::player::STATE_KAITEN_HAMMER_START;
}

static bool IsKaitenHammerSwing() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    s32 state = mario->m_StateManager->m_Current->m_Id;
    as::Context::current()->done();
    return state == wld::fld::player::STATE_KAITEN_HAMMER_SWING;
}

static void OutsideFlgNoEncountOff() {
    if (Player* mario = GetMario()) {
        mario->m_Flags->outside &= ~wld::fld::player::OUTSIDE_NO_ENCOUNT;
    }
    as::Context::current()->done();
}

static void OutsideFlgNoEncountOn() {
    if (Player* mario = GetMario()) {
        mario->m_Flags->outside |= wld::fld::player::OUTSIDE_NO_ENCOUNT;
    }
    as::Context::current()->done();
}

static void OutsideFlgNoTouchItemOff() {
    if (Player* mario = GetMario()) {
        mario->m_Flags->outside &= ~wld::fld::player::OUTSIDE_NO_TOUCH_ITEM;
    }
    as::Context::current()->done();
}

static void OutsideFlgNoTouchItemOn() {
    if (Player* mario = GetMario()) {
        mario->m_Flags->outside |= wld::fld::player::OUTSIDE_NO_TOUCH_ITEM;
    }
    as::Context::current()->done();
}

static void UsePushAnime(bool pushanime) {
    GetMario()->setUsePushAnime(pushanime);
    as::Context::current()->done();
}

static void SetDisablePinchAnim(bool disable) {
    GetMario()->m_DisablePinchAnim = disable;
}

static void EnableHipAttack() {
    GetMario()->m_StatusFlags &= ~wld::chr::STATUS_NO_HIP_ATTACK;
    as::Context::current()->done();
}

static void DisableHipAttack() {
    GetMario()->m_StatusFlags |= wld::chr::STATUS_NO_HIP_ATTACK;
    as::Context::current()->done();
}

static bool IsPartyNoFollowArea() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_PartyNoFollowArea;
}

static bool IsPartyForceRecoverArea() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_PartyForceRecoverArea;
}

static math::Vec3 GetPartyNoFollowWarpPos() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_PartyNoFollowWarpPos;
}

static math::Vec3 GetPartyForceRecoverWarpPos() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_PartyForceRecoverWarpPos;
}

static void PlayStampSE() {
    GetMario()->playStampSE();
    as::Context::current()->done();
}

// An empty string the unit constructs at start-up; nothing reads it.
static as::string s_Empty("");

// Script constants (registered by address).
static const s32 ACTION_JUMP = 1;
static const s32 ACTION_HAMMER = 2;
static const s32 ACTION_OTOTO = 4;
static const s32 ACTION_AWAWA = 8;
static const s32 ACTION_FIRST_ATTACK = 256;
static const s32 ACTION_MENU = 128;
static const s32 ACTION_VIVIAN_HIDE = 512;
static const s32 ACTION_KOURA_ATTACK = 2048;
static const s32 ACTION_KOURA_ATTACK_HOLD = 4096;
static const s32 ACTION_KOURA_ATTACK_RET = 8192;
static const s32 ACTION_CLOUDA_WIND = 16384;
static const s32 ACTION_BARREL_MOVE = 32768;
static const s32 ACTION_YOSHI_RIDE_FALL = 65536;
static const s32 EVENT_ENTER = 2;
static const s32 EVENT_EXIT = 4;
static const s32 EVENT_TALK = 8;
static const s32 EVENT_EVENT = 16;
static const s32 EVENT_ITEMGET = 128;
static const s32 EVENT_NO_CINEMA = 256;
static const s32 EVENT_CAMERA_NO_FOLLOW = 512;
static const s32 EVENT_BATTLE = 1024;
static const s32 EVENT_CAMERA_NO_SHIFT = 2048;
static const s32 EVENT_STEALTH = 4096;
static const s32 EVENT_FIELD_STOP = 8192;
static const s32 EVENT_NO_JUMP = 65536;
static const s32 EVENT_SET_DAMAGE_PARAM = 1048576;
static const s32 EVENT_SET_DAMAGE_PARAM_REQUEST = 2097152;
static const s32 EVENT_NG_FALL_JUMP = 4194304;
static const s32 EVENT_BATTLE_NO_MUTEKI = 8388608;
static const s32 EVENT_FORCE_CINEMA = 33554432;
static const s32 EVENT_PARTY_COMMAND = 67108864;
static const s32 EVENT_PARTY_CHANGE = 134217728;
static const s32 StopPriority_System = 70;
static const s32 StopPriority_Event = 100;
static const s32 StopPriority_MapLink = 200;
static const s32 StopPriority_Stealth = 300;
static const s32 StopPriority_ItemGet = 400;
static const s32 StopPriority_Pepalyze = 600;
static const s32 StopPriority_Encount = 1024;
static const s32 StopPriority_Damage = 2048;
static const s32 DamageType_Yoko = 1;
static const s32 DamageType_EnemyToge = 2;
static const s32 DamageType_EnemyYokoToge = 3;
static const s32 DamageType_Toge = 4;
static const s32 DamageType_YokoToge = 5;
static const s32 DamageType_Electric = 9;
static const s32 DamageType_Fire = 6;
static const s32 DamageType_Water = 7;
static const s32 DamageType_Fall = 8;
static const s32 DamageType_EnemyFire = 10;
static const s32 StickState_Stay = 0;
static const s32 StickState_Walk = 1;
static const s32 StickState_Run = 2;

static bool IsStop() {
    bool stop = GetMario()->m_StopWait->isStop();
    as::Context::current()->done();
    return stop;
}

static void SetStealth(bool stealth) {
    Player* mario = GetMario();
    if (mario->m_StopWait->isStop()) {
        mario->m_Flags->event = (mario->m_Flags->event & ~EVENT_STEALTH) | (stealth ? EVENT_STEALTH : 0);
    }
    as::Context::current()->done();
}

static void HammerKeep(bool keep) {
    wld::fld::player::StopWait* stop = GetMario()->m_StopWait;
    stop->keepFlags = (stop->keepFlags & ~wld::fld::player::STOP_KEEP_HAMMER) |
                      (keep ? wld::fld::player::STOP_KEEP_HAMMER : 0);
    as::Context::current()->done();
}

static bool ActionFlgCheck(s32 flg) {
    Player* mario = GetMario();
    bool set = mario != nullptr && (mario->m_Flags->action & flg) != 0;
    as::Context::current()->done();
    return set;
}

static void SetActionFlg(s32 flg, bool set) {
    if (Player* mario = GetMario()) {
        wld::fld::player::Flags* flags = mario->m_Flags;
        flags->action = !set ? flags->action & ~flg : flags->action | flg;
    }
    as::Context::current()->done();
}

static wld::chr::ChrHandle GetDamageChr() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_DamageChr;
}

static void SetRecoverPos(const math::Vec3& pos) {
    as::Context::current()->done();
    GetMario()->m_RecoverPos = pos;
}

static bool IsBackGround() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_Pera->m_Type == wld::chr::PERA_BACKGROUND;
}

static bool IsDotMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_Pera->m_Type == wld::chr::PERA_DOT;
}

static void RequestEntryNormalMode() {
    as::Context::current()->done();
    pouch::g_PouchData->entryMode = 0;
}

static void RequestMarioSide() {
    as::Context::current()->done();
    pouch::g_PouchData->requestSide = pouch::SIDE_MARIO;
}

static void RequestPeachSide() {
    as::Context::current()->done();
    pouch::g_PouchData->requestSide = pouch::SIDE_PEACH;
}

static void RequestKoopaSide() {
    as::Context::current()->done();
    pouch::g_PouchData->requestSide = pouch::SIDE_KOOPA;
}

static bool IsMarioSide() {
    as::Context::current()->done();
    return pouch::g_PouchData->side == pouch::SIDE_MARIO;
}

static bool IsPeachSide() {
    as::Context::current()->done();
    return pouch::g_PouchData->side == pouch::SIDE_PEACH;
}

static bool IsKoopaSide() {
    as::Context::current()->done();
    return pouch::g_PouchData->side == pouch::SIDE_KOOPA;
}

static bool IsKaitenHammer() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    s32 state = mario->m_StateManager->m_Current->m_Id;
    as::Context::current()->done();
    return state == wld::fld::player::STATE_KAITEN_HAMMER_START || state == wld::fld::player::STATE_KAITEN_HAMMER_SWING;
}

static bool IsPartyAbility() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    as::Context::current()->done();
    return mario->m_StateManager->m_Current->m_Id == wld::fld::player::STATE_PARTY_ABILITY;
}

static math::Vec3 GetRecoverPos() {
    as::Context::current()->done();
    return GetMario()->getRecoverPos();
}

static bool IsEnableCallPartyHint() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isEnableCallPartyHint();
}

static void SetKoopa2DMode(s32 mode) {
    as::Context::current()->done();
    GetMario()->setKoopa2DMode(mode);
}

static s32 GetKoopa2DLevel() {
    as::Context::current()->done();
    return std::max(GetMario()->getKoopa2DLevel(), 0);
}

static void SetPeachSizeNormal() {
    as::Context::current()->done();
    if (pouch::g_PouchData->side == pouch::SIDE_PEACH) {
        GetMario()->setPeachSizeNormal();
    }
}

static void SetPeachSizeBig() {
    as::Context::current()->done();
    if (pouch::g_PouchData->side == pouch::SIDE_PEACH) {
        GetMario()->setPeachSizeBig();
    }
}

static void SetPeachSizeSmall() {
    as::Context::current()->done();
    if (pouch::g_PouchData->side == pouch::SIDE_PEACH) {
        GetMario()->setPeachSizeSmall();
    }
}

static void ApplyYoshiColor() {
    if (Player* mario = GetMario()) {
        mario->applyYoshiColor();
    }
    as::Context::current()->done();
}

// FAKE: natives not decompiled yet, declared for their registration records.
static void CustomStop(const as::string& stop_name, bool wait, bool keepui, bool wait_ground, bool no_move, s32 pri,
                       bool wait_state, bool no_hit, bool auto_fall, bool ride_off, bool stay_anim, bool no_reset) {
    as::Context* context = as::Context::current();
    const char* name = stop_name.c_str();
    if (wait) {
        StopWaitPlayer(context, name, wait_ground, no_move, pri, wait_state, no_hit, auto_fall, ride_off, stay_anim);
    } else {
        StopPlayer(context, name, wait_ground, no_move, pri, wait_state, no_hit, keepui, auto_fall, ride_off, no_reset);
    }
}
static void CustomStopNoResetPlayer(const as::string& stop_name, bool wait, bool keepui, bool wait_ground, bool no_move,
                                    s32 pri, bool wait_state, bool no_hit, bool auto_fall, bool ride_off,
                                    bool stay_anim) {
    as::Context* context = as::Context::current();
    const char* name = stop_name.c_str();
    if (wait) {
        StopWaitPlayer(context, name, wait_ground, no_move, pri, wait_state, no_hit, auto_fall, ride_off, stay_anim);
    } else {
        StopPlayer(context, name, wait_ground, no_move, pri, wait_state, no_hit, keepui, auto_fall, ride_off, true);
    }
}
static void Stop(const as::string& stop_name) {
    StopPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, false, true, true,
               false);
}
static void StopNoResetPlayer(const as::string& stop_name) {
    StopPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, false, true, true,
               true);
}
static void StopNoCancelParty(const as::string& stop_name) {
    StopPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, false, true, false,
               false);
}
static void StopNoCancelPartyNoResetPlayer(const as::string& stop_name) {
    StopPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, false, true, false,
               true);
}
static void StopWait(const as::string& stop_name) {
    StopWaitPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, true, true,
                   true);
}
static void StopWaitNoCancelParty(const as::string& stop_name) {
    StopWaitPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, true, false,
                   true);
}
static bool WeakStopWait(const as::string& stop_name, bool wait_ground, bool no_move, s32 pri, bool wait_state,
                         bool no_hit, bool auto_fall) {
    return WeakStopWaitPlayer(stop_name, wait_ground, no_move, pri, wait_state, no_hit, false, auto_fall);
}
static void StopKeepUI(const as::string& stop_name) {
    StopPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, true, true, true,
               false);
}
static void StopKeepUINoResetPlayer(const as::string& stop_name) {
    StopPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, true, true, true,
               true);
}
static void StopWaitKeepUI(const as::string& stop_name) {
    StopWaitPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, true, true,
                   true);
}
static bool WeakStopWaitKeepUI(const as::string& stop_name, bool wait_ground, bool no_move, s32 pri, bool wait_state,
                               bool no_hit, bool auto_fall) {
    return WeakStopWaitPlayer(stop_name, wait_ground, no_move, pri, wait_state, no_hit, true, auto_fall);
}
static as::string GetStopName() {
    wld::fld::player::StopWait* stop = GetMario()->m_StopWait;
    bool is_stop = stop->isStop();
    as::string name(stop->name.c_str());
    as::Context::current()->done();
    if (is_stop) {
        return name;
    }
    return as::string("");
}
static as::string GetStopRequestName() {
    wld::fld::player::StopWait* stop = GetMario()->m_StopWait;
    bool request = stop->request;
    as::string name(stop->name.c_str());
    as::Context::current()->done();
    if (request) {
        return name;
    }
    return as::string("");
}

static bool IsRestart(const as::string& stop_name) {
    Player* mario = GetMario();
    const char* name = stop_name.c_str();
    wld::fld::player::StopWait* stop = mario->m_StopWait;
    std::string_view view(name);
    if (std::string_view(stop->name) != view) {
        return false;
    }
    if (stop->isStop() || stop->request) {
        return true;
    }
    return false;
}
static void Restart(const as::string& stop_name, bool return_status_flg) {
    as::Context* context = as::Context::current();
    if (Player* mario = GetMario()) {
        const char* name = stop_name.c_str();
        if (*name == '\0') {
            name = as::Context::current()->m_Name;
        }
        mario->m_StopWait->restart(mario, name, return_status_flg);
    }
    context->done();
}
static void AutoRestart(const as::string& stop_name, as::ContextHandle handle) {
    if (handle.get() == nullptr) {
        handle = as::ContextHandle(as::Context::current());
    }
    Player* mario = GetMario();
    const char* name = stop_name.c_str();
    if (*name == '\0') {
        name = as::Context::current()->m_Name;
    }
    std::vector<wld::fld::player::StopRestart>& restarts = mario->m_StopWait->restarts;
    std::string_view view(name);
    for (std::vector<wld::fld::player::StopRestart>::iterator it = restarts.begin(), end = restarts.end();
         it != end; ++it) {
        if (it->name == view) {
            it->context = as::ContextHandle(handle.get());
            it->mode = wld::fld::player::STOP_RESTART_AUTO;
        }
    }
    as::Context::current()->done();
}
static bool IsEnableReaction() {
    as::Context::current()->done();
    if (!GetMario()->canAct()) {
        return false;
    }
    if (ui::hud::g_WinWork.flags & ui::hud::WIN_HIDDEN) {
        return true;
    }
    s32 timer = ui::hud::g_WinWork.openTimer;
    if (timer != 0 && timer < 200) {
        return false;
    }
    return !ui::hud::g_WinWork.openRequested;
}
static bool IsPinch() {
    as::Context::current()->done();
    if (GetMario()->m_StatusFlags & wld::chr::STATUS_NO_PINCH) {
        return false;
    }
    s16 hp = pouch::g_PouchData->hp;
    s16 maxHp = pouch::g_PouchData->maxHp;
    return hp < 6 && hp < maxHp;
}

HIDDEN bool CheckFreeSpace();
static void SetGameOverFunc(const as::string& func_name) {
    Player* mario = GetMario();
    as::string decl;
    decl = "void ";
    decl += func_name;
    decl += "()";
    mario->m_GameOverFunc = decl.c_str();
    as::Context::current()->done();
}
static void EnableSilhouette() {
    GetMario()->m_StopWait->silhouette = true;
    gfx::filters::Silhouette* silhouette = g_Wld->m_GfxObj->m_PlayerSilhouette;
    // Shown again: the silhouette fades in (as gfx::SetPlayerSilhouetteVisibility does).
    if ((silhouette->m_HideFlags & 7) != 0) {
        silhouette->m_FadeAlpha = 1.0f;
        silhouette->m_FadeTime = 0.0f;
        silhouette->m_FadeElapsed = 0.0f;
        silhouette->m_FadeState = 2;
    }
    silhouette->setHiddenByScript(false);
    as::Context::current()->done();
}

static void DisableSilhouette() {
    GetMario()->m_StopWait->silhouette = false;
    g_Wld->m_GfxObj->m_PlayerSilhouette->setHiddenByScript(true);
    as::Context::current()->done();
}

HIDDEN void Fall(const as::string&, const as::string&, f32, bool);
static void ChangeJumpParamOnce(const as::string& jump_name) {
    Player* mario = GetMario();
    const char* name = jump_name.c_str();
    mario->m_JumpData = FindJumpData(name);
    mario->m_JumpDataOnce = true;
    as::Context::current()->done();
}
static void Jump() {
    GetMario()->m_StateManager->change(wld::fld::player::STATE_JUMP);
    as::Context::current()->done();
}
static void JumpRollLow() {
    Player* mario = GetMario();
    mario->m_JumpData = FindJumpData("mario_rollmode_b");
    mario->m_JumpDataOnce = true;
    mario->m_StateManager->change(wld::fld::player::STATE_JUMP);
    as::Context::current()->done();
}
static void JumpStandJump(f32 height) {
    Player* mario = GetMario();
    wld::fld::player::g_MoveWork.waterRange = height - 5.0f;
    mario->m_JumpData = FindJumpData("mario_jumpstand");
    mario->m_JumpDataOnce = true;
    mario->m_StateManager->change(wld::fld::player::STATE_JUMP);
    as::Context::current()->done();
}
static void Hammer() {
    Player* mario = GetMario();
    if (as::Context::running()->isFirstCall()) {
        mario->m_StopWait->keepFlags |= wld::fld::player::STOP_KEEP_HAMMER_SWING;
    }
    as::Context* context;
    as::NativeResult result;
    if (!(mario->m_StopWait->keepFlags & wld::fld::player::STOP_KEEP_HAMMER_SWING)) {
        mario->changeAnime("静止", 0.0f, 0, false, false);
        context = as::Context::running();
        result = as::NATIVE_DONE;
    } else {
        context = as::Context::running();
        result = as::NATIVE_SUSPEND;
    }
    context->end(result);
}
static void StarCancel() {
    Player* mario = GetMario();
    if (mario->isStar()) {
        mario->m_Star = false;
        mario->m_StarRequest = false;
        mario->m_StarTimer = 0;
        mario->m_Model->getObj()->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_DEFAULT;
    }
    as::Context::current()->done();
}
static void StartBlink(s32 frame) {
    as::Context::current()->done();
    GetMario()->startBlink(frame);
}
static void EndBlink() {
    as::Context::current()->done();
    GetMario()->endBlink();
}
HIDDEN void Damage(s32, s32, s32, f32, wld::chr::ChrHandle, as::string&, bool, bool);
HIDDEN void DamageKnockBack(s32, s32, s32, f32, f32, bool, bool);
HIDDEN math::Vec3 GetGroundPos(const math::Vec3&, const math::Vec3&);
HIDDEN void DamageAndRecover(s32, s32, math::Vec3, f32, f32, bool, bool);
HIDDEN void DamageAndRecover2D(s32, s32, math::Vec3, f32, f32, bool, bool);
static bool IsDamageEvent() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (mario->m_InDamageEvent) {
        return true;
    }
    as::Context* context = mario->m_DamageEvent.get();
    if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
        return true;
    }
    context = mario->m_SystemCtrlEvent.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

static void WaitDamageEvent() {
    Player* mario = GetMario();
    bool busy;
    if (mario->m_InDamageEvent) {
        busy = true;
    } else {
        as::Context* context = mario->m_DamageEvent.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            busy = true;
        } else {
            context = mario->m_SystemCtrlEvent.get();
            busy = context != nullptr && context->m_State == as::Context::STATE_RUNNING;
        }
    }
    as::Context* context = as::Context::current();
    if (busy) {
        context->wait();
    } else {
        context->done();
    }
}

static void ExitDamageEvent() {
    Player* mario = GetMario();
    if (mario->m_InDamageEvent) {
        mario->m_InDamageEvent = false;
        if (mario->m_DamageEvent.get() != nullptr) {
            mario->m_DamageType = 0;
            as::g_Manager->stopContext(mario->m_DamageEvent, true);
        }
        mario->m_InDamageEvent = false;
        mario->m_DamageType = 0;
        mario->m_DamageEvent.reset();
        mario->m_DamageChr.reset();
        mario->m_Flags->event &= ~EVENT_SET_DAMAGE_PARAM;
        // A damage parameter requested meanwhile takes effect now.
        if (mario->m_Flags->event & EVENT_SET_DAMAGE_PARAM_REQUEST) {
            mario->m_Flags->event &= ~EVENT_SET_DAMAGE_PARAM_REQUEST;
            mario->m_Flags->event |= EVENT_SET_DAMAGE_PARAM;
        }
    }
    as::Context::current()->done();
}

static void WaitSystemCtrlTypeDamage() {
    s32 type = GetMario()->m_SystemCtrl->type;
    as::Context* context = as::Context::current();
    if (type == wld::fld::player::SYSTEM_CTRL_DAMAGE) {
        context->wait();
    } else {
        context->done();
    }
}

HIDDEN math::Vec3 GetAveragePos();
HIDDEN bool IsCollisionFootHit();
HIDDEN math::Vec3 GetCollisionFootHitPos();
HIDDEN wld::fld::player::PlayerHandle GetAccessWaitChara();
HIDDEN wld::fld::player::PlayerHandle GetAccessWaitNpc();
static wld::fld::mobj::MobjHandle GetAccessWaitMobj() {
    as::Context::current()->done();
    if (wld::chr::Chr* chr = wld::fld::player::g_Manager->m_Param->m_AccessWait.get()) {
        return wld::fld::mobj::MobjHandle(wld::chr::DynamicCast<wld::fld::mobj::Mobj>(chr));
    }
    return wld::fld::mobj::MobjHandle();
}
static wld::fld::player::PlayerHandle GetFrontMobj() {
    as::Context::current()->done();
    return wld::fld::player::g_Manager->m_Param->getFrontMobj();
}
static bool CheckAccessWaitObject(wld::chr::ChrHandle obj) {
    as::Context::current()->done();
    wld::fld::player::PlayerParam* param = wld::fld::player::g_Manager->m_Param;
    if (!param->m_AccessWaiting) {
        return false;
    }
    return param->m_AccessWait.get() == obj.get();
}
static as::string GetCaseMonoshiriLabel() {
    as::Context::current()->done();
    return as::string(wld::fld::player::g_Manager->m_Param->m_CaseMonoshiriLabel.c_str());
}
HIDDEN s32 CheckStickState();
static void SetStickLimit(f32 dir) {
    Player* mario = GetMario();
    f32 rad = nn::util::DegreeToRadian(-dir);
    f32 sin = std::sin(rad);
    f32 cos = std::cos(rad);
    mario->m_StickLimit = true;
    // The stick's up direction (0, 1) turned by -dir.
    mario->m_StickLimitDir.x = cos * 0.0f - sin;
    mario->m_StickLimitDir.y = sin * 0.0f + cos;
    as::Context::current()->done();
}

static bool CheckRun() {
    Player* mario = GetMario();
    as::Context::current()->done();
    const std::deque<bool>& history = mario->m_RunHistory;
    f32 run = static_cast<f32>(std::accumulate(history.begin(), history.end(), static_cast<s64>(0)));
    return run / static_cast<f32>(history.size()) > 0.2f;
}
static bool IsLower(const math::Vec3& a, const math::Vec3& b) {
    return a.get_y() < b.get_y();
}
static f32 GetFallPower() {
    Player* mario = GetMario();
    as::Context::current()->done();
    const std::deque<math::Vec3>& history = mario->m_PosHistory;
    if (history.empty()) {
        return 0.0f;
    }
    std::deque<math::Vec3>::const_iterator low = std::min_element(history.begin(), history.end(), IsLower);
    std::deque<math::Vec3>::const_iterator high = std::max_element(history.begin(), history.end(), IsLower);
    return high->get_y() - low->get_y();
}
static void SetMovePower(f32 x, f32 z, bool forPaperModeGame) {
    Player* mario = GetMario();
    mario->m_MovePowerForPaperModeGame = forPaperModeGame;
    mario->m_MovePower = math::Vec3(x, 0.0f, z);
    as::Context::current()->done();
}
static f32 GetKoopa2DScale(s32 level) {
    as::Context::current()->done();
    GetMario();
    switch (level) {
    case 0:
        return 0.3f;
    case 1:
        return 1.0f;
    case 2:
        return 1.4f;
    case 3:
        return 3.1f;
    default:
        return 1.0f;
    }
}

// The part hits: its shape (if any) collides and the part and its reaction are on.
static bool IsPartHit(wld::chr::HitShape::Part* part) {
    return (part->shape == nullptr || part->shape->isEnabled()) && part->enabled && part->reactionActive;
}
static bool IsKoopaBreath() {
    as::Context::current()->done();
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    wld::chr::HitShape::Part* breath = mario->m_HitShape->findPart("breath_hit");
    wld::chr::HitShape::Part* root = mario->m_HitShape->findPart("breath_hit_nemoto");
    if (!breath->reactionActive && !root->reactionActive) {
        return false;
    }
    return IsPartHit(breath) || IsPartHit(root);
}
static void ResetKoopaBreath() {
    as::Context::current()->done();
    if (Player* mario = GetMario()) {
        wld::fld::player::PlayerStateManager* states = mario->m_StateManager;
        if (states->m_Current != nullptr && states->m_Current->m_Id == wld::fld::player::STATE_KOOPA_BREATH) {
            wld::fld::player::state::KoopaBreath* breath = static_cast<wld::fld::player::state::KoopaBreath*>(
                states->m_States[wld::fld::player::STATE_KOOPA_BREATH].get());
            mario->m_MoveSpeed = 0.0f;
            breath->reset(mario);
        }
    }
}
static bool IsJump() {
    as::Context::current()->done();
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    switch (mario->m_StateManager->m_Current->m_Id) {
    case wld::fld::player::STATE_JUMP:
    case wld::fld::player::STATE_FALL:
    case wld::fld::player::STATE_AIR_UP:
    case wld::fld::player::STATE_AIR_DOWN:
    case wld::fld::player::STATE_HIP_ATTACK:
    case wld::fld::player::STATE_JABARA_HIT_FALL:
        return true;
    default:
        return false;
    }
}

static bool IsJumpStandJump() {
    as::Context::current()->done();
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    return std::string_view(mario->m_JumpData->name) == std::string_view("mario_jumpstand");
}
static bool IsMoving() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    s32 state = mario->m_StateManager->m_Current->m_Id;
    as::Context::current()->done();
    switch (state) {
    case wld::fld::player::STATE_WALK:
    case wld::fld::player::STATE_RUN:
    case wld::fld::player::STATE_JUMP:
    case wld::fld::player::STATE_FALL:
    case wld::fld::player::STATE_AIR_UP:
    case wld::fld::player::STATE_AIR_DOWN:
    case wld::fld::player::STATE_HIP_ATTACK:
    case wld::fld::player::STATE_JABARA_HIT_FALL:
        return true;
    default:
        return false;
    }
}

HIDDEN void EnableBalloonForceOff();
HIDDEN void DisableBalloonForceOff();
static bool IsNoGroundNoRecverPos() {
    Player* mario = GetMario();
    bool result = false;
    if (!(mario->m_StatusFlags & wld::chr::STATUS_GROUND)) {
        result = IsNoRecoverPos(mario, mario->m_Position);
    }
    as::Context::current()->done();
    return result;
}
static bool IsNoRecverPos() {
    Player* mario = GetMario();
    bool result = IsNoRecoverPos(mario, mario->m_Position);
    as::Context::current()->done();
    return result;
}
static bool CheckNoRecverPos(const math::Vec3& pos) {
    bool result = IsNoRecoverPos(GetMario(), pos);
    as::Context::current()->done();
    return result;
}
static s32 GetMugenFallCount() {
    s32 count = wld::fld::player::g_MoveWork.fallCount;
    as::Context::current()->done();
    return count;
}
static void AddMugenFallCount() {
    wld::fld::player::g_MoveWork.fallCount++;
    as::Context::current()->done();
}
HIDDEN void MoveDispOffsetToZero(f32);

static as::RegisterGlobalProperty s_ACTION_JUMP("player", "const as_s32 ACTION_JUMP", &ACTION_JUMP);
static as::RegisterGlobalProperty s_ACTION_HAMMER("player", "const as_s32 ACTION_HAMMER", &ACTION_HAMMER);
static as::RegisterGlobalProperty s_ACTION_OTOTO("player", "const as_s32 ACTION_OTOTO", &ACTION_OTOTO);
static as::RegisterGlobalProperty s_ACTION_AWAWA("player", "const as_s32 ACTION_AWAWA", &ACTION_AWAWA);
static as::RegisterGlobalProperty s_ACTION_FIRST_ATTACK("player", "const as_s32 ACTION_FIRST_ATTACK", &ACTION_FIRST_ATTACK);
static as::RegisterGlobalProperty s_ACTION_MENU("player", "const as_s32 ACTION_MENU", &ACTION_MENU);
static as::RegisterGlobalProperty s_ACTION_VIVIAN_HIDE("player", "const as_s32 ACTION_VIVIAN_HIDE", &ACTION_VIVIAN_HIDE);
static as::RegisterGlobalProperty s_ACTION_KOURA_ATTACK("player", "const as_s32 ACTION_KOURA_ATTACK", &ACTION_KOURA_ATTACK);
static as::RegisterGlobalProperty s_ACTION_KOURA_ATTACK_HOLD("player", "const as_s32 ACTION_KOURA_ATTACK_HOLD", &ACTION_KOURA_ATTACK_HOLD);
static as::RegisterGlobalProperty s_ACTION_KOURA_ATTACK_RET("player", "const as_s32 ACTION_KOURA_ATTACK_RET", &ACTION_KOURA_ATTACK_RET);
static as::RegisterGlobalProperty s_ACTION_CLOUDA_WIND("player", "const as_s32 ACTION_CLOUDA_WIND", &ACTION_CLOUDA_WIND);
static as::RegisterGlobalProperty s_ACTION_BARREL_MOVE("player", "const as_s32 ACTION_BARREL_MOVE", &ACTION_BARREL_MOVE);
static as::RegisterGlobalProperty s_ACTION_YOSHI_RIDE_FALL("player", "const as_s32 ACTION_YOSHI_RIDE_FALL", &ACTION_YOSHI_RIDE_FALL);
static as::RegisterGlobalProperty s_EVENT_ENTER("player", "const as_s32 EVENT_ENTER", &EVENT_ENTER);
static as::RegisterGlobalProperty s_EVENT_EXIT("player", "const as_s32 EVENT_EXIT", &EVENT_EXIT);
static as::RegisterGlobalProperty s_EVENT_TALK("player", "const as_s32 EVENT_TALK", &EVENT_TALK);
static as::RegisterGlobalProperty s_EVENT_EVENT("player", "const as_s32 EVENT_EVENT", &EVENT_EVENT);
static as::RegisterGlobalProperty s_EVENT_ITEMGET("player", "const as_s32 EVENT_ITEMGET", &EVENT_ITEMGET);
static as::RegisterGlobalProperty s_EVENT_NO_CINEMA("player", "const as_s32 EVENT_NO_CINEMA", &EVENT_NO_CINEMA);
static as::RegisterGlobalProperty s_EVENT_CAMERA_NO_FOLLOW("player", "const as_s32 EVENT_CAMERA_NO_FOLLOW", &EVENT_CAMERA_NO_FOLLOW);
static as::RegisterGlobalProperty s_EVENT_BATTLE("player", "const as_s32 EVENT_BATTLE", &EVENT_BATTLE);
static as::RegisterGlobalProperty s_EVENT_CAMERA_NO_SHIFT("player", "const as_s32 EVENT_CAMERA_NO_SHIFT", &EVENT_CAMERA_NO_SHIFT);
static as::RegisterGlobalProperty s_EVENT_STEALTH("player", "const as_s32 EVENT_STEALTH", &EVENT_STEALTH);
static as::RegisterGlobalProperty s_EVENT_FIELD_STOP("player", "const as_s32 EVENT_FIELD_STOP", &EVENT_FIELD_STOP);
static as::RegisterGlobalProperty s_EVENT_NO_JUMP("player", "const as_s32 EVENT_NO_JUMP", &EVENT_NO_JUMP);
static as::RegisterGlobalProperty s_EVENT_SET_DAMAGE_PARAM("player", "const as_s32 EVENT_SET_DAMAGE_PARAM", &EVENT_SET_DAMAGE_PARAM);
static as::RegisterGlobalProperty s_EVENT_SET_DAMAGE_PARAM_REQUEST("player", "const as_s32 EVENT_SET_DAMAGE_PARAM_REQUEST", &EVENT_SET_DAMAGE_PARAM_REQUEST);
static as::RegisterGlobalProperty s_EVENT_NG_FALL_JUMP("player", "const as_s32 EVENT_NG_FALL_JUMP", &EVENT_NG_FALL_JUMP);
static as::RegisterGlobalProperty s_EVENT_BATTLE_NO_MUTEKI("player", "const as_s32 EVENT_BATTLE_NO_MUTEKI", &EVENT_BATTLE_NO_MUTEKI);
static as::RegisterGlobalProperty s_EVENT_FORCE_CINEMA("player", "const as_s32 EVENT_FORCE_CINEMA", &EVENT_FORCE_CINEMA);
static as::RegisterGlobalProperty s_EVENT_PARTY_COMMAND("player", "const as_s32 EVENT_PARTY_COMMAND", &EVENT_PARTY_COMMAND);
static as::RegisterGlobalProperty s_EVENT_PARTY_CHANGE("player", "const as_s32 EVENT_PARTY_CHANGE", &EVENT_PARTY_CHANGE);
static as::RegisterGlobalProperty s_StopPriority_System("player", "const as_s32 StopPriority_System", &StopPriority_System);
static as::RegisterGlobalProperty s_StopPriority_Event("player", "const as_s32 StopPriority_Event", &StopPriority_Event);
static as::RegisterGlobalProperty s_StopPriority_MapLink("player", "const as_s32 StopPriority_MapLink", &StopPriority_MapLink);
static as::RegisterGlobalProperty s_StopPriority_Stealth("player", "const as_s32 StopPriority_Stealth", &StopPriority_Stealth);
static as::RegisterGlobalProperty s_StopPriority_ItemGet("player", "const as_s32 StopPriority_ItemGet", &StopPriority_ItemGet);
static as::RegisterGlobalProperty s_StopPriority_Pepalyze("player", "const as_s32 StopPriority_Pepalyze", &StopPriority_Pepalyze);
static as::RegisterGlobalProperty s_StopPriority_Encount("player", "const as_s32 StopPriority_Encount", &StopPriority_Encount);
static as::RegisterGlobalProperty s_StopPriority_Damage("player", "const as_s32 StopPriority_Damage", &StopPriority_Damage);
static as::RegisterGlobalProperty s_DamageType_Yoko("player", "const as_s32 DamageType_Yoko", &DamageType_Yoko);
static as::RegisterGlobalProperty s_DamageType_EnemyToge("player", "const as_s32 DamageType_EnemyToge", &DamageType_EnemyToge);
static as::RegisterGlobalProperty s_DamageType_EnemyYokoToge("player", "const as_s32 DamageType_EnemyYokoToge", &DamageType_EnemyYokoToge);
static as::RegisterGlobalProperty s_DamageType_Toge("player", "const as_s32 DamageType_Toge", &DamageType_Toge);
static as::RegisterGlobalProperty s_DamageType_YokoToge("player", "const as_s32 DamageType_YokoToge", &DamageType_YokoToge);
static as::RegisterGlobalProperty s_DamageType_Electric("player", "const as_s32 DamageType_Electric", &DamageType_Electric);
static as::RegisterGlobalProperty s_DamageType_Fire("player", "const as_s32 DamageType_Fire", &DamageType_Fire);
static as::RegisterGlobalProperty s_DamageType_Water("player", "const as_s32 DamageType_Water", &DamageType_Water);
static as::RegisterGlobalProperty s_DamageType_Fall("player", "const as_s32 DamageType_Fall", &DamageType_Fall);
static as::RegisterGlobalProperty s_DamageType_EnemyFire("player", "const as_s32 DamageType_EnemyFire", &DamageType_EnemyFire);
static as::RegisterGlobalProperty s_StickState_Stay("player", "const as_s32 StickState_Stay", &StickState_Stay);
static as::RegisterGlobalProperty s_StickState_Walk("player", "const as_s32 StickState_Walk", &StickState_Walk);
static as::RegisterGlobalProperty s_StickState_Run("player", "const as_s32 StickState_Run", &StickState_Run);
static as::RegisterGlobalFunction s_CustomStop("player", asFUNCTION(CustomStop), "void CustomStop(const ::string& stop_name, bool wait, bool keepui, bool wait_ground=true, bool no_move=true, int pri=player::StopPriority_Event, bool wait_state=true, bool no_hit=true, bool auto_fall=true, bool ride_off=true, bool stay_anim=true, bool no_reset=false)");
static as::RegisterGlobalFunction s_CustomStopNoResetPlayer("player", asFUNCTION(CustomStopNoResetPlayer), "void CustomStopNoResetPlayer(const ::string& stop_name, bool wait, bool keepui, bool wait_ground=true, bool no_move=true, int pri=player::StopPriority_Event, bool wait_state=true, bool no_hit=true, bool auto_fall=true, bool ride_off=true, bool stay_anim=true)");
static as::RegisterGlobalFunction s_Stop("player", asFUNCTION(Stop), "void Stop(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopNoResetPlayer("player", asFUNCTION(StopNoResetPlayer), "void StopNoResetPlayer(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopNoCancelParty("player", asFUNCTION(StopNoCancelParty), "void StopNoCancelParty(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopNoCancelPartyNoResetPlayer("player", asFUNCTION(StopNoCancelPartyNoResetPlayer), "void StopNoCancelPartyNoResetPlayer(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopWait("player", asFUNCTION(StopWait), "void StopWait(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopWaitNoCancelParty("player", asFUNCTION(StopWaitNoCancelParty), "void StopWaitNoCancelParty(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_WeakStopWait("player", asFUNCTION(WeakStopWait), "bool WeakStopWait(const ::string& stop_name=\"\", bool wait_ground=true, bool no_move=true, int pri=player::StopPriority_Damage, bool wait_state=true, bool no_hit=true, bool auto_fall=true)");
static as::RegisterGlobalFunction s_StopKeepUI("player", asFUNCTION(StopKeepUI), "void StopKeepUI(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopKeepUINoResetPlayer("player", asFUNCTION(StopKeepUINoResetPlayer), "void StopKeepUINoResetPlayer(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopWaitKeepUI("player", asFUNCTION(StopWaitKeepUI), "void StopWaitKeepUI(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_WeakStopWaitKeepUI("player", asFUNCTION(WeakStopWaitKeepUI), "bool WeakStopWaitKeepUI(const ::string& stop_name=\"\", bool wait_ground=true, bool no_move=true, int pri=player::StopPriority_Damage, bool wait_state=true, bool no_hit=true, bool auto_fall=true)");
static as::RegisterGlobalFunction s_IsStop("player", asFUNCTION(IsStop), "bool IsStop()");
static as::RegisterGlobalFunction s_IsStopRequest("player", asFUNCTION(IsStopRequest), "bool IsStopRequest()");
static as::RegisterGlobalFunction s_GetStopName("player", asFUNCTION(GetStopName), "string GetStopName()");
static as::RegisterGlobalFunction s_GetStopRequestName("player", asFUNCTION(GetStopRequestName), "string GetStopRequestName()");
static as::RegisterGlobalFunction s_CancelStopWaitLanding("player", asFUNCTION(CancelStopWaitLanding), "void CancelStopWaitLanding()");
static as::RegisterGlobalFunction s_SetNextNoWaitAccess("player", asFUNCTION(SetNextNoWaitAccess), "void SetNextNoWaitAccess()");
static as::RegisterGlobalFunction s_IsRestart("player", asFUNCTION(IsRestart), "bool IsRestart(const ::string& stop_name)");
static as::RegisterGlobalFunction s_Restart("player", asFUNCTION(Restart), "void Restart(const ::string& stop_name=\"\", bool return_status_flg = true)");
static as::RegisterGlobalFunction s_AutoRestart("player", asFUNCTION(AutoRestart), "void AutoRestart (const ::string& stop_name=\"\", as::ContextHandle handle=as::ContextHandle())");
static as::RegisterGlobalFunction s_ResetSystemCtrl("player", asFUNCTION(ResetSystemCtrl), "void ResetSystemCtrl()");
static as::RegisterGlobalFunction s_IsEnableReaction("player", asFUNCTION(IsEnableReaction), "bool IsEnableReaction()");
static as::RegisterGlobalFunction s_IsPinch("player", asFUNCTION(IsPinch), "bool IsPinch()");
static as::RegisterGlobalFunction s_CheckFreeSpace("player", asFUNCTION(CheckFreeSpace), "bool CheckFreeSpace()");
static as::RegisterGlobalFunction s_GetSleepMsec("player", asFUNCTION(GetSleepMsec), "f32 GetSleepMsec()");
static as::RegisterGlobalFunction s_DisableGameOver("player", asFUNCTION(DisableGameOver), "void DisableGameOver()");
static as::RegisterGlobalFunction s_EnableGameOver("player", asFUNCTION(EnableGameOver), "void EnableGameOver()");
static as::RegisterGlobalFunction s_ResetGameOver("player", asFUNCTION(ResetGameOver), "void ResetGameOver()");
static as::RegisterGlobalFunction s_SetGameOverFunc("player", asFUNCTION(SetGameOverFunc), "void SetGameOverFunc(const as::string& func_name)");
static as::RegisterGlobalFunction s_GameOver("player", asFUNCTION(GameOver), "void GameOver()");
static as::RegisterGlobalFunction s_EnableSilhouette("player", asFUNCTION(EnableSilhouette), "void EnableSilhouette()");
static as::RegisterGlobalFunction s_DisableSilhouette("player", asFUNCTION(DisableSilhouette), "void DisableSilhouette()");
static as::RegisterGlobalFunction s_EnableKeepStar("player", asFUNCTION(EnableKeepStar), "void EnableKeepStar()");
static as::RegisterGlobalFunction s_SetStealth("player", asFUNCTION(SetStealth), "void SetStealth(bool stealth)");
static as::RegisterGlobalFunction s_IsGround("player", asFUNCTION(IsGround), "bool IsGround()");
static as::RegisterGlobalFunction s_EnableHammerSE("player", asFUNCTION(EnableHammerSE), "void EnableHammerSE()");
static as::RegisterGlobalFunction s_DisableHammerSE("player", asFUNCTION(DisableHammerSE), "void DisableHammerSE()");
static as::RegisterGlobalFunction s_EnableHammerEffect("player", asFUNCTION(EnableHammerEffect), "void EnableHammerEffect()");
static as::RegisterGlobalFunction s_DisableHammerEffect("player", asFUNCTION(DisableHammerEffect), "void DisableHammerEffect()");
static as::RegisterGlobalFunction s_SetHammerEffectScale("player", asFUNCTION(SetHammerEffectScale), "void SetHammerEffectScale(float scale)");
static as::RegisterGlobalFunction s_ResetHammerEffectScale("player", asFUNCTION(ResetHammerEffectScale), "void ResetHammerEffectScale()");
static as::RegisterGlobalFunction s_Fall("player", asFUNCTION(Fall), "void Fall(const string& fall_anime, const string& land_anime, f32 ground_y=-1000.0f, bool move_xz=false)");
static as::RegisterGlobalFunction s_ChangeJumpParamOnce("player", asFUNCTION(ChangeJumpParamOnce), "void ChangeJumpParamOnce(const string& jump_name)");
static as::RegisterGlobalFunction s_Jump("player", asFUNCTION(Jump), "void Jump(void)");
static as::RegisterGlobalFunction s_JumpRollLow("player", asFUNCTION(JumpRollLow), "void JumpRollLow(void)");
static as::RegisterGlobalFunction s_JumpStandJump("player", asFUNCTION(JumpStandJump), "void JumpStandJump(float height)");
static as::RegisterGlobalFunction s_Hammer("player", asFUNCTION(Hammer), "void Hammer(void)");
static as::RegisterGlobalFunction s_HammerKeep("player", asFUNCTION(HammerKeep), "void HammerKeep(bool is_keep)");
static as::RegisterGlobalFunction s_DisableMoveStickX("player", asFUNCTION(DisableMoveStickX), "void DisableMoveStickX(bool disable)");
static as::RegisterGlobalFunction s_DisableMoveStickY("player", asFUNCTION(DisableMoveStickY), "void DisableMoveStickY(bool disable)");
static as::RegisterGlobalFunction s_IsDisableMoveStickX("player", asFUNCTION(IsDisableMoveStickX), "bool IsDisableMoveStickX()");
static as::RegisterGlobalFunction s_IsDisableMoveStickY("player", asFUNCTION(IsDisableMoveStickY), "bool IsDisableMoveStickY()");
static as::RegisterGlobalFunction s_LockHammerDir("player", asFUNCTION(LockHammerDir), "void LockHammerDir(f32 dir)");
static as::RegisterGlobalFunction s_UnlockHammerDir("player", asFUNCTION(UnlockHammerDir), "void UnlockHammerDir(void)");
static as::RegisterGlobalFunction s_LockConfettiDir("player", asFUNCTION(LockConfettiDir), "void LockConfettiDir(f32 dir)");
static as::RegisterGlobalFunction s_UnlockConfettiDir("player", asFUNCTION(UnlockConfettiDir), "void UnlockConfettiDir(void)");
static as::RegisterGlobalFunction s_DisableJump("player", asFUNCTION(DisableJump), "void DisableJump(bool disable)");
static as::RegisterGlobalFunction s_DisableAccess("player", asFUNCTION(DisableAccess), "void DisableAccess(bool disable)");
static as::RegisterGlobalFunction s_DisableWalk("player", asFUNCTION(DisableWalk), "void DisableWalk(bool disable)");
static as::RegisterGlobalFunction s_DisableHammer("player", asFUNCTION(DisableHammer), "void DisableHammer(bool disable)");
static as::RegisterGlobalFunction s_DisableMenu("player", asFUNCTION(DisableMenu), "void DisableMenu(bool disable, bool with_shortcut = true, bool release_timer_equip = true)");
static as::RegisterGlobalFunction s_DisableMenuForParty("player", asFUNCTION(DisableMenuForParty), "void DisableMenuForParty(bool disable)");
static as::RegisterGlobalFunction s_ForceEnableHelp("player", asFUNCTION(ForceEnableHelp), "void ForceEnableHelp(bool enabled)");
static as::RegisterGlobalFunction s_EnableMenuStopSE("player", asFUNCTION(EnableMenuStopSE), "void EnableMenuStopSE(bool enabled)");
static as::RegisterGlobalFunction s_EnableShortcutStopSE("player", asFUNCTION(EnableShortcutStopSE), "void EnableShortcutStopSE(bool enabled)");
static as::RegisterGlobalFunction s_DisableCallParty("player", asFUNCTION(DisableCallParty), "void DisableCallParty(bool disable)");
static as::RegisterGlobalFunction s_DisableSysAnime("player", asFUNCTION(DisableSysAnime), "void DisableSysAnime(bool disable)");
static as::RegisterGlobalFunction s_DisableFollowItem("player", asFUNCTION(DisableFollowItem), "void DisableFollowItem()");
static as::RegisterGlobalFunction s_EnableFollowItem("player", asFUNCTION(EnableFollowItem), "void EnableFollowItem()");
static as::RegisterGlobalFunction s_StarRequest("player", asFUNCTION(StarRequest), "void StarRequest()");
static as::RegisterGlobalFunction s_StarCancel("player", asFUNCTION(StarCancel), "void StarCancel()");
static as::RegisterGlobalFunction s_IsStar("player", asFUNCTION(IsStar), "bool IsStar()");
static as::RegisterGlobalFunction s_IsBlink("player", asFUNCTION(IsBlink), "bool IsBlink()");
static as::RegisterGlobalFunction s_StartBlink("player", asFUNCTION(StartBlink), "void StartBlink(int count)");
static as::RegisterGlobalFunction s_EndBlink("player", asFUNCTION(EndBlink), "void EndBlink()");
static as::RegisterGlobalFunction s_ActionFlgCheck("player", asFUNCTION(ActionFlgCheck), "bool ActionFlgCheck(int flag)");
static as::RegisterGlobalFunction s_SetActionFlg("player", asFUNCTION(SetActionFlg), "void SetActionFlg(int flag, bool set)");
static as::RegisterGlobalFunction s_GetDamageType("player", asFUNCTION(GetDamageType), "int GetDamageType()");
static as::RegisterGlobalFunction s_GetDamageChr("player", asFUNCTION(GetDamageChr), "chr::Handle GetDamageChr()");
static as::RegisterGlobalFunction s_Damage("player", asFUNCTION(Damage), "void Damage(int damage, int type, int frame, f32 influence=1.0f, chr::Handle obj = chr::Handle(), string& func=\"player_damage_event\", bool direct=false, bool hpLimit1=false)");
static as::RegisterGlobalFunction s_DamageKnockBack("player", asFUNCTION(DamageKnockBack), "void DamageKnockBack(int damage, int type, int frame, f32 knock_back_dir, f32 influence=1.0f, bool direct=false, bool hpLimit1=false)");
static as::RegisterGlobalFunction s_GetRecoverPos("player", asFUNCTION(GetRecoverPos), "math::Vec3 GetRecoverPos()");
static as::RegisterGlobalFunction s_SetRecoverPos("player", asFUNCTION(SetRecoverPos), "void SetRecoverPos(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetGroundPos("player", asFUNCTION(GetGroundPos), "math::Vec3 GetGroundPos(const math::Vec3& start, const math::Vec3& end)");
static as::RegisterGlobalFunction s_DamageAndRecover("player", asFUNCTION(DamageAndRecover), "void DamageAndRecover(int damage, int type, math::Vec3 recover_pos, f32 recover_height=-1.0f, f32 influence=1.0f, bool direct=false, bool hpLimit1=false)");
static as::RegisterGlobalFunction s_DamageAndRecover2D("player", asFUNCTION(DamageAndRecover2D), "void DamageAndRecover2D(int damage, int type, math::Vec3 recover_pos, f32 recover_height, f32 influence=1.0f, bool direct=false, bool hpLimit1=false)");
static as::RegisterGlobalFunction s_DamageOnlyHP("player", asFUNCTION(DamageOnlyHP), "void DamageOnlyHP (int damage, bool hpLimit1=false)");
static as::RegisterGlobalFunction s_IsDamageEvent("player", asFUNCTION(IsDamageEvent), "bool IsDamageEvent(void)");
static as::RegisterGlobalFunction s_WaitDamageEvent("player", asFUNCTION(WaitDamageEvent), "void WaitDamageEvent(void)");
static as::RegisterGlobalFunction s_ExitDamageEvent("player", asFUNCTION(ExitDamageEvent), "void ExitDamageEvent()");
static as::RegisterGlobalFunction s_IsSystemCtrlTypeDamage("player", asFUNCTION(IsSystemCtrlTypeDamage), "bool IsSystemCtrlTypeDamage(void)");
static as::RegisterGlobalFunction s_WaitSystemCtrlTypeDamage("player", asFUNCTION(WaitSystemCtrlTypeDamage), "void WaitSystemCtrlTypeDamage(void)");
static as::RegisterGlobalFunction s_GetAveragePos("player", asFUNCTION(GetAveragePos), "math::Vec3 GetAveragePos()");
static as::RegisterGlobalFunction s_EventFlgCheck("player", asFUNCTION(EventFlgCheck), "bool EventFlgCheck(u32 flg)");
static as::RegisterGlobalFunction s_EventOn("player", asFUNCTION(EventOn), "void EventOn(u32 flg)");
static as::RegisterGlobalFunction s_EventOff("player", asFUNCTION(EventOff), "void EventOff(u32 flg)");
static as::RegisterGlobalFunction s_GetWalkSpeed("player", asFUNCTION(GetWalkSpeed), "f32 GetWalkSpeed(void)");
static as::RegisterGlobalFunction s_GetRunSpeed("player", asFUNCTION(GetRunSpeed), "f32 GetRunSpeed(void)");
static as::RegisterGlobalFunction s_IsCollisionFootHit("player", asFUNCTION(IsCollisionFootHit), "bool IsCollisionFootHit(void)");
static as::RegisterGlobalFunction s_GetCollisionFootHitPos("player", asFUNCTION(GetCollisionFootHitPos), "math::Vec3 GetCollisionFootHitPos(void)");
static as::RegisterGlobalFunction s_GetAccessWaitChara("player", asFUNCTION(GetAccessWaitChara), "Handle GetAccessWaitChara()");
static as::RegisterGlobalFunction s_GetAccessWaitNpc("player", asFUNCTION(GetAccessWaitNpc), "Handle GetAccessWaitNpc()");
static as::RegisterGlobalFunction s_GetAccessWaitMobj("player", asFUNCTION(GetAccessWaitMobj), "Handle GetAccessWaitMobj()");
static as::RegisterGlobalFunction s_GetFrontMobj("player", asFUNCTION(GetFrontMobj), "Handle GetFrontMobj()");
static as::RegisterGlobalFunction s_CheckAccessWaitObject("player", asFUNCTION(CheckAccessWaitObject), "bool CheckAccessWaitObject(chr::Handle obj)");
static as::RegisterGlobalFunction s_GetCaseMonoshiriLabel("player", asFUNCTION(GetCaseMonoshiriLabel), "string GetCaseMonoshiriLabel()");
static as::RegisterGlobalFunction s_CheckStickState("player", asFUNCTION(CheckStickState), "s32 CheckStickState()");
static as::RegisterGlobalFunction s_SetStickLimit("player", asFUNCTION(SetStickLimit), "void SetStickLimit(f32 dir)");
static as::RegisterGlobalFunction s_CheckRun("player", asFUNCTION(CheckRun), "bool CheckRun()");
static as::RegisterGlobalFunction s_GetFallPower("player", asFUNCTION(GetFallPower), "f32 GetFallPower()");
static as::RegisterGlobalFunction s_SetMovePower("player", asFUNCTION(SetMovePower), "void SetMovePower(float x, float z, bool forPaperModeGame)");
static as::RegisterGlobalFunction s_SetMovePowerY("player", asFUNCTION(SetMovePowerY), "void SetMovePowerY(float y)");
static as::RegisterGlobalFunction s_SetStickMoveScale("player", asFUNCTION(SetStickMoveScale), "void SetStickMoveScale(float scale)");
static as::RegisterGlobalFunction s_SetDisableMoveX("player", asFUNCTION(SetDisableMoveX), "void SetDisableMoveX(bool negative, bool positive)");
static as::RegisterGlobalFunction s_NoStickUp_ForCameraFlip("player", asFUNCTION(NoStickUp_ForCameraFlip), "void NoStickUp_ForCameraFlip()");
static as::RegisterGlobalFunction s_SetCheckToHitMapSide("player", asFUNCTION(SetCheckToHitMapSide), "void SetCheckToHitMapSide(bool enable)");
static as::RegisterGlobalFunction s_SetCheckToHitMapLower("player", asFUNCTION(SetCheckToHitMapLower), "void SetCheckToHitMapLower(bool enable)");
static as::RegisterGlobalFunction s_IsEnableCallPartyHint("player", asFUNCTION(IsEnableCallPartyHint), "bool IsEnableCallPartyHint(void)");
static as::RegisterGlobalFunction s_IsBackGround("player", asFUNCTION(IsBackGround), "bool IsBackGround(void)");
static as::RegisterGlobalFunction s_IsDotMode("player", asFUNCTION(IsDotMode), "bool IsDotMode(void)");
static as::RegisterGlobalFunction s_RequestEntryNormalMode("player", asFUNCTION(RequestEntryNormalMode), "void RequestEntryNormalMode(void)");
static as::RegisterGlobalFunction s_RequestMarioSide("player", asFUNCTION(RequestMarioSide), "void RequestMarioSide(void)");
static as::RegisterGlobalFunction s_RequestPeachSide("player", asFUNCTION(RequestPeachSide), "void RequestPeachSide(void)");
static as::RegisterGlobalFunction s_RequestKoopaSide("player", asFUNCTION(RequestKoopaSide), "void RequestKoopaSide(void)");
static as::RegisterGlobalFunction s_IsMarioSide("player", asFUNCTION(IsMarioSide), "bool IsMarioSide(void)");
static as::RegisterGlobalFunction s_IsPeachSide("player", asFUNCTION(IsPeachSide), "bool IsPeachSide(void)");
static as::RegisterGlobalFunction s_IsKoopaSide("player", asFUNCTION(IsKoopaSide), "bool IsKoopaSide(void)");
static as::RegisterGlobalFunction s_SetKoopa2DMode("player", asFUNCTION(SetKoopa2DMode), "void SetKoopa2DMode(int level)");
static as::RegisterGlobalFunction s_GetKoopa2DLevel("player", asFUNCTION(GetKoopa2DLevel), "int GetKoopa2DLevel()");
static as::RegisterGlobalFunction s_GetKoopa2DScale("player", asFUNCTION(GetKoopa2DScale), "float GetKoopa2DScale(int level)");
static as::RegisterGlobalFunction s_IsKoopaBreath("player", asFUNCTION(IsKoopaBreath), "bool IsKoopaBreath(void)");
static as::RegisterGlobalFunction s_ResetKoopaBreath("player", asFUNCTION(ResetKoopaBreath), "void ResetKoopaBreath(void)");
static as::RegisterGlobalFunction s_SetPeachSizeNormal("player", asFUNCTION(SetPeachSizeNormal), "void SetPeachSizeNormal(void)");
static as::RegisterGlobalFunction s_SetPeachSizeBig("player", asFUNCTION(SetPeachSizeBig), "void SetPeachSizeBig(void)");
static as::RegisterGlobalFunction s_SetPeachSizeSmall("player", asFUNCTION(SetPeachSizeSmall), "void SetPeachSizeSmall(void)");
static as::RegisterGlobalFunction s_IsJump("player", asFUNCTION(IsJump), "bool IsJump(void)");
static as::RegisterGlobalFunction s_IsJumpStandJump("player", asFUNCTION(IsJumpStandJump), "bool IsJumpStandJump(void)");
static as::RegisterGlobalFunction s_IsStay("player", asFUNCTION(IsStay), "bool IsStay(void)");
static as::RegisterGlobalFunction s_IsMoving("player", asFUNCTION(IsMoving), "bool IsMoving(void)");
static as::RegisterGlobalFunction s_IsKaitenHammer("player", asFUNCTION(IsKaitenHammer), "bool IsKaitenHammer(void)");
static as::RegisterGlobalFunction s_IsKaitenHammerStart("player", asFUNCTION(IsKaitenHammerStart), "bool IsKaitenHammerStart(void)");
static as::RegisterGlobalFunction s_IsKaitenHammerSwing("player", asFUNCTION(IsKaitenHammerSwing), "bool IsKaitenHammerSwing(void)");
static as::RegisterGlobalFunction s_IsPartyAbility("player", asFUNCTION(IsPartyAbility), "bool IsPartyAbility(void)");
static as::RegisterGlobalFunction s_ApplyYoshiColor("player", asFUNCTION(ApplyYoshiColor), "void ApplyYoshiColor(void)");
static as::RegisterGlobalFunction s_OutsideFlgNoEncountOff("player", asFUNCTION(OutsideFlgNoEncountOff), "void OutsideFlgNoEncountOff()");
static as::RegisterGlobalFunction s_OutsideFlgNoEncountOn("player", asFUNCTION(OutsideFlgNoEncountOn), "void OutsideFlgNoEncountOn()");
static as::RegisterGlobalFunction s_OutsideFlgNoTouchItemOff("player", asFUNCTION(OutsideFlgNoTouchItemOff), "void OutsideFlgNoTouchItemOff()");
static as::RegisterGlobalFunction s_OutsideFlgNoTouchItemOn("player", asFUNCTION(OutsideFlgNoTouchItemOn), "void OutsideFlgNoTouchItemOn()");
static as::RegisterGlobalFunction s_EnableBalloonForceOff("player", asFUNCTION(EnableBalloonForceOff), "void EnableBalloonForceOff()");
static as::RegisterGlobalFunction s_DisableBalloonForceOff("player", asFUNCTION(DisableBalloonForceOff), "void DisableBalloonForceOff()");
static as::RegisterGlobalFunction s_IsNoGroundNoRecverPos("player", asFUNCTION(IsNoGroundNoRecverPos), "bool IsNoGroundNoRecverPos()");
static as::RegisterGlobalFunction s_IsNoRecverPos("player", asFUNCTION(IsNoRecverPos), "bool IsNoRecverPos()");
static as::RegisterGlobalFunction s_CheckNoRecverPos("player", asFUNCTION(CheckNoRecverPos), "bool CheckNoRecverPos(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetMugenFallCount("player", asFUNCTION(GetMugenFallCount), "as_s32 GetMugenFallCount()");
static as::RegisterGlobalFunction s_AddMugenFallCount("player", asFUNCTION(AddMugenFallCount), "void AddMugenFallCount()");
static as::RegisterGlobalFunction s_MoveDispOffsetToZero("player", asFUNCTION(MoveDispOffsetToZero), "void MoveDispOffsetToZero(as_f32 frame)");
static as::RegisterGlobalFunction s_UsePushAnime("player", asFUNCTION(UsePushAnime), "void UsePushAnime(bool pushanime)");
static as::RegisterGlobalFunction s_SetDisablePinchAnim("player", asFUNCTION(SetDisablePinchAnim), "void SetDisablePinchAnim(bool disable)");
static as::RegisterGlobalFunction s_EnableHipAttack("player", asFUNCTION(EnableHipAttack), "void EnableHipAttack()");
static as::RegisterGlobalFunction s_DisableHipAttack("player", asFUNCTION(DisableHipAttack), "void DisableHipAttack()");
static as::RegisterGlobalFunction s_IsPartyNoFollowArea("player", asFUNCTION(IsPartyNoFollowArea), "bool IsPartyNoFollowArea()");
static as::RegisterGlobalFunction s_IsPartyForceRecoverArea("player", asFUNCTION(IsPartyForceRecoverArea), "bool IsPartyForceRecoverArea()");
static as::RegisterGlobalFunction s_GetPartyNoFollowWarpPos("player", asFUNCTION(GetPartyNoFollowWarpPos), "math::Vec3 GetPartyNoFollowWarpPos()");
static as::RegisterGlobalFunction s_GetPartyForceRecoverWarpPos("player", asFUNCTION(GetPartyForceRecoverWarpPos), "math::Vec3 GetPartyForceRecoverWarpPos()");
static as::RegisterGlobalFunction s_PlayStampSE("player", asFUNCTION(PlayStampSE), "void PlayStampSE()");
