#pragma once

// A partner on the field (RTTI wld::fld::party::Party, a character; constructor 0x7100423090).
// Only what the natives use is mapped.

#include <string>
#include <vector>

#include "as/handle.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/chr/script_func.h"
#include "wld/fld/handles.h"
#include "wld/handle.h"
#include "wld/res/res.h"

namespace wld {
namespace fld {
namespace player {
class SubModel;
}  // namespace player
namespace party {

// A timed state effect on a partner (the object at 0x2448; the class is not mapped).
class Affect {
public:
    // Starts effect `type` on `owner` for `frames` frames, or for good when it is -1 (0x710050196c).
    void start(chr::Chr* owner, s32 type, s32 frames);
};

// The character a partner targets: one of two (the object at 0x1300; the class is not mapped).
struct Target {
    chr::Chr* get() const { return isSecond ? second : first; }

    bool isSecond;
    chr::Chr* first;   // 0x08
    chr::Chr* second;  // 0x10
};

// What a partner floats on (the object at 0x12f0; the class is not mapped).
struct FloatState {
    u8 pad_0[0x24];
    bool floating;  // 0x24 (IsFloating)
    u8 pad_25[0x28 - 0x25];
    // The partner's action script, null for a partner without one, and the namespace of its
    // functions ("void <namespace>::force_cancel_action(void)").
    const char* actionScript;     // 0x28
    const char* actionNamespace;  // 0x30
    u8 pad_38[0x68 - 0x38];
    void* keyControl;  // 0x68: what Party::getKeyControl returns
};

class Party;

// A flag of the partner that scripts request (three bytes; the class name is not known). While the
// value changes (m_Prev and m_Current differ) the new value counts, else the request.
struct Flag {
    bool get() const { return m_Prev ? (m_Current && m_Request) : (m_Current || m_Request); }

    bool m_Prev;
    bool m_Current;
    bool m_Request;
};

// Partner states (RTTI wld::fld::party::PartyStateId): the ids the PartyStateManager constructor
// stores each state at.
enum PartyStateId {
    STATE_INIT = 0,
    STATE_STAY = 1,
    STATE_WALK = 2,
    STATE_DASH = 3,
    STATE_JUMP = 4,
    STATE_JUMP_DIR = 5,
    STATE_FALL = 6,
    STATE_FALL_DIR = 7,
    STATE_LANDING = 8,
    STATE_RETURN = 9,
    STATE_STOP = 10,
    STATE_COMMAND = 11,
    STATE_COMMAND_HINT = 12,
    STATE_BEGIN_SLIT_MODE = 13,
    STATE_END_SLIT_MODE = 14,
    STATE_NUM = 15,
};
// A state of the partner's state machine (RTTI wld::base::State<wld::fld::party::Party>).
typedef base::State<Party> State;

// The partner's state machine (RTTI wld::fld::party::PartyStateManager, the object at 0xf20).
class PartyStateManager : public base::StateManager<Party, PartyStateId> {
public:
    explicit PartyStateManager(Party* party);  // 0x71005769b8
    ~PartyStateManager() override;

    Party* m_Party;  // 0x40
};

class Party : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Party, chr::Chr>(); }

    // Declared first so that it stays the key function: the vtable is not emitted until the
    // destructor is written.
    ~Party() override;  // 0x71004236fc
    // 0x710042b4ec: neither of the partner's scripts runs and Mario's action flags let it be
    // called. Not decompiled.
    bool canBeCalled();
    void onUpdateBegin() override;   // 0x710042cc10: empty
    void updateChildren() override;  // 0x7100429f58
    void show() override;            // 0x710042cc3c
    void hide() override;            // 0x710042cce4
    void updateDispModel(bool on) override;  // 0x710042cd7c
    void setCheckToHitMap(bool enable) override;       // 0x71004368a4
    void setCheckToHitMapUpper(bool enable) override;  // 0x71004368f8
    void setCheckToHitMapLower(bool enable) override;  // 0x7100436908
    void setCheckToHitMapSide(bool enable) override;   // 0x7100436918
    bool isCheckToHitMapUpper() override;  // 0x7100436928
    bool isCheckToHitMapLower() override;  // 0x7100436934
    bool isCheckToHitMapSide() override;   // 0x7100436940
    bool isBeginSlitMode() override;  // 0x710043694c
    bool isEndSlitMode() override;    // 0x7100436970
    bool isSlitMode() override;       // 0x7100436994
    bool isModeDirLeft() override;    // 0x71004369e8
    // Changes to the state `id`, keeping the one left.
    void changeState(PartyStateId id) {
        m_PrevStateId = m_StateManager->m_Current->m_Id;
        m_StateManager->change(id);
    }

