// The script namespace `pouch`: natives that read and change the pouch (pouch::PouchData).

#include <algorithm>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "../add_on/scriptarray/scriptarray.h"

using pouch::g_PouchData;

/** The name of the chapter. */
static as::string GetStageName() {
    as::Context::current()->done();
    return as::string(g_PouchData->stageName.c_str());
}

/** The name of the map group. */
static as::string GetCourseName() {
    as::Context::current()->done();
    return as::string(g_PouchData->courseName.c_str());
}

/** The name of the map. */
static as::string GetMapName() {
    as::Context::current()->done();
    return as::string(g_PouchData->mapName.c_str());
}

/** Sets the entrance Mario came in by. */
static void SetBeroName(as::string name) {
    pouch::PouchData* pouch = g_PouchData;
    pouch->beroName = name.c_str();
    as::Context::current()->done();
}

/** The entrance Mario came in by. */
static as::string GetBeroName() {
    as::Context::current()->done();
    return as::string(g_PouchData->beroName.c_str());
}

/** Mario's most HP without badges. */
static s32 GetMaxHPBase() {
    as::Context::current()->done();
    return g_PouchData->maxHpBase;
}

/** Mario's most HP. */
static s32 GetMaxHP() {
    as::Context::current()->done();
    return g_PouchData->maxHp;
}

/** Mario's HP. */
static s32 GetHP() {
    as::Context::current()->done();
    return g_PouchData->hp;
}

// Sets Mario's HP. When it drops to zero, records which way he faced for the game over scene.

/** Sets Mario's HP; at 0 the game over starts. */
static void SetMarioHP(pouch::PouchData* pouch, s16 hp) {
    s16 old = pouch->hp;
    pouch->hp = std::min(hp, pouch->maxHp);
    if (old > 0 && pouch->hp <= 0) {
        if (pouch->inBattle) {
            pouch->gameoverIsLeft = false;
        } else if (wld::fld::player::g_Manager != nullptr && wld::fld::player::g_Manager->find("mario") != nullptr) {
            pouch->gameoverIsLeft = wld::fld::player::g_Manager->find("mario")->m_Direction.isLeft();
        } else {
            pouch->gameoverIsLeft = false;
        }
    }
}

/** Sets Mario's HP. */
static void SetHP(s32 hp) {
    SetMarioHP(g_PouchData, hp);
    as::Context::current()->done();
}

/** Mario's most FP without badges. */
static s32 GetMaxFPBase() {
    as::Context::current()->done();
    return g_PouchData->maxFpBase;
}

/** Mario's most FP. */
static s32 GetMaxFP() {
    as::Context::current()->done();
    return g_PouchData->maxFp;
}

/** Mario's FP. */
static s32 GetFP() {
    as::Context::current()->done();
    return g_PouchData->fp;
}

/** Sets Mario's FP. */
static void SetFP(s32 fp) {
    g_PouchData->fp = std::min<s16>(fp, g_PouchData->maxFp);
    as::Context::current()->done();
}

/** Mario's BP. */
static s32 GetMaxBP() {
    as::Context::current()->done();
    return g_PouchData->maxBp;
}

/** The most Star Power. */
static s32 GetMaxAP() {
    as::Context::current()->done();
    return g_PouchData->maxAp;
}

/** The Star Power. */
static s32 GetAP() {
    as::Context::current()->done();
    return g_PouchData->ap;
}

/** Sets the Star Power. */
static void SetAP(s32 ap) {
    s16 value = ap;
    if (value < 0) {
        value = 0;
    }
    g_PouchData->ap = std::min(value, g_PouchData->maxAp);
    as::Context::current()->done();
}

/** The level of the hammer. */
static s32 GetHammerLv() {
    as::Context::current()->done();
    return g_PouchData->getHammerLv();
}

/** The level of the boots. */
static s32 GetBootsLv() {
    as::Context::current()->done();
    return g_PouchData->getBootsLv();
}

/** The HP of partner `id`. */
static s32 GetPartyHP(s32 id) {
    as::Context::current()->done();
    return g_PouchData->party[id].hp;
}

/** The most HP of partner `id`. */
static s32 GetPartyMaxHP(s32 id) {
    as::Context::current()->done();
    return g_PouchData->party[id].maxHp;
}

/** Sets the HP of partner `id`. */
static void SetPartyHP(s32 id, s32 hp) {
    pouch::PouchParty& party = g_PouchData->party[id];
    party.hp = std::min<s16>(hp, party.maxHp);
    as::Context::current()->done();
}

/** The rank of partner `id`. */
static s32 GetPartyLv(s32 id) {
    as::Context::current()->done();
    return g_PouchData->party[id].lv;
}

/** Sets the rank of partner `id`, 0 to 2. */
static void SetPartyLv(s32 id, s32 lv) {
    pouch::PouchData* pouch = g_PouchData;
    pouch->party[id].lv = std::max(std::min(lv, pouch::PARTY_LV_MAX), 0);
    as::Context::current()->done();
}

/** Mario's coins. */
static s32 GetCoin() {
    as::Context::current()->done();
    return g_PouchData->coin;
}

/** Sets Mario's coins. */
static void SetCoin(s32 coin) {
    pouch::PouchData* pouch = g_PouchData;
    s16 value = coin;
    if (value < 0) {
        value = 0;
    }
    if (value > pouch::COIN_MAX) {
        value = pouch::COIN_MAX;
    }
    pouch->coin = value;
    as::Context::current()->done();
}

