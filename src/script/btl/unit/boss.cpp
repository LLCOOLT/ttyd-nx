// The script namespace `btl::unit::boss`: natives for boss battle units (the Shadow Queen's
// hands, the Smorg, the X-Naut horde, the fake Mario, the Shadow Sirens and the Magnus von
// Grapple satellites) and the namespace's registration records.

#include <cstring>
#include <string>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/btl/battle.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/stage.h"
#include "wld/btl/unit/boss/boss.h"
#include "wld/btl/unit/boss/constants.h"
#include "wld/btl/unit/boss/moamoa.h"
#include "wld/btl/unit/boss/zakogun.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/enemy/enemy.h"
#include "wld/btl/unit/parts.h"
#include "wld/fld/nannpc.h"

using namespace wld;
using namespace wld::btl;
using namespace wld::btl::unit;
using namespace wld::btl::unit::boss;

// FAKE: declared again as hidden, so that the callbacks are reached directly, as from their own file.
namespace wld::btl::unit::boss {
__attribute__((visibility("hidden"))) void ZakogunExtInit();
__attribute__((visibility("hidden"))) void ZakogunExtMain();
__attribute__((visibility("hidden"))) void QueenHandInit();
__attribute__((visibility("hidden"))) void QueenHandMain();
}  // namespace wld::btl::unit::boss

struct QueenHandWork;

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/**
 * The crowd entries the swarm of small hands is set up from (defined in
 * src/wld/btl/unit/boss/black_peach.cpp).
 */
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) fld::nannpc::Entry g_QueenHandEntries[15];

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld

/** Fills the table of the Shadow Queen's thousand small hands. */
static void shadow_queen_1000() {
    // The swarm's crowd entries: seven waiting hands and seven stopped ones, 8 frames apart.
    fld::nannpc::Entry* entry = g_QueenHandEntries;
// Kept (possibly original): the loop stays rolled, as in the game.
#pragma clang loop unroll(disable)
    for (s32 frame = 0; frame < 0x38; frame += 8) {
        entry->chr = "c_s_hand";
        entry->anime = "N_Small_WaitA1";
        entry->frame = static_cast<f32>(frame);
        entry++;
    }
// Kept (possibly original): the loop stays rolled, as in the game.
#pragma clang loop unroll(disable)
    for (s32 frame = 0; frame < 0x38; frame += 8) {
        entry->chr = "c_s_hand";
        entry->anime = "N_Small_StopA1";
        entry->frame = static_cast<f32>(frame);
        entry++;
    }
    entry->chr = nullptr;
    fld::nannpc::SetupWithCount(100, g_QueenHandEntries, QueenHandInit, QueenHandMain, nullptr);
    as::Context::current()->done();
}

/** Clears the audience away for the Shadow Queen. */
static void queen_kankyaku_delete_evt() {
    wld::btl::unit::boss::QueenKankyakuDeleteEvt();
    as::Context::current()->done();
}

