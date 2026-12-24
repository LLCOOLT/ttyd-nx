// The script namespace `btl::ui`: natives for the battle's status window, break slot, damage
// numbers and the UI objects scripts create (wld::btl::ui, through btl::UIHandle).

#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "fake.h"
#include "gfx/camera.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/scissor_obj.h"
#include "gfx/scene_obj.h"
#include "pouch/pouch.h"
#include "ui/hud/hud.h"
#include "ui/manager.h"
#include "wld/base/model.h"
#include "wld/btl/ac.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/handle.h"
#include "wld/btl/ui/constants.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/parts.h"

// Kept (possibly original): instantiated in another file, as in the game.
extern template class gfx::Handle<wld::base::Model>;

using namespace wld::btl;
using wld::btl::ui::DynamicCast;
using wld::btl::ui::UIBase;
using wld::btl::ui::UIHandle;
using wld::btl::ui::UILayer;
using wld::btl::ui::UIModel;
using wld::btl::unit::BTLUNIT;
namespace btlui = wld::btl::ui;

namespace wld {
namespace btl {
namespace ui {

/** The part of the battle interface that scripts control. */
template <>
UIScript* Manager::getUI<UIScript>() {
    return DynamicCast<UIScript>(m_UIs[UI_INDEX_SCRIPT].get());
}

}  // namespace ui
}  // namespace btl
}  // namespace wld

/** Empties announcement `work` (as Manager::clearWork does each). */
static inline void ClearAnnounce(btlui::Manager::Work& work) {
    work.m_Id = 0;
    for (s32 i = 0; i < 4; i++) {
        work.m_Values[i].m_Type = unit::UNITWORK_INT;
        work.m_Values[i].m_Value = 0;
    }
    memset(work.m_Text, 0, sizeof(work.m_Text) + sizeof(f32) * 3);
}

/** Whether message window `window` is still open. */
static inline bool IsAnnounceOpen(const s32& window) {
    return g_BattleWork->m_UIManager->getUI<btlui::UIMessage>()->m_Explains[window].m_State != 0;
}

/**
 * Shows message `msg` in message window `type` at (x, y) for `frame` frames (of the field clock), and waits
 * until the time is up or the window has closed.
 */