/** Gives or takes coins; notes when there is no room for more. */
static void AddCoin(s32 coin) {
    pouch::PouchData* pouch = g_PouchData;
    if (pouch->coin == pouch::COIN_MAX && coin > 0) {
        pouch::g_CoinOverflow = true;
    }
    pouch->coin += coin;
    if (pouch->coin < 0) {
        pouch->coin = 0;
    }
    if (pouch->coin > pouch::COIN_MAX) {
        pouch->coin = pouch::COIN_MAX;
    }

    as::Context::current()->done();
}

/** Mario's shine sprites. */
static s32 GetSuperCoin() {

    as::Context::current()->done();
    return g_PouchData->superCoin;
}

/** Sets Mario's shine sprites. */
static void SetSuperCoin(s32 coin) {
    g_PouchData->superCoin = coin;
    as::Context::current()->done();
}

/** Gives or takes shine sprites. */
static void AddSuperCoin(s32 coin) {
    g_PouchData->superCoin += coin;
    as::Context::current()->done();
}

/** Mario's star pieces. */
static s32 GetStarPiece() {
    as::Context::current()->done();
    return g_PouchData->starPiece;
}

/** Sets Mario's star pieces. */
static void SetStarPiece(s32 num) {
    g_PouchData->starPiece = num;
    as::Context::current()->done();
}

/** Gives or takes star pieces. */
static void AddStarPiece(s32 num) {
    g_PouchData->starPiece += num;
    as::Context::current()->done();
}

/** Mario's casino medals. */
static s32 GetMonte() {
    as::Context::current()->done();
    return g_PouchData->yuugijouWork.monte;
}

/** Sets Mario's casino medals. */
static void SetMonte(s32 num) {
    g_PouchData->yuugijouWork.monte = std::min(std::max(num, 0), pouch::COIN_MAX);
    as::Context::current()->done();
}

/** Gives or takes casino medals. */
static void AddMonte(s32 num) {
    g_PouchData->yuugijouWork.monte = std::min(std::max(g_PouchData->yuugijouWork.monte + num, 0), pouch::COIN_MAX);
    as::Context::current()->done();
}

/** The casino medals left at the counter. */
static s32 GetMonteKeep() {
    as::Context::current()->done();
    return g_PouchData->yuugijouWork.monteKeep;
}

/** Sets the casino medals left at the counter. */
static void SetMonteKeep(s32 num) {
    g_PouchData->yuugijouWork.monteKeep = std::min(std::max(num, 0), pouch::COIN_MAX);
    as::Context::current()->done();
}

/** Gives Mario Crystal Star `no`, with its Star Power; the first one also brings an audience. */
static void GetStarStone(s32 no) {
    pouch::PouchData* pouch = g_PouchData;
    if (pouch->starStones == 0) {
        pouch->audienceCount = 2.0f;
    }
    pouch->starStones |= 1 << no;
    // FAKE: the lower bound is tested on the 16-bit value but applied to the int, and the upper
    // bound on the stored field; clamping one s16 gives the same result with other instructions.
    s32 maxAp = no * 100 + 100;
    if (static_cast<s16>(maxAp) < 0) {
        maxAp = 0;
    }
    pouch->maxAp = maxAp;
    if (pouch->maxAp > pouch::MAX_AP_MAX) {
        pouch->maxAp = pouch::MAX_AP_MAX;
    }
    as::Context::current()->done();
}

/** Saves where the area `shapeName` of the map `mapName` is. */
static bool SetBoundingShapePosition(as::string mapName, as::string shapeName, const math::Vec3& pos) {
    as::Context::current()->done();
    return g_PouchData->boundingShapes.set(mapName.c_str(), shapeName.c_str(), pos);
}

/** Forgets the saved place of the area `shapeName`. */
static bool UnsetBoundingShapePosition(as::string mapName, as::string shapeName) {
    as::Context::current()->done();
    return g_PouchData->boundingShapes.unset(mapName.c_str(), shapeName.c_str());
}

/** Lets partner `id` join. */
static void JoinParty(s32 id) {
    as::Context::current()->done();
    g_PouchData->party[id].joined = true;
}

/** Takes partner `id` out of the team. */
static void RemoveParty(s32 id) {
    as::Context::current()->done();
    g_PouchData->party[id].joined = false;
}

/** Marks partner `id` as away for a time. */
static void SetPartyAway(s32 id) {
    as::Context::current()->done();
    g_PouchData->party[id].away = true;
}

/** Ends SetPartyAway. */
static void UnsetPartyAway(s32 id) {
    as::Context::current()->done();
    g_PouchData->party[id].away = false;
}

/** Whether partner `id` has joined. */
static bool IsPartyAdded(s32 id) {
    as::Context::current()->done();
    return g_PouchData->party[id].joined;
}

/** Lets partner `id` follow Mario, if none does. */
static void SetPartyFollowing(s32 id) {
    as::Context::current()->done();
    pouch::PouchData* pouch = g_PouchData;
    if (pouch->followingParty == 0) {
        pouch->followingParty = id;
        pouch->followerPartyId = id;
    }
}

/** Makes `id` the extra partner, if there is none. */
static void SetExPartyFromEventList(s32 id) {
    as::Context::current()->done();
    if (g_PouchData->exParty == 0) {
        g_PouchData->exParty = id;
    }
}

/** Ends the extra partner `id`. */
static void RemoveExPartyFromEventList(s32 id) {
    as::Context::current()->done();
    if (g_PouchData->exParty == id) {
        g_PouchData->exParty = 0;
    }
}

/** Ends the extra partner. */
static void RemoveAllExParty() {
    as::Context::current()->done();
    g_PouchData->exParty = 0;
}

/** The partner that followed Mario last. */
static s32 GetFollowerPartyID() {
    as::Context::current()->done();
    return g_PouchData->followerPartyId;
}

