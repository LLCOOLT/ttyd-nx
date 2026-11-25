#pragma once

// The pouch: Mario's run-time save state (story event, HP/FP, coins, party, item lists, ...).
// One 0x5858-byte object is allocated at start-up (0x71002a6fa8 constructs it) and reached
// through g_PouchData. Field names follow the `pouch` script natives that read them
// (GetHP, GetCoin, GetPartyLv, ...), and the GameCube release's pouch where the natives give none
// (audienceCount). The pad_ ranges are not mapped yet.
//
// The copy assignment (0x71002a847c) copies gswEvent, then calls an out-of-line copy for
// 0x18-0x4788 (0x71002af3d0): that range is probably a member struct of its own.

#include <stddef.h>

#include <string>
#include <vector>

#include "lottery/lottery.h"
#include "types.h"

namespace math {
struct Vec3;
}

namespace pouch {

// One party member's entry (index = party id).
struct PouchParty {
    bool joined;   // JoinParty / RemoveParty / IsPartyAdded
    bool away;     // SetPartyAway / UnsetPartyAway
    u8 color;      // SetPartyColor / GetPartyColor
    u8 pad_3;
    s16 maxHp;     // GetPartyMaxHP
    u8 pad_6[2];
    s16 hp;        // GetPartyHP / SetPartyHP
    s16 lv;        // GetPartyLv / SetPartyLv
};

const s32 PARTY_COUNT = 8;
// The index of the Yoshi in PouchData::party.
const s32 PARTY_YOSHI = 4;
const size_t GSW_EVENT_LENGTH = 0x18;

const s32 KEY_ITEM_COUNT = 128;
const s32 HAVE_ITEM_COUNT = 20;
// Without ITEM_KEY_POUCH only the first 15 item slots can be used.
const s32 HAVE_ITEM_COUNT_SMALL = 15;
const s32 KEEP_ITEM_COUNT = 32;
const s32 BADGE_COUNT = 200;
const s32 MAIL_COUNT = 99;

// The highest coin and piantas count.
const s32 COIN_MAX = 9999;
// The highest star power (100 per crystal star).
const s32 MAX_AP_MAX = 800;
// The highest partner level (super rank).
const s32 PARTY_LV_MAX = 2;

// Script constants (`const as_s32 pouch::STARSTONE_1`, ...): the crystal stars, and the colours
// of a partner (PouchParty::color).
const s32 STARSTONE_1 = 0;
const s32 STARSTONE_2 = 1;
const s32 STARSTONE_3 = 2;
const s32 STARSTONE_4 = 3;
const s32 STARSTONE_5 = 4;
const s32 STARSTONE_6 = 5;
const s32 STARSTONE_7 = 6;
const s32 STARSTONE_8 = 7;
const s32 PARTY_COLOR_GREEN = 0;
const s32 PARTY_COLOR_RED = 1;
const s32 PARTY_COLOR_BLUE = 2;
const s32 PARTY_COLOR_ORANGE = 3;
const s32 PARTY_COLOR_PINK = 4;
const s32 PARTY_COLOR_BLACK = 5;
const s32 PARTY_COLOR_WHITE = 6;


// The value of an empty item slot.
constexpr const char* ITEM_NULL = "ITEM_NULL";

// How the game was started (PouchData::startMode).
enum StartMode {
    START_NEW_GAME = 0,
    START_LOAD_GAME = 1,
    START_AUTO_SAVE = 2,
};

// What PouchData::getMailState reports.
enum MailState {
    MAIL_NONE = 0,
    MAIL_RECEIVED = 1,
    MAIL_OPENED = 2,
};

// Positions the script gave to "EXBB_" bounding shapes, by map (its functions are 0x71008c6068
// onward; the names describe them).
class BoundingShapePositions {
public:
    struct Entry {
        char mapName[0x40];
        char shapeName[0x40];
        f32 pos[3];
    };

    // Sets the position of shape `shapeName` in map `mapName` (0x71008c6068).
    bool set(const char* mapName, const char* shapeName, const math::Vec3& pos);
    // Removes it (0x71008c62c4).
    bool unset(const char* mapName, const char* shapeName);

