// The script namespace `player`: changing Mario's paper mode, rides and partner abilities.

#include <cmath>
#include <cstring>
#include <list>
#include <string_view>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/register.h"
#include "collision/object/obj_root.h"
#include "math/vector.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/state.h"

using namespace wld::fld::player;


static void ToPlaneMode(f32 dir) {
    GetMario()->toPlaneMode(dir);
    as::Context::current()->done();
}

static bool IsShipMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_Pera->m_Type == wld::chr::PERA_SHIP;
}

static void ToRollModeImmediate() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->toRollModeImmediate();
}

static void BeginYoshiRide() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags |= wld::chr::STYLE_YOSHI_RIDE;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

static void EndYoshiRide() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags &= ~wld::chr::STYLE_YOSHI_RIDE;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

static void BeginBarrelLift() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags |= wld::chr::STYLE_BARREL_LIFT;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

static void EndBarrelLift() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags &= ~wld::chr::STYLE_BARREL_LIFT;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

static void BeginVivianHide() {
    GetMario()->beginVivianHide();
    as::Context::current()->done();
}

static void EndVivianHide() {
    GetMario()->endVivianHide();
    as::Context::current()->done();
}

static bool IsKeepPartyAbilityButton() {
    as::Context::current()->done();
    return (GetMario()->m_PartyAbilityButtons & PARTY_ABILITY_BUTTON_KEEP) != 0;
}