/** Keeps a copy of the pouch. */
static void Push() {
    pouch::g_PushedPouch = *g_PouchData;
    as::Context::current()->done();
}

/** Takes the copy of the pouch back. */
static void Pop() {
    *g_PouchData = pouch::g_PushedPouch;
    as::Context::current()->done();
}

/** Works out Mario's values again from his badges. */
static void ReviseMarioParam() {
    g_PouchData->reviseMarioParam();
    as::Context::current()->done();
}

/** Works out the partners' values again from the badges. */
static void RevisePartyParam() {
    g_PouchData->revisePartyParam();
    as::Context::current()->done();
}

/** How many key items Mario has. */
static s32 GetKeyItemCount() {
    as::Context::current()->done();
    pouch::PouchData* pouch = g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::KEY_ITEM_COUNT; i++) {
        if (pouch->keyItems[i] != pouch::ITEM_NULL) {
            count++;
        }
    }
    return count;
}

/** The ids of Mario's key items. */
static void GetKeyItemList(CScriptArray* list) {
    list->Resize(0);
    for (s32 i = 0; i < pouch::KEY_ITEM_COUNT; i++) {
        std::string item = g_PouchData->keyItems[i];
        if (item != pouch::ITEM_NULL) {
            as::string name(item.c_str());
            list->InsertLast(&name);
        }
    }
    list->Release();
    as::Context::current()->done();
}

/** How many items Mario carries. */
static s32 GetHaveItemCount() {
    as::Context::current()->done();
    pouch::PouchData* pouch = g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::HAVE_ITEM_COUNT; i++) {
        if (pouch->haveItems[i] != pouch::ITEM_NULL) {
            count++;
        }
    }
    return count;
}

/** The ids of the items Mario carries. */
static void GetHaveItemList(CScriptArray* list) {
    list->Resize(0);
    for (s32 i = 0; i < pouch::HAVE_ITEM_COUNT; i++) {
        std::string item = g_PouchData->haveItems[i];
        if (item != pouch::ITEM_NULL) {
            as::string name(item.c_str());
            list->InsertLast(&name);
        }
    }
    list->Release();
    as::Context::current()->done();
}

/** How many more items Mario can carry. */
static s32 GetEmptyHaveItemCount() {
    as::Context::current()->done();
    pouch::PouchData* pouch = g_PouchData;
    s32 slots = pouch->checkItem("ITEM_KEY_POUCH") != 0 ? pouch::HAVE_ITEM_COUNT : pouch::HAVE_ITEM_COUNT_SMALL;
    s32 count = 0;
    for (s32 i = 0; i < slots; i++) {
        if (pouch->haveItems[i] == pouch::ITEM_NULL) {
            count++;
        }
    }
    return count;
}

/** How many items are in storage. */
static s32 GetKeepItemCount() {
    as::Context::current()->done();
    pouch::PouchData* pouch = g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::KEEP_ITEM_COUNT; i++) {
        if (pouch->keepItems[i] != pouch::ITEM_NULL) {
            count++;
        }
    }
    return count;
}

/** How many more items fit into storage. */
static s32 GetEmptyKeepItemCount() {
    as::Context::current()->done();
    pouch::PouchData* pouch = g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::KEEP_ITEM_COUNT; i++) {
        if (pouch->keepItems[i] == pouch::ITEM_NULL) {
            count++;
        }
    }
    return count;
}

/** How many badges Mario has. */
static s32 GetHaveBadgeCount() {
    as::Context::current()->done();
    pouch::PouchData* pouch = g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch->haveBadges[i] != pouch::ITEM_NULL) {
            count++;
        }
    }
    return count;
}

/** How many badges Mario wears. */
static s32 GetEquipBadgeCount() {
    as::Context::current()->done();
    pouch::PouchData* pouch = g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch->equipBadges[i] != pouch::ITEM_NULL) {
            count++;
        }
    }
    return count;
}

/** Whether there is no room for another badge. */
static bool IsFullHaveBadge() {
    as::Context::current()->done();
    pouch::PouchData* pouch = g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch->haveBadges[i] != pouch::ITEM_NULL) {
            count++;
        }
    }
    return count >= pouch::BADGE_COUNT;
}

/** Takes away one `id` that is not worn; false when there is none. */
static bool RemoveItemNoEq(as::string id) {
    as::Context::current()->done();
    bool removed = g_PouchData->removeItemNoEq(id.c_str());
    if (removed) {
        g_PouchData->reviseMarioParam();
        g_PouchData->revisePartyParam();
    }
    return removed;
}

/** Takes away the item `id` at `index`; false when it is not there. */
static bool RemoveItemIndex(as::string id, s32 index) {
    as::Context::current()->done();
    bool removed = g_PouchData->removeItemIndex(id.c_str(), index);
    if (removed) {
        g_PouchData->reviseMarioParam();
        g_PouchData->revisePartyParam();
    }
    return removed;
}

/** Takes away one `id`; false when there is none. */
static bool RemoveItem(as::string id) {
    as::Context::current()->done();
    bool removed = g_PouchData->removeItem(id.c_str());
    if (removed) {
        g_PouchData->reviseMarioParam();
        g_PouchData->revisePartyParam();
    }
    return removed;
}

/** Puts `id` into storage; false when it is full. */
static bool AddKeepItem(as::string id) {
    as::Context::current()->done();
    return g_PouchData->addKeepItem(id.c_str());
}

/** Takes the item `id` at `index` out of storage. */
static bool RemoveKeepItemIndex(as::string id, s32 index) {
    as::Context::current()->done();
    return g_PouchData->removeKeepItemIndex(id.c_str(), index);
}

