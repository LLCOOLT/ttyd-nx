#pragma once

// A partner on the field (RTTI wld::fld::party::Party, a character; constructor 0x7100423090).
// Only what the natives use is mapped.

#include <string>

#include "as/handle.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "types.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/handle.h"

namespace wld {
namespace fld {
namespace party {

// A timed state effect on a partner (the object at 0x2448; the class is not mapped).
class Affect {
public:
    // Starts effect `type` on `owner` for `frames` frames, or for good when it is -1 (0x710050196c).
    void start(chr::Chr* owner, s32 type, s32 frames);
};

// What a partner floats on (the object at 0x12f0; the class is not mapped).
struct FloatState {
    u8 pad_0[0x24];
    bool floating;  // 0x24 (IsFloating)
};

class Party : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Party, chr::Chr>(); }

    // Runs the script function `funcName` as the partner's action (0x710042f4b4).
    void switchAction(std::string funcName);
    void stopActionScript();  // 0x710042f5cc
    // Ends the stop called `stopName` (party::Restart; "#no_name" for an unnamed one). 0x710042e7dc.
    void restart(std::string stopName);
    // Ends the partner's action; `forceResetFollow` also resets its following (party::StopWait's
    // force_reset_follow; party::CancelDamage passes false). 0x710042fbb8.
    void resetAction(bool forceResetFollow);

    // The damage reactions of the party::Damage* natives.
    void damageKnockBack(f32 dir);                                  // 0x7100432574
    void damageYoko();                                              // 0x710043307c
    void damageToge();                                              // 0x7100430fdc
    void damageToge(const math::Vec3& returnPos);                   // 0x7100433b48
    void damageElectric();                                          // 0x71004346a8
    void damageElectric(const math::Vec3& returnPos0, const math::Vec3& returnPos1);  // 0x71004351ac
    void damageWaterDeep();                                         // 0x7100431aa8
    void damageFire();                                              // 0x7100435dd8

    void setNearFollow(bool near) { m_NearFollow = near; }
    void setStepEffectWhileStop(bool enable) { m_StepEffectWhileStop = enable; }

    u8 pad_f20[0x12a0 - 0xf20];
    as::ContextHandle m_SubCommand;  // 0x12a0 (SetSubCommand)
    u8 pad_12b8[0x12f0 - 0x12b8];
    FloatState* m_FloatState;     // 0x12f0
    u8 pad_12f8[0x1360 - 0x12f8];
    math::Vec3 m_ValidHomePos;    // 0x1360 (CalcHomePos, GetValidHomePos, SetValidHomePos)
    u8 pad_1370[0x1380 - 0x1370];
    f32 m_NowDir;                 // 0x1380 (Update_m_nowDir)
    u8 pad_1384[0x1390 - 0x1384];
    math::Vec3 m_FollowOffsetPosition;  // 0x1390 (SetFollowOffsetPosition)
    u8 pad_13a0;
    bool m_JumpDisabled;          // 0x13a1 (party::DisableJump)
    u8 pad_13a2[0x242c - 0x13a2];
    s32 m_StayCount;              // 0x242c: IsStay once above 2
    u8 pad_2430[0x2448 - 0x2430];
    Affect m_Affect;              // 0x2448 (SetAffect)
    u8 pad_2449[0x2598 - 0x2449];
    as::ContextHandle m_ActionContext;  // 0x2598: the action script (IsActioinBusy)
    u8 pad_25b0[0x25d0 - 0x25b0];
    std::string m_HammerHitFunc;  // 0x25d0: ResetAction sets "void hammer_hit(string)"
    u8 pad_25e8[0x2610 - 0x25e8];
    s32 m_PartyMemberType;        // 0x2610 (GetPartyMemberType)
    u8 pad_2614[0x2630 - 0x2614];
    s32 m_LostLevel;              // 0x2630 (ResetLostLevel)
    bool m_StepEffectWhileStop;   // 0x2634 (EnableStepEffectWhileStop)
    u8 pad_2635[0x2638 - 0x2635];
    bool m_StopFall;              // 0x2638
    bool m_StopResolve;           // 0x2639
    bool m_StrongStopResolve;     // 0x263a
    bool m_NearFollow;            // 0x263b
    s32 m_LostTime;               // 0x263c (ResetLostLevel)
    bool m_FollowTakingPlayer;    // 0x2640 (EnableFollowTakingPlayer)
    u8 pad_2641[0x2748 - 0x2641];
    bool m_MoveSound;             // 0x2748 (EnableMoveSound)
    u8 pad_2749[0x2758 - 0x2749];
    chr::ChrHandle m_KouraHitChr;  // 0x2758 (GetKouraHitChr, ResetKouraHitChr)
    bool m_ReleaseAbilityKeep;    // 0x2778
};

// The script type party::Handle (0x20 bytes; RTTI wld::fld::party::PartyHandle). Its vtable is defined
// outside the natives.
}  // namespace party
}  // namespace fld
}  // namespace wld

// FAKE: util::Handle<Party>'s vtable is reached through the GOT, as when another unit defines it.
extern template class util::Handle<wld::fld::party::Party>;

namespace wld {
namespace fld {
namespace party {

class PartyHandle : public Handle<Party> {
public:
    PartyHandle() {}
    explicit PartyHandle(Party* party) : Handle<Party>(party) {}
    PartyHandle(const PartyHandle& h) : Handle<Party>(h.get()) {}
    explicit PartyHandle(const chr::ChrHandle& h) : Handle<Party>(chr::DynamicCast<Party>(h.get())) {}
    virtual ~PartyHandle();
    PartyHandle& operator=(const PartyHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x710057690c).
    chr::ChrHandle toChrHandle() const;
};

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