// FAKE: natives not decompiled yet, declared for their registration records.
static void BeginPartyAbilityStop() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StateManager->change(STATE_PARTY_ABILITY);
}
static void EndPartyAbilityStop() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (mario->isState(STATE_STOP)) {
        mario->m_StopWait->partyAbilityStop = false;
    }
    if (mario->getStateManager()->m_Current->m_Id == STATE_PARTY_ABILITY) {
        if (mario->m_StatusFlags & wld::chr::STATUS_GROUND) {
            mario->m_StateManager->change(STATE_STAY);
        } else {
            mario->m_StateManager->change(STATE_FALL);
        }
    }
}
// Waits until the plane mode has reached its PLANE_STEP_SHORTCUT step.
// 0x71008ec490
static void WaitStartPlaneMode() {
    Player* mario = GetMario();
    bool started = false;
    if (mario->isState(STATE_PLANE_MODE)) {
        state::PlaneMode* plane =
            static_cast<state::PlaneMode*>(mario->m_StateManager->m_States[STATE_PLANE_MODE].get());
        started = plane->m_Step == state::PLANE_STEP_SHORTCUT;
    }
    as::Context* context = as::Context::current();
    if (started) {
        context->done();
    } else {
        context->wait();
    }
}
// Starts the ship mode, the ship heading to `toPos` and turned to `dir`; waits while the start
// state runs.
// 0x71008ec5a0
static void ToShipMode(const math::Vec3& toPos, f32 dir) {
    Player* mario = GetMario();
    if (as::Context::running()->isFirstCall()) {
        wld::base::StateManager<Player, PlayerStateId>* manager = mario->m_StateManager.get();
        state::BeginShipMode* begin =
            static_cast<state::BeginShipMode*>(manager->m_States[STATE_SHIP_MODE_START].get());
        begin->m_Pos = toPos;
        begin->m_Angle = dir;
        manager->change(STATE_SHIP_MODE_START);
        as::Context::running()->wait();
        return;
    }
    State* current = mario->m_StateManager->m_Current;
    if (current != nullptr && current->m_Id == STATE_SHIP_MODE_START) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

// Ends the ship mode, the ship landing at `toPos` turned to `dir`; waits while the end state
// runs.
// 0x71008ec820
static void EndShipMode(const math::Vec3& toPos, f32 dir) {
    Player* mario = GetMario();
    if (as::Context::running()->isFirstCall()) {
        PlayerStateManager* manager = mario->getStateManager();
        state::EndShipMode* end =
            static_cast<state::EndShipMode*>(manager->m_States[STATE_SHIP_MODE_END].get());
        end->m_LandPos = toPos;
        end->m_LandDir = dir;
        manager->change(STATE_SHIP_MODE_END);
        as::Context::running()->wait();
        return;
    }
    State* current = mario->getStateManager()->m_Current;
    if (current != nullptr && current->m_Id == STATE_SHIP_MODE_END) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}
static bool IsKaitenHammerCharge() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (!mario->isState(STATE_KAITEN_HAMMER_START)) {
        return false;
    }
    return static_cast<state::HammerKaiten*>(mario->m_StateManager->m_States[STATE_KAITEN_HAMMER_START].get())
               ->m_Step > 0;
}
// Neither a paper mode (slit, roll, ship, plane) nor a style change or the jabara grab runs.
// 0x71008ecf50
static bool IsNormalMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    PlayerStateManager* manager = mario->getStateManager();
    State* current = manager->m_Current;
    bool special = true;
    if (current == nullptr) {
        special = (u32)(mario->m_Pera->m_Type - wld::chr::PERA_SLIT) < 3;
    } else if (current->m_Id != STATE_PLANE_MODE &&
               (u32)(mario->m_Pera->m_Type - wld::chr::PERA_SLIT) >= 3) {
        switch (current->m_Id) {
        case STATE_STOP:
            special = mario->isPrevState(STATE_JABARA_GRAB);
            break;
        case STATE_STYLE_CHANGE:
        case STATE_JABARA_GRAB:
        case STATE_SHIP_MODE_START:
        case STATE_SHIP_MODE_END:
        case STATE_SLIT_MODE_START:
        case STATE_SLIT_MODE_END:
        case STATE_ROLL_MODE_START:
        case STATE_ROLL_MODE_END:
            break;
        default:
            special = false;
            break;
        }
    }
    return !special;
}
static void RollModeMoveReset() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->getStateManager()->m_Roll.reset(mario);
}
static bool IsRollNarrowArea() {
    as::Context::current()->done();
    Player* mario = GetMario();
    if (mario->isPeraType(wld::chr::PERA_ROLL) || mario->isState(STATE_ROLL_MODE_START) ||
        mario->isState(STATE_ROLL_MODE_END)) {
        return !mario->getStateManager()->canEndRollMode();
    }
    return false;
}
// Ends the paper mode, the plane, the ship or the jabara grab with its animation; the partner
// says hello afterwards when the mode asked for it.
// 0x71008ed360
static void ToNormalMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (mario == nullptr) {
        return;
    }
    s32 type = mario->m_Pera->m_Type;
    if (type == wld::chr::PERA_ROLL) {
        mario->m_StateManager->change(STATE_ROLL_MODE_END);
        mario->m_MoveSpeed = 0.0f;
        mario->m_SystemCtrl->shipModeEnded = true;
    } else if (type == wld::chr::PERA_SLIT) {
        if (!mario->isSlitNarrowArea()) {
            mario->m_StateManager->change(STATE_SLIT_MODE_END);
            mario->m_MoveSpeed = 0.0f;
            for (wld::fld::party::Party* party : wld::fld::party::g_Manager->getPartyList()) {
                if (party->m_StyleFlags & wld::chr::STYLE_SLIT_MODE) {
                    party->changeState(wld::fld::party::STATE_END_SLIT_MODE);
                }
            }
        }
        return;
    } else {
        PlayerStateManager* manager = mario->getStateManager();
        State* current = manager->m_Current;
        if (current != nullptr && current->m_Id == STATE_PLANE_MODE) {
            Player* player = manager->m_Player;
            player->onAnimeEvent(0);
            if (player->m_Pera != nullptr) {
                player->m_Pera->update();
            }
            if (mario->isState(STATE_PLANE_MODE)) {
                static_cast<state::PlaneMode*>(mario->m_StateManager->m_Current)->m_SkipChecks = true;
            }
        } else if (type == wld::chr::PERA_SHIP) {
            state::EndShipMode* end =
                static_cast<state::EndShipMode*>(manager->m_States[STATE_SHIP_MODE_END].get());
            end->setLanding(mario->m_Position, mario->m_Dir);
            manager->change(STATE_SHIP_MODE_END);
            mario->m_MoveSpeed = 0.0f;
        } else if (current != nullptr &&
                   (current->m_Id == STATE_JABARA_GRAB ||
                    (current->m_Id == STATE_STOP && mario->isPrevState(STATE_JABARA_GRAB)) ||
                    (current->m_Id == STATE_STYLE_CHANGE &&
                     static_cast<StyleChangeState*>(current)->getNextId() == STATE_JABARA_GRAB))) {
            manager->endJabaraGrabImmediate();
            mario->m_MoveSpeed = 0.0f;
        } else {
            return;
        }
    }
    if (mario->m_SystemCtrl->shipModeEnded) {
        mario->startPartyHello();
        mario->m_SystemCtrl->shipModeEnded = false;
    }
}