/** Takes one `id` out of storage. */
static bool RemoveKeepItem(as::string id) {
    as::Context::current()->done();
    return g_PouchData->removeKeepItem(id.c_str());
}

/** How many of `id` Mario has. */
static s32 CheckItem(as::string id) {
    as::Context::current()->done();
    return g_PouchData->checkItem(id.c_str());
}

/** Fills Mario's HP and FP, and his Star Power unless `noAP`. */
static void RecoveryMario(bool noAP) {
    SetMarioHP(g_PouchData, g_PouchData->maxHp);
    pouch::PouchData* pouch = g_PouchData;
    pouch->fp = pouch->maxFp;
    if (!noAP) {
        pouch->ap = pouch->maxAp;
    }
    as::Context::current()->done();
}

/** Fills the HP of every partner. */
static void RecoveryPartyAll() {
    pouch::PouchData* pouch = g_PouchData;
    for (s32 i = 0; i < pouch::PARTY_COUNT; i++) {
        pouch->party[i].hp = pouch->party[i].maxHp;
    }
    as::Context::current()->done();
}

/** Brings the mail `id` and shows the notice. */
static void ReceiveMail(as::string id) {
    g_PouchData->receiveMail(id.c_str());
    ui::hud::Incoming* notice = ui::g_Manager->m_MailNotice;
    if (notice != nullptr) {
        notice->show(id.c_str());
    }
    as::Context::current()->done();
}

/** Marks the mail `id` as read. */
static void OpenMail(as::string id) {
    g_PouchData->openMail(id.c_str());
    as::Context::current()->done();
}

/** Whether the mail `id` was read. */
static bool IsOpenMail(as::string id) {
    as::Context::current()->done();
    return g_PouchData->getMailState(id.c_str()) == pouch::MAIL_OPENED;
}

/** Whether the mail `id` has come. */
static bool IsHaveMail(as::string id) {
    as::Context::current()->done();
    return g_PouchData->getMailState(id.c_str()) != pouch::MAIL_NONE;
}

/** Puts the badge `id` on. */
static void EquipBadgeId(as::string id) {
    g_PouchData->equipBadge(id.c_str());
    as::Context::current()->done();
}

/** Takes the badge `id` off. */
static void UnEquipBadgeId(as::string id) {
    g_PouchData->unequipBadge(id.c_str());
    as::Context::current()->done();
}

/** Sets the colour of partner `id`. */
static void SetPartyColor(s32 id, s32 color) {
    g_PouchData->party[id].color = color;
    as::Context::current()->done();
}

/** The colour of partner `id`. */
static s32 GetPartyColor(s32 id) {
    as::Context::current()->done();
    return g_PouchData->party[id].color;
}

/** The name of the Yoshi partner. */
static as::string GetYoshiName() {
    as::Context::current()->done();
    return as::string(g_PouchData->getYoshiName());
}

/** Names the Yoshi partner and notes the language of the name. */
static void SetYoshiName(const as::string& name) {
    s32 language = sys::g_Language;
    pouch::g_Switch->setGsw("GSW_YOSHI_NAME_LANGUAGE", language);

    g_PouchData->setYoshiName(name.c_str(), true);
    as::Context::current()->done();
}

/** Turns Mario into his shadow self. */
static void SetKagemarioMode() {
    g_PouchData->kagemarioMode = true;
    as::Context::current()->done();
}

/** Turns Mario back from his shadow self. */
static void UnsetKagemarioMode() {
    g_PouchData->kagemarioMode = false;
    as::Context::current()->done();
}

/** Whether Mario is his shadow self. */
static bool IsKagemarioMode() {
    as::Context::current()->done();
    return g_PouchData->kagemarioMode;
}

/** The set of battle stages in use. */
static s32 GetBatStageSet() {
    as::Context::current()->done();
    return g_PouchData->batStageSet;
}

/** How many of the badge `id` Mario wears. */
static s32 EquipCheckBadge(const as::string& id) {
    as::Context::current()->done();
    pouch::PouchData* pouch = g_PouchData;
    const char* name = id.c_str();
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch->equipBadges[i] == name) {
            count++;
        }
    }
    return count;
}

/** Whether there is a badge in slot `index` of those worn. */
static bool EquipCheckBadgeIndex(s32 index) {
    as::Context::current()->done();
    return g_PouchData->equipBadges[index] != pouch::ITEM_NULL;
}

/** The badge in slot `index`. */
static as::string GetHaveBadgeName(s32 index) {
    as::Context::current()->done();
    return as::string(g_PouchData->haveBadges[index].c_str());
}

/** The item in slot `index`. */
static as::string GetHaveItemName(s32 index) {
    as::Context::current()->done();
    return as::string(g_PouchData->haveItems[index].c_str());
}

/** How often Merlee's charm still works. */
static s32 GetMajinaiCount() {
    as::Context::current()->done();
    return g_PouchData->majinaiCount;
}

/** Gives Merlee's charm `count` uses, if fewer are left. */
static void SetMajinaiInit(s32 count) {
    pouch::PouchData* pouch = g_PouchData;
    if (pouch->majinaiCount < count) {
        pouch->majinaiCount = count;
        pouch->majinaiLeft = 0xff;
        pouch->majinaiEffect = 0;
    }
    as::Context::current()->done();
}

/** The step the title screen is at. */
static s32 GetTitleSeq() {
    as::Context::current()->done();
    return g_PouchData->titleSeq;
}

/** Sets the step the title screen is at. */
static void SetTitleSeq(s32 seq) {
    g_PouchData->titleSeq = seq;
    as::Context::current()->done();
}