static void AnnounceMessage(s32 type, f32 x, f32 y, const as::string& msg, f32 frame) {
    as::Context* context = as::Context::current();
    btlui::Manager* manager = g_BattleWork->m_UIManager;
    f32& left = context->m_NativeWork.refFloat();
    btlui::Manager::Work& work = manager->m_Works[type];
    size_t length = msg.size();
    as::Context* current = as::Context::current();
    if (length == 0) {
        current->done();
        return;
    }
    if (current->isFirstCall()) {
        left = frame;
        // The window and the y position are written through a second lookup of the work.
        ClearAnnounce(work);
        work.m_Place.m_X = static_cast<s32>(x);
        manager->m_Works[type].m_Place.m_Y = static_cast<s32>(y);
        manager->m_Works[type].m_Place.m_Window = type;
        work.m_Frames = frame;
        strcpy(work.m_Text, msg.c_str());
        g_BattleWork->m_UIManager->getUI<btlui::UIMessage>()->announce();
    }
    left -= pouch::g_PouchData->fieldTimeStep;
    if (!(left <= 0.0f) && IsAnnounceOpen(type)) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

// The window that AnnounceMessageArgString's stacked messages (window 1) start in, the last
// of them, and the frames each waiting message adds before the next opens.
static const s32 ANNOUNCE_STACK_FIRST = 1;
static const s32 ANNOUNCE_STACK_LAST = 5;
static const f32 ANNOUNCE_STACK_GAP = 20.0f;

/**
 * AnnounceMessage with the text `param` for the message's insert value. Window 1 stacks: the message takes
 * the first free window from 1 to 5 (else window `type`), and opens after the delays of the waiting ones.
 * Waits until the message has opened and closed.
 */
static void AnnounceMessageArgString(s32 type, f32 x, f32 y, const as::string& msg, f32 frame,
                                     const as::string& param) {
    s32& window = as::Context::current()->m_NativeWork2.refInt();
    size_t length = msg.size();
    as::Context* current = as::Context::current();
    if (length == 0) {
        current->done();
        return;
    }
    if (current->isFirstCall()) {
        btlui::Manager* manager = g_BattleWork->m_UIManager;
        f32 delay = 0.0f;
        if (type == ANNOUNCE_STACK_FIRST) {
            for (s32 i = ANNOUNCE_STACK_FIRST; i <= ANNOUNCE_STACK_LAST; i++) {
                f32 wait = manager->m_Works[i].m_Frames;
                if (wait > 0.0f) {
                    delay = wait + ANNOUNCE_STACK_GAP + delay;
                }
            }
        }
        s32 free;
        for (free = ANNOUNCE_STACK_FIRST; free <= ANNOUNCE_STACK_LAST; free++) {
            if (!IsAnnounceOpen(free)) {
                break;
            }
        }
        if (free > ANNOUNCE_STACK_LAST) {
            free = type;
        }
        window = free;
        // The window goes through a second lookup of the work, as in AnnounceMessage.
        btlui::Manager* ui = g_BattleWork->m_UIManager;
        btlui::Manager::Work& work = ui->m_Works[free];
        ClearAnnounce(work);
        ui->m_Works[free].m_Place.m_Window = free;
        work.m_Place.m_X = static_cast<s32>(x);
        work.m_Frames = frame;
        work.m_Place.m_Y = static_cast<s32>(y);
        work.m_Delay = delay;
        const char* text = param.c_str();
        work.m_Values[0].m_Type = unit::UNITWORK_STRING;
        work.m_Values[0].m_Value = reinterpret_cast<s64>(text);
        strcpy(work.m_Text, msg.c_str());
        g_BattleWork->m_UIManager->getUI<btlui::UIMessage>()->announce();
    }
    btlui::Manager::Work& work = g_BattleWork->m_UIManager->m_Works[window];
    // Still waiting to open, or open with frames left.
    if (work.m_Delay > 0.0f ||
        (!(work.m_Frames <= 0.0f) && IsAnnounceOpen(window))) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

/** AnnounceMessage with the number `param` for the message's insert value. */
static void AnnounceMessageArgNum(s32 type, f32 x, f32 y, const as::string& msg, f32 frame, s32 param) {
    as::Context* context = as::Context::current();
    btlui::Manager* manager = g_BattleWork->m_UIManager;
    f32& left = context->m_NativeWork.refFloat();
    btlui::Manager::Work& work = manager->m_Works[type];
    size_t length = msg.size();
    as::Context* current = as::Context::current();
    if (length == 0) {
        current->done();
        return;
    }
    if (current->isFirstCall()) {
        left = frame;
        ClearAnnounce(work);
        s16 px = static_cast<s32>(x);
        s16 py = static_cast<s32>(y);
        work.m_Frames = frame;
        manager->m_Works[type].m_Place.m_Window = type;
        work.m_Values[0].m_Type = unit::UNITWORK_INT;
        work.m_Place.m_X = px;
        manager->m_Works[type].m_Place.m_Y = py;
        s64 value = param;
        char* text = work.m_Text;
        work.m_Values[0].m_Value = value;
        strcpy(text, msg.c_str());
        g_BattleWork->m_UIManager->getUI<btlui::UIMessage>()->announce();
    }
    left -= pouch::g_PouchData->fieldTimeStep;
    if (!(left <= 0.0f) && IsAnnounceOpen(type)) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

// The BattleWork::m_BattleFlags bit StatusWindowOff sets while it holds the guard off
// (BATTLE_FLAG_GUARD), for StatusWindowOn to put it back.
static const u32 BATTLE_FLAG_GUARD_HELD = 2;

/** Clears the action command's guard input (as ResetResultACDefence). */
static inline void ResetGuardInput() {
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_ResultACDefence = 0;
    ac->m_GuardInputCount = 0;
    ac->m_GuardInputTime = 0;
    memset(&ac->m_GuardInput, 0, sizeof(ac->m_GuardInput));
}

/**
 * Shows the status window (and the Glitz Pit's window and the break slot's), and gives the guard back if
 * StatusWindowOff held it.
 */
static void StatusWindowOn() {
    BattleWork* wp = g_BattleWork;
    wp->m_StatusWindowOn = true;
    wp->updateStatusWindow();
    if (g_BattleWork->m_FieldBattleInfo->m_ArenaMatch != 0) {
        g_BattleWork->m_UIManager->getUI<btlui::UIArena>()->m_Visible = true;
    }
    g_BattleWork->m_UIManager->getUI<btlui::UIBreakSlot>()->m_ShowMinislot = true;
    if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_GUARD_HELD) {
        g_BattleWork->m_BattleFlags = (g_BattleWork->m_BattleFlags & ~(BATTLE_FLAG_GUARD_HELD | BATTLE_FLAG_GUARD)) |
                                      BATTLE_FLAG_GUARD;
        ResetGuardInput();
    }
    as::Context::current()->done();
}

// The frames StatusWindowOff waits for the window to slide out (fewer when it is already
// closing or closed).
static const f32 STATUS_WINDOW_OFF_FRAMES = 60.0f;
static const f32 STATUS_WINDOW_OFF_FRAMES_CLOSED = 10.0f;

/**
 * Hides the status window and holds the guard off, then waits for the window to go (and for the AP recovery
 * display to end).
 */
static void StatusWindowOff() {
    f32& left = as::Context::current()->m_NativeWork.refFloat();
    if (as::Context::running()->isFirstCall()) {
        left = STATUS_WINDOW_OFF_FRAMES;
        BattleWork* wp = g_BattleWork;
        wp->m_StatusWindowOn = false;
        wp->updateStatusWindow();
        if (g_BattleWork->m_FieldBattleInfo->m_ArenaMatch != 0) {
            g_BattleWork->m_UIManager->getUI<btlui::UIArena>()->m_Visible = false;
        }
        g_BattleWork->m_UIManager->getUI<btlui::UIBreakSlot>()->m_ShowMinislot = false;
        u32 flags = g_BattleWork->m_BattleFlags;
        if (flags & BATTLE_FLAG_GUARD) {
            flags |= BATTLE_FLAG_GUARD_HELD;
            g_BattleWork->m_BattleFlags = flags;
        }
        g_BattleWork->m_BattleFlags = flags & ~BATTLE_FLAG_GUARD;
        ResetGuardInput();
        if (::ui::hud::g_StatusWork.flags & (::ui::hud::STATUS_CLOSING | ::ui::hud::STATUS_CLOSED)) {
            left = STATUS_WINDOW_OFF_FRAMES_CLOSED;
        }
    }
    if (g_BattleWork->m_StatusWindowAPRecovery) {
        as::Context::running()->wait();
        return;
    }
    left -= pouch::g_PouchData->fieldTimeStep;
    f32 rest = left;
    as::Context* context = as::Context::current();
    if (!(rest <= 0.0f)) {
        context->wait();
        return;
    }
    context->done();
}

/** Closes the status window without waiting for it. */
static void StatusWindowOffNoWait() {
    BattleWork* wp = g_BattleWork;
    wp->m_StatusWindowOn = false;
    wp->updateStatusWindow();
    if (g_BattleWork->m_FieldBattleInfo->m_ArenaMatch != 0) {
        g_BattleWork->m_UIManager->getUI<btlui::UIArena>()->m_Visible = false;
    }
    as::Context::current()->done();
}

/** Lets the status window show. */
static void StatusWindowSystemOn() {
    BattleWork* wp = g_BattleWork;
    wp->m_StatusWindowSystem = true;
    wp->updateStatusWindow();
    as::Context::current()->done();
}

/** Keeps the status window closed. */
static void StatusWindowSystemOff() {
    BattleWork* wp = g_BattleWork;
    wp->m_StatusWindowSystem = false;
    wp->updateStatusWindow();
    as::Context::current()->done();
}

/** Ends the blinking in the status window. */
static void StatusBlinkClear() {
    ::ui::Layer* status = ::ui::g_Manager->findBind("Info_Status");
    ::ui::hud::g_StatusWork.blink.flags = 0;
    status->setPartAnimEnd("Lct_Hp_MAR", 1);
    status->setPartAnimEnd("Lct_Hp_Party", 1);
    status->setPartAnimEnd("Lct_Fp", 1);
    status->removeAnime(5);
    as::Context::current()->done();
}

/** Lets Mario's HP blink for `frame` frames. */
static void StatusMarioHPBlink(f32 frame) {
    ::ui::Layer* status = ::ui::g_Manager->findBind("Info_Status");
    s32 frames = frame;
    ::ui::hud::g_StatusWork.blink.flags |= ::ui::hud::STATUS_BLINK_MARIO_HP;
    ::ui::hud::g_StatusWork.blink.frames = frames;
    status->setPartAnimFrame("Lct_Hp_MAR", 1, 0.0f);
    as::Context::current()->done();
}

/** Lets the partner's HP blink for `frame` frames. */
static void StatusPartyHPBlink(f32 frame) {
    ::ui::Layer* status = ::ui::g_Manager->findBind("Info_Status");
    s32 frames = frame;
    ::ui::hud::g_StatusWork.blink.flags |= ::ui::hud::STATUS_BLINK_PARTY_HP;
    ::ui::hud::g_StatusWork.blink.frames = frames;
    status->setPartAnimFrame("Lct_Hp_Party", 1, 0.0f);
    as::Context::current()->done();
}

/** Lets the FP blink for `frame` frames. */
static void StatusFPBlink(f32 frame) {
    ::ui::Layer* status = ::ui::g_Manager->findBind("Info_Status");
    s32 frames = frame;
    ::ui::hud::g_StatusWork.blink.flags |= ::ui::hud::STATUS_BLINK_FP;
    ::ui::hud::g_StatusWork.blink.frames = frames;
    status->setPartAnimFrame("Lct_Fp", 1, 0.0f);
    as::Context::current()->done();
}

/** Flashes the coins in the status window. */
static void StatusFlashCoin() {
    ::ui::hud::StatusFlashCoin();
    as::Context::current()->done();
}

/** Flashes the Star Points in the status window. */
static void StatusFlashStarPoint() {
    ::ui::hud::StatusFlashStarPoint();
    as::Context::current()->done();
}

/** Waits until the flashing has ended. */
static void StatusFlashWait() {
    bool end = ::ui::hud::StatusFlashIsEnd();
    as::Context* context = as::Context::current();
    if (end) {
        context->done();
    } else {
        context->wait();
    }
}

/** Whether something in the status window still flashes. */
static bool StatusFlashIsBusy() {
    as::Context::current()->done();
    return !::ui::hud::StatusFlashIsEnd();
}

/** Lets the Star Power blink for `frame` frames. */
static void StatusAPBlink(f32 frame) {
    ::ui::hud::StatusAPBlink(frame);
    as::Context::current()->done();
}

/** Lets the status window look at its values now. */
static void StatusWindowCheck() {
    ::ui::hud::StatusWindowCheck();
    as::Context::current()->done();
}

/** Whether the status window shows Star Power coming back. */
static bool IsStatusWindowAPRecoveryOn() {
    as::Context::current()->done();
    return g_BattleWork->m_StatusWindowAPRecovery;
}

/** Keeps the status window from following its values. */
static void StatusWinStopCheckValue(bool v) {
    ::ui::hud::g_StatusWork.winStopCheck = v;
    as::Context::current()->done();
}

/** How many turns the bingo's effect still lasts. */
static s32 BreakSlotGetBreakTurn() {
    as::Context::current()->done();
    return btlui::g_BreakSlotBreakTurn;
}

/** Sets the flags `flag` of the bingo slot. */
static void OnBreakSlotFlag(s32 flag) {
    btlui::g_BreakSlotFlags |= flag;
    as::Context::current()->done();
}

/** Clears the flags `flag` of the bingo slot. */
static void OffBreakSlotFlag(s32 flag) {
    btlui::g_BreakSlotFlags &= ~flag;
    as::Context::current()->done();
}

/** Whether the bingo slot has one of the flags `flag`. */
static bool CheckBreakSlotFlag(s32 flag) {
    as::Context::current()->done();
    return (btlui::g_BreakSlotFlags & flag) != 0;
}

/** Sets the status window up for a lecture battle. */
static void EnableStatusWindowLecture() {
    g_BattleWork->m_StatusWindowLecture = true;
    as::Context::current()->done();
}

/** Ends EnableStatusWindowLecture. */
static void DisableStatusWindowLecture() {
    g_BattleWork->m_StatusWindowLecture = false;
    as::Context::current()->done();
}

/** Sets the status window up for the epilogue. */
static void EnableStatusWindowEpilogue() {
    g_BattleWork->m_StatusWindowEpilogue = true;
    as::Context::current()->done();
}

/** Ends EnableStatusWindowEpilogue. */
static void DisableStatusWindowEpilogue() {
    g_BattleWork->m_StatusWindowEpilogue = false;
    as::Context::current()->done();
}

/** Shows the HP that unit `id` gets back. */
static void HealHP(s32 id, s32 num, f32 ox, f32 oy, f32 oz) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        f32 px = unit->m_Position.get_x();
        f32 py = unit->m_Position.get_y();
        f32 pz = unit->m_Position.get_z();
        f32 mg = unit->m_StatusMg;
        f32 scale = btlui::g_DispScale;
        f32 x = (px + ox) * scale;
        f32 y = scale * (py + oy + mg * unit->m_Height);
        f32 z = (pz + oz) * scale;
        g_BattleWork->m_UIManager->getUI<btlui::UIDamage>()->healHP(x, y, z, num, false);
    }
    as::Context::current()->done();
}