// Waits while a mode change, the style change or the plane runs, or a partner is in the slit
// mode.
// 0x71008ed840
static void WaitToNormalMode() {
    Player* mario = GetMario();
    State* current = mario->m_StateManager->m_Current;
    if (current != nullptr &&
        ((u32)(current->m_Id - STATE_SHIP_MODE_START) < 6 || current->m_Id == STATE_STYLE_CHANGE ||
         current->m_Id == STATE_PLANE_MODE)) {
        as::Context::running()->wait();
        return;
    }
    for (wld::fld::party::Party* party : wld::fld::party::g_Manager->getPartyList()) {
        if (party->m_StyleFlags & wld::chr::STYLE_SLIT_MODE) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

// Sets the character's motion when it has a motion source and the motion differs (Chr::changeMotion
// inlined, as main has it here).
// FAKE: always_inline (Chr::changeMotion is noinline for its other callers).
__attribute__((always_inline)) static inline void ChangeMotionInline(wld::chr::Chr* chr, const char* name) {
    if (chr->m_ModelLoads.m_MotionSource == nullptr) {
        return;
    }
    if (std::strcmp(chr->m_ModelLoads.m_MotionName.c_str(), name) == 0) {
        return;
    }
    chr->m_ModelLoads.m_MotionName.assign(name);
    chr->m_ModelLoads.reload();
}

// Ends the paper mode, the plane, the ship, the jabara and the spin hammer at once; without
// `noPartyHello` the partner says hello at once when the mode asked for it.
// 0x71008edb70
static void ToNormalModeImmediateEx(bool noPartyHello) {
    Player* mario = GetMario();
    wld::fld::party::Party* party = wld::fld::party::g_Manager->m_Following;
    s32 type = mario->m_Pera->m_Type;
    PlayerStateManager* manager = mario->getStateManager();
    State* current = manager->m_Current;
    if (type == wld::chr::PERA_SLIT ||
        (current != nullptr && (current->m_Id & ~1) == STATE_SLIT_MODE_START)) {
        if (current != nullptr && (current->m_Id & ~1) == STATE_SLIT_MODE_START) {
            manager->change(STATE_STAY);
        }
        manager->endSlitModeImmediate();
        if (party != nullptr && (party->m_StyleFlags & wld::chr::STYLE_SLIT_MODE)) {
            party->changeAnime("静止", 0.0f, 0, false, false);
            ChangeMotionInline(party, "通常");
            party->m_StyleFlags &= ~wld::chr::STYLE_SLIT_MODE;
            if (party->m_Pera != nullptr) {
                party->m_Pera->update();
            }
        }
    } else if (current == nullptr) {
        if (type == wld::chr::PERA_ROLL) {
            manager->endRollModeImmediate();
        } else if (type == wld::chr::PERA_SHIP) {
            manager->endShipModeImmediate();
        } else if (mario->isBarrelLift() && party != nullptr) {
            party->forceCancelAction();
        }
    } else if (type == wld::chr::PERA_ROLL || (current->m_Id & ~1) == STATE_ROLL_MODE_START) {
        if ((current->m_Id & ~1) == STATE_ROLL_MODE_START) {
            manager->change(STATE_STAY);
        }
        manager->endRollModeImmediate();
    } else if (current->m_Id == STATE_PLANE_MODE) {
        mario->m_SystemCtrl->immediateEnd = true;
        manager->change(STATE_STAY);
        manager->endPlaneModeImmediate();
    } else if (type == wld::chr::PERA_SHIP) {
        manager->endShipModeImmediate();
    } else if (current->m_Id == STATE_JABARA_GRAB ||
               (current->m_Id == STATE_STYLE_CHANGE &&
                static_cast<StyleChangeState*>(current)->getNextId() == STATE_JABARA_GRAB) ||
               (current->m_Id == STATE_STOP && mario->isPrevState(STATE_JABARA_GRAB))) {
        manager->endJabaraGrabImmediate();
    } else if (current->m_Id == STATE_KAITEN_HAMMER_SWING || current->m_Id == STATE_KAITEN_HAMMER_START) {
        manager->endHammerKaitenImmediate();
    } else if (current->m_Id == STATE_JABARA_JUMP) {
        manager->endJabaraJumpImmediate();
    } else if (mario->isBarrelLift() && party != nullptr) {
        party->forceCancelAction();
    }
    mario->m_SystemCtrl->immediateEnd = false;
    if (!noPartyHello && mario->m_SystemCtrl->shipModeEnded) {
        mario->m_SystemCtrl->shipModeEnded = false;
        mario->startPartyHelloImmediate();
    }
    as::Context::current()->done();
}

__attribute__((always_inline)) static inline wld::chr::HitShape::Part* FindPart(wld::chr::HitShape* hitShape,
                                                                               std::string_view name) {
    collision::hit::ShapeObj* shape =
        reinterpret_cast<collision::object::ShapeList*>(&hitShape->parts)->GetShape(name);
    if (shape == nullptr) {
        static collision::hit::ShapeObj s_Empty = []() {
            collision::hit::ShapeObj empty;
            empty.m_Active = false;
            return empty;
        }();
        shape = &s_Empty;
    }
    return reinterpret_cast<wld::chr::HitShape::Part*>(shape);
}

// The player's collision shape is in the group of Vivian's hiding.
// 0x71008ee700
static bool IsVivianShadow() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return FindPart(mario->m_HitShape, ".")->group == VIVIAN_HIDE_GROUP;
}

// The same, or the player's actions are turned off (ACTION_NO_ACT).
// 0x71008ee880
static bool IsVivianShadowAll() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (FindPart(mario->m_HitShape, ".")->group == VIVIAN_HIDE_GROUP) {
        return true;
    }
    return (mario->m_Flags->action & ACTION_NO_ACT) != 0;
}
static void SetFixedSlitMode(bool fixed) {
    g_MoveWork.fixedSlitMode = fixed;
    as::Context::current()->done();
}
static bool IsSlitNarrowArea() {
    as::Context::current()->done();
    Player* mario = GetMario();
    if (mario->isPeraType(wld::chr::PERA_SLIT) && !mario->isState(STATE_SLIT_MODE_START) &&
        !mario->isState(STATE_SLIT_MODE_END)) {
        return mario->isSlitNarrowArea();
    }
    return false;
}
static bool IsBusyPartyHello() {
    Player* mario = GetMario();
    as::Context::current()->done();
    as::Context* context = mario->m_PartyEvent.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}
