// The script namespace `btl::disp`: natives for battle display layers: conversions to and from
// the UI's display positions, an item icon shown for a while, and display flags.

#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/btl/battle.h"
#include "wld/btl/disp/constants.h"
#include "wld/btl/item/item.h"
#include "wld/btl/item/manager.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/model.h"
#include "pouch/pouch.h"

using namespace wld::btl;

// Turns a position of the battle into one of the drawn picture's scale.
// 0x710075c590
static void ConvertToDispPosition(f32& x, f32& y, f32& z) {
    x = wld::btl::ui::g_DispScale * x;
    y = wld::btl::ui::g_DispScale * y;
    z = wld::btl::ui::g_DispScale * z;
    as::Context::current()->done();
}

// Turns a position of the battle into one of the drawn picture's scale.
// 0x710075c680
static void ConvertToDispPosition(math::Vec3& pos) {
    pos *= wld::btl::ui::g_DispScale;
    as::Context::current()->done();
}

// Turns a position of the drawn picture's scale back into one of the battle.
// 0x710075c750
static void ConvertFromDispPosition(f32& x, f32& y, f32& z) {
    x /= wld::btl::ui::g_DispScale;
    y /= wld::btl::ui::g_DispScale;
    z /= wld::btl::ui::g_DispScale;
    as::Context::current()->done();
}

// Turns a position of the drawn picture's scale back into one of the battle.
// 0x710075c840
static void ConvertFromDispPosition(math::Vec3& pos) {
    pos /= wld::btl::ui::g_DispScale;
    as::Context::current()->done();
}

// An object that is set up and not being removed (read through a reference, so both fields are
// loaded before the test).
template <class T>
static bool IsLive(const T& object) {
    return object.m_ExistState != wld::chr::EXIST_STATE_REMOVED && object.m_StateReady;
}

// Shows the icon of item `itemId` at the battle position (x, y, z) for `frame` frames (of the
// field clock), then removes it.
// 0x710075c920
static void DispItemIcon(f32 x, f32 y, f32 z, const as::string& itemId, f32 frame) {
    f32& left = as::Context::current()->m_NativeWork.refFloat();
    if (as::Context::current()->isFirstCall()) {
        left = frame;
        item::ItemHandle handle = static_cast<item::Manager*>(g_BattleWork->m_ItemManager)
                                      ->entry(0.0f, "DispItemIcon", itemId.c_str());
        item::Item* icon = handle.get();
        if (icon != nullptr) {
            icon->m_Position = math::Vec3(wld::btl::ui::g_DispScale * x, wld::btl::ui::g_DispScale * y, wld::btl::ui::g_DispScale * z);
        }
    }
    left -= pouch::g_PouchData->fieldTimeStep;
    if (left > 0.0f) {
        as::Context::current()->wait();
        return;
    }
    // Time is up: the icon goes.
    for (wld::chr::Chr& chr : g_BattleWork->m_ItemManager->m_ChrList) {
        item::Item* object = wld::chr::DynamicCast<item::Item>(&chr);
        if (IsLive(*object) &&
            std::strcmp(object->m_Name, "DispItemIcon") == 0) {
            // Slot 2: the item's owner takes it off.
            object->attach();
            break;
        }
    }
    as::Context::current()->done();
}

// Shows the effects of status changes on the units.
// 0x710075cc70
static void OnStatusEffect() {
    g_BattleWork->m_BattleFlags2 |= BATTLE_FLAG2_STATUS_EFFECT;
    as::Context::current()->done();
}

// Hides the effects of status changes on the units.
// 0x710075cd40
static void OffStatusEffect() {
    g_BattleWork->m_BattleFlags2 &= ~BATTLE_FLAG2_STATUS_EFFECT;
    as::Context::current()->done();
}

// Shows the signs of low HP (danger and peril) again.
// 0x710075ce10
static void OnPinchDanger() {
    g_BattleWork->m_BattleFlags2 &= ~BATTLE_FLAG2_NO_PINCH_DANGER;
    as::Context::current()->done();
}

// Hides the signs of low HP (danger and peril).
// 0x710075cee0
static void OffPinchDanger() {
    g_BattleWork->m_BattleFlags2 |= BATTLE_FLAG2_NO_PINCH_DANGER;
    as::Context::current()->done();
}

// Whether the battle leaves out the additional render settings.
// 0x710075cfb0
static bool IsDispFlagNoGfxSubParam() {
    u32 flags = g_BattleWork->m_BattleFlags2;
    as::Context::current()->done();
    return (flags & BATTLE_FLAG2_NO_GFX_SUB_PARAM) != 0;
}