/** Shows the HP that a unit gets back at a point of the stage. */
static void HealHP(s32 num, f32 x, f32 y, f32 z) {
    btlui::UIDamage* damage = g_BattleWork->m_UIManager->getUI<btlui::UIDamage>();
    f32 scale = btlui::g_DispScale;
    damage->healHP(scale * x, scale * y, scale * z, num, false);
    as::Context::current()->done();
}

/** Shows the HP that a unit gets back at a point of the stage, `dispScale` times as large. */
static void HealHP(s32 num, f32 x, f32 y, f32 z, f32 dispScale) {
    btlui::UIDamage* damage = g_BattleWork->m_UIManager->getUI<btlui::UIDamage>();
    f32 scale = btlui::g_DispScale;
    damage->healHP(scale * x, scale * y, scale * z, dispScale, num, false);
    as::Context::current()->done();
}

/** Shows the FP that unit `id` gets back. */
static void HealFP(s32 id, s32 num, f32 ox, f32 oy, f32 oz) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        f32 px = unit->m_Position.get_x();
        f32 py = unit->m_Position.get_y();
        f32 pz = unit->m_Position.get_z();
        f32 mg = unit->m_StatusMg;
        f32 scale = btlui::g_DispScale;
        f32 x = (px + ox) * scale;
        f32 y = scale * (py + oy + mg * unit->m_Height);
        f32 z = (pz + oz) * scale;
        g_BattleWork->m_UIManager->getUI<btlui::UIDamage>()->healFP(x, y, z, num, false);
    }
    as::Context::current()->done();
}

/** Shows the FP that a unit gets back at a point of the stage. */
static void HealFP(s32 num, f32 x, f32 y, f32 z) {
    btlui::UIDamage* damage = g_BattleWork->m_UIManager->getUI<btlui::UIDamage>();
    f32 scale = btlui::g_DispScale;
    damage->healFP(scale * x, scale * y, scale * z, num, false);
    as::Context::current()->done();
}

/** Shows a damage number at a point of the stage. */
static void DamageHP(s32 num, f32 x, f32 y, f32 z, bool is_player) {
    btlui::UIDamage* damage = g_BattleWork->m_UIManager->getUI<btlui::UIDamage>();
    f32 scale = btlui::g_DispScale;
    damage->damageHP(scale * x, scale * y, scale * z, num, is_player);
    as::Context::current()->done();
}

/** Shows the button to press against a member of the audience who throws. */
static void AudienceAttackButtonStart() {
    btlui::UIAudienceAttack* attack = g_BattleWork->m_UIManager->getUI<btlui::UIAudienceAttack>();
    attack->m_Position = math::Vec3();
    attack->m_State = btlui::AUDIENCE_ATTACK_STATE_SHOWN;
    as::Context::current()->done();
}

/** Hides the button to press against a member of the audience who throws. */
static void AudienceAttackButtonEnd() {
    btlui::UIAudienceAttack* attack = g_BattleWork->m_UIManager->getUI<btlui::UIAudienceAttack>();
    if (attack->m_State != btlui::AUDIENCE_ATTACK_STATE_NONE && attack->m_State != btlui::AUDIENCE_ATTACK_STATE_END) {
        attack->m_Button->hide();
        attack->m_Button->deleteAnime(0);
        attack->m_State = btlui::AUDIENCE_ATTACK_STATE_NONE;
    }
    as::Context::current()->done();
}

/** Closes the ring of commands. */
static void RingCommandEnd() {
    g_BattleWork->m_UIManager->getUI<btlui::UIRingCommand>()->end(0, 0);
    as::Context::current()->done();
}

inline UIHandle::UIHandle(UIBase* object) : Handle<UIBase>(object) {}

/** A new UI object of the script UI: entered, added to its children and loaded with `load`. */
template <class T>
static inline T* EntryScriptUI() {
    T* ui = new T(g_BattleWork->m_UIManager);
    g_BattleWork->m_UIManager->getUI<btlui::UIScript>()->addChild(ui);
    return ui;
}

/** Creates a 3D model UI object of model `model` in folder `folder`, called `name`. */
static UIHandle EntryUIModel3D(const as::string& name, const as::string& folder, const as::string& model) {
    UIModel* ui = EntryScriptUI<UIModel>();
    ui->load(name.c_str(), folder.c_str(), model.c_str());
    as::Context::current()->done();
    return UIHandle(ui);
}

/** Creates a 2D layout UI object of model `model` in folder `folder`, called `name`. */
static UIHandle EntryUIModel2D(const as::string& name, const as::string& folder, const as::string& model) {
    UIModel* ui = EntryScriptUI<UIModel>();
    ui->loadLayout(name.c_str(), folder.c_str(), model.c_str());
    as::Context::current()->done();
    return UIHandle(ui);
}

/**
 * Creates a UI object of model `model` in folder `folder`, called `name`, as a layer, which other objects can
 * follow.
 */
static UIHandle EntryUILayer(const as::string& name, const as::string& folder, const as::string& model) {
    UILayer* ui = EntryScriptUI<UILayer>();
    ui->loadLayout(name.c_str(), folder.c_str(), model.c_str());
    as::Context::current()->done();
    return UIHandle(ui);
}

/** Waits until a script's picture is loaded. */
static void WaitEntryUI(UIHandle handle) {
    UIBase* ui = handle.get();
    if (ui != nullptr && !ui->isReady()) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Deletes a script's picture. */
static void DeleteUI(UIHandle handle) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        g_BattleWork->m_UIManager->getUI<btlui::UIScript>()->removeChild(ui);
        delete ui;
    }
    as::Context::current()->done();
}

/** Whether a script's picture still exists. */
static bool IsAlive(UIHandle handle) {
    UIBase* ui = handle.get();
    as::Context::current()->done();
    return ui != nullptr;
}