    std::vector<Entry> m_Entries;
};

// One place of a yuu minigame's ranking (getRanking, setRanking).
// The count-down of the sub natives (StartCountDown ... GetCountDownMsec).
struct CountDown {
    u16 flags;  // COUNTDOWN_*
    u8 pad_2[0x8 - 0x2];
    u64 elapsed;    // os ticks counted so far
    u64 startTime;  // PouchData::fieldTime when it started
    s32 msec;       // the length
    s32 msec2;
    f32 maxAngle;
    f32 minAngle;
    u64 lastTick;
    f32 angle;
    f32 scale;
    s32 state;  // 2: EndCountDown asked to end it
    s32 result;
};

// flags of a CountDown.
const u16 COUNTDOWN_RUNNING = 1;
const u16 COUNTDOWN_ENDED = 2;
const u16 COUNTDOWN_STOPPED = 8;
const u16 COUNTDOWN_PAUSED = 0x10;

struct YuuRanking {
    s32 rank;
    f32 record;
    s32 monte;
    u8 pad_c[0x10 - 0xc];
    std::string date;
};
const s32 YUU_RANKING_COUNT = 5;

// PouchData::side values (player::IsMarioSide, IsPeachSide, IsKoopaSide).
const u8 SIDE_MARIO = 0;
const u8 SIDE_PEACH = 1;
const u8 SIDE_KOOPA = 2;

// PouchData::sortItems types: what to sort and by what (the pause menu's sort window); the
// _REVERSE ones sort last to first.
const s32 POUCH_SORT_ITEM_AIUEO = 0;
const s32 POUCH_SORT_ITEM_KIND = 1;
const s32 POUCH_SORT_KEY_AIUEO = 2;
const s32 POUCH_SORT_KEY_KIND = 3;
const s32 POUCH_SORT_BADGE_AIUEO = 4;
const s32 POUCH_SORT_BADGE_KIND = 5;
const s32 POUCH_SORT_BADGE_BP = 6;
const s32 POUCH_SORT_REVERSE = 7;

struct PouchData {
    PouchData& operator=(const PouchData& other);  // 0x71002a847c

    // How many of item `id` the pouch holds (0x71002abae0).
    s32 checkItem(const char* id);
    // Remove item `id` from the items (0x71002ac1bc); NoEq leaves badges equipped (0x71002ac4c8);
    // Index removes the one in slot `index` (0x71002ac8b8).
    bool removeItem(const char* id);
    bool removeItemNoEq(const char* id);
    bool removeItemIndex(const char* id, s32 index);
    // The same for the items left in storage (0x71002ad22c, 0x71002ad388).
    bool removeKeepItemIndex(const char* id, s32 index);
    bool removeKeepItem(const char* id);
    // FAKE: noescape stands for the nocapture that link-time optimisation inferred from the body;
    // without it the call before the native returns is not a tail call.
    void openMail(const std::string& id __attribute__((noescape)));  // 0x71002acc94
    s32 getMailState(const std::string& id);      // 0x71002acff8
    void equipBadge(const char* id);              // 0x71002ad628
    void unequipBadge(const char* id);            // 0x71002ad724
    const char* getYoshiName();                   // 0x71002a9460
    // The display name of partner `id` (the Yoshi's own name for PARTY_YOSHI; 0x71002a9388).
    const char* getPartyName(s32 id);
    void setYoshiName(const char* name, bool b);  // 0x71002a90ac
    // Recompute Mario's and the partners' stats from levels and badges (0x71002a8014, 0x71002a82bc).
    // Resets the pouch for a new game and names the event the story starts with ("DEMO",
    // "GAMESTART") (0x71002a7810; not decompiled yet).
    void initGame(const char* gswEvent, bool flag);
    void reviseMarioParam();
    void revisePartyParam();
    // Sorts the items, the important things or the badges (0x71002a9824; POUCH_SORT_*).
    void sortItems(s32 type);

    u8 getHammerLv() {
        if (checkItem("ITEM_KEY_HAMMER_LV3") != 0) {
            hammerLv = 3;
        } else if (checkItem("ITEM_KEY_KAITEN_HAMMER") != 0) {
            hammerLv = 2;
        } else {
            hammerLv = checkItem("ITEM_KEY_HAMMER_LV1") != 0;
        }
        return hammerLv;
    }