static as::RegisterNamespace s_Namespace("btl::disp");
static as::RegisterGlobalProperty s_BTL_ANMFLG_CHANGE_TRG("btl::disp", "as_s32 BTL_ANMFLG_CHANGE_TRG", &wld::btl::disp::BTL_ANMFLG_CHANGE_TRG);
static as::RegisterGlobalProperty s_BTL_ANMFLG_DIRECT("btl::disp", "as_s32 BTL_ANMFLG_DIRECT", &wld::btl::disp::BTL_ANMFLG_DIRECT);
static as::RegisterGlobalProperty s_BTL_ANMFLG_PERA_DIRECT("btl::disp", "as_s32 BTL_ANMFLG_PERA_DIRECT", &wld::btl::disp::BTL_ANMFLG_PERA_DIRECT);
static as::RegisterGlobalProperty s_BTL_ANMFLG_DAMAGE("btl::disp", "as_s32 BTL_ANMFLG_DAMAGE", &wld::btl::disp::BTL_ANMFLG_DAMAGE);
static as::RegisterGlobalProperty s_BTL_ANMFLG_BURNED("btl::disp", "as_s32 BTL_ANMFLG_BURNED", &wld::btl::disp::BTL_ANMFLG_BURNED);
static as::RegisterGlobalProperty s_BTL_ANMFLG_BLACK("btl::disp", "as_s32 BTL_ANMFLG_BLACK", &wld::btl::disp::BTL_ANMFLG_BLACK);
static as::RegisterGlobalProperty s_BTL_ANMFLG_STATUS_PAPER("btl::disp", "as_s32 BTL_ANMFLG_STATUS_PAPER", &wld::btl::disp::BTL_ANMFLG_STATUS_PAPER);
static as::RegisterGlobalProperty s_BTL_ANMFLG_COMMAND("btl::disp", "as_s32 BTL_ANMFLG_COMMAND", &wld::btl::disp::BTL_ANMFLG_COMMAND);
static as::RegisterGlobalProperty s_BTL_ANMFLG_CAPTURE_OUT("btl::disp", "as_s32 BTL_ANMFLG_CAPTURE_OUT", &wld::btl::disp::BTL_ANMFLG_CAPTURE_OUT);
static as::RegisterGlobalProperty s_BTL_ANMFLG_FORCE_POSE_CHANGE("btl::disp", "as_s32 BTL_ANMFLG_FORCE_POSE_CHANGE", &wld::btl::disp::BTL_ANMFLG_FORCE_POSE_CHANGE);
static as::RegisterGlobalFunction s_ConvertToDispPosition("btl::disp", asFUNCTIONPR(ConvertToDispPosition, (f32&, f32&, f32&), void), "void ConvertToDispPosition(as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_ConvertToDispPosition2("btl::disp", asFUNCTIONPR(ConvertToDispPosition, (math::Vec3&), void), "void ConvertToDispPosition(math::Vec3& pos)");
static as::RegisterGlobalFunction s_ConvertFromDispPosition("btl::disp", asFUNCTIONPR(ConvertFromDispPosition, (f32&, f32&, f32&), void), "void ConvertFromDispPosition(as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_ConvertFromDispPosition2("btl::disp", asFUNCTIONPR(ConvertFromDispPosition, (math::Vec3&), void), "void ConvertFromDispPosition(math::Vec3& pos)");
static as::RegisterGlobalFunction s_DispItemIcon("btl::disp", asFUNCTION(DispItemIcon), "void DispItemIcon(as_f32 x, as_f32 y, as_f32 z, const string& item_id, as_f32 frame)");
static as::RegisterGlobalFunction s_OnStatusEffect("btl::disp", asFUNCTION(OnStatusEffect), "void OnStatusEffect()");
static as::RegisterGlobalFunction s_OffStatusEffect("btl::disp", asFUNCTION(OffStatusEffect), "void OffStatusEffect()");
static as::RegisterGlobalFunction s_OnPinchDanger("btl::disp", asFUNCTION(OnPinchDanger), "void OnPinchDanger()");
static as::RegisterGlobalFunction s_OffPinchDanger("btl::disp", asFUNCTION(OffPinchDanger), "void OffPinchDanger()");
static as::RegisterGlobalFunction s_IsDispFlagNoGfxSubParam("btl::disp", asFUNCTION(IsDispFlagNoGfxSubParam), "bool IsDispFlagNoGfxSubParam()");