    // In the init and stay states always; else the base's answer (0x710042d098).
    bool isDrawn() override;
    math::Vec3 getPos() override;     // 0x710042d0c4: Mario's
    void* getKeyControl() override;   // 0x710042f6c4

    // Runs the script function `funcName` as the partner's action (0x710042f4b4).
    void switchAction(std::string funcName);
    void stopActionScript();  // 0x710042f5cc
    // Runs the function `decl` of the partner's script as its action, named "<partner>_action",
    // after stopping the action in progress (0x710042ef08). The function is looked up in the
    // partner's script, the script resource it was created from, then the map's.
    as::ContextHandle runAction(const char* decl);
    // Stops the partner for the stop called `stopName` (party::Stop, StopWait). 0x710042e5dc.
    void stop(bool waitGround, bool noMove, std::string stopName);
    // Ends the stop called `stopName` (party::Restart; "#no_name" for an unnamed one). 0x710042e7dc.
    void restart(std::string stopName);
    // Ends the partner's action; `forceResetFollow` also resets its following (party::StopWait's
    // force_reset_follow; party::CancelDamage passes false). 0x710042fbb8.
    void resetAction(bool forceResetFollow);

    // Runs the action's "call_party" after ending the action in progress (0x710042f7bc).
    void callParty();
    // Stops the partner's command and runs its action's "cancel_action", unless a cancel is
    // already running (0x710042ff2c); the forced form stops that one first (0x71004303a4).
    void cancelAction();
    void forceCancelAction();
    // Starts the action's "stay_event" unless it is running (0x7100430828).
    void startStayEvent();

    // The damage reactions of the party::Damage* natives.
    void damageKnockBack(f32 dir);                                  // 0x7100432574
    void damageYoko();                                              // 0x710043307c
    void damageToge();                                              // 0x7100430fdc
    void damageToge(const math::Vec3& returnPos);                   // 0x7100433b48
    void damageElectric();                                          // 0x71004346a8
    void damageElectric(const math::Vec3& returnPos0, const math::Vec3& returnPos1);  // 0x71004351ac
    void damageWaterDeep();                                         // 0x7100431aa8
    void damageFire();                                              // 0x7100435dd8

    // What the Dash, Walk, Stay, Landing, Return and EndSlitMode states do after the collision:
    // changes to the falling states when the partner has left the ground (0x7100577f90).
    void postCollisionCommon();

    void setNearFollow(bool near) { m_NearFollow = near; }
    void setStepEffectWhileStop(bool enable) { m_StepEffectWhileStop = enable; }