static void CancelPartyHello() {
    Player* mario = GetMario();
    as::Context* context = mario->m_PartyEvent.get();
    if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(mario->m_PartyEvent, true);
        mario->m_PartyEvent.reset();
    }
    as::Context::current()->done();
}
// The player's model faces left of the camera's view (the roll mode then ends towards the left).
// 0x71008ef1a0
static bool CheckLeftForEndRollMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    f32 camAngle = mario->m_ModelLoads.m_Model->getCamAngle();
    f32 dir = mario->m_ModelDir;
    f32 camera = std::fmod(camAngle + 180.0f, 360.0f);
    camera = std::fmod(camera + 360.0f, 360.0f) + 0.0f;
    dir = std::fmod(dir, 360.0f);
    dir = std::fmod(dir + 360.0f, 360.0f) + 0.0f;
    if (std::fabs(dir - camera) >= 180.0f) {
        if (dir < camera) {
            dir += 360.0f;
        } else {
            dir -= 360.0f;
        }
    }
    return dir - camera > 0.0f;
}

static void ToShipMode() {
    Player* mario = GetMario();
    math::Vec3 pos = mario->m_Position;
    ToShipMode(pos, mario->m_Dir);
}

static bool IsShipModeAll() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (mario->m_Pera->m_Type == wld::chr::PERA_SHIP) {
        return true;
    }
    State* current = mario->m_StateManager->m_Current;
    return current != nullptr && (current->m_Id & ~1) == STATE_SHIP_MODE_START;
}

static void ToNormalModeImmediate() {
    ToNormalModeImmediateEx(false);
}

static bool IsYoshiRide() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isYoshiRide();
}

static bool IsBarrelLift() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isBarrelLift();
}

static bool IsStyleChanging() {
    State* current = GetMario()->m_StateManager->m_Current;
    bool changing = false;
    if (current != nullptr) {
        switch (current->m_Id) {
            case STATE_STYLE_CHANGE:
            case STATE_SHIP_MODE_START:
            case STATE_SHIP_MODE_START + 1:
            case STATE_SHIP_MODE_START + 2:
            case STATE_SHIP_MODE_START + 3:
            case STATE_SHIP_MODE_START + 4:
            case STATE_SHIP_MODE_START + 5:
                changing = true;
                break;
        }
    }
    as::Context::current()->done();
    return changing;
}