/** The story event of the last save, as the settings file keeps it. */
static as::string GetConfigGswEvent() {
    as::Context::current()->done();
    std::string event = g_PouchData->config.configGswEvent;
    return as::string(event.c_str());
}

/** Whether Ms. Mowz has joined, as the settings file keeps it. */
static bool GetConfigJoinChuchurina() {
    as::Context::current()->done();
    return g_PouchData->config.configJoinChuchurina;
}

/** Whether Yoshi has joined, as the settings file keeps it. */
static bool GetConfigJoinYoshi() {
    as::Context::current()->done();
    return g_PouchData->config.configJoinYoshi;
}

/** How far Luigi's story is, as the settings file keeps it. */
static s32 GetConfigLuigiStory() {
    as::Context::current()->done();
    return g_PouchData->config.configLuigiStory;
}

/** Yoshi's colour, as the settings file keeps it. */
static s32 GetConfigYoshiColor() {
    as::Context::current()->done();
    return g_PouchData->config.configYoshiColor;
}

/** Whether Mario fell to the left at the game over. */
static bool GameoverIsLeft() {
    as::Context::current()->done();
    return g_PouchData->gameoverIsLeft;
}

/** Whether the game over scene is skipped. */
static bool GameoverIsSkip() {
    as::Context::current()->done();
    return g_PouchData->gameoverIsSkip;
}

/** Shows the game over scene. */
static void GameoverClearSkip() {
    as::Context::current()->done();
    g_PouchData->gameoverIsSkip = false;
}

/** Skips the game over scene. */
static void GameoverEnableSkip() {
    as::Context::current()->done();
    g_PouchData->gameoverIsSkip = true;
}

/** Sends Mario back to Rogueport (gor_00). */
static void LastSetting() {
    g_PouchData->stageName = "STG0";
    g_PouchData->courseName = "gor";
    g_PouchData->mapName = "gor_00";
    g_PouchData->beroName = "return";
    as::Context::current()->done();
}

/** Whether a new game was started. */
static bool IsStartNewGame() {
    as::Context::current()->done();
    return g_PouchData->startMode == pouch::START_NEW_GAME;
}

/** Whether a saved game was loaded. */
static bool IsStartLoadGame() {
    as::Context::current()->done();
    return g_PouchData->startMode == pouch::START_LOAD_GAME;
}

/** Whether an automatic save was loaded. */
static bool IsStartAutoSave() {
    as::Context::current()->done();
    return g_PouchData->startMode == pouch::START_AUTO_SAVE;
}

/** Notes that a saved game was loaded. */
static void SetStartLoadGame() {
    g_PouchData->startMode = pouch::START_LOAD_GAME;
    as::Context::current()->done();
}