/** Shows a picture. */
static void ShowUI(UIHandle handle) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        ui->show();
    }
    as::Context::current()->done();
}

/** Hides a picture. */
static void HideUI(UIHandle handle) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        ui->hide();
    }
    as::Context::current()->done();
}

/** Whether a picture shows. */
static bool IsShowUI(UIHandle handle) {
    UIBase* ui = handle.get();
    bool show = false;
    if (ui != nullptr) {
        show = ui->isShow();
    }
    as::Context::current()->done();
    return show;
}

/** Moves a picture. */
static void SetPositionUI(UIHandle handle, f32 x, f32 y, f32 z) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        ui->m_Position = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** Where a picture is. */
static void GetPositionUI(UIHandle handle, f32& x, f32& y, f32& z) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        x = ui->m_Position.get_x();
        y = ui->m_Position.get_y();
        z = ui->m_Position.get_z();
    }
    as::Context::current()->done();
}

/** Turns a picture. */
static void SetRotateUI(UIHandle handle, f32 x, f32 y, f32 z) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        ui->m_Rotate = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** How a picture is turned. */
static void GetRotateUI(UIHandle handle, f32& x, f32& y, f32& z) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        x = ui->m_Rotate.get_x();
        y = ui->m_Rotate.get_y();
        z = ui->m_Rotate.get_z();
    }
    as::Context::current()->done();
}

/** Sets the size of a picture. */
static void SetScaleUI(UIHandle handle, f32 x, f32 y, f32 z) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        ui->m_Scale = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** The size of a picture. */
static void GetScaleUI(UIHandle handle, f32& x, f32& y, f32& z) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        x = ui->m_Scale.get_x();
        y = ui->m_Scale.get_y();
        z = ui->m_Scale.get_z();
    }
    as::Context::current()->done();
}

/** Starts the animation `anime` of a picture. */
static void ChangeAnimeUI(UIHandle handle, const as::string& anime) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr) {
        model->changeAnime(anime.c_str(), 0, 0, 0.0f);
    }
    as::Context::current()->done();
}

/** Starts the animation `anime` of a picture on channel `ch`. */
static void ChangeAnimeUI(UIHandle handle, const as::string& anime, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr) {
        model->changeAnime(anime.c_str(), ch, 0, 0.0f);
    }
    as::Context::current()->done();
}

/** Ends the animation on channel `ch`. */
static void DeleteAnimeUI(UIHandle handle, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr) {
        model->deleteAnime(ch);
    }
    as::Context::current()->done();
}

/** Whether the animation on channel `ch` has run through once. */
static bool IsLoopedAnimeUI(UIHandle handle, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    bool looped = true;
    if (model != nullptr) {
        looped = model->isAnimeLooped(ch);
    }
    as::Context::current()->done();
    return looped;
}

/** Whether the animation on channel `ch` starts over in this frame. */
static bool IsLoopTimingAnimeUI(UIHandle handle, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    bool timing = true;
    if (model != nullptr) {
        timing = model->isAnimeLoopTiming(ch);
    }
    as::Context::current()->done();
    return timing;
}

/** Waits until the animation on channel `ch` has run through once. */
static void WaitLoopedAnimeUI(UIHandle handle, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr && !model->isAnimeLooped(ch)) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Waits until the animation on channel `ch` starts over. */
static void WaitLoopTimingAnimeUI(UIHandle handle, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr && !model->isAnimeLoopTiming(ch)) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Sets the speed of the animation on channel `ch`. */
static void SetSpeedAnimeUI(UIHandle handle, f32 speed, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr) {
        model->setAnimeSpeed(speed, ch);
    }
    as::Context::current()->done();
}

/** Sets the frame of the animation on channel `ch`. */
static void SetFrameAnimeUI(UIHandle handle, f32 frame, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr) {
        model->setAnimeFrame(frame, ch);
    }
    as::Context::current()->done();
}

// FAKE: no code. An empty loop in front of a layer test. The compiler removes it only in the last step
// of the link, so the test is not merged with the object test before it.
static inline void KeepLayerTest(const UILayer* layer) {
    for (s32 i = 0; i < (__builtin_constant_p(reinterpret_cast<s64>(layer)) ? 1000 : 2); i++) {
        if (__builtin_constant_p(i)) {
            FAKE_BARRIER_VOLATILE();
        }
    }
}

/**
 * Makes `target` follow the locator `name` of layer `handle`: a model as a follower (only its position if
 * `pos_only`), any other object on the locator.
 */
static void SetFollowUI(UIHandle handle, const as::string& name, UIHandle target, bool pos_only) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (UIModel* model = DynamicCast<UIModel>(handle.get()); model != nullptr && layer != nullptr) {
        layer->setFollow(name.c_str(), model, pos_only);
    } else if (UIBase* base = DynamicCast<UIBase>(handle.get())) {
        KeepLayerTest(layer);
        if (layer != nullptr) {
            layer->setFollowLocator(name.c_str(), base);
        }
    }
    as::Context::current()->done();
}

/**
 * Meant to stop `target` following a locator of layer `handle`.
 *
 * `target` is never read: `handle` is looked up again (a model: the layer's clearFollow; another UI object:
 * its locator text). A model with no layer falls through to the locator-text test.
 */
static void ClearFollowUI(UIHandle handle, UIHandle target) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (UIBase* model = handle.get(); DynamicCast<UIModel>(model) != nullptr && layer != nullptr) {
        layer->clearFollow(model);
    } else if (UIBase* object = handle.get(); DynamicCast<UIBase>(object) != nullptr) {
        KeepLayerTest(layer);
        if (layer != nullptr) {
            for (std::list<std::unique_ptr<UILayer::LocatorText> >::iterator it = layer->m_LocatorTexts.begin();
                 it != layer->m_LocatorTexts.end(); ++it) {
                if ((*it)->m_Target == object) {
                    object->m_FixAngle = false;
                    UILayer::LocatorText* text = it->get();
                    text->m_Target = nullptr;
                    text->m_Locator = nullptr;
                    layer->m_LocatorTexts.remove(*it);
                    break;
                }
            }
        }
    }
    as::Context::current()->done();
}

/** Lets a picture follow nothing any more. */
static void ClearFollowAllUI(UIHandle handle) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr) {
        layer->clearFollowAll();
    }
    as::Context::current()->done();
}

/** Makes the visibility animations of layer `handle`'s model scale it (`flag` is not read). */
static void SetVisibilityAnimToScaleFlag(UIHandle handle, bool flag) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr && layer->m_ModelCreated) {
        layer->m_Model->getObj()->m_VisibilityAnimToScale = true;
    }
    as::Context::current()->done();
}

/** Puts the icon of the item `item_id` on the material `mt_name` of a picture. */
static void ChangeItemIconUI(UIHandle handle, const as::string& item_id, const as::string& mt_name) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr) {
        layer->changeItemIcon(item_id.c_str(), mt_name.c_str());
    }
    as::Context::current()->done();
}

/** Gives a picture a frame that cuts it off. */
static void CreateScissorUI(UIHandle handle) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr) {
        layer->createScissor();
    }
    as::Context::current()->done();
}

// The screen's middle in 1920x1080 units (the scissor's origin is its top left).
static const f32 SCISSOR_ORIGIN_X = 960.0f;
static const f32 SCISSOR_ORIGIN_Y = 540.0f;

/**
 * The depth at which `scissor` sorts, for the battle depth `z`. The matrices of the scissor's scene's camera
 * give the depth: the view matrix times the projection matrix, then the point (0, 0, z) through the product
 * (its depth column only).
 */
static inline f32 ScissorDepth(gfx::models::ScissorObj* scissor, f32 z) {
    const gfx::Camera* camera = scissor->m_Scene->m_Camera;
    math::Mtx44 viewProj = camera->m_ViewMtx * camera->m_ProjMtx;
    const float32x4x4_t& m = viewProj._m;
    f32 depth = z * m.val[2][2] + (0.0f * m.val[0][2] + 0.0f * m.val[1][2]);
    return m.val[3][2] + depth;
}

