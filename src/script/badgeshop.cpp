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

namespace badgeshop {

// The badges on sale, as the shop's undecompiled code keeps them: two bits per badge (512 of
// them), four to a byte, in tables of 0x80 bytes.
struct Data {
    u8 pad_0[0x80];
    u8 throwKinds[0x80];        // 0x80: the thrown items on sale and how many of each
    u8 starmaniacKinds[0x80];   // 0x100
    u8 bottakuruZaiko[0x80];    // 0x180
    u8 bunnyTeresaKinds[0x80];  // 0x200
};

// The shop's data while it runs.
extern Data* g_Data;

// How many kinds the Bottakuru (the badge seller of Rogueport) has (0x71009bb4d0).
s32 GetBottakuruKinds();

// The two bits of badge `index` in `bits`.
inline s32 GetKind(const u8* bits, s32 index) {
    s32 slot = index & 3;
    u16 mask;
    switch (slot) {
    case 0:
        mask = 0x3;
        break;
    case 1:
        mask = 0xc;
        break;
    case 2:
        mask = 0x30;
        break;
    default:
        mask = 0xc0;
        break;
    }
    return (bits[(s16)index / 4] & mask) >> (slot * 2);
}

}  // namespace badgeshop

static s32 GetThrowKindCount() {
    as::Context::current()->done();
    s32 count = 0;
    for (s64 i = 0; i != 0x200; i++) {
        count += badgeshop::GetKind(badgeshop::g_Data->throwKinds, i);
    }
    return count;
}

static s32 GetBottakuruKindCount() {
    as::Context::current()->done();
    return badgeshop::GetBottakuruKinds();
}

static s32 GetBottakuruZaikoKindCount() {
    as::Context::current()->done();
    s32 count = 0;
    for (s64 i = 0; i != 0x200; i++) {
        if (badgeshop::GetKind(badgeshop::g_Data->bottakuruZaiko, i) != 0) {
            count++;
        }
    }
    return count;
}

static s32 GetBunnyTeresaKindCount() {
    as::Context::current()->done();
    s32 count = 0;
    for (s64 i = 0; i != 0x200; i++) {
        if (badgeshop::GetKind(badgeshop::g_Data->bunnyTeresaKinds, i) != 0) {
            count++;
        }
    }
    return count;
}

static s32 GetStarmaniacKindCount() {
    as::Context::current()->done();
    s32 count = 0;
    for (s64 i = 0; i != 0x200; i++) {
        if (badgeshop::GetKind(badgeshop::g_Data->starmaniacKinds, i) != 0) {
            count++;
        }
    }
    return count;
}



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
