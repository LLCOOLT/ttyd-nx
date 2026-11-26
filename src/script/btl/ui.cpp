// The script namespace `btl::ui`: natives for the battle's status window, break slot, damage
// numbers and the UI objects scripts create (wld::btl::ui, through btl::UIHandle).
//
// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// data/lto_symbols.txt gives them stand-ins: the registration records take their addresses with
// adrp/add, as from this file.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "ui/hud/hud.h"
#include "ui/manager.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/handle.h"
#include "wld/btl/ui/constants.h"
#include "wld/btl/ui/ui.h"

#define HIDDEN __attribute__((visibility("hidden")))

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

template <>
UIScript* Manager::getUI<UIScript>() {
    return DynamicCast<UIScript>(m_UIs[UI_INDEX_SCRIPT].get());
}

}  // namespace ui
}  // namespace btl
}  // namespace wld

HIDDEN void AnnounceMessage(s32 type, f32 x, f32 y, const as::string& msg, f32 frame);

HIDDEN void AnnounceMessageArgString(s32 type, f32 x, f32 y, const as::string& msg, f32 frame, const as::string& param);

HIDDEN void AnnounceMessageArgNum(s32 type, f32 x, f32 y, const as::string& msg, f32 frame, s32 param);

HIDDEN void StatusWindowOn();

HIDDEN void StatusWindowOff();

static void StatusWindowOffNoWait() {
    BattleWork* wp = g_BattleWork;
    wp->m_StatusWindowOn = false;
    wp->updateStatusWindow();
    if (g_BattleWork->m_FieldBattleInfo->m_ArenaMatch != 0) {
        g_BattleWork->m_UIManager->getUI<btlui::UIArena>()->m_Visible = false;
    }
    as::Context::current()->done();
}

static void StatusWindowSystemOn() {
    BattleWork* wp = g_BattleWork;
    wp->m_StatusWindowSystem = true;
    wp->updateStatusWindow();
    as::Context::current()->done();
}

static void StatusWindowSystemOff() {
    BattleWork* wp = g_BattleWork;
    wp->m_StatusWindowSystem = false;
    wp->updateStatusWindow();
    as::Context::current()->done();
}

static void StatusBlinkClear() {
    ::ui::Layer* status = ::ui::g_Manager->findBind("Info_Status");
    ::ui::hud::g_StatusWork.blink.flags = 0;
    status->setPartAnimEnd("Lct_Hp_MAR", 1);
    status->setPartAnimEnd("Lct_Hp_Party", 1);
    status->setPartAnimEnd("Lct_Fp", 1);
    status->removeAnime(5);
    as::Context::current()->done();
}

static void StatusMarioHPBlink(f32 frame) {
    ::ui::Layer* status = ::ui::g_Manager->findBind("Info_Status");
    s32 frames = frame;
    ::ui::hud::g_StatusWork.blink.flags |= ::ui::hud::STATUS_BLINK_MARIO_HP;
    ::ui::hud::g_StatusWork.blink.frames = frames;
    status->setPartAnimFrame("Lct_Hp_MAR", 1, 0.0f);
    as::Context::current()->done();
}

static void StatusPartyHPBlink(f32 frame) {
    ::ui::Layer* status = ::ui::g_Manager->findBind("Info_Status");
    s32 frames = frame;
    ::ui::hud::g_StatusWork.blink.flags |= ::ui::hud::STATUS_BLINK_PARTY_HP;
    ::ui::hud::g_StatusWork.blink.frames = frames;
    status->setPartAnimFrame("Lct_Hp_Party", 1, 0.0f);
    as::Context::current()->done();
}

static void StatusFPBlink(f32 frame) {
    ::ui::Layer* status = ::ui::g_Manager->findBind("Info_Status");
    s32 frames = frame;
    ::ui::hud::g_StatusWork.blink.flags |= ::ui::hud::STATUS_BLINK_FP;
    ::ui::hud::g_StatusWork.blink.frames = frames;
    status->setPartAnimFrame("Lct_Fp", 1, 0.0f);
    as::Context::current()->done();
}

static void StatusFlashCoin() {
    ::ui::hud::StatusFlashCoin();
    as::Context::current()->done();
}

static void StatusFlashStarPoint() {
    ::ui::hud::StatusFlashStarPoint();
    as::Context::current()->done();
}

static void StatusFlashWait() {
    bool end = ::ui::hud::StatusFlashIsEnd();
    as::Context* context = as::Context::current();
    if (end) {
        context->done();
    } else {
        context->wait();
    }
}

static bool StatusFlashIsBusy() {
    as::Context::current()->done();
    return !::ui::hud::StatusFlashIsEnd();
}