/** Clips layer `handle` to the rectangle (x, y, w, h) around the screen's middle, from depth z. */
static void SetScissorOnAreaUI(UIHandle handle, f32 x, f32 y, f32 w, f32 h, f32 z) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr && layer->m_Scissor != nullptr) {
        s32& left = layer->m_Scissor->m_Scissor[0];
        left = static_cast<s32>(x + SCISSOR_ORIGIN_X);
        s32& top = layer->m_Scissor->m_Scissor[1];
        top = static_cast<s32>(y + SCISSOR_ORIGIN_Y - h);
        s32& width = layer->m_Scissor->m_Scissor[2];
        width = static_cast<s32>(w);
        s32& height = layer->m_Scissor->m_Scissor[3];
        height = static_cast<s32>(h);
        f32& depth = layer->m_Scissor->m_ElementDepth;
        depth = ScissorDepth(layer->m_Scissor, z);
    }
    as::Context::current()->done();
}

/** Ends layer `handle`'s clipping at depth z. */
static void SetScissorOffAreaUI(UIHandle handle, f32 z) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr && layer->m_ScissorOff != nullptr) {
        layer->m_ScissorOff->m_ElementDepth = ScissorDepth(layer->m_ScissorOff, z);
    }
    as::Context::current()->done();
}

/** Shows or hides a scissor. */
static inline void SetScissorVisible(gfx::models::ScissorObj* scissor, bool visible) {
    scissor->m_HideFlags = (scissor->m_HideFlags & ~gfx::RenderObj::HIDE_BY_SCRIPT) | !visible;
}

/** Turns layer `handle`'s clipping on or off. */
static void SetScissorVisibleUI(UIHandle handle, bool visible) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr) {
        if (layer->m_Scissor != nullptr) {
            SetScissorVisible(layer->m_Scissor, visible);
        }
        if (layer->m_ScissorOff != nullptr) {
            SetScissorVisible(layer->m_ScissorOff, visible);
        }
    }
    as::Context::current()->done();
}

/**
 * Turns the two halves of layer `handle`'s clipping on or off: `vis_on` for where it starts, `vis_off` for
 * where it ends.
 */
static void SetScissorVisibleUI(UIHandle handle, bool vis_on, bool vis_off) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr) {
        if (layer->m_Scissor != nullptr) {
            SetScissorVisible(layer->m_Scissor, vis_on);
        }
        if (layer->m_ScissorOff != nullptr) {
            SetScissorVisible(layer->m_ScissorOff, vis_off);
        }
    }
    as::Context::current()->done();
}

// SetMessageUI's text flags when the script gives none.
static const u32 MESSAGE_UI_DEFAULT_MODE = 0x10004;

/** Writes message `msg` in text pane `node` of layer `handle`. */
static void SetMessageUI(UIHandle handle, const as::string& msg, const as::string& node, u32 mode) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr) {
        u32 flags = MESSAGE_UI_DEFAULT_MODE;
        if (mode != 0) {
            flags = mode;
        }
        layer->setText(msg.c_str(), node.c_str(), flags, 1.0f);
    }
    as::Context::current()->done();
}

/** Writes message `msg` up to character `no` in text pane `node` of layer `handle`. */
static void SetMessageArgCharUI(UIHandle handle, const as::string& msg, s32 no, const as::string& node, u32 mode) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr) {
        u32 flags = MESSAGE_UI_DEFAULT_MODE;
        if (mode != 0) {
            flags = mode;
        }
        layer->setTextUpTo(msg.c_str(), no, node.c_str(), flags, 1.0f);
    }
    as::Context::current()->done();
}

/** Creates the locator on bone `loc` of layer `handle`. */
static void CreateLocatorUI(UIHandle handle, const as::string& loc) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr) {
        layer->createLocator(loc.c_str());
    }
    as::Context::current()->done();
}

/** The world position of locator `loc` of layer `handle` (0 without the layer). */
static math::Vec3 GetLocatorWorldPositionUI(UIHandle handle, const as::string& loc) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    math::Vec3 pos;
    if (layer != nullptr) {
        pos = layer->getLocatorWorldPos(loc.c_str());
    }
    as::Context::current()->done();
    return pos;
}

/** Lets the bingo's picture go. */
static void BreakSlotBingOut() {
    g_BattleWork->m_UIManager->getUI<btlui::UIBreakSlot>()->m_Slot->changeAnime("Slot_Layout_BINGO_Out", 1, 0, 0.0f);
    as::Context::current()->done();
}

/** Shows the window with the number of the audience. */
static void ShowAudienceWindow() {
    g_BattleWork->m_UIManager->getUI<btlui::UIAudience>()->m_WindowVisible = true;
    as::Context::current()->done();
}

/** Hides the window with the number of the audience. */
static void HideAudienceWindow() {
    g_BattleWork->m_UIManager->getUI<btlui::UIAudience>()->m_WindowVisible = false;
    as::Context::current()->done();
}

/** Lets the audience window glow. */
static void StartFlashAudienceWindow() {
    g_BattleWork->m_UIManager->getUI<btlui::UIAudience>()->m_Glow->changeAnime("Command_Layout_Audience_Glow", 1, 1, 0.0f);
    as::Context::current()->done();
}

/** Ends the glow of the audience window. */
static void EndFlashAudienceWindow() {
    g_BattleWork->m_UIManager->getUI<btlui::UIAudience>()->m_Glow->changeAnime("Command_Layout_Audience_Glow_Off", 1, 0, 0.0f);
    as::Context::current()->done();
}

/** Whether the glow of the audience window has run through once. */
static bool CheckLoopFlashAudienceWindow() {
    as::Context::current()->done();
    return g_BattleWork->m_UIManager->getUI<btlui::UIAudience>()->m_Glow->isAnimeLooped(1);
}

/** Plays the glow again once it reached its end. */
static void ContinueFlashAudienceWindow() {
    as::Context::current()->done();
    btlui::UIAudience* audience = g_BattleWork->m_UIManager->getUI<btlui::UIAudience>();
    f32 last = audience->m_Glow->getAnimeEndFrame(1) - 1.0f;
    f32 frame = audience->m_Glow->getAnimeFrame(1);
    bool playing = !(last <= frame);
    if (!playing) {
        audience->m_Glow->changeAnime("Command_Layout_Audience_Glow", 1, 1, 0.0f);
    }
    as::Context* context = as::Context::current();
    if (playing) {
        context->wait();
        return;
    }
    context->done();
}

/** Waits until the glow has run through once. */
static void WaitFlashAudienceWindow() {
    as::Context::current()->done();
    bool looped = g_BattleWork->m_UIManager->getUI<btlui::UIAudience>()->m_Glow->isAnimeLooped(1);
    as::Context* context = as::Context::current();
    if (looped) {
        context->done();
    } else {
        context->wait();
    }
}

/** Turns the sound signals of the audience window's glow on. */
static void EnableSoundSignalAudienceWindow() {
    g_BattleWork->m_UIManager->getUI<btlui::UIAudience>()->m_Glow->enableSoundSignal();
    as::Context::current()->done();
}

/** Turns the sound signals of the audience window's glow off. */
static void DisableSoundSignalAudienceWindow() {
    g_BattleWork->m_UIManager->getUI<btlui::UIAudience>()->m_Glow->disableSoundSignal();
    as::Context::current()->done();
}

/** Lets the audience's Star Power fly to Mario again. */
static void StartElementAP() {
    g_BattleWork->m_UIManager->getUI<btlui::UIElementAP>();
    g_BattleWork->m_Audience->m_BaseFlags &= ~audience::BATTLE_AUDIENCEBAES_FLAG_APSRC_STOP_TRG;
    as::Context::current()->done();
}