static bool IsStyleCharging() {
    State* current = GetMario()->m_StateManager->m_Current;
    bool charging = false;
    if (current != nullptr) {
        charging = current->m_Id == STATE_KAITEN_HAMMER_START || current->m_Id == STATE_JABARA_JUMP;
    }
    as::Context::current()->done();
    return charging;
}

static void WaitPartyChange() {
    u32 event = GetMario()->m_Flags->event;
    as::Context* context = as::Context::current();
    if ((event & EVENT_PARTY_CHANGE) != 0) {
        context->wait();
    } else {
        context->done();
    }
}

// 0x71008ecc30
static bool IsJabaraGrab() {
    Player* mario = GetMario();
    as::Context::current()->done();
    PlayerStateManager* manager = mario->getStateManager();
    State* current = manager->m_Current;
    if (current == nullptr) {
        return false;
    }
    if (current->m_Id == STATE_STOP) {
        State* previous = manager->m_Prev;
        return previous != nullptr && previous->m_Id == STATE_JABARA_GRAB;
    }
    if (current->m_Id == STATE_JABARA_GRAB) {
        return true;
    }
    if (current->m_Id == STATE_STYLE_CHANGE) {
        return static_cast<StyleChangeState*>(current)->m_NextId == STATE_JABARA_GRAB;
    }
    return false;
}

static bool IsJabaraGrabMove() {
    Player* mario = GetMario();
    as::Context::current()->done();
    PlayerStateManager* manager = mario->getStateManager();
    State* current = manager->m_Current;
    if (current == nullptr) {
        return false;
    }
    if (current->m_Id == STATE_STOP) {
        State* previous = manager->m_Prev;
        return previous != nullptr && previous->m_Id == STATE_JABARA_GRAB;
    }
    return current->m_Id == STATE_JABARA_GRAB;
}

static void SetDisableAAccessFromPartyAbility(bool disable) {
    g_Manager->m_Param->m_DisableAAccessFromPartyAbility = disable;
    as::Context::current()->done();
}

