// The script namespace `btl::disp`: natives for battle display layers. None of them is decompiled yet; this
// file holds the namespace's registration records.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/btl/battle.h"
#include "wld/btl/disp/constants.h"

// FAKE: natives not decompiled yet. They are declared with external linkage and hidden
// visibility, with stand-in definitions from data/lto_symbols.txt (`direct`), so that the
// records below take their addresses with adrp/add as in main.
__attribute__((visibility("hidden"))) void ConvertToDispPosition(f32&, f32&, f32&);
__attribute__((visibility("hidden"))) void ConvertToDispPosition(math::Vec3&);
__attribute__((visibility("hidden"))) void ConvertFromDispPosition(f32&, f32&, f32&);
__attribute__((visibility("hidden"))) void ConvertFromDispPosition(math::Vec3&);
__attribute__((visibility("hidden"))) void DispItemIcon(f32, f32, f32, const as::string&, f32);
__attribute__((visibility("hidden"))) void OnStatusEffect();
__attribute__((visibility("hidden"))) void OffStatusEffect();
__attribute__((visibility("hidden"))) void OnPinchDanger();
__attribute__((visibility("hidden"))) void OffPinchDanger();
__attribute__((visibility("hidden"))) bool IsDispFlagNoGfxSubParam();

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