/** Keeps the audience's Star Power from flying to Mario. */
static void StopElementAP() {
    g_BattleWork->m_UIManager->getUI<btlui::UIElementAP>();
    g_BattleWork->m_Audience->m_BaseFlags |= audience::BATTLE_AUDIENCEBAES_FLAG_APSRC_STOP_TRG;
    as::Context::current()->done();
}

/** Turns the sound signals of layer `handle`'s model on. */
static void EnableSoundSingnal(UIHandle handle) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr && layer != nullptr) {
        model->enableSoundSignal();
    }
    as::Context::current()->done();
}

/** Turns the sound signals of layer `handle`'s model off. */
static void DisableSoundSingnal(UIHandle handle) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr && layer != nullptr) {
        model->disableSoundSignal();
    }
    as::Context::current()->done();
}

/** Shows the HP gauges of the enemies. */
static void StartEnemyHP() {
    btlui::UIEnemyHP* enemyHP = g_BattleWork->m_UIManager->getUI<btlui::UIEnemyHP>();
    enemyHP->m_Position = math::Vec3();
    for (s32 i = 0; i < btlui::ENEMY_HP_GAUGE_MAX; i++) {
        enemyHP->m_Gauges[i].m_Model->changeAnime("Gauge_EnemyHP_Decrease", 0, 0, 0.0f);
        enemyHP->m_Gauges[i].m_Model->setAnimeSpeed(0.0f, 0);
        enemyHP->m_Gauges[i].m_Model->setAnimeFrame(100.0f, 0);
        enemyHP->m_Gauges[i].m_Model->changeAnime("Gauge_EnemyHP_Out", 1, 0, 0.0f);
        enemyHP->m_Gauges[i].m_Model->setAnimeFrame(999.0f, 1);
        enemyHP->m_Gauges[i].m_Model->hide();
    }
    enemyHP->m_State = 1;
    as::Context::current()->done();
}

/** Hides the HP gauges of the enemies. */
static void EndEnemyHP() {
    g_BattleWork->m_UIManager->getUI<btlui::UIEnemyHP>()->end();
    as::Context::current()->done();
}

/** Whether the bingo's picture shows. */
static bool IsBingoIn() {
    as::Context::current()->done();
    return btlui::g_BreakSlotBingoIn;
}