static void StatusAPBlink(f32 frame) {
    ::ui::hud::StatusAPBlink(frame);
    as::Context::current()->done();
}

static void StatusWindowCheck() {
    ::ui::hud::StatusWindowCheck();
    as::Context::current()->done();
}

static bool IsStatusWindowAPRecoveryOn() {
    as::Context::current()->done();
    return g_BattleWork->m_StatusWindowAPRecovery;
}

static void StatusWinStopCheckValue(bool v) {
    ::ui::hud::g_StatusWork.winStopCheck = v;
    as::Context::current()->done();
}

static s32 BreakSlotGetBreakTurn() {
    as::Context::current()->done();
    return btlui::g_BreakSlotBreakTurn;
}

static void OnBreakSlotFlag(s32 flag) {
    btlui::g_BreakSlotFlags |= flag;
    as::Context::current()->done();
}

static void OffBreakSlotFlag(s32 flag) {
    btlui::g_BreakSlotFlags &= ~flag;
    as::Context::current()->done();
}

static bool CheckBreakSlotFlag(s32 flag) {
    as::Context::current()->done();
    return (btlui::g_BreakSlotFlags & flag) != 0;
}

static void EnableStatusWindowLecture() {
    g_BattleWork->m_StatusWindowLecture = true;
    as::Context::current()->done();
}

static void DisableStatusWindowLecture() {
    g_BattleWork->m_StatusWindowLecture = false;
    as::Context::current()->done();
}

static void EnableStatusWindowEpilogue() {
    g_BattleWork->m_StatusWindowEpilogue = true;
    as::Context::current()->done();
}

static void DisableStatusWindowEpilogue() {
    g_BattleWork->m_StatusWindowEpilogue = false;
    as::Context::current()->done();
}

static void HealHP(s32 id, s32 num, f32 ox, f32 oy, f32 oz) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        f32 scale = btlui::g_DispScale;
        f32 x = (unit->m_Position.get_x() + ox) * scale;
        f32 y = scale * (unit->m_Position.get_y() + oy + unit->m_StatusMg * unit->m_Height);
        f32 z = (unit->m_Position.get_z() + oz) * scale;
        g_BattleWork->m_UIManager->getUI<btlui::UIDamage>()->healHP(x, y, z, num, false);
    }
    as::Context::current()->done();
}

static void HealHP(s32 num, f32 x, f32 y, f32 z) {
    btlui::UIDamage* damage = g_BattleWork->m_UIManager->getUI<btlui::UIDamage>();
    f32 scale = btlui::g_DispScale;
    damage->healHP(scale * x, scale * y, scale * z, num, false);
    as::Context::current()->done();
}

static void HealHP(s32 num, f32 x, f32 y, f32 z, f32 dispScale) {
    btlui::UIDamage* damage = g_BattleWork->m_UIManager->getUI<btlui::UIDamage>();
    f32 scale = btlui::g_DispScale;
    damage->healHP(scale * x, scale * y, scale * z, dispScale, num, false);
    as::Context::current()->done();
}

static void HealFP(s32 id, s32 num, f32 ox, f32 oy, f32 oz) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        f32 scale = btlui::g_DispScale;
        f32 x = (unit->m_Position.get_x() + ox) * scale;
        f32 y = scale * (unit->m_Position.get_y() + oy + unit->m_StatusMg * unit->m_Height);
        f32 z = (unit->m_Position.get_z() + oz) * scale;
        g_BattleWork->m_UIManager->getUI<btlui::UIDamage>()->healFP(x, y, z, num, false);
    }
    as::Context::current()->done();
}

static void HealFP(s32 num, f32 x, f32 y, f32 z) {
    btlui::UIDamage* damage = g_BattleWork->m_UIManager->getUI<btlui::UIDamage>();
    f32 scale = btlui::g_DispScale;
    damage->healFP(scale * x, scale * y, scale * z, num, false);
    as::Context::current()->done();
}

static void DamageHP(s32 num, f32 x, f32 y, f32 z, bool is_player) {
    btlui::UIDamage* damage = g_BattleWork->m_UIManager->getUI<btlui::UIDamage>();
    f32 scale = btlui::g_DispScale;
    damage->damageHP(scale * x, scale * y, scale * z, num, is_player);
    as::Context::current()->done();
}

static void AudienceAttackButtonStart() {
    btlui::UIAudienceAttack* attack = g_BattleWork->m_UIManager->getUI<btlui::UIAudienceAttack>();
    attack->m_Position = math::Vec3();
    attack->m_State = 1;
    as::Context::current()->done();
}