    u8 getBootsLv() {
        if (checkItem("ITEM_KEY_BELLOWS") != 0) {
            bootsLv = 3;
        } else if (checkItem("ITEM_KEY_BOOTS_LV2") != 0) {
            bootsLv = 2;
        } else {
            bootsLv = checkItem("ITEM_KEY_BOOTS_LV1") != 0;
        }
        return bootsLv;
    }

    // Puts `id` in the first slot of the storage, moving the others down; fails when it is full.
    bool addKeepItem(const char* id) {
        s32 i = KEEP_ITEM_COUNT - 1;
        while (keepItems[i] != ITEM_NULL) {
            if (--i < 0) {
                return false;
            }
        }
        for (; i > 0; i--) {
            keepItems[i] = keepItems[i - 1];
        }
        keepItems[0] = id;
        return true;
    }

    // Stores mail `id` after the mail received so far.
    void receiveMail(const std::string& id) {
        s32 count = 0;
        for (s32 i = 0; i < MAIL_COUNT; i++) {
            if (mails[i] != "") {
                count++;
            }
        }
        mails[count] = id;
    }

    // The current story event (sw::GswEvent), as its name.
    char gswEvent[GSW_EVENT_LENGTH];
    s16 hp;
    s16 maxHp;
    s16 fp;
    s16 maxFp;
    s16 coin;
    s16 ap;
    s16 maxAp;
    u8 pad_26[0x2c - 0x26];
    f32 audienceCount;
    s16 batStageSet;
    s16 level;  // Mario's level
    // One bit per crystal star (GetStarStone).
    u16 starStones;
    s16 maxHpBase;
    s16 maxFpBase;
    // The badge points the equipped badges leave (negative once a level-down overspends them).
    s16 unallocatedBp;
    s16 maxBp;
    u8 pad_3e[2];
    u8 bootsLv;
    u8 hammerLv;
    s16 starPiece;
    s16 superCoin;
    // The record of consecutive jumps (btl RecordRenzokuJumpCount).
    u16 renzokuJumpRecord;
    u8 pad_48[0x50 - 0x48];
    std::string keyItems[KEY_ITEM_COUNT];
    std::string haveItems[HAVE_ITEM_COUNT];
    std::string keepItems[KEEP_ITEM_COUNT];
    std::string haveBadges[BADGE_COUNT];
    std::string equipBadges[BADGE_COUNT];
    u8 pad_36b0[0x3778 - 0x36b0];
    std::string mails[MAIL_COUNT];
    u8 pad_40c0[0x4762 - 0x40c0];
    // The shop points (shop::GetShopPoint, at most shop::SHOP_POINT_MAX).
    s16 shopPoint;
    // The shop point rewards already exchanged, one bit per shop::g_ShopPointItems entry.
    u32 shopPointExchanged;
    u8 majinaiCount;
    u8 majinaiLeft;
    u8 majinaiUsed;
    u8 pad_476b[0x4788 - 0x476b];
    PouchParty party[PARTY_COUNT];
    s32 followingParty;
    s32 exParty;
    s32 followerPartyId;
    // The koopa minigame (koopa::GetCoin, GetScore).
    u8 koopaCoin;
    u8 pad_47f5[0x47f8 - 0x47f5];
    u32 koopaScore;
    u8 pad_47fc[0x4800 - 0x47fc];
    std::string stageName;
    std::string courseName;
    std::string mapName;
    std::string beroName;
    u8 side;           // 0x4860: the side being played (SIDE_*)
    u8 requestSide;    // 0x4861: the side to play next (player::Request*Side)
    u8 entryMode;      // 0x4862: player::RequestEntryNormalMode clears it
    bool kagemarioMode;
    u8 pad_4864[0x4868 - 0x4864];
    CountDown countDown;
    lottery::Lottery lottery;
    u8 pad_48e8[0x4940 - 0x48e8];
    // The fade to run next (fade::Manager::setNextRun): its name and length in msec.
    std::string nextRunName;
    s32 nextRunMsec;
    u8 pad_495c[0x4964 - 0x495c];
    // The save slot the pouch was last saved to (save::data::Pouch's save stores it; the file
    // select starts its cursor there).
    s32 saveSlot;
    u8 pad_4968[0x4970 - 0x4968];
    std::string configGswEvent;
    bool configJoinChuchurina;
    bool configJoinYoshi;
    u8 pad_498a[2];
    s32 configLuigiStory;
    s32 configYoshiColor;
    u8 pad_4994[0x49a5 - 0x4994];
    // When set, a game over does not record which way Mario faced.
    bool gameoverNoCheck;
    u8 pad_49a6[2];
    s32 titleSeq;
    bool gameoverIsLeft;
    bool gameoverIsSkip;
    u8 pad_49ae[0x49b4 - 0x49ae];
    s32 vCount;  // btl GetVCount
    u8 pad_49b8[0x4a34 - 0x49b8];
    u8 startMode;
    u8 pad_4a35[0x4a38 - 0x4a35];
    BoundingShapePositions boundingShapes;
    u8 pad_4a50[0x4a68 - 0x4a50];
    // The field clock (an os tick count) and its step per frame (the field scripts scale their
    // movement by it).
    u64 fieldTime;
    u8 pad_4a70[0x4a78 - 0x4a70];
    f32 fieldTimeStep;
    u8 pad_4a7c[0x4a8c - 0x4a7c];
    // The buttons pressed this frame (the file select reads bit 8 as decide and bit 9 as
    // cancel, 0x30 and 0xc0 as the directions) and the stick directions pushed this frame
    // (0x30000 and 0xc0000).
    u32 buttonTrigger;
    u8 pad_4a90[0x4adc - 0x4a90];
    u32 stickTrigger;
    u8 pad_4ae0[0x4b24 - 0x4ae0];
    s32 cameraShake;  // the battle camera's shake
    u8 pad_4b28[0x4b50 - 0x4b28];
    // The kind of the last encounter (btl::GetEncountType).
    s32 encountType;
    u8 pad_4b54[0x4fe8 - 0x4b54];
    s32 battleResult;  // btl GetResult
    u8 pad_4fec[0x4ff4 - 0x4fec];
    // The kept result of a battle rule (btl::GetBattleRuleKeepResult).
    s32 battleRuleKeepResult;
    u8 pad_4ff8[0x5039 - 0x4ff8];
    // Set by btl::DisableMajinaiCoinUp.
    bool majinaiCoinUpDisabled;
    u8 pad_503a[0x54dc - 0x503a];
    s32 monteKeep;
    s32 monte;
    u8 pad_54e4[0x54ec - 0x54e4];
    // The records of the yuu minigames (yuu_00, yuu_01, yuu_02): how often each was played and
    // its best results.
    s32 yuu00PlayCount;
    YuuRanking yuu00Ranking[YUU_RANKING_COUNT];
    s32 yuu01PlayCount;
    u8 pad_55bc[0x55c0 - 0x55bc];
    YuuRanking yuu01Ranking[YUU_RANKING_COUNT];
    s32 yuu02PlayCount;
    u8 pad_568c[0x5690 - 0x568c];
    YuuRanking yuu02Ranking[YUU_RANKING_COUNT];
    s32 yuu03PlayCount;
    u8 pad_575c[0x5760 - 0x575c];
    YuuRanking yuu03Ranking[YUU_RANKING_COUNT];
    u8 pad_5828[0x5858 - 0x5828];
};
static_assert(offsetof(PouchData, keyItems) == 0x50, "PouchData layout");
static_assert(offsetof(PouchData, mails) == 0x3778, "PouchData layout");
static_assert(offsetof(PouchData, party) == 0x4788, "PouchData layout");
static_assert(offsetof(PouchData, stageName) == 0x4800, "PouchData layout");
static_assert(offsetof(PouchData, configGswEvent) == 0x4970, "PouchData layout");
static_assert(offsetof(PouchData, titleSeq) == 0x49a8, "PouchData layout");
static_assert(sizeof(PouchData) == 0x5858, "PouchData layout");

// The pouch in use (0x7102525040).
extern PouchData* g_PouchData;
// The copy that the script's pouch::Push takes and pouch::Pop puts back (0x7102507c80).
// Hidden: main reaches it directly from the natives.
extern __attribute__((visibility("hidden"))) PouchData g_PushedPouch;
// Set when coins are gained while the purse is full (0x71026047fa; nothing in main reads it
// through this address).
extern __attribute__((visibility("hidden"))) bool g_CoinOverflow;

// The partner id (0 to 7) and the extra partner id (8 to 20) of a partner's name (0x71002a950c,
// 0x71002a9600).
s32 GetPartyId(const char* name);
s32 GetExPartyId(const char* name);

}  // namespace pouch