static as::RegisterNamespace s_Namespace("btl::ui");
static as::RegisterGlobalProperty s_BATTLE_BREAKSLOT_FLAG_SAC_LECTURE("btl::ui", "as_s32 BATTLE_BREAKSLOT_FLAG_SAC_LECTURE", &wld::btl::ui::BATTLE_BREAKSLOT_FLAG_SAC_LECTURE);
static as::RegisterGlobalProperty s_BATTLE_BREAKSLOT_FLAG_BLACK_PEACH("btl::ui", "as_s32 BATTLE_BREAKSLOT_FLAG_BLACK_PEACH", &wld::btl::ui::BATTLE_BREAKSLOT_FLAG_BLACK_PEACH);
static as::RegisterGlobalProperty s_BATTLE_BREAKSLOT_FLAG_BLACK_PEACH2("btl::ui", "as_s32 BATTLE_BREAKSLOT_FLAG_BLACK_PEACH2", &wld::btl::ui::BATTLE_BREAKSLOT_FLAG_BLACK_PEACH2);
static as::RegisterGlobalProperty s_BATTLE_BREAKSLOT_FLAG_IN_EFFECT("btl::ui", "as_s32 BATTLE_BREAKSLOT_FLAG_IN_EFFECT", &wld::btl::ui::BATTLE_BREAKSLOT_FLAG_IN_EFFECT);
static as::RegisterGlobalProperty s_BREAKSLOT_ITEM_KIND_DOKU_KINOKO("btl::ui", "const as_s32 BREAKSLOT_ITEM_KIND_DOKU_KINOKO", &wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO);
static as::RegisterGlobalProperty s_BREAKSLOT_ITEM_KIND_STAR("btl::ui", "const as_s32 BREAKSLOT_ITEM_KIND_STAR", &wld::btl::ui::BREAKSLOT_ITEM_KIND_STAR);
static as::RegisterGlobalProperty s_BREAKSLOT_ITEM_KIND_SHINE("btl::ui", "const as_s32 BREAKSLOT_ITEM_KIND_SHINE", &wld::btl::ui::BREAKSLOT_ITEM_KIND_SHINE);
static as::RegisterGlobalProperty s_BREAKSLOT_ITEM_KIND_FLOWER("btl::ui", "const as_s32 BREAKSLOT_ITEM_KIND_FLOWER", &wld::btl::ui::BREAKSLOT_ITEM_KIND_FLOWER);
static as::RegisterGlobalProperty s_BREAKSLOT_ITEM_KIND_KINOKO("btl::ui", "const as_s32 BREAKSLOT_ITEM_KIND_KINOKO", &wld::btl::ui::BREAKSLOT_ITEM_KIND_KINOKO);
static as::RegisterGlobalProperty s_BTLMSGTYPE_NORMAL("btl::ui", "const as_s32 BTLMSGTYPE_NORMAL", &wld::btl::ui::BTLMSGTYPE_NORMAL);
static as::RegisterGlobalProperty s_BTLMSGTYPE_ITEM_NAME("btl::ui", "const as_s32 BTLMSGTYPE_ITEM_NAME", &wld::btl::ui::BTLMSGTYPE_ITEM_NAME);
static as::RegisterGlobalProperty s_BTLMSGTYPE_NORMAL_AB("btl::ui", "const as_s32 BTLMSGTYPE_NORMAL_AB", &wld::btl::ui::BTLMSGTYPE_NORMAL_AB);
static as::RegisterGlobalProperty s_BTLMSGTYPE_NORMAL_PARAM("btl::ui", "const as_s32 BTLMSGTYPE_NORMAL_PARAM", &wld::btl::ui::BTLMSGTYPE_NORMAL_PARAM);
static as::RegisterGlobalFunction s_AnnounceMessage("btl::ui", asFUNCTION(AnnounceMessage), "void AnnounceMessage(as_s32 type, as_f32 x, as_f32 y, const string& msg, as_f32 frame)");
static as::RegisterGlobalFunction s_AnnounceMessageArgString("btl::ui", asFUNCTION(AnnounceMessageArgString), "void AnnounceMessageArgString(as_s32 type, as_f32 x, as_f32 y, const string& msg, as_f32 frame, const string& param)");
static as::RegisterGlobalFunction s_AnnounceMessageArgNum("btl::ui", asFUNCTION(AnnounceMessageArgNum), "void AnnounceMessageArgNum(as_s32 type, as_f32 x, as_f32 y, const string& msg, as_f32 frame, as_s32 param)");
static as::RegisterGlobalFunction s_StatusWindowOn("btl::ui", asFUNCTION(StatusWindowOn), "void StatusWindowOn()");
static as::RegisterGlobalFunction s_StatusWindowOff("btl::ui", asFUNCTION(StatusWindowOff), "void StatusWindowOff()");
static as::RegisterGlobalFunction s_StatusWindowOffNoWait("btl::ui", asFUNCTION(StatusWindowOffNoWait), "void StatusWindowOffNoWait()");
static as::RegisterGlobalFunction s_StatusWindowSystemOn("btl::ui", asFUNCTION(StatusWindowSystemOn), "void StatusWindowSystemOn()");
static as::RegisterGlobalFunction s_StatusWindowSystemOff("btl::ui", asFUNCTION(StatusWindowSystemOff), "void StatusWindowSystemOff()");
static as::RegisterGlobalFunction s_StatusBlinkClear("btl::ui", asFUNCTION(StatusBlinkClear), "void StatusBlinkClear()");
static as::RegisterGlobalFunction s_StatusMarioHPBlink("btl::ui", asFUNCTION(StatusMarioHPBlink), "void StatusMarioHPBlink(as_f32 frame)");
static as::RegisterGlobalFunction s_StatusPartyHPBlink("btl::ui", asFUNCTION(StatusPartyHPBlink), "void StatusPartyHPBlink(as_f32 frame)");
static as::RegisterGlobalFunction s_StatusFPBlink("btl::ui", asFUNCTION(StatusFPBlink), "void StatusFPBlink(as_f32 frame)");
static as::RegisterGlobalFunction s_StatusFlashCoin("btl::ui", asFUNCTION(StatusFlashCoin), "void StatusFlashCoin()");
static as::RegisterGlobalFunction s_StatusFlashStarPoint("btl::ui", asFUNCTION(StatusFlashStarPoint), "void StatusFlashStarPoint()");
static as::RegisterGlobalFunction s_StatusFlashWait("btl::ui", asFUNCTION(StatusFlashWait), "void StatusFlashWait()");
static as::RegisterGlobalFunction s_StatusFlashIsBusy("btl::ui", asFUNCTION(StatusFlashIsBusy), "bool StatusFlashIsBusy()");
static as::RegisterGlobalFunction s_StatusAPBlink("btl::ui", asFUNCTION(StatusAPBlink), "void StatusAPBlink(as_f32 frame)");
static as::RegisterGlobalFunction s_StatusWindowCheck("btl::ui", asFUNCTION(StatusWindowCheck), "void StatusWindowCheck()");
static as::RegisterGlobalFunction s_IsStatusWindowAPRecoveryOn("btl::ui", asFUNCTION(IsStatusWindowAPRecoveryOn), "bool IsStatusWindowAPRecoveryOn()");
static as::RegisterGlobalFunction s_StatusWinStopCheckValue("btl::ui", asFUNCTION(StatusWinStopCheckValue), "void StatusWinStopCheckValue(bool v)");
static as::RegisterGlobalFunction s_BreakSlotGetBreakTurn("btl::ui", asFUNCTION(BreakSlotGetBreakTurn), "as_s32 BreakSlotGetBreakTurn()");
static as::RegisterGlobalFunction s_OnBreakSlotFlag("btl::ui", asFUNCTION(OnBreakSlotFlag), "void OnBreakSlotFlag(int flag)");
static as::RegisterGlobalFunction s_OffBreakSlotFlag("btl::ui", asFUNCTION(OffBreakSlotFlag), "void OffBreakSlotFlag(int flag)");
static as::RegisterGlobalFunction s_CheckBreakSlotFlag("btl::ui", asFUNCTION(CheckBreakSlotFlag), "bool CheckBreakSlotFlag(int flag)");
static as::RegisterGlobalFunction s_EnableStatusWindowLecture("btl::ui", asFUNCTION(EnableStatusWindowLecture), "void EnableStatusWindowLecture()");
static as::RegisterGlobalFunction s_DisableStatusWindowLecture("btl::ui", asFUNCTION(DisableStatusWindowLecture), "void DisableStatusWindowLecture()");
static as::RegisterGlobalFunction s_EnableStatusWindowEpilogue("btl::ui", asFUNCTION(EnableStatusWindowEpilogue), "void EnableStatusWindowEpilogue()");
static as::RegisterGlobalFunction s_DisableStatusWindowEpilogue("btl::ui", asFUNCTION(DisableStatusWindowEpilogue), "void DisableStatusWindowEpilogue()");
static as::RegisterGlobalFunction s_HealHP("btl::ui", asFUNCTIONPR(HealHP, (s32, s32, f32, f32, f32), void), "void HealHP(as_s32 id, as_s32 num, as_f32 ox, as_f32 oy, as_f32 oz)");
static as::RegisterGlobalFunction s_HealHP2("btl::ui", asFUNCTIONPR(HealHP, (s32, f32, f32, f32), void), "void HealHP(as_s32 num, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_HealHP3("btl::ui", asFUNCTIONPR(HealHP, (s32, f32, f32, f32, f32), void), "void HealHP(as_s32 num, as_f32 x, as_f32 y, as_f32 z, as_f32 scale)");
static as::RegisterGlobalFunction s_HealFP("btl::ui", asFUNCTIONPR(HealFP, (s32, s32, f32, f32, f32), void), "void HealFP(as_s32 id, as_s32 num, as_f32 ox, as_f32 oy, as_f32 oz)");
static as::RegisterGlobalFunction s_HealFP2("btl::ui", asFUNCTIONPR(HealFP, (s32, f32, f32, f32), void), "void HealFP(as_s32 num, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_DamageHP("btl::ui", asFUNCTION(DamageHP), "void DamageHP(as_s32 num, as_f32 x, as_f32 y, as_f32 z, bool is_player)");
static as::RegisterGlobalFunction s_AudienceAttackButtonStart("btl::ui", asFUNCTION(AudienceAttackButtonStart), "void AudienceAttackButtonStart()");
static as::RegisterGlobalFunction s_AudienceAttackButtonEnd("btl::ui", asFUNCTION(AudienceAttackButtonEnd), "void AudienceAttackButtonEnd()");
static as::RegisterGlobalFunction s_RingCommandEnd("btl::ui", asFUNCTION(RingCommandEnd), "void RingCommandEnd()");
static as::RegisterGlobalFunction s_EntryUIModel3D("btl::ui", asFUNCTION(EntryUIModel3D), "UIHandle EntryUIModel3D(const string& name, const string& folder, const string& model)");
static as::RegisterGlobalFunction s_EntryUIModel2D("btl::ui", asFUNCTION(EntryUIModel2D), "UIHandle EntryUIModel2D(const string& name, const string& folder, const string& model)");
static as::RegisterGlobalFunction s_EntryUILayer("btl::ui", asFUNCTION(EntryUILayer), "UIHandle EntryUILayer(const string& name, const string& folder, const string& model)");
static as::RegisterGlobalFunction s_WaitEntryUI("btl::ui", asFUNCTION(WaitEntryUI), "void WaitEntryUI(UIHandle handle)");
static as::RegisterGlobalFunction s_DeleteUI("btl::ui", asFUNCTION(DeleteUI), "void DeleteUI(UIHandle handle)");
static as::RegisterGlobalFunction s_IsAlive("btl::ui", asFUNCTION(IsAlive), "bool IsAlive(UIHandle handle)");
static as::RegisterGlobalFunction s_ShowUI("btl::ui", asFUNCTION(ShowUI), "void ShowUI(UIHandle handle)");
static as::RegisterGlobalFunction s_HideUI("btl::ui", asFUNCTION(HideUI), "void HideUI(UIHandle handle)");
static as::RegisterGlobalFunction s_IsShowUI("btl::ui", asFUNCTION(IsShowUI), "bool IsShowUI(UIHandle handle)");
static as::RegisterGlobalFunction s_SetPositionUI("btl::ui", asFUNCTION(SetPositionUI), "void SetPositionUI(UIHandle handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPositionUI("btl::ui", asFUNCTION(GetPositionUI), "void GetPositionUI(UIHandle handle, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetRotateUI("btl::ui", asFUNCTION(SetRotateUI), "void SetRotateUI(UIHandle handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetRotateUI("btl::ui", asFUNCTION(GetRotateUI), "void GetRotateUI(UIHandle handle, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetScaleUI("btl::ui", asFUNCTION(SetScaleUI), "void SetScaleUI(UIHandle handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetScaleUI("btl::ui", asFUNCTION(GetScaleUI), "void GetScaleUI(UIHandle handle, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_ChangeAnimeUI("btl::ui", asFUNCTIONPR(ChangeAnimeUI, (UIHandle, const as::string&), void), "void ChangeAnimeUI(UIHandle handle, const string& anime)");
static as::RegisterGlobalFunction s_ChangeAnimeUI2("btl::ui", asFUNCTIONPR(ChangeAnimeUI, (UIHandle, const as::string&, s32), void), "void ChangeAnimeUI(UIHandle handle, const string& anime, as_s32 ch)");
static as::RegisterGlobalFunction s_DeleteAnimeUI("btl::ui", asFUNCTION(DeleteAnimeUI), "void DeleteAnimeUI(UIHandle handle, as_s32 ch)");
static as::RegisterGlobalFunction s_IsLoopedAnimeUI("btl::ui", asFUNCTION(IsLoopedAnimeUI), "bool IsLoopedAnimeUI(UIHandle handle, as_s32 ch)");
static as::RegisterGlobalFunction s_IsLoopTimingAnimeUI("btl::ui", asFUNCTION(IsLoopTimingAnimeUI), "bool IsLoopTimingAnimeUI(UIHandle handle, as_s32 ch)");
static as::RegisterGlobalFunction s_WaitLoopedAnimeUI("btl::ui", asFUNCTION(WaitLoopedAnimeUI), "void WaitLoopedAnimeUI(UIHandle handle, as_s32 ch)");
static as::RegisterGlobalFunction s_WaitLoopTimingAnimeUI("btl::ui", asFUNCTION(WaitLoopTimingAnimeUI), "void WaitLoopTimingAnimeUI(UIHandle handle, as_s32 ch)");
static as::RegisterGlobalFunction s_SetSpeedAnimeUI("btl::ui", asFUNCTION(SetSpeedAnimeUI), "void SetSpeedAnimeUI(UIHandle handle, as_f32 speed, as_s32 ch)");
static as::RegisterGlobalFunction s_SetFrameAnimeUI("btl::ui", asFUNCTION(SetFrameAnimeUI), "void SetFrameAnimeUI(UIHandle handle, as_f32 frame, as_s32 ch)");
static as::RegisterGlobalFunction s_SetFollowUI("btl::ui", asFUNCTION(SetFollowUI), "void SetFollowUI(UIHandle handle, const string& name, UIHandle target, bool pos_only)");
static as::RegisterGlobalFunction s_ClearFollowUI("btl::ui", asFUNCTION(ClearFollowUI), "void ClearFollowUI(UIHandle handle, UIHandle target)");
static as::RegisterGlobalFunction s_ClearFollowAllUI("btl::ui", asFUNCTION(ClearFollowAllUI), "void ClearFollowAllUI(UIHandle handle)");
static as::RegisterGlobalFunction s_SetVisibilityAnimToScaleFlag("btl::ui", asFUNCTION(SetVisibilityAnimToScaleFlag), "void SetVisibilityAnimToScaleFlag(UIHandle handle, bool flag)");
static as::RegisterGlobalFunction s_ChangeItemIconUI("btl::ui", asFUNCTION(ChangeItemIconUI), "void ChangeItemIconUI(UIHandle handle, const string& item_id, const string& mt_name)");
static as::RegisterGlobalFunction s_CreateScissorUI("btl::ui", asFUNCTION(CreateScissorUI), "void CreateScissorUI(UIHandle handle)");
static as::RegisterGlobalFunction s_SetScissorOnAreaUI("btl::ui", asFUNCTION(SetScissorOnAreaUI), "void SetScissorOnAreaUI(UIHandle handle, float x, float y, float w, float h, float z)");
static as::RegisterGlobalFunction s_SetScissorOffAreaUI("btl::ui", asFUNCTION(SetScissorOffAreaUI), "void SetScissorOffAreaUI(UIHandle handle, float z)");
static as::RegisterGlobalFunction s_SetScissorVisibleUI("btl::ui", asFUNCTIONPR(SetScissorVisibleUI, (UIHandle, bool), void), "void SetScissorVisibleUI(UIHandle handle, bool visible)");
static as::RegisterGlobalFunction s_SetScissorVisibleUI2("btl::ui", asFUNCTIONPR(SetScissorVisibleUI, (UIHandle, bool, bool), void), "void SetScissorVisibleUI(UIHandle handle, bool vis_on, bool vis_off)");
static as::RegisterGlobalFunction s_SetMessageUI("btl::ui", asFUNCTION(SetMessageUI), "void SetMessageUI(UIHandle handle, const string& msg, const string& node, as_u32 mode)");
static as::RegisterGlobalFunction s_SetMessageArgCharUI("btl::ui", asFUNCTION(SetMessageArgCharUI), "void SetMessageArgCharUI(UIHandle handle, const string& msg, as_s32 no, const string& node, as_u32 mode)");
static as::RegisterGlobalFunction s_CreateLocatorUI("btl::ui", asFUNCTION(CreateLocatorUI), "void CreateLocatorUI(UIHandle handle, const string& loc)");
static as::RegisterGlobalFunction s_GetLocatorWorldPositionUI("btl::ui", asFUNCTION(GetLocatorWorldPositionUI), "math::Vec3 GetLocatorWorldPositionUI(UIHandle handle, const string& loc)");
static as::RegisterGlobalFunction s_BreakSlotBingOut("btl::ui", asFUNCTION(BreakSlotBingOut), "void BreakSlotBingOut()");
static as::RegisterGlobalFunction s_ShowAudienceWindow("btl::ui", asFUNCTION(ShowAudienceWindow), "void ShowAudienceWindow()");
static as::RegisterGlobalFunction s_HideAudienceWindow("btl::ui", asFUNCTION(HideAudienceWindow), "void HideAudienceWindow()");
static as::RegisterGlobalFunction s_StartFlashAudienceWindow("btl::ui", asFUNCTION(StartFlashAudienceWindow), "void StartFlashAudienceWindow()");
static as::RegisterGlobalFunction s_EndFlashAudienceWindow("btl::ui", asFUNCTION(EndFlashAudienceWindow), "void EndFlashAudienceWindow()");
static as::RegisterGlobalFunction s_CheckLoopFlashAudienceWindow("btl::ui", asFUNCTION(CheckLoopFlashAudienceWindow), "bool CheckLoopFlashAudienceWindow()");
static as::RegisterGlobalFunction s_ContinueFlashAudienceWindow("btl::ui", asFUNCTION(ContinueFlashAudienceWindow), "void ContinueFlashAudienceWindow()");
static as::RegisterGlobalFunction s_WaitFlashAudienceWindow("btl::ui", asFUNCTION(WaitFlashAudienceWindow), "void WaitFlashAudienceWindow()");
static as::RegisterGlobalFunction s_EnableSoundSignalAudienceWindow("btl::ui", asFUNCTION(EnableSoundSignalAudienceWindow), "void EnableSoundSignalAudienceWindow()");
static as::RegisterGlobalFunction s_DisableSoundSignalAudienceWindow("btl::ui", asFUNCTION(DisableSoundSignalAudienceWindow), "void DisableSoundSignalAudienceWindow()");
static as::RegisterGlobalFunction s_StartElementAP("btl::ui", asFUNCTION(StartElementAP), "void StartElementAP()");
static as::RegisterGlobalFunction s_StopElementAP("btl::ui", asFUNCTION(StopElementAP), "void StopElementAP()");
static as::RegisterGlobalFunction s_EnableSoundSingnal("btl::ui", asFUNCTION(EnableSoundSingnal), "void EnableSoundSingnal(UIHandle handle)");
static as::RegisterGlobalFunction s_DisableSoundSingnal("btl::ui", asFUNCTION(DisableSoundSingnal), "void DisableSoundSingnal(UIHandle handle)");
static as::RegisterGlobalFunction s_StartEnemyHP("btl::ui", asFUNCTION(StartEnemyHP), "void StartEnemyHP()");
static as::RegisterGlobalFunction s_EndEnemyHP("btl::ui", asFUNCTION(EndEnemyHP), "void EndEnemyHP()");
static as::RegisterGlobalFunction s_IsBingoIn("btl::ui", asFUNCTION(IsBingoIn), "bool IsBingoIn()");