static as::RegisterGlobalFunction s_BeginPartyAbilityStop("player", asFUNCTION(BeginPartyAbilityStop), "void BeginPartyAbilityStop(void)");
static as::RegisterGlobalFunction s_EndPartyAbilityStop("player", asFUNCTION(EndPartyAbilityStop), "void EndPartyAbilityStop(void)");
static as::RegisterGlobalFunction s_ToPlaneMode("player", asFUNCTION(ToPlaneMode), "void ToPlaneMode(float dir)");
static as::RegisterGlobalFunction s_WaitStartPlaneMode("player", asFUNCTION(WaitStartPlaneMode), "void WaitStartPlaneMode()");
static as::RegisterGlobalFunction s_ToShipMode("player", asFUNCTIONPR(ToShipMode, (const math::Vec3&, f32), void), "void ToShipMode(const math::Vec3& toPos, float dir)");
static as::RegisterGlobalFunction s_ToShipMode2("player", asFUNCTIONPR(ToShipMode, (), void), "void ToShipMode()");
static as::RegisterGlobalFunction s_EndShipMode("player", asFUNCTION(EndShipMode), "void EndShipMode(const math::Vec3& toPos, float dir)");
static as::RegisterGlobalFunction s_IsShipMode("player", asFUNCTION(IsShipMode), "bool IsShipMode()");
static as::RegisterGlobalFunction s_IsShipModeAll("player", asFUNCTION(IsShipModeAll), "bool IsShipModeAll()");
static as::RegisterGlobalFunction s_IsJabaraGrab("player", asFUNCTION(IsJabaraGrab), "bool IsJabaraGrab()");
static as::RegisterGlobalFunction s_IsJabaraGrabMove("player", asFUNCTION(IsJabaraGrabMove), "bool IsJabaraGrabMove()");
static as::RegisterGlobalFunction s_IsKaitenHammerCharge("player", asFUNCTION(IsKaitenHammerCharge), "bool IsKaitenHammerCharge()");
static as::RegisterGlobalFunction s_IsNormalMode("player", asFUNCTION(IsNormalMode), "bool IsNormalMode()");
static as::RegisterGlobalFunction s_ToRollModeImmediate("player", asFUNCTION(ToRollModeImmediate), "void ToRollModeImmediate()");
static as::RegisterGlobalFunction s_RollModeMoveReset("player", asFUNCTION(RollModeMoveReset), "void RollModeMoveReset()");
static as::RegisterGlobalFunction s_IsRollNarrowArea("player", asFUNCTION(IsRollNarrowArea), "bool IsRollNarrowArea(void)");
static as::RegisterGlobalFunction s_ToNormalMode("player", asFUNCTION(ToNormalMode), "void ToNormalMode(void)");
static as::RegisterGlobalFunction s_WaitToNormalMode("player", asFUNCTION(WaitToNormalMode), "void WaitToNormalMode(void)");
static as::RegisterGlobalFunction s_ToNormalModeImmediateEx("player", asFUNCTION(ToNormalModeImmediateEx), "void ToNormalModeImmediateEx(bool no_party_hello)");
static as::RegisterGlobalFunction s_ToNormalModeImmediate("player", asFUNCTION(ToNormalModeImmediate), "void ToNormalModeImmediate(void)");
static as::RegisterGlobalFunction s_BeginYoshiRide("player", asFUNCTION(BeginYoshiRide), "void BeginYoshiRide()");
static as::RegisterGlobalFunction s_EndYoshiRide("player", asFUNCTION(EndYoshiRide), "void EndYoshiRide()");
static as::RegisterGlobalFunction s_IsYoshiRide("player", asFUNCTION(IsYoshiRide), "bool IsYoshiRide()");
static as::RegisterGlobalFunction s_BeginBarrelLift("player", asFUNCTION(BeginBarrelLift), "void BeginBarrelLift()");
static as::RegisterGlobalFunction s_EndBarrelLift("player", asFUNCTION(EndBarrelLift), "void EndBarrelLift()");
static as::RegisterGlobalFunction s_IsBarrelLift("player", asFUNCTION(IsBarrelLift), "bool IsBarrelLift()");
static as::RegisterGlobalFunction s_BeginVivianHide("player", asFUNCTION(BeginVivianHide), "void BeginVivianHide()");
static as::RegisterGlobalFunction s_EndVivianHide("player", asFUNCTION(EndVivianHide), "void EndVivianHide()");
static as::RegisterGlobalFunction s_IsVivianShadow("player", asFUNCTION(IsVivianShadow), "bool IsVivianShadow()");
static as::RegisterGlobalFunction s_IsVivianShadowAll("player", asFUNCTION(IsVivianShadowAll), "bool IsVivianShadowAll()");
static as::RegisterGlobalFunction s_IsKeepPartyAbilityButton("player", asFUNCTION(IsKeepPartyAbilityButton), "bool IsKeepPartyAbilityButton(void)");
static as::RegisterGlobalFunction s_SetDisableAAccessFromPartyAbility("player", asFUNCTION(SetDisableAAccessFromPartyAbility), "void SetDisableAAccessFromPartyAbility(bool disable)");
static as::RegisterGlobalFunction s_SetFixedSlitMode("player", asFUNCTION(SetFixedSlitMode), "void SetFixedSlitMode(bool fixed)");
static as::RegisterGlobalFunction s_IsSlitNarrowArea("player", asFUNCTION(IsSlitNarrowArea), "bool IsSlitNarrowArea(void)");
static as::RegisterGlobalFunction s_IsStyleChanging("player", asFUNCTION(IsStyleChanging), "bool IsStyleChanging(void)");
static as::RegisterGlobalFunction s_IsStyleCharging("player", asFUNCTION(IsStyleCharging), "bool IsStyleCharging(void)");
static as::RegisterGlobalFunction s_IsBusyPartyHello("player", asFUNCTION(IsBusyPartyHello), "bool IsBusyPartyHello()");
static as::RegisterGlobalFunction s_CancelPartyHello("player", asFUNCTION(CancelPartyHello), "void CancelPartyHello()");
static as::RegisterGlobalFunction s_CheckLeftForEndRollMode("player", asFUNCTION(CheckLeftForEndRollMode), "bool CheckLeftForEndRollMode()");
static as::RegisterGlobalFunction s_WaitPartyChange("player", asFUNCTION(WaitPartyChange), "void WaitPartyChange()");