/** Lets the small hands come out and waits for them. */
static void queen_hand_small_entry_evt() {
    s32 result = wld::btl::unit::boss::QueenHandSmallEntryEvt(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->end(as::NATIVE_SUSPEND);
}

/** Lets the small hands come back and waits for them. */
static void queen_hand_small_recovery_evt() {
    s32 result = wld::btl::unit::boss::QueenHandSmallRecoveryEvt(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->end(as::NATIVE_SUSPEND);
}

/** Lets the small hands die and waits for them. */
static void queen_hand_small_dead_evt() {
    s32 result = wld::btl::unit::boss::QueenHandSmallDeadEvt(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->end(as::NATIVE_SUSPEND);
}

/** Moves the whole swarm of small hands. */
static void queen_hand_small_1000hand_set_offset_evt(f32 x, f32 y, f32 z) {
    wld::btl::unit::boss::QueenHandSmallSetOffset(x, y, z);
    as::Context::current()->done();
}

/** The first step of the Shadow Queen's draining of the audience. */
static void queen_hp_drain_1_evt() {
    s32 result = wld::btl::unit::boss::QueenHpDrain1Evt(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->end(as::NATIVE_SUSPEND);
}

/** The second step of the draining. */
static void queen_hp_drain_2_evt() {
    // The native's work variable holds the count (an int, kept between calls).
    // The first lookup tests the thread's slot but not the proxy.
    as::Manager* manager = as::g_Manager;
    u32 thread = as::g_ProxyAS->GetThreadIndex();
    asIScriptContext* slot = manager->m_CurrentContexts[thread];
    as::Context* context = slot != nullptr ? static_cast<as::Context*>(slot->GetCustomPointer()) : nullptr;
    s32 result = QueenHpDrain2Evt(as::Context::running()->isFirstCall(), &context->m_NativeWork.refInt());
    context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->end(as::NATIVE_SUSPEND);
}

/** The third step of the draining. */
static void queen_hp_drain_3_evt() {
    s32 result = wld::btl::unit::boss::QueenHpDrain3Evt(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->end(as::NATIVE_SUSPEND);
}

/** The fifth step of the draining. */
static void queen_hp_drain_5_evt() {
    s32 result = wld::btl::unit::boss::QueenHpDrain5Evt(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->end(as::NATIVE_SUSPEND);
}

/** The first step of the small hands' dragging. */
static void queen_hand_small_drag_1_evt() {
    s32 result = wld::btl::unit::boss::QueenHandSmallDrag1Evt(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->end(as::NATIVE_SUSPEND);
}

/** The second step of the dragging. */
static void queen_hand_small_drag_2_evt() {
    s32 result = wld::btl::unit::boss::QueenHandSmallDrag2Evt(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->end(as::NATIVE_SUSPEND);
}

/** The third step of the dragging. */
static void queen_hand_small_drag_3_evt() {
    s32 result = wld::btl::unit::boss::QueenHandSmallDrag3Evt(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->end(as::NATIVE_SUSPEND);
}

/** The first step of the thousand hands' attack. */
static void queen_hand_small_1000hand_1_evt() {
    s32 result = wld::btl::unit::boss::QueenHandSmall1000hand1Evt(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->end(as::NATIVE_SUSPEND);
}

/** The second step of the thousand hands' attack. */
static void queen_hand_small_1000hand_2_evt() {
    s32 result = wld::btl::unit::boss::QueenHandSmall1000hand2Evt(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->end(as::NATIVE_SUSPEND);
}

/** The step in which the thousand hands drag Peach into the dark. */
static void peach_hand1000_dark_drag_1_evt() {
    s32 result = wld::btl::unit::boss::PeachHand1000DarkDrag1Evt(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->end(as::NATIVE_SUSPEND);
}

/** Makes the script's unit the body of the swarm of little Smorgs. */
static void evt_moamoa() {
    MoamoaOn(as::Context::running()->m_BattleUnitId);
    as::Context::current()->done();
}

/** Fits the size of the swarm to its unit and waits for it. */
static void moamoa_set_bodyScale() {
    s32 result = MoamoaSetBodyScale(as::Context::running()->m_BattleUnitId);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Forgets the unit that is the swarm's body. */
static void evt_moamoa_mainUnitIdClear() {
    moamoa_work->bodyWork.m_Type = UNITWORK_INT;
    moamoa_work->bodyWork.m_Value.i = -1;
    as::Context::current()->done();
}

/** Lets the swarm circle. */
static void moamoa_guruguru() {
    wld::btl::unit::boss::MoamoaGuruguru();
    as::Context::current()->done();
}

/** Scatters the swarm like a bomb and waits for the end. */
static void moamoa_bomb() {
    s32 result = wld::btl::unit::boss::MoamoaBomb(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Moves the swarm onto the tentacles. */
static void moamoa1_on() {
    wld::btl::unit::boss::Moamoa1On();
    as::Context::current()->done();
}

/** Moves the swarm onto the mouth. */
static void moamoa2_on() {
    wld::btl::unit::boss::Moamoa2On();
    as::Context::current()->done();
}

/** The crowd's poses: the character, its motion and the motion's frame. */
static const fld::nannpc::Entry s_ZakogunEntries[] = {
    {"c_zako_n", "N_WaitA1", 0.0f},
    {"c_zako_n", "N_WaitA1", 2.0f},
    {"c_zako_n", "N_WaitA1", 4.0f},
    {"c_zako_n", "N_WaitA1", 6.0f},
    {"c_zako_n", "N_WaitA1", 8.0f},
    {"c_zako_n", "N_WaitA1", 10.0f},
    {"c_zako_n", "N_WaitA1", 12.0f},
    {"c_zako_n", "N_WaitA1", 14.0f},
    {"c_zako_n", "N_WaitA1", 16.0f},
    {"c_zako_n", "N_WaitA1", 18.0f},
    {"c_zako_n", "N_WaitA1", 20.0f},
    {"c_zako_n", "N_WaitA1", 22.0f},
    {"c_zako_n", "N_WaitA1", 24.0f},
    {"c_zako_n", "N_WaitA1", 26.0f},
    {"c_zako_n", "N_WaitA1", 28.0f},
    {"c_zako_n", "N_WaitA1", 30.0f},
    {"c_zako_n", "N_WaitA1", 32.0f},
    {"c_zako_n", "N_WaitA1", 34.0f},
    {"c_zako_n", "N_WaitA1", 36.0f},
    {"c_zako_n", "N_WaitA1", 38.0f},
    {"c_zako_n", "N_StopB1", 0.0f},
    {"c_zako_n", "N_StopC1", 0.0f},
    {"c_zako_n", "N_RunA1", 0.0f},
    {"c_zako_n", "N_RunA1", 1.0f},
    {"c_zako_n", "N_RunA1", 2.0f},
    {"c_zako_n", "N_RunA1", 3.0f},
    {"c_zako_n", "N_RunA1", 4.0f},
    {"c_zako_n", "N_RunA1", 5.0f},
    {"c_zako_n", "N_RunA1", 6.0f},
    {"c_zako_n", "N_RunA1", 7.0f},
    {"c_zako_n", "N_RunA1", 8.0f},
    {"c_zako_n", "N_RunA1", 9.0f},
    {"c_zako_n", "N_AttackC1", 0.0f},
    {"c_zako_n", "N_DamageA1", 0.0f},
    {"c_zako_n", "N_DamageA1", 3.0f},
    {"c_zako_n", "N_DamageA1", 6.0f},
    {"c_zako_n", "N_JumpA1", 0.0f},
    {"c_zako_n", "N_Hanging_WaitA1", 0.0f},
    {"c_zako_n", "N_Hanging_WaitA1", 10.0f},
    {"c_zako_n", "N_Hanging_WaitA1", 20.0f},
    {"c_zako_n", "N_Hanging_WaitA1", 30.0f},
    {"c_zako_n", "N_Hanging_AttackA1", 0.0f},
    {"c_zako_n", "N_Hanging_AttackA1", 8.0f},
    {"c_zako_n", "N_Hanging_AttackA1", 12.0f},
    {"c_zako_n", "N_AttackB1", 0.0f},
    {"c_zako_n", "N_Hanging_DamageA1", 0.0f},
    {"c_zako_n", "N_Hanging_DamageA1", 2.0f},
    {"c_zako_n", "N_Hanging_DamageA1", 4.0f},
    {nullptr, nullptr, 0.0f},
};

/** Puts the crowd of X-Nauts of Lord Crump's battles on the stage. */
static void zakogun_entry() {
    fld::nannpc::SetupWithCount(ZAKOGUN_MAX, s_ZakogunEntries, ZakogunExtInit, ZakogunExtMain, nullptr);
    as::Context::current()->done();
}

/** Sets the crowd up for the first battle. */
static void zakogun_ext_init1() {
    wld::btl::unit::boss::ZakogunExtInit1();
    as::Context::current()->done();
}

/** Sets the crowd up for the second battle. */
static void zakogun_ext_init2() {
    wld::btl::unit::boss::ZakogunExtInit2();
    as::Context::current()->done();
}

/** Sets the crowd up for the third battle. */
static void zakogun_ext_init3() {
    wld::btl::unit::boss::ZakogunExtInit3();
    as::Context::current()->done();
}

/** Raises the ceiling and waits for it. */
static void up_ceil() {
    s32 result = wld::btl::unit::boss::UpCeil(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Lowers the ceiling and waits for it. */
static void down_ceil() {
    s32 result = wld::btl::unit::boss::DownCeil(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Lets the first group flee and waits for it. */
static void zakogun_escape1() {
    s32 result = wld::btl::unit::boss::ZakogunEscape1(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Lets the second group flee and waits for it. */
static void zakogun_escape2() {
    s32 result = wld::btl::unit::boss::ZakogunEscape2(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Lets the third group flee and waits for it. */
static void zakogun_escape3() {
    // Every member of the third formation leaves; done once all have gone.
    if (as::Context::running()->isFirstCall()) {
        for (s32 i = 0; i < ZAKOGUN_GROUP3_NUM; i++) {
            ZakoGun* zako = &zakogun[i];
            zako->state = ZAKO_STATE_ESCAPE;
            zako->poseBase = 0x16;
            zako->poseNum = 10;
            zako->poseDiv = 1;
            zako->poseCount = 0;
        }
    }
    s32 gone = 0;
    for (s32 i = 0; i < ZAKOGUN_GROUP3_NUM; i++) {
        if (zakogun[i].state == ZAKO_STATE_GONE) {
            gone++;
        }
    }
    as::Context* context = as::Context::current();
    if (gone != ZAKOGUN_GROUP3_NUM) {
        context->wait();
        return;
    }
    context->done();
}

/** Lets the crowd flinch. */
static void zakogun_damage_pose() {
    // The members show their damage pose (0x21 for formations 0 and 2, 0x2d for formation 1).
    if (as::Context::running()->isFirstCall()) {
        for (s32 i = 0; i < ZAKOGUN_MAX;) {
            s32 index = i++;
            if (zakogun == nullptr) continue;
            ZakoGun* zako = &zakogun[index];
            switch (zakogun_work->flag) {
            case 0:
            case 2:
                ZakogunSetPose(zako, 0x21, 3, 3);
                break;
            case 1:
                ZakogunSetPose(zako, 0x2d, 3, 2);
                break;
            default:
                break;
            }
        }
    }
    as::Context::current()->done();
}

/** Opens a gap in the crowd. */
static void zakogun_start_sukima(s32 arg) {
    wld::btl::unit::boss::ZakogunStartSukima(arg);
    as::Context::current()->done();
}

/** Ends the flinching of the crowd. */
static void zakogun_damage_pose_cancel() {
    ZakogunDamagePoseCancel(as::Context::running()->isFirstCall());
    as::Context::current()->done();
}

/** Closes the gap in the first group. */
static void zakogun_end_sukima() {
    // The soldiers not dead (ZAKO_STATE_DEAD to 89) take their place in line again.
    for (s32 i = 0; i < ZAKOGUN_GROUP1_NUM; i++) {
        ZakoGun* zako = &zakogun[i];
        if (!(static_cast<u8>(zako->state) >= 80 && static_cast<u8>(zako->state) <= 89)) {
            zako->state = ZAKO1_STATE_STAND;
        }
    }
    as::Context::current()->done();
}

/** Lets the first group die. */
static void zakogun_dead1() {
    for (s32 i = 0; i < ZAKOGUN_GROUP1_NUM; i++) {
        zakogun[i].state = ZAKO_STATE_DEAD;
    }
    as::Context::current()->done();
}

/** Lets the second group die. */
static void zakogun_dead2() {
    for (s32 i = 0; i < ZAKOGUN_GROUP2_NUM; i++) {
        zakogun[i].state = ZAKO_STATE_DEAD;
    }
    as::Context::current()->done();
}

/** Lets the third group die. */
static void zakogun_dead3() {
    for (s32 i = 0; i < ZAKOGUN_GROUP3_NUM; i++) {
        zakogun[i].state = ZAKO_STATE_DEAD;
    }
    as::Context::current()->done();
}

/** Sets the unit the crowd attacks. */
static void zakogun_set_target_id(s32 id) {
    zakogun_work->targetId = BattleTransID(as::Context::current(), id);
    as::Context::current()->done();
}

/** The attack of the first group; waits until all are back. */
static void zakogun_attack1() {
    // The first formation attacks; done once all six are back in line.
    if (as::Context::running()->isFirstCall()) {
        for (s32 i = 0; i < ZAKOGUN_GROUP1_NUM; i++) {
            zakogun[i].state = ZAKO1_STATE_ATTACK;
        }
    }
    s32 back = 0;
    for (s32 i = 0; i < ZAKOGUN_GROUP1_NUM; i++) {
        if (zakogun[i].state == ZAKO1_STATE_STAND) {
            back++;
        }
    }
    as::Context* context = as::Context::current();
    if (back != ZAKOGUN_GROUP1_NUM) {
        context->wait();
        return;
    }
    context->done();
}

/** The attack of the second group; waits for its end. */
static void zakogun_attack2() {
    s32 result = wld::btl::unit::boss::ZakogunAttack2(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** The shaking in the second group's attack; waits for its end. */
static void zakogun_attack2_yusuri() {
    s32 result = wld::btl::unit::boss::ZakogunAttack2Yusuri(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Shakes the ceiling. */
static void shake_ceil() {
    bool isFirstCall = as::Context::running()->isFirstCall();
    // The ceiling is the stage object "if_body".
    StageObject* ceil = nullptr;
    StageObject* objects = g_BattleWork->m_StageWork->m_Objects;
    for (s32 i = 0; i < STAGE_OBJECT_MAX; i++) {
        if (objects[i].m_Id != 0 && std::strcmp(objects[i].m_FixData->m_Name, "if_body") == 0) {
            ceil = &objects[i];
            break;
        }
    }
    if (isFirstCall) {
        zakogun_work->timer2 = 0.0f;
        zakogun_work->start = math::Vec3(0.0f, 130.0f, 0.0f);
        zakogun_work->end = math::Vec3(0.0f, 135.0f, 0.0f);
    }
    // It shakes between 130 and 135 for 17 frames, then rests at 130.
    ceil->m_Position.set_y(IntplValue(zakogun_work->start.get_y(), zakogun_work->end.get_y(), 4,
                                      static_cast<s32>(zakogun_work->timer2), 9, false));
    f32 timer = pouch::g_PouchData->fieldTimeStep + zakogun_work->timer2;
    zakogun_work->timer2 = timer;
    if (timer > 17.0f) {
        ceil->m_Position.set_y(130.0f);
    }
    as::Context* context = as::Context::current();
    if (timer > 17.0f) {
        context->done();
        return;
    }
    context->wait();
}

/** The index of the unit of UNITKIND_ENEMY_KANBU3 (the last one), or -1. */
static inline s32 FindKanbu3() {
    s32 found = -1;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && unit->m_KindBase == "UNITKIND_ENEMY_KANBU3") {
            found = i;
        }
    }
    return found;
}

/** The unit of Lord Crump in the third battle. */
static s32 zakogun_get_kanbu_id_evtcmd() {
    as::Context::current()->done();
    return FindKanbu3();
}

/** The first step of the third group's attack: the crowd gathers to a ball. */
static void zakogun_attack3_1() {
    // The third formation gathers into the ball; done once all are in it.
    if (as::Context::running()->isFirstCall()) {
        ZakoGunWork* work = zakogun_work;
        work->pos = math::Vec3(0.0f, 55.0f, 0.0f);
        work->radius = 25.0f;
        work->angle = 0.0f;
        work->count = 0;
        for (s32 i = 0; i < ZAKOGUN_GROUP3_NUM; i++) {
            zakogun[i].state = ZAKO3_STATE_GATHER;
        }
    }
    s32 gathered = 0;
    for (s32 i = 0; i < ZAKOGUN_GROUP3_NUM; i++) {
        if (zakogun[i].state == ZAKO3_STATE_ON_BALL) {
            gathered++;
        }
    }
    as::Context* context = as::Context::current();
    if (gathered != ZAKOGUN_GROUP3_NUM) {
        context->wait();
        return;
    }
    context->done();
}

/** The second step of the third group's attack. */
static void zakogun_attack3_2() {
    s32 result = wld::btl::unit::boss::ZakogunAttack32(as::Context::running()->isFirstCall());
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** The last step of the third group's attack: waits until all are back. */
static void zakogun_attack3_3() {
    // The ball breaks apart; done once every member is back.
    if (as::Context::running()->isFirstCall()) {
        for (s32 i = 0; i < ZAKOGUN_GROUP3_NUM; i++) {
            zakogun[i].state = ZAKO3_STATE_SCATTER;
        }
    }
    s32 back = 0;
    for (s32 i = 0; i < ZAKOGUN_GROUP3_NUM; i++) {
        if (zakogun[i].state == ZAKO3_STATE_STAND) {
            back++;
        }
    }
    as::Context* context = as::Context::current();
    if (back != ZAKOGUN_GROUP3_NUM) {
        context->wait();
        return;
    }
    context->done();
}

/** Puts Lord Crump on top of the ball. */
static void zakogun_kanbu_on_ball() {
    // The X-Naut leader stands 45 above the ball. The search is FindKanbu3's, written out.
    BattleWork* work = g_BattleWork;
    s32 found = -1;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && unit->m_KindBase == "UNITKIND_ENEMY_KANBU3") {
            found = i;
        }
    }
    BTLUNIT* kanbu = work->m_Units[(u32)found];
    const math::Vec3& ball = zakogun_work->pos;
    kanbu->m_Position = math::Vec3(ball.get_x(), ball.get_y() + 45.0f, ball.get_z());
    as::Context::current()->done();
}

/** The partners the fake Mario copies (enemy::FakerParam's order): Goombella, Koops, Flurrie and Yoshi. */
static const s32 s_GulliblePartyIds[4] = {1, 2, 5, 4};

/** Makes the values of the four partners the false Mario copies: full HP and FP without badges. */
static void _gullible_party_init() {
    u32 id = as::Context::running()->m_BattleUnitId;
    pouch::PouchData* pouch = pouch::g_PouchData;
    BTLUNIT* unit = id < UNIT_MAX ? g_BattleWork->m_Units[id] : nullptr;
    enemy::FakerParam* params = static_cast<enemy::FakerParam*>(g_BattleAllocator.Allocate(sizeof(enemy::FakerParam) * 4, 0x20));
    unit->m_KindWork = params;
    // FAKE: the annotation hides the address, so that this clearing is not joined with the loop's.
    std::memset(reinterpret_cast<void*>(__builtin_annotation(reinterpret_cast<uintptr_t>(params) + 0x90, "fake")), 0, sizeof(enemy::FakerParam) * 4 - 0x90);
    // Each starts at the partner's and Mario's maxima without the badges (maxHpBase, maxFpBase).
    for (s32 i = 0; i < 4; i++) {
        enemy::FakerParam& param = params[i];
        param.m_Size = 1.0f;
        std::memset(&param.m_Status, 0, sizeof(param.m_Status));
        param.m_StatusFlags = 0;
        param.m_Hp = pouch::g_PouchData->party[s_GulliblePartyIds[i]].maxHpBase;
        param.m_MaxHp = param.m_Hp;
        param.m_Fp = pouch->maxFpBase;
        param.m_MaxFp = param.m_Fp;
    }
    as::Context::current()->done();
}

/** Loads the values of one of the false Mario's partners into unit `id`. */
static void _load_param(s32 data_unit_id, s32 id) {
    as::Context* context = as::Context::current();
    u32 dataUnit = BattleTransID(context, data_unit_id);
    u32 party = BattleTransID(context, id);
    enemy::FakerMarioLoadParam(dataUnit, party);
    as::Context::current()->done();
}

/** Saves unit `id` as one of the false Mario's partners. */
static void _save_param(s32 data_unit_id, s32 id) {
    as::Context* context = as::Context::current();
    u32 dataUnit = BattleTransID(context, data_unit_id);
    u32 party = BattleTransID(context, id);
    enemy::FakerMarioSaveParam(dataUnit, party);
    as::Context::current()->done();
}

/** Orders the three Shadow Sirens' ids by their HP, the most first. */
static void majo3_sort(s32 hp0, s32 hp1, s32 hp2, s32& id0, s32& id1, s32& id2) {
    struct Entry {
        s32 id;
        s32 hp;
    };
    Entry e0 = {id0, hp0};
    Entry e1 = {id1, hp1};
    Entry e2 = {id2, hp2};
    if (e0.hp < e1.hp) {
        std::swap(e0, e1);
    }
    if (e1.hp < e2.hp) {
        std::swap(e1, e2);
    }
    if (e0.hp < e1.hp) {
        std::swap(e0, e1);
    }
    id0 = e0.id;
    id1 = e1.id;
    id2 = e2.id;
    as::Context::current()->done();
}

/** Moves the satellites of Magnus von Grapple 2.0 in and waits for them. */
static void battenSatelliteToInside(s32 unitId, s32 num) {
    s32 result = BattenSatelliteToInside(as::Context::running()->isFirstCall(), unitId, num);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

/** Moves `num` satellites of Magnus von Grapple 2.0 out and waits for them. */
static void battenSatelliteToOutside(s32 unitId, s32 num) {
    s32 result = BattenSatelliteToOutside(as::Context::running()->isFirstCall(), unitId, num);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

static as::RegisterNamespace s_Namespace("btl::unit::boss");
static as::RegisterGlobalFunction s_shadow_queen_1000("btl::unit::boss", asFUNCTION(shadow_queen_1000), "void shadow_queen_1000()");
static as::RegisterGlobalFunction s_queen_kankyaku_delete_evt("btl::unit::boss", asFUNCTION(queen_kankyaku_delete_evt), "void queen_kankyaku_delete_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_entry_evt("btl::unit::boss", asFUNCTION(queen_hand_small_entry_evt), "void queen_hand_small_entry_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_recovery_evt("btl::unit::boss", asFUNCTION(queen_hand_small_recovery_evt), "void queen_hand_small_recovery_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_dead_evt("btl::unit::boss", asFUNCTION(queen_hand_small_dead_evt), "void queen_hand_small_dead_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_1000hand_set_offset_evt("btl::unit::boss", asFUNCTION(queen_hand_small_1000hand_set_offset_evt), "void queen_hand_small_1000hand_set_offset_evt(as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_queen_hp_drain_1_evt("btl::unit::boss", asFUNCTION(queen_hp_drain_1_evt), "void queen_hp_drain_1_evt()");
static as::RegisterGlobalFunction s_queen_hp_drain_2_evt("btl::unit::boss", asFUNCTION(queen_hp_drain_2_evt), "void queen_hp_drain_2_evt()");
static as::RegisterGlobalFunction s_queen_hp_drain_3_evt("btl::unit::boss", asFUNCTION(queen_hp_drain_3_evt), "void queen_hp_drain_3_evt()");
static as::RegisterGlobalFunction s_queen_hp_drain_5_evt("btl::unit::boss", asFUNCTION(queen_hp_drain_5_evt), "void queen_hp_drain_5_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_drag_1_evt("btl::unit::boss", asFUNCTION(queen_hand_small_drag_1_evt), "void queen_hand_small_drag_1_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_drag_2_evt("btl::unit::boss", asFUNCTION(queen_hand_small_drag_2_evt), "void queen_hand_small_drag_2_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_drag_3_evt("btl::unit::boss", asFUNCTION(queen_hand_small_drag_3_evt), "void queen_hand_small_drag_3_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_1000hand_1_evt("btl::unit::boss", asFUNCTION(queen_hand_small_1000hand_1_evt), "void queen_hand_small_1000hand_1_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_1000hand_2_evt("btl::unit::boss", asFUNCTION(queen_hand_small_1000hand_2_evt), "void queen_hand_small_1000hand_2_evt()");
static as::RegisterGlobalFunction s_peach_hand1000_dark_drag_1_evt("btl::unit::boss", asFUNCTION(peach_hand1000_dark_drag_1_evt), "void peach_hand1000_dark_drag_1_evt()");
static as::RegisterGlobalFunction s_evt_moamoa("btl::unit::boss", asFUNCTION(evt_moamoa), "void evt_moamoa()");
static as::RegisterGlobalFunction s_moamoa_set_bodyScale("btl::unit::boss", asFUNCTION(moamoa_set_bodyScale), "void moamoa_set_bodyScale()");
static as::RegisterGlobalFunction s_evt_moamoa_mainUnitIdClear("btl::unit::boss", asFUNCTION(evt_moamoa_mainUnitIdClear), "void evt_moamoa_mainUnitIdClear()");
static as::RegisterGlobalFunction s_moamoa_guruguru("btl::unit::boss", asFUNCTION(moamoa_guruguru), "void moamoa_guruguru()");
static as::RegisterGlobalFunction s_moamoa_bomb("btl::unit::boss", asFUNCTION(moamoa_bomb), "void moamoa_bomb()");
static as::RegisterGlobalFunction s_moamoa1_on("btl::unit::boss", asFUNCTION(moamoa1_on), "void moamoa1_on()");
static as::RegisterGlobalFunction s_moamoa2_on("btl::unit::boss", asFUNCTION(moamoa2_on), "void moamoa2_on()");
static as::RegisterGlobalFunction s_zakogun_entry("btl::unit::boss", asFUNCTION(zakogun_entry), "void zakogun_entry()");
static as::RegisterGlobalFunction s_zakogun_ext_init1("btl::unit::boss", asFUNCTION(zakogun_ext_init1), "void zakogun_ext_init1()");
static as::RegisterGlobalFunction s_zakogun_ext_init2("btl::unit::boss", asFUNCTION(zakogun_ext_init2), "void zakogun_ext_init2()");
static as::RegisterGlobalFunction s_zakogun_ext_init3("btl::unit::boss", asFUNCTION(zakogun_ext_init3), "void zakogun_ext_init3()");
static as::RegisterGlobalFunction s_up_ceil("btl::unit::boss", asFUNCTION(up_ceil), "void up_ceil()");
static as::RegisterGlobalFunction s_down_ceil("btl::unit::boss", asFUNCTION(down_ceil), "void down_ceil()");
static as::RegisterGlobalFunction s_zakogun_escape1("btl::unit::boss", asFUNCTION(zakogun_escape1), "void zakogun_escape1()");
static as::RegisterGlobalFunction s_zakogun_escape2("btl::unit::boss", asFUNCTION(zakogun_escape2), "void zakogun_escape2()");
static as::RegisterGlobalFunction s_zakogun_escape3("btl::unit::boss", asFUNCTION(zakogun_escape3), "void zakogun_escape3()");
static as::RegisterGlobalFunction s_zakogun_damage_pose("btl::unit::boss", asFUNCTION(zakogun_damage_pose), "void zakogun_damage_pose()");
static as::RegisterGlobalFunction s_zakogun_start_sukima("btl::unit::boss", asFUNCTION(zakogun_start_sukima), "void zakogun_start_sukima(as_s32 arg)");
static as::RegisterGlobalFunction s_zakogun_damage_pose_cancel("btl::unit::boss", asFUNCTION(zakogun_damage_pose_cancel), "void zakogun_damage_pose_cancel()");
static as::RegisterGlobalFunction s_zakogun_end_sukima("btl::unit::boss", asFUNCTION(zakogun_end_sukima), "void zakogun_end_sukima()");
static as::RegisterGlobalFunction s_zakogun_dead1("btl::unit::boss", asFUNCTION(zakogun_dead1), "void zakogun_dead1()");
static as::RegisterGlobalFunction s_zakogun_dead2("btl::unit::boss", asFUNCTION(zakogun_dead2), "void zakogun_dead2()");
static as::RegisterGlobalFunction s_zakogun_dead3("btl::unit::boss", asFUNCTION(zakogun_dead3), "void zakogun_dead3()");
static as::RegisterGlobalFunction s_zakogun_set_target_id("btl::unit::boss", asFUNCTION(zakogun_set_target_id), "void zakogun_set_target_id(as_s32 id)");
static as::RegisterGlobalFunction s_zakogun_attack1("btl::unit::boss", asFUNCTION(zakogun_attack1), "void zakogun_attack1()");
static as::RegisterGlobalFunction s_zakogun_attack2("btl::unit::boss", asFUNCTION(zakogun_attack2), "void zakogun_attack2()");
static as::RegisterGlobalFunction s_zakogun_attack2_yusuri("btl::unit::boss", asFUNCTION(zakogun_attack2_yusuri), "void zakogun_attack2_yusuri()");
static as::RegisterGlobalFunction s_shake_ceil("btl::unit::boss", asFUNCTION(shake_ceil), "void shake_ceil()");
static as::RegisterGlobalFunction s_zakogun_get_kanbu_id_evtcmd("btl::unit::boss", asFUNCTION(zakogun_get_kanbu_id_evtcmd), "as_s32 zakogun_get_kanbu_id_evtcmd()");
static as::RegisterGlobalFunction s_zakogun_attack3_1("btl::unit::boss", asFUNCTION(zakogun_attack3_1), "void zakogun_attack3_1()");
static as::RegisterGlobalFunction s_zakogun_attack3_2("btl::unit::boss", asFUNCTION(zakogun_attack3_2), "void zakogun_attack3_2()");
static as::RegisterGlobalFunction s_zakogun_attack3_3("btl::unit::boss", asFUNCTION(zakogun_attack3_3), "void zakogun_attack3_3()");
static as::RegisterGlobalFunction s_zakogun_kanbu_on_ball("btl::unit::boss", asFUNCTION(zakogun_kanbu_on_ball), "void zakogun_kanbu_on_ball()");
static as::RegisterGlobalFunction s__gullible_party_init("btl::unit::boss", asFUNCTION(_gullible_party_init), "void _gullible_party_init()");
static as::RegisterGlobalFunction s__load_param("btl::unit::boss", asFUNCTION(_load_param), "void _load_param(as_s32 data_unit_id, as_s32 id)");
static as::RegisterGlobalFunction s__save_param("btl::unit::boss", asFUNCTION(_save_param), "void _save_param(as_s32 data_unit_id, as_s32 id)");
static as::RegisterGlobalFunction s_majo3_sort("btl::unit::boss", asFUNCTION(majo3_sort), "void majo3_sort(as_s32 hp0, as_s32 hp1, as_s32 hp2, as_s32& id0, as_s32& id1, as_s32& id2)");
static as::RegisterGlobalFunction s_battenSatelliteToInside("btl::unit::boss", asFUNCTION(battenSatelliteToInside), "void battenSatelliteToInside(int unitId, int num)");
static as::RegisterGlobalFunction s_battenSatelliteToOutside("btl::unit::boss", asFUNCTION(battenSatelliteToOutside), "void battenSatelliteToOutside(int unitId, int num)");