/** The script API of namespace `pouch`. */
static as::RegisterNamespace s_Namespace("pouch");
static as::RegisterGlobalProperty s_STARSTONE_1("pouch", "const as_s32 STARSTONE_1", &pouch::STARSTONE_1);
static as::RegisterGlobalProperty s_STARSTONE_2("pouch", "const as_s32 STARSTONE_2", &pouch::STARSTONE_2);
static as::RegisterGlobalProperty s_STARSTONE_3("pouch", "const as_s32 STARSTONE_3", &pouch::STARSTONE_3);
static as::RegisterGlobalProperty s_STARSTONE_4("pouch", "const as_s32 STARSTONE_4", &pouch::STARSTONE_4);
static as::RegisterGlobalProperty s_STARSTONE_5("pouch", "const as_s32 STARSTONE_5", &pouch::STARSTONE_5);
static as::RegisterGlobalProperty s_STARSTONE_6("pouch", "const as_s32 STARSTONE_6", &pouch::STARSTONE_6);
static as::RegisterGlobalProperty s_STARSTONE_7("pouch", "const as_s32 STARSTONE_7", &pouch::STARSTONE_7);
static as::RegisterGlobalProperty s_STARSTONE_8("pouch", "const as_s32 STARSTONE_8", &pouch::STARSTONE_8);
static as::RegisterGlobalProperty s_PARTY_COLOR_GREEN("pouch", "const as_s32 PARTY_COLOR_GREEN", &pouch::PARTY_COLOR_GREEN);
static as::RegisterGlobalProperty s_PARTY_COLOR_RED("pouch", "const as_s32 PARTY_COLOR_RED", &pouch::PARTY_COLOR_RED);
static as::RegisterGlobalProperty s_PARTY_COLOR_BLUE("pouch", "const as_s32 PARTY_COLOR_BLUE", &pouch::PARTY_COLOR_BLUE);
static as::RegisterGlobalProperty s_PARTY_COLOR_ORANGE("pouch", "const as_s32 PARTY_COLOR_ORANGE", &pouch::PARTY_COLOR_ORANGE);
static as::RegisterGlobalProperty s_PARTY_COLOR_PINK("pouch", "const as_s32 PARTY_COLOR_PINK", &pouch::PARTY_COLOR_PINK);
static as::RegisterGlobalProperty s_PARTY_COLOR_BLACK("pouch", "const as_s32 PARTY_COLOR_BLACK", &pouch::PARTY_COLOR_BLACK);
static as::RegisterGlobalProperty s_PARTY_COLOR_WHITE("pouch", "const as_s32 PARTY_COLOR_WHITE", &pouch::PARTY_COLOR_WHITE);
static as::RegisterGlobalFunction s_GetStageName("pouch", asFUNCTION(GetStageName), "string GetStageName(void)");
static as::RegisterGlobalFunction s_GetCourseName("pouch", asFUNCTION(GetCourseName), "string GetCourseName(void)");
static as::RegisterGlobalFunction s_GetMapName("pouch", asFUNCTION(GetMapName), "string GetMapName(void)");
static as::RegisterGlobalFunction s_SetBeroName("pouch", asFUNCTION(SetBeroName), "void SetBeroName(string name)");
static as::RegisterGlobalFunction s_GetBeroName("pouch", asFUNCTION(GetBeroName), "string GetBeroName(void)");
static as::RegisterGlobalFunction s_GetMaxHPBase("pouch", asFUNCTION(GetMaxHPBase), "int GetMaxHPBase(void)");
static as::RegisterGlobalFunction s_GetMaxHP("pouch", asFUNCTION(GetMaxHP), "int GetMaxHP(void)");
static as::RegisterGlobalFunction s_GetHP("pouch", asFUNCTION(GetHP), "int GetHP(void)");
static as::RegisterGlobalFunction s_SetHP("pouch", asFUNCTION(SetHP), "void SetHP(int hp)");
static as::RegisterGlobalFunction s_GetMaxFPBase("pouch", asFUNCTION(GetMaxFPBase), "int GetMaxFPBase(void)");
static as::RegisterGlobalFunction s_GetMaxFP("pouch", asFUNCTION(GetMaxFP), "int GetMaxFP(void)");
static as::RegisterGlobalFunction s_GetFP("pouch", asFUNCTION(GetFP), "int GetFP(void)");
static as::RegisterGlobalFunction s_SetFP("pouch", asFUNCTION(SetFP), "void SetFP(int hp)");
static as::RegisterGlobalFunction s_GetMaxBP("pouch", asFUNCTION(GetMaxBP), "int GetMaxBP(void)");
static as::RegisterGlobalFunction s_GetMaxAP("pouch", asFUNCTION(GetMaxAP), "int GetMaxAP(void)");
static as::RegisterGlobalFunction s_GetAP("pouch", asFUNCTION(GetAP), "int GetAP(void)");
static as::RegisterGlobalFunction s_SetAP("pouch", asFUNCTION(SetAP), "void SetAP(int hp)");
static as::RegisterGlobalFunction s_GetHammerLv("pouch", asFUNCTION(GetHammerLv), "int GetHammerLv(void)");
static as::RegisterGlobalFunction s_GetBootsLv("pouch", asFUNCTION(GetBootsLv), "int GetBootsLv(void)");
static as::RegisterGlobalFunction s_GetPartyHP("pouch", asFUNCTION(GetPartyHP), "int GetPartyHP(as_s32 party_id)");
static as::RegisterGlobalFunction s_GetPartyMaxHP("pouch", asFUNCTION(GetPartyMaxHP), "int GetPartyMaxHP(as_s32 party_id)");
static as::RegisterGlobalFunction s_SetPartyHP("pouch", asFUNCTION(SetPartyHP), "void SetPartyHP(as_s32 party_id, int hp)");
static as::RegisterGlobalFunction s_GetPartyLv("pouch", asFUNCTION(GetPartyLv), "int GetPartyLv(as_s32 party_id)");
static as::RegisterGlobalFunction s_SetPartyLv("pouch", asFUNCTION(SetPartyLv), "void SetPartyLv(as_s32 party_id, int lv)");
static as::RegisterGlobalFunction s_GetCoin("pouch", asFUNCTION(GetCoin), "int GetCoin(void)");
static as::RegisterGlobalFunction s_SetCoin("pouch", asFUNCTION(SetCoin), "void SetCoin(int coin)");
static as::RegisterGlobalFunction s_AddCoin("pouch", asFUNCTION(AddCoin), "void AddCoin(int coin)");
static as::RegisterGlobalFunction s_GetSuperCoin("pouch", asFUNCTION(GetSuperCoin), "int GetSuperCoin(void)");
static as::RegisterGlobalFunction s_SetSuperCoin("pouch", asFUNCTION(SetSuperCoin), "void SetSuperCoin(int coin)");
static as::RegisterGlobalFunction s_AddSuperCoin("pouch", asFUNCTION(AddSuperCoin), "void AddSuperCoin(int coin)");
static as::RegisterGlobalFunction s_GetStarPiece("pouch", asFUNCTION(GetStarPiece), "int GetStarPiece(void)");
static as::RegisterGlobalFunction s_SetStarPiece("pouch", asFUNCTION(SetStarPiece), "void SetStarPiece(int num)");
static as::RegisterGlobalFunction s_AddStarPiece("pouch", asFUNCTION(AddStarPiece), "void AddStarPiece(int num)");
static as::RegisterGlobalFunction s_GetMonte("pouch", asFUNCTION(GetMonte), "int GetMonte(void)");
static as::RegisterGlobalFunction s_SetMonte("pouch", asFUNCTION(SetMonte), "void SetMonte(int num)");
static as::RegisterGlobalFunction s_AddMonte("pouch", asFUNCTION(AddMonte), "void AddMonte(int num)");
static as::RegisterGlobalFunction s_GetMonteKeep("pouch", asFUNCTION(GetMonteKeep), "int GetMonteKeep(void)");
static as::RegisterGlobalFunction s_SetMonteKeep("pouch", asFUNCTION(SetMonteKeep), "void SetMonteKeep(int num)");
static as::RegisterGlobalFunction s_GetStarStone("pouch", asFUNCTION(GetStarStone), "void GetStarStone(int no)");
static as::RegisterGlobalFunction s_SetBoundingShapePosition("pouch", asFUNCTION(SetBoundingShapePosition), "bool SetBoundingShapePosition(string mapName, string BBName, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_UnsetBoundingShapePosition("pouch", asFUNCTION(UnsetBoundingShapePosition), "bool UnsetBoundingShapePosition(string mapName, string BBName)");
static as::RegisterGlobalFunction s_JoinParty("pouch", asFUNCTION(JoinParty), "void JoinParty(as_s32 party_id)");
static as::RegisterGlobalFunction s_RemoveParty("pouch", asFUNCTION(RemoveParty), "void RemoveParty(as_s32 party_id)");
static as::RegisterGlobalFunction s_SetPartyAway("pouch", asFUNCTION(SetPartyAway), "void SetPartyAway(as_s32 party_id)");
static as::RegisterGlobalFunction s_UnsetPartyAway("pouch", asFUNCTION(UnsetPartyAway), "void UnsetPartyAway(as_s32 party_id)");
static as::RegisterGlobalFunction s_IsPartyAdded("pouch", asFUNCTION(IsPartyAdded), "bool IsPartyAdded(as_s32 party_id)");
static as::RegisterGlobalFunction s_SetPartyFollowing("pouch", asFUNCTION(SetPartyFollowing), "void SetPartyFollowing(as_s32 party_id)");
static as::RegisterGlobalFunction s_SetExPartyFromEventList("pouch", asFUNCTION(SetExPartyFromEventList), "void SetExPartyFromEventList(as_s32 party_id)");
static as::RegisterGlobalFunction s_RemoveExPartyFromEventList("pouch", asFUNCTION(RemoveExPartyFromEventList), "void RemoveExPartyFromEventList(as_s32 party_id)");
static as::RegisterGlobalFunction s_RemoveAllExParty("pouch", asFUNCTION(RemoveAllExParty), "void RemoveAllExParty()");
static as::RegisterGlobalFunction s_GetFollowerPartyID("pouch", asFUNCTION(GetFollowerPartyID), "int GetFollowerPartyID()");
static as::RegisterGlobalFunction s_Push("pouch", asFUNCTION(Push), "void Push()");
static as::RegisterGlobalFunction s_Pop("pouch", asFUNCTION(Pop), "void Pop()");
static as::RegisterGlobalFunction s_ReviseMarioParam("pouch", asFUNCTION(ReviseMarioParam), "void ReviseMarioParam()");
static as::RegisterGlobalFunction s_RevisePartyParam("pouch", asFUNCTION(RevisePartyParam), "void RevisePartyParam()");
static as::RegisterGlobalFunction s_GetKeyItemCount("pouch", asFUNCTION(GetKeyItemCount), "int GetKeyItemCount(void)");
static as::RegisterGlobalFunction s_GetKeyItemList("pouch", asFUNCTION(GetKeyItemList), "void GetKeyItemList(array<string>@ list)");
static as::RegisterGlobalFunction s_GetHaveItemCount("pouch", asFUNCTION(GetHaveItemCount), "int GetHaveItemCount(void)");
static as::RegisterGlobalFunction s_GetHaveItemList("pouch", asFUNCTION(GetHaveItemList), "void GetHaveItemList(array<string>@ list)");
static as::RegisterGlobalFunction s_GetEmptyHaveItemCount("pouch", asFUNCTION(GetEmptyHaveItemCount), "int GetEmptyHaveItemCount(void)");
static as::RegisterGlobalFunction s_GetKeepItemCount("pouch", asFUNCTION(GetKeepItemCount), "int GetKeepItemCount(void)");
static as::RegisterGlobalFunction s_GetEmptyKeepItemCount("pouch", asFUNCTION(GetEmptyKeepItemCount), "int GetEmptyKeepItemCount(void)");
static as::RegisterGlobalFunction s_GetHaveBadgeCount("pouch", asFUNCTION(GetHaveBadgeCount), "int GetHaveBadgeCount(void)");
static as::RegisterGlobalFunction s_GetEquipBadgeCount("pouch", asFUNCTION(GetEquipBadgeCount), "int GetEquipBadgeCount(void)");
static as::RegisterGlobalFunction s_IsFullHaveBadge("pouch", asFUNCTION(IsFullHaveBadge), "bool IsFullHaveBadge(void)");
static as::RegisterGlobalFunction s_RemoveItemNoEq("pouch", asFUNCTION(RemoveItemNoEq), "bool RemoveItemNoEq(string id)");
static as::RegisterGlobalFunction s_RemoveItemIndex("pouch", asFUNCTION(RemoveItemIndex), "bool RemoveItemIndex(string id, as_s32 index)");
static as::RegisterGlobalFunction s_RemoveItem("pouch", asFUNCTION(RemoveItem), "bool RemoveItem(string id)");
static as::RegisterGlobalFunction s_AddKeepItem("pouch", asFUNCTION(AddKeepItem), "bool AddKeepItem(string id)");
static as::RegisterGlobalFunction s_RemoveKeepItemIndex("pouch", asFUNCTION(RemoveKeepItemIndex), "bool RemoveKeepItemIndex(string id, int index)");
static as::RegisterGlobalFunction s_RemoveKeepItem("pouch", asFUNCTION(RemoveKeepItem), "bool RemoveKeepItem(string id)");
static as::RegisterGlobalFunction s_CheckItem("pouch", asFUNCTION(CheckItem), "as_s32 CheckItem(string id)");
static as::RegisterGlobalFunction s_RecoveryMario("pouch", asFUNCTION(RecoveryMario), "void RecoveryMario(bool noAP)");
static as::RegisterGlobalFunction s_RecoveryPartyAll("pouch", asFUNCTION(RecoveryPartyAll), "void RecoveryPartyAll()");
static as::RegisterGlobalFunction s_ReceiveMail("pouch", asFUNCTION(ReceiveMail), "void ReceiveMail(string id)");
static as::RegisterGlobalFunction s_OpenMail("pouch", asFUNCTION(OpenMail), "void OpenMail(string id)");
static as::RegisterGlobalFunction s_IsOpenMail("pouch", asFUNCTION(IsOpenMail), "bool IsOpenMail(string id)");
static as::RegisterGlobalFunction s_IsHaveMail("pouch", asFUNCTION(IsHaveMail), "bool IsHaveMail(string id)");
static as::RegisterGlobalFunction s_EquipBadgeId("pouch", asFUNCTION(EquipBadgeId), "void EquipBadgeId(string id)");
static as::RegisterGlobalFunction s_UnEquipBadgeId("pouch", asFUNCTION(UnEquipBadgeId), "void UnEquipBadgeId(string id)");
static as::RegisterGlobalFunction s_SetPartyColor("pouch", asFUNCTION(SetPartyColor), "void SetPartyColor(as_s32 party_id, as_s32 color)");
static as::RegisterGlobalFunction s_GetPartyColor("pouch", asFUNCTION(GetPartyColor), "int GetPartyColor(as_s32 party_id)");
static as::RegisterGlobalFunction s_GetYoshiName("pouch", asFUNCTION(GetYoshiName), "string GetYoshiName(void)");
static as::RegisterGlobalFunction s_SetYoshiName("pouch", asFUNCTION(SetYoshiName), "void SetYoshiName(const string& name)");
static as::RegisterGlobalFunction s_SetKagemarioMode("pouch", asFUNCTION(SetKagemarioMode), "void SetKagemarioMode()");
static as::RegisterGlobalFunction s_UnsetKagemarioMode("pouch", asFUNCTION(UnsetKagemarioMode), "void UnsetKagemarioMode()");
static as::RegisterGlobalFunction s_IsKagemarioMode("pouch", asFUNCTION(IsKagemarioMode), "bool IsKagemarioMode()");
static as::RegisterGlobalFunction s_GetBatStageSet("pouch", asFUNCTION(GetBatStageSet), "as_s32 GetBatStageSet()");
static as::RegisterGlobalFunction s_EquipCheckBadge("pouch", asFUNCTION(EquipCheckBadge), "as_s32 EquipCheckBadge(const string& id)");
static as::RegisterGlobalFunction s_EquipCheckBadgeIndex("pouch", asFUNCTION(EquipCheckBadgeIndex), "bool EquipCheckBadgeIndex(as_s32 index)");
static as::RegisterGlobalFunction s_GetHaveBadgeName("pouch", asFUNCTION(GetHaveBadgeName), "string GetHaveBadgeName(as_s32 index)");
static as::RegisterGlobalFunction s_GetHaveItemName("pouch", asFUNCTION(GetHaveItemName), "string GetHaveItemName(as_s32 index)");
static as::RegisterGlobalFunction s_GetMajinaiCount("pouch", asFUNCTION(GetMajinaiCount), "int GetMajinaiCount()");
static as::RegisterGlobalFunction s_SetMajinaiInit("pouch", asFUNCTION(SetMajinaiInit), "void SetMajinaiInit(as_s32 count)");
static as::RegisterGlobalFunction s_GetTitleSeq("pouch", asFUNCTION(GetTitleSeq), "int GetTitleSeq()");
static as::RegisterGlobalFunction s_SetTitleSeq("pouch", asFUNCTION(SetTitleSeq), "void SetTitleSeq(int seq)");
static as::RegisterGlobalFunction s_GetConfigGswEvent("pouch", asFUNCTION(GetConfigGswEvent), "string GetConfigGswEvent()");
static as::RegisterGlobalFunction s_GetConfigJoinChuchurina("pouch", asFUNCTION(GetConfigJoinChuchurina), "bool GetConfigJoinChuchurina()");
static as::RegisterGlobalFunction s_GetConfigJoinYoshi("pouch", asFUNCTION(GetConfigJoinYoshi), "bool GetConfigJoinYoshi()");
static as::RegisterGlobalFunction s_GetConfigLuigiStory("pouch", asFUNCTION(GetConfigLuigiStory), "int GetConfigLuigiStory()");
static as::RegisterGlobalFunction s_GetConfigYoshiColor("pouch", asFUNCTION(GetConfigYoshiColor), "int GetConfigYoshiColor()");
static as::RegisterGlobalFunction s_GameoverIsLeft("pouch", asFUNCTION(GameoverIsLeft), "bool GameoverIsLeft()");
static as::RegisterGlobalFunction s_GameoverIsSkip("pouch", asFUNCTION(GameoverIsSkip), "bool GameoverIsSkip()");
static as::RegisterGlobalFunction s_GameoverClearSkip("pouch", asFUNCTION(GameoverClearSkip), "void GameoverClearSkip()");
static as::RegisterGlobalFunction s_GameoverEnableSkip("pouch", asFUNCTION(GameoverEnableSkip), "void GameoverEnableSkip()");
static as::RegisterGlobalFunction s_LastSetting("pouch", asFUNCTION(LastSetting), "void LastSetting()");
static as::RegisterGlobalFunction s_IsStartNewGame("pouch", asFUNCTION(IsStartNewGame), "bool IsStartNewGame()");
static as::RegisterGlobalFunction s_IsStartLoadGame("pouch", asFUNCTION(IsStartLoadGame), "bool IsStartLoadGame()");
static as::RegisterGlobalFunction s_IsStartAutoSave("pouch", asFUNCTION(IsStartAutoSave), "bool IsStartAutoSave()");
static as::RegisterGlobalFunction s_SetStartLoadGame("pouch", asFUNCTION(SetStartLoadGame), "void SetStartLoadGame()");