static void AudienceAttackButtonEnd() {
    btlui::UIAudienceAttack* attack = g_BattleWork->m_UIManager->getUI<btlui::UIAudienceAttack>();
    if (attack->m_State != 0 && attack->m_State != 3) {
        attack->m_Button->hide();
        attack->m_Button->deleteAnime(0);
        attack->m_State = 0;
    }
    as::Context::current()->done();
}

static void RingCommandEnd() {
    g_BattleWork->m_UIManager->getUI<btlui::UIRingCommand>()->end(0, 0);
    as::Context::current()->done();
}

HIDDEN UIHandle EntryUIModel3D(const as::string& name, const as::string& folder, const as::string& model);

HIDDEN UIHandle EntryUIModel2D(const as::string& name, const as::string& folder, const as::string& model);

HIDDEN UIHandle EntryUILayer(const as::string& name, const as::string& folder, const as::string& model);

static void WaitEntryUI(UIHandle handle) {
    UIBase* ui = handle.get();
    if (ui != nullptr && !ui->isReady()) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

static void DeleteUI(UIHandle handle) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        g_BattleWork->m_UIManager->getUI<btlui::UIScript>()->removeChild(ui);
        delete ui;
    }
    as::Context::current()->done();
}

static bool IsAlive(UIHandle handle) {
    UIBase* ui = handle.get();
    as::Context::current()->done();
    return ui != nullptr;
}

static void ShowUI(UIHandle handle) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        ui->show();
    }
    as::Context::current()->done();
}

static void HideUI(UIHandle handle) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        ui->hide();
    }
    as::Context::current()->done();
}

static bool IsShowUI(UIHandle handle) {
    UIBase* ui = handle.get();
    bool show = false;
    if (ui != nullptr) {
        show = ui->isShow();
    }
    as::Context::current()->done();
    return show;
}

static void SetPositionUI(UIHandle handle, f32 x, f32 y, f32 z) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        ui->m_Position = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

static void GetPositionUI(UIHandle handle, f32& x, f32& y, f32& z) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        x = ui->m_Position.get_x();
        y = ui->m_Position.get_y();
        z = ui->m_Position.get_z();
    }
    as::Context::current()->done();
}

static void SetRotateUI(UIHandle handle, f32 x, f32 y, f32 z) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        ui->m_Rotate = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

static void GetRotateUI(UIHandle handle, f32& x, f32& y, f32& z) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        x = ui->m_Rotate.get_x();
        y = ui->m_Rotate.get_y();
        z = ui->m_Rotate.get_z();
    }
    as::Context::current()->done();
}

static void SetScaleUI(UIHandle handle, f32 x, f32 y, f32 z) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        ui->m_Scale = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

static void GetScaleUI(UIHandle handle, f32& x, f32& y, f32& z) {
    UIBase* ui = handle.get();
    if (ui != nullptr) {
        x = ui->m_Scale.get_x();
        y = ui->m_Scale.get_y();
        z = ui->m_Scale.get_z();
    }
    as::Context::current()->done();
}

static void ChangeAnimeUI(UIHandle handle, const as::string& anime) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr) {
        model->changeAnime(anime.c_str(), 0, 0, 0.0f);
    }
    as::Context::current()->done();
}

static void ChangeAnimeUI(UIHandle handle, const as::string& anime, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr) {
        model->changeAnime(anime.c_str(), ch, 0, 0.0f);
    }
    as::Context::current()->done();
}

static void DeleteAnimeUI(UIHandle handle, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr) {
        model->deleteAnime(ch);
    }
    as::Context::current()->done();
}

static bool IsLoopedAnimeUI(UIHandle handle, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    bool looped = true;
    if (model != nullptr) {
        looped = model->isAnimeLooped(ch);
    }
    as::Context::current()->done();
    return looped;
}

static bool IsLoopTimingAnimeUI(UIHandle handle, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    bool timing = true;
    if (model != nullptr) {
        timing = model->isAnimeLoopTiming(ch);
    }
    as::Context::current()->done();
    return timing;
}

static void WaitLoopedAnimeUI(UIHandle handle, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr && !model->isAnimeLooped(ch)) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

static void WaitLoopTimingAnimeUI(UIHandle handle, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr && !model->isAnimeLoopTiming(ch)) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

static void SetSpeedAnimeUI(UIHandle handle, f32 speed, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr) {
        model->setAnimeSpeed(speed, ch);
    }
    as::Context::current()->done();
}

static void SetFrameAnimeUI(UIHandle handle, f32 frame, s32 ch) {
    UIModel* model = DynamicCast<UIModel>(handle.get());
    if (model != nullptr) {
        model->setAnimeFrame(frame, ch);
    }
    as::Context::current()->done();
}

HIDDEN void SetFollowUI(UIHandle handle, const as::string& name, UIHandle target, bool pos_only);