    PartyStateManager* m_StateManager;  // 0xf20
    // Where the partner's event functions are looked up: its own script, then the script
    // module it was created from, then the field's.
    as::ScriptHandle m_Script;    // 0xf28
    res::ResHandle m_ScriptRes;   // 0xf40
    u8 pad_f60[0x1138 - 0xf60];
    // The script functions of the partner's action: "call_party", "cancel_action" and
    // "force_cancel_action", "stay_event" (only their scripts are read here).
    chr::ScriptFunc m_CommandFunc;  // 0x1138
    chr::ScriptFunc m_CancelFunc;   // 0x11a8
    chr::ScriptFunc m_StayFunc;     // 0x1218
    // The contexts running them.
    as::ContextHandle m_Command;      // 0x1288: "call_party"
    as::ContextHandle m_SubCommand;   // 0x12a0 (SetSubCommand)
    as::ContextHandle m_CancelAction;  // 0x12b8: "cancel_action" or "force_cancel_action"
    as::ContextHandle m_StayEvent;    // 0x12d0: "stay_event"
    u8 pad_12e8[0x12f0 - 0x12e8];
    FloatState* m_FloatState;     // 0x12f0
    u8 pad_12f8[0x1300 - 0x12f8];
    Target m_Target;              // 0x1300 (GetTargetChr)
    u8 pad_1318[0x1360 - 0x1318];
    math::Vec3 m_ValidHomePos;    // 0x1360 (CalcHomePos, GetValidHomePos, SetValidHomePos)
    u8 pad_1370[0x1380 - 0x1370];
    f32 m_NowDir;                 // 0x1380 (Update_m_nowDir)
    u8 pad_1384[0x1390 - 0x1384];
    math::Vec3 m_FollowOffsetPosition;  // 0x1390 (SetFollowOffsetPosition)
    // Copied each frame from the character the partner follows (0x710042ba18); while set,
    // leaving the Fall and FallDir states does not show the model again.
    bool m_KeepHidden;            // 0x13a0
    bool m_JumpDisabled;          // 0x13a1 (party::DisableJump)
    u8 pad_13a2[0x2420 - 0x13a2];
    s32 m_PrevStateId;            // 0x2420: the state left by the last changeState
    u8 pad_2424[0x242c - 0x2424];
    s32 m_StayCount;              // 0x242c: IsStay once above 2
    u8 pad_2430[0x2448 - 0x2430];
    Affect m_Affect;              // 0x2448 (SetAffect)
    u8 pad_2449[0x2598 - 0x2449];
    as::ContextHandle m_ActionContext;  // 0x2598: the action script (IsActioinBusy)
    u8 pad_25b0[0x25d0 - 0x25b0];
    // The declaration of the action script's function: "void <name>(string)" (switchAction;
    // party::ResetAction sets "void hammer_hit(string)").
    std::string m_ActionFunc;     // 0x25d0
    u8 pad_25e8[0x2610 - 0x25e8];
    s32 m_PartyMemberType;        // 0x2610 (GetPartyMemberType)
    u8 pad_2614[0x261a - 0x2614];
    // The stop of scripts (party::Stop, StopWait, Restart): requested by the first stop and cleared
    // by the restart of the last one, with the stop's options.
    Flag m_StopRequest;           // 0x261a (IsStopRequest)
    Flag m_StopWaitGround;        // 0x261d: wait_ground
    u8 pad_2620;
    bool m_ActionStarted;         // 0x2621: set by runAction, cleared by resetAction
    u8 pad_2622[0x2626 - 0x2622];
    bool m_StopNoMove;            // 0x2626: no_move
    u8 pad_2627[0x2630 - 0x2627];
    s32 m_LostLevel;              // 0x2630 (ResetLostLevel)
    bool m_StepEffectWhileStop;   // 0x2634 (EnableStepEffectWhileStop)
    u8 pad_2635[0x2638 - 0x2635];
    bool m_StopFall;              // 0x2638
    bool m_StopResolve;           // 0x2639
    bool m_StrongStopResolve;     // 0x263a
    bool m_NearFollow;            // 0x263b
    s32 m_LostTime;               // 0x263c (ResetLostLevel)
    bool m_FollowTakingPlayer;    // 0x2640 (EnableFollowTakingPlayer)
    // Which sides of the map the partner collides with (setCheckToHitMapUpper, ...).
    bool m_CheckToHitMapUpper;    // 0x2641
    bool m_CheckToHitMapLower;    // 0x2642
    bool m_CheckToHitMapSide;     // 0x2643
    u8 pad_2644[0x2678 - 0x2644];
    // The names of the stops in force ("#no_name" for an unnamed one).
    std::vector<std::string> m_StopNames;  // 0x2678
    s32 m_StopTime;               // 0x2690: reset by the first stop
    u8 pad_2694[0x26c4 - 0x2694];
    s32 m_ReturnCount;            // 0x26c4: advanced by the Return state's update; cleared by its enter and by Stay's exit
    u8 pad_26c8[0x2748 - 0x26c8];
    bool m_MoveSound;             // 0x2748 (EnableMoveSound)
    u8 pad_2749[0x2750 - 0x2749];
    // The model shown in the slit mode (party::ChangeSlitAnime).
    player::SubModel* m_SlitModel;  // 0x2750
    chr::ChrHandle m_KouraHitChr;  // 0x2758 (GetKouraHitChr, ResetKouraHitChr)
    bool m_ReleaseAbilityKeep;    // 0x2778
};

// The script type party::Handle: wld/fld/handles.h. Its constructors:
inline PartyHandle::PartyHandle(Party* party) : Handle<Party>(party) {}
inline PartyHandle::PartyHandle(const PartyHandle& h) : Handle<Party>(h.get()) {}
inline PartyHandle::PartyHandle(const chr::ChrHandle& h) : Handle<Party>(chr::DynamicCast<Party>(h.get())) {}

// The partner called `name` (0x71003f7ff0), among those of `owner`'s script.
PartyHandle GetHandle(const char* name, PartyHandle owner);

// The partners' debug names, by party id ("なし", "クリスチーヌ", ...; 0x7100ebe850), and the
// extra partners', from EXPARTY_NONE (8) on (0x7100ebe8d0). Every unit reaches them directly.
const s32 EX_PARTY_NAME_COUNT = 13;
extern __attribute__((visibility("hidden"))) const char* const g_PartyNames[pouch::PARTY_COUNT];
extern __attribute__((visibility("hidden"))) const char* const g_ExPartyNames[EX_PARTY_NAME_COUNT];

}  // namespace party
}  // namespace fld
}  // namespace wld

// FAKE: see wld::chr::StaticChrType.
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::party::Party, wld::chr::Chr>();
