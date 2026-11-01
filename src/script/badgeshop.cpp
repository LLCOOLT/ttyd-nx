// The script namespace `badgeshop`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace badgeshop_native {
HIDDEN void ThrowInc();
HIDDEN void ThrowDec();
HIDDEN void SpecialInc();
HIDDEN void SpecialDec();
HIDDEN void StarmaniacInc();
HIDDEN void StarmaniacDec();
HIDDEN void BottakuruInc();
HIDDEN void BottakuruDec();
HIDDEN void BunnyTeresaInc();
HIDDEN void BunnyTeresaDec();
HIDDEN void GetThrowKindCount();
HIDDEN void GetBottakuruKindCount();
HIDDEN void GetBottakuruZaikoKindCount();
HIDDEN void GetBunnyTeresaKindCount();
HIDDEN void GetStarmaniacKindCount();
HIDDEN void GetSpecialZaikoCount();
HIDDEN void GetBargainZaikoCount();
HIDDEN void GetBargainKind();
HIDDEN void GetSelectValue();
HIDDEN void SetBuyItem();
HIDDEN void Setup();
HIDDEN void UIStart();
HIDDEN void UIEnd();
}  // namespace badgeshop_native

using namespace badgeshop_native;


// The script API of namespace `badgeshop`.
static as::RegisterGlobalFunction s_ThrowInc("badgeshop", asFUNCTION(ThrowInc), "void ThrowInc(string item_id)");
static as::RegisterGlobalFunction s_ThrowDec("badgeshop", asFUNCTION(ThrowDec), "void ThrowDec(string item_id)");
static as::RegisterGlobalFunction s_SpecialInc("badgeshop", asFUNCTION(SpecialInc), "void SpecialInc(string item_id)");
static as::RegisterGlobalFunction s_SpecialDec("badgeshop", asFUNCTION(SpecialDec), "void SpecialDec(string item_id)");
static as::RegisterGlobalFunction s_StarmaniacInc("badgeshop", asFUNCTION(StarmaniacInc), "void StarmaniacInc(string item_id)");
static as::RegisterGlobalFunction s_StarmaniacDec("badgeshop", asFUNCTION(StarmaniacDec), "void StarmaniacDec(string item_id)");
static as::RegisterGlobalFunction s_BottakuruInc("badgeshop", asFUNCTION(BottakuruInc), "void BottakuruInc(string item_id)");
static as::RegisterGlobalFunction s_BottakuruDec("badgeshop", asFUNCTION(BottakuruDec), "void BottakuruDec(string item_id)");
static as::RegisterGlobalFunction s_BunnyTeresaInc("badgeshop", asFUNCTION(BunnyTeresaInc), "void BunnyTeresaInc(string item_id)");
static as::RegisterGlobalFunction s_BunnyTeresaDec("badgeshop", asFUNCTION(BunnyTeresaDec), "void BunnyTeresaDec(string item_id)");
static as::RegisterGlobalFunction s_GetThrowKindCount("badgeshop", asFUNCTION(GetThrowKindCount), "as_s32 GetThrowKindCount()");
static as::RegisterGlobalFunction s_GetBottakuruKindCount("badgeshop", asFUNCTION(GetBottakuruKindCount), "as_s32 GetBottakuruKindCount()");
static as::RegisterGlobalFunction s_GetBottakuruZaikoKindCount("badgeshop", asFUNCTION(GetBottakuruZaikoKindCount), "as_s32 GetBottakuruZaikoKindCount()");
static as::RegisterGlobalFunction s_GetBunnyTeresaKindCount("badgeshop", asFUNCTION(GetBunnyTeresaKindCount), "as_s32 GetBunnyTeresaKindCount()");
static as::RegisterGlobalFunction s_GetStarmaniacKindCount("badgeshop", asFUNCTION(GetStarmaniacKindCount), "as_s32 GetStarmaniacKindCount()");
static as::RegisterGlobalFunction s_GetSpecialZaikoCount("badgeshop", asFUNCTION(GetSpecialZaikoCount), "as_s32 GetSpecialZaikoCount(string item_id)");
static as::RegisterGlobalFunction s_GetBargainZaikoCount("badgeshop", asFUNCTION(GetBargainZaikoCount), "as_s32 GetBargainZaikoCount()");
static as::RegisterGlobalFunction s_GetBargainKind("badgeshop", asFUNCTION(GetBargainKind), "as_s32 GetBargainKind(const as::Variable& work)");
static as::RegisterGlobalFunction s_GetSelectValue("badgeshop", asFUNCTION(GetSelectValue), "void GetSelectValue(string& name, string& item_no, int& bargain_price, int& need_bp)");
static as::RegisterGlobalFunction s_SetBuyItem("badgeshop", asFUNCTION(SetBuyItem), "void SetBuyItem(const string& item_id)");
static as::RegisterGlobalFunction s_Setup("badgeshop", asFUNCTION(Setup), "void Setup()");
static as::RegisterGlobalFunction s_UIStart("badgeshop", asFUNCTION(UIStart), "void UIStart()");
static as::RegisterGlobalFunction s_UIEnd("badgeshop", asFUNCTION(UIEnd), "void UIEnd()");