HIDDEN void ClearFollowUI(UIHandle handle, UIHandle target);

static void ClearFollowAllUI(UIHandle handle) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr) {
        layer->clearFollowAll();
    }
    as::Context::current()->done();
}

HIDDEN void SetVisibilityAnimToScaleFlag(UIHandle handle, bool flag);

static void ChangeItemIconUI(UIHandle handle, const as::string& item_id, const as::string& mt_name) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr) {
        layer->changeItemIcon(item_id.c_str(), mt_name.c_str());
    }
    as::Context::current()->done();
}

static void CreateScissorUI(UIHandle handle) {
    UILayer* layer = DynamicCast<UILayer>(handle.get());
    if (layer != nullptr) {
        layer->createScissor();
    }
    as::Context::current()->done();
}

HIDDEN void SetScissorOnAreaUI(UIHandle handle, f32 x, f32 y, f32 w, f32 h, f32 z);

HIDDEN void SetScissorOffAreaUI(UIHandle handle, f32 z);

HIDDEN void SetScissorVisibleUI(UIHandle handle, bool visible);

HIDDEN void SetScissorVisibleUI(UIHandle handle, bool vis_on, bool vis_off);

HIDDEN void SetMessageUI(UIHandle handle, const as::string& msg, const as::string& node, u32 mode);

HIDDEN void SetMessageArgCharUI(UIHandle handle, const as::string& msg, s32 no, const as::string& node, u32 mode);

HIDDEN void CreateLocatorUI(UIHandle handle, const as::string& loc);

HIDDEN math::Vec3 GetLocatorWorldPositionUI(UIHandle handle, const as::string& loc);

static void BreakSlotBingOut() {
    g_BattleWork->m_UIManager->getUI<btlui::UIBreakSlot>()->m_Slot->changeAnime("Slot_Layout_BINGO_Out", 1, 0, 0.0f);
    as::Context::current()->done();
}

static void ShowAudienceWindow() {
    g_BattleWork->m_UIManager->getUI<btlui::UIAudience>()->m_WindowVisible = true;
    as::Context::current()->done();
}

static void HideAudienceWindow() {
    g_BattleWork->m_UIManager->getUI<btlui::UIAudience>()->m_WindowVisible = false;
    as::Context::current()->done();
}

static void StartFlashAudienceWindow() {
    g_BattleWork->m_UIManager->getUI<btlui::UIAudience>()->m_Glow->changeAnime("Command_Layout_Audience_Glow", 1, 1, 0.0f);
    as::Context::current()->done();
}

static void EndFlashAudienceWindow() {
    g_BattleWork->m_UIManager->getUI<btlui::UIAudience>()->m_Glow->changeAnime("Command_Layout_Audience_Glow_Off", 1, 0, 0.0f);
    as::Context::current()->done();
}

static bool CheckLoopFlashAudienceWindow() {
    as::Context::current()->done();
    return g_BattleWork->m_UIManager->getUI<btlui::UIAudience>()->m_Glow->isAnimeLooped(1);
}

// Plays the glow again once it reached its end.
static void ContinueFlashAudienceWindow() {
    as::Context::current()->done();
    btlui::UIAudience* audience = g_BattleWork->m_UIManager->getUI<btlui::UIAudience>();
    f32 last = audience->m_Glow->getAnimeEndFrame(1) - 1.0f;
    f32 frame = audience->m_Glow->getAnimeFrame(1);
    if (last <= frame) {
        audience->m_Glow->changeAnime("Command_Layout_Audience_Glow", 1, 1, 0.0f);
    }
    as::Context* context = as::Context::current();
    if (last <= frame) {
        context->done();
        return;
    }
    context->wait();
}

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

HIDDEN void EnableSoundSignalAudienceWindow();

HIDDEN void DisableSoundSignalAudienceWindow();

static void StartElementAP() {
    g_BattleWork->m_UIManager->getUI<btlui::UIElementAP>();
    g_BattleWork->m_Audience->m_BaseFlags &= ~audience::BATTLE_AUDIENCEBAES_FLAG_APSRC_STOP_TRG;
    as::Context::current()->done();
}

static void StopElementAP() {
    g_BattleWork->m_UIManager->getUI<btlui::UIElementAP>();
    g_BattleWork->m_Audience->m_BaseFlags |= audience::BATTLE_AUDIENCEBAES_FLAG_APSRC_STOP_TRG;
    as::Context::current()->done();
}

HIDDEN void EnableSoundSingnal(UIHandle handle);

HIDDEN void DisableSoundSingnal(UIHandle handle);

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

static void EndEnemyHP() {
    g_BattleWork->m_UIManager->getUI<btlui::UIEnemyHP>()->end();
    as::Context::current()->done();
}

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
