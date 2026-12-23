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
#include "util/handle.h"
#include "wld/btl/battle_set_data.h"
#include "wld/fld/handles.h"

namespace math {
struct Vec3;
}

namespace pouch {

// One party member's entry (index = party id).
struct PouchParty {
    // Hands every field to a save archive (include "pouch/serialize.h" to use it).
    template <class Archive>
    void serialize(Archive& archive);

    bool joined;   // JoinParty / RemoveParty / IsPartyAdded
    bool away;     // SetPartyAway / UnsetPartyAway
    u8 color;      // SetPartyColor / GetPartyColor
    u8 pad_3;
    s16 maxHp;     // GetPartyMaxHP
    s16 maxHpBase; // without the badges (BTLUNIT::reviseHpFp)
    s16 hp;        // GetPartyHP / SetPartyHP
    s16 lv;        // GetPartyLv / SetPartyLv
};

const s32 PARTY_COUNT = 8;
// The index of the Yoshi in PouchData::party.
const s32 PARTY_YOSHI = 4;
const size_t GSW_EVENT_LENGTH = 16;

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
// The save data writes it as "countDownWork" (the keys are in the comments where the names
// differ).
struct CountDown {
    // Hands every field to a save archive (include "pouch/serialize.h" to use it).
    template <class Archive>
    void serialize(Archive& archive);

    u16 flags;  // COUNTDOWN_* ("flag")
    u8 pad_2[0x8 - 0x2];
    s64 elapsed;    // os ticks counted so far ("time")
    s64 startTime;  // PouchData::fieldTime when it started ("time_t")
    u32 msec;       // the length
    u32 msec2;
    f32 maxAngle;  // "px"
    f32 minAngle;  // "py"
    // The position ("x", "y"); StartCountDown clears both as one word (lastTick).
    union {
        struct {
            f32 x;
            f32 y;
        };
        u64 lastTick;
    };
    f32 angle;
    f32 scale;
    s32 state;   // 2: EndCountDown asked to end it ("seq")
    s32 result;  // "cnt"
};

// flags of a CountDown.
const u16 COUNTDOWN_RUNNING = 1;
const u16 COUNTDOWN_ENDED = 2;
const u16 COUNTDOWN_STOPPED = 8;
const u16 COUNTDOWN_PAUSED = 0x10;

// One best result of a yuu minigame. Each minigame has a record type of its own (`Game` is its
// number): the save data has four identical writers for them.
template <s32 Game>
struct YuuRanking {
    // Hands every field to a save archive (include "pouch/serialize.h" to use it).
    template <class Archive>
    void serialize(Archive& archive);

    s32 rank;
    f32 record;
    s32 monte;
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

const s32 GALLERY_COUNT = 500;
// The pictures of the gallery come in groups of this many slots (PouchStatus::galleryArtOpen).
const s32 GALLERY_GROUP_SIZE = 50;
const s32 YOSHI_NAME_LENGTH = 25;

// The start of the pouch: the current story event (sw::GswEvent), as its name.
struct PouchEventName {
    // FAKE: the u64 view makes the pouch's first member a u64 array for the optimiser, which then
    // folds the step to the PouchStatus base into the field offsets (ReceiveMail, AddKeepItem).
    // Packed so the base keeps 17 bytes, the 16 and 1 that C_Load::setupSlot's copy of a pouch
    // copies; the PouchStatus base still starts at 0x18, its own alignment.
    union {
        char gswEvent[GSW_EVENT_LENGTH];  // "sw_event_str"
        u64 pad_0[GSW_EVENT_LENGTH / sizeof(u64)];
    };
    // The version of the save data's layout.
    u8 version;
} __attribute__((packed));
static_assert(sizeof(PouchEventName) == 17, "PouchEventName");

// Mario's status and belongings: the part of the pouch at 0x18 that the save data writes as one
// object (the key of a field is in its comment where the name differs).
struct PouchStatus {
    ~PouchStatus();  // 0x71002ae008
    PouchStatus& operator=(const PouchStatus& other);  // 0x71002af3d0

    // Hands every field to a save archive (include "pouch/serialize.h" to use it).
    template <class Archive>
    void serialize(Archive& archive);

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

    s16 hp;
    s16 maxHp;
    s16 fp;
    s16 maxFp;
    s16 coin;
    s16 ap;
    s16 maxAp;
    s16 pp;
    s16 starRank;
    u8 pad_2a[2];
    f32 audienceCount;  // "audienceNum"
    s16 batStageSet;
    s16 level;  // Mario's level ("lv")
    // One bit per crystal star (GetStarStone; "super_action").
    u16 starStones;
    s16 maxHpBase;
    s16 maxFpBase;
    // The badge points the equipped badges leave (negative once a level-down overspends them; "bp").
    s16 unallocatedBp;
    s16 maxBp;  // "bp_base"
    s16 starPoint;
    char bootsLv;  // "jump_lv"
    char hammerLv;
    s16 starPiece;
    s16 superCoin;  // "powerUpPiece"
    // The record of consecutive jumps (btl RecordRenzokuJumpCount; "renzokuJumpMaxCount").
    u16 renzokuJumpRecord;
    s16 escapeRate;
    std::string keyItems[KEY_ITEM_COUNT];
    std::string haveItems[HAVE_ITEM_COUNT];
    std::string keepItems[KEEP_ITEM_COUNT];
    std::string haveBadges[BADGE_COUNT];
    std::string equipBadges[BADGE_COUNT];
    bool newBadge[BADGE_COUNT];
    std::string mails[MAIL_COUNT];  // "mail_order_id"
    bool mailOpen[MAIL_COUNT];
    bool mailLook[MAIL_COUNT];
    bool galleryArtOpen[GALLERY_COUNT];
    bool gallerySoundOpen[GALLERY_COUNT];
    bool gallerySoundNostalgicOpen[GALLERY_COUNT];
    // The shop points (shop::GetShopPoint, at most shop::SHOP_POINT_MAX).
    s16 shopPoint;
    // The shop point rewards already exchanged, one bit per shop::g_ShopPointItems entry
    // ("shop_point_flag").
    u32 shopPointExchanged;
    u8 majinaiCount;
    s8 majinaiLeft;  // "majinai_turn_count"
    u8 majinaiUsed;  // "majinai_effect_type"
    char yoshiName[YOSHI_NAME_LENGTH];
    // FAKE: fills the tail, which main never reuses for `party`; without it the base gets an IR
    // type of its own and the copy loops of C_Load::setupSlot count in another order.
    s32 : 32;
};

// The maps of the last game overs, as the save data writes them ("deathInfo").
struct DeathInfo {
    // Hands every field to a save archive (include "pouch/serialize.h" to use it).
    template <class Archive>
    void serialize(Archive& archive);

    std::string mapIdLog[2];
    std::string clearMapId;
};

// One entry of the badge shop's bargain table.
struct BadgeBargain {
    // Hands every field to a save archive (include "pouch/serialize.h" to use it).
    template <class Archive>
    void serialize(Archive& archive);

    s32 itemNo;  // "item_no"
};
const s32 BADGE_SHOP_TABLE_COUNT = 128;

// The badge shops' stock ("badgeShopWork"; each field is saved under its name with the words
// split by '_', e.g. "badge_table_special").
struct BadgeShopWork {
    // Hands every field to a save archive (include "pouch/serialize.h" to use it).
    template <class Archive>
    void serialize(Archive& archive);

    u8 badgeTableSpecial[BADGE_SHOP_TABLE_COUNT];
    u8 badgeTableThrow[BADGE_SHOP_TABLE_COUNT];
    u8 badgeTableStarmaniac[BADGE_SHOP_TABLE_COUNT];
    u8 badgeItemTableBottakuru[BADGE_SHOP_TABLE_COUNT];
    u8 badgeItemTableBteresa[BADGE_SHOP_TABLE_COUNT];
    BadgeBargain badgeTableBargain[BADGE_SHOP_TABLE_COUNT];
    s32 badgeSpecialSu;
    s32 badgeThrowSu;
    u16 badgeTableFlag;
    s32 badgeBteresaHead;
    s32 badgeBteresaNext;
};

// The information shop's tables ("johoyaSaveData"; "johoya_table_keti", ...).
struct JohoyaSaveData {
    // Hands every field to a save archive (include "pouch/serialize.h" to use it).
    template <class Archive>
    void serialize(Archive& archive);

    u8 johoyaTableKeti[13];
    u8 johoyaTablePerfect[13];
    u8 johoyaTableLuigi[13];
};

// How the battle being entered started: the NPC met (copied by NpcHandle's copy constructor, which
// looks the NPC up again: C_Load::setupSlot) and the words of npc::Manager::entryBattle.
struct EncountEntry {
    wld::fld::npc::NpcHandle handle;
    s32 type;  // the kind of the encounter (btl::GetEncountType)
    s32 attackMode;
    s32 flag;  // 0x28
};
static_assert(sizeof(EncountEntry) == 0x30, "EncountEntry layout");
static_assert(offsetof(EncountEntry, flag) == 0x28, "EncountEntry layout");

struct EncountFlags {
    bool battleFlag;
    // Set by btl::DisableMajinaiCoinUp.
    bool majinaiCoinUpDisabled;
};

// The battle being entered and its result. PouchData's copy constructor copies the flags on their
// own, apart from the badge shop's record after them (C_Load::setupSlot).
struct EncountWork {
    EncountEntry entry;                    // 0x0
    wld::btl::FieldBattleInfo battleInfo;  // 0x30
    EncountFlags flags;                    // 0x508
};

struct PouchData : PouchEventName, PouchStatus {
    // Hands every field to a save archive (include "pouch/serialize.h" to use it); the keys of the
    // fields are in serialize.h.
    template <class Archive>
    void serialize(Archive& archive);
    // The groups of fields the save data writes as one object (serialize.h).
    struct FollowerWork;
    // The koopa minigame's coins and score (koopa::GetCoin, GetScore). Its constructor is in
    // script/koopa.cpp, so the pouch's constructor calls it until link time.
    struct KoopaWork {
        KoopaWork();
        template <class Archive>
        void serialize(Archive& archive);

        u8 coin;
        u32 score;
    };
    // The settings record (save:/cf.bin, save::data::Config): the save slots, the settings menu
    // and the starting event. Built by its own constructor, before the pouch's later fields.
    struct SaveConfig {
        // The starting event of a new game. Built in a helper (NRVO): main zeroes the member, then
        // assigns the name out of line, in place of the inline constructor from a pointer.
        static std::string DefaultGswEvent() {
            std::string event;
            event = "STG0_00";
            return event;
        }

        // The save slot the pouch was last read from (save::data::Pouch's save posts the settings
        // when it differs from saveSlot).
        s32 loadSlot = 0;
        // The save slot the pouch was last saved to (save::data::Pouch's save stores it; the file
        // select starts its cursor there).
        s32 saveSlot = 0;
        // The settings menu's vibration level (its text "MainMenuLog_Setting_Vibe_State_" + level
        // + 3) and brightness (0x4968, 0x496c).
        s32 configVibe = 0;
        s32 configBright = 0;
        std::string configGswEvent = DefaultGswEvent();
        bool configJoinChuchurina = false;
        bool configJoinYoshi = false;
        s32 configLuigiStory = 0;
        s32 configYoshiColor = 0;
    };
    // The fade to run next (fade::Manager::setNextRun): its name and length in msec.
    struct NextFadeInfo {
        template <class Archive>
        void serialize(Archive& archive);

        std::string name;
        s32 msec;
    };
    struct YuugijouWork {
        ~YuugijouWork();  // 0x71002adbd4
        YuugijouWork& operator=(const YuugijouWork& other);  // 0x71002af770

        // Clears the records (0x71002a7650).
        void init();

        // Hands every field to a save archive (include "pouch/serialize.h" to use it).
        template <class Archive>
        void serialize(Archive& archive);

        u32 flag;  // "flag"
        s32 monteKeep;  // "montemedal_keep"
        s32 monte;  // "montemedal"
        u32 monteCount;  // "montemedal_count"
        s32 monteDisp;  // "montemedal_disp"
        // The records of the yuu minigames (yuu_00, yuu_01, yuu_02, yuu_03): how often each was
        // played and its best results.
        s32 yuu00PlayCount;
        YuuRanking<0> yuu00Ranking[YUU_RANKING_COUNT];
        s32 yuu01PlayCount;
        YuuRanking<1> yuu01Ranking[YUU_RANKING_COUNT];
        s32 yuu02PlayCount;
        YuuRanking<2> yuu02Ranking[YUU_RANKING_COUNT];
        s32 yuu03PlayCount;
        YuuRanking<3> yuu03Ranking[YUU_RANKING_COUNT];
    };

    PouchData();  // 0x71002a6fa8
    // Kept (possibly original): hidden, so gsw_event.cpp's static initializer registers it with adrp/add as main does
    // (kept whole by an extern line in data/lto_symbols.txt).
    __attribute__((visibility("hidden"))) ~PouchData();  // 0x71002a6a04
    PouchData& operator=(const PouchData& other);  // 0x71002a847c

    // How many of item `id` the pouch holds (0x71002abae0).
    s32 checkItem(const char* id);
    // Picks up item `id`: coins, hearts, flowers, star pieces and the like add to their counts, the
    // boots and hammers raise their levels, a new badge sets its "GSWF_" flag; the others go in
    // their list (0x71002a7bc8). False when the list is full.
    bool getItem(const char* id);
    // How many of the usable item slots are empty (0x71002aba2c).
    s32 getEmptyHaveItemCount();
    // Whether item `id` can be picked up: coins, hearts, flowers and the like always can, the
    // others when their list has an empty slot (0x71002abf48).
    bool canGetItem(const char* id);
    // Remove item `id` from the items (0x71002ac1bc); NoEq leaves badges equipped (0x71002ac4c8);
    // Index removes the one in slot `index` (0x71002ac8b8).
    bool removeItem(const char* id);
    bool removeItemNoEq(const char* id);
    bool removeItemIndex(const char* id, s32 index);
    // The same for the items left in storage (0x71002ad22c, 0x71002ad388).
    bool removeKeepItemIndex(const char* id, s32 index);
    bool removeKeepItem(const char* id);
    // Marks mail `id` as opened and seen (0x71002acc94).
    void openMail(const std::string& id);
    // Marks mail `id` as seen (0x71002acdbc) and tells whether it was (0x71002acedc).
    void lookMail(const std::string& id);
    bool isMailLook(const std::string& id);
    s32 getMailState(const std::string& id);  // 0x71002acff8
    // How many of badge `id` are equipped (0x71002ad480).
    s32 equipCheckBadge(const char* id);
    // Equips the badge in slot `index` of haveBadges, or takes it off (0x71002ad51c,
    // 0x71002ad5b0); false when the slot is empty.
    bool equipBadgeIndex(s32 index);
    bool unequipBadgeIndex(s32 index);
    // Equips the first badge `id`, or takes off the first equipped one (0x71002ad628,
    // 0x71002ad724); false when there is none.
    bool equipBadge(const char* id);
    bool unequipBadge(const char* id);
    // The message label of the Yoshi's name: the name it was given when the current language can
    // show it, else the default (0x71002a9460).
    const char* getYoshiName();
    // The Yoshi's name as text, or the default name's text (0x71002adae0).
    const char* getYoshiNameText();
    // The message label of partner `id`'s name (the Yoshi's from getYoshiName; 0x71002a9388).
    const char* getPartyName(s32 id);
    // How many badges the pouch holds (0x71002a9788).
    s32 getHaveBadgeCount();
    // Whether the W emblem is equipped, and whether both the L and W emblems are (0x71002ad810,
    // 0x71002ad8b0).
    bool isWEmblemEquipped();
    bool isLWEmblemEquipped();
    // Whether Mario walks slowly: the Slow Go badge is equipped, Mario is playing and no lecture or
    // minigame is running (0x71002ad9dc).
    bool isSlowGo();
    // How many partners joined the party and are not away (0x71002a92ec).
    s32 getPartyCount();
    // Names the Yoshi (the default name when `name` is blank); `registerFont` has the fonts
    // prepare its characters (0x71002a90ac).
    void setYoshiName(const char* name, bool registerFont);
    // Recompute Mario's and the partners' stats from levels and badges (0x71002a8014, 0x71002a82bc).
    // Resets the pouch for a new game: the switches, Mario's status and belongings, the work and
    // the clocks, then the boots, the hammer and the stats (0x71002a7810; both parameters are
    // unused).
    void initGame(const char* gswEvent, bool flag);
    // Resets Mario's status and belongings and the partners, and names the Yoshi (0x71002a8764).
    void initStatus();
    // Resets the map, battle and minigame work after the status (0x71002a7478).
    void initWork();
    // Brings a loaded pouch up to date: a version 0 pouch gets its work reset and the switches
    // cleared; HP stays at least 1 (0x71002a72dc).
    void upgrade();
    // Whether every picture of gallery group `group` is open (0x71002ad198).
    bool isGalleryArtAllOpen(s32 group);
    void reviseMarioParam();
    void revisePartyParam();
    // Sorts the items, the important things or the badges (0x71002a9824; POUCH_SORT_*).
    void sortItems(s32 type);

    // The hammer level from the hammers held, also stored in hammerLv (0x71002a7fa8).
    // FAKE: always_inline lets large callers (Hammer::update, UIStatusIcon) inline it.
    __attribute__((always_inline)) s32 getHammerLv() {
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

    // The slot of mail `id`, or -1.
    s32 findMail(const std::string& id);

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

    PouchParty party[PARTY_COUNT];
    s32 followingParty;
    s32 exParty;
    s32 followerPartyId;
    KoopaWork koopaWork;  // 0x47f4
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
    DeathInfo deathInfo;
    NextFadeInfo nextFadeInfo;
    SaveConfig config;  // 0x4960
    // The date and time of the last save.
    alignas(8) u16 year;
    u8 month;
    u8 day;
    u8 hour;
    u8 minute;
    u8 second;
    u8 pad_499f;
    // Half the frames the status bar blinks a changed number for (ui::hud::StatusWindowCheck).
    s32 statusBlinkTime;  // 0x49a0
    // Cleared by D_GamePlay::exec when it resets the battle entries.
    bool battleEntryFlag;
    // When set, a game over does not record which way Mario faced.
    bool gameoverNoCheck;
    u8 pad_49a6[2];
    s32 titleSeq;
    bool gameoverIsLeft;
    bool gameoverIsSkip;
    u8 pad_49ae[0x49b0 - 0x49ae];
    // vCount before this frame's update (sys::time::Manager::Update).
    s32 prevVCount;  // 0x49b0
    s32 vCount;  // btl GetVCount
    // Set by initGame (what reads it is not known).
    bool newGame;  // 0x49b8
    u8 pad_49b9[0x4a34 - 0x49b9];
    u8 startMode;
    BoundingShapePositions boundingShapes;
    s64 playTime;
    // FIXME: two readings of the same words were merged; each pair names one member.
    // This frame's step of the base timer as os ticks, and the clock that adds it every frame
    // (sys::time::Manager::Update). initGame reads them as the play time counted so far and the
    // tick it was last counted from (it clears the one and starts the other).
    union {
        s64 frameTicks;  // 0x4a58
        s64 playTimeCounted;
    };
    union {
        s64 gameTime;  // 0x4a60
        s64 playStartTick;
    };
    // The field clock (an os tick count) and its step per frame (the field scripts scale their
    // movement by it).
    s64 fieldTime;  // "time"
    // The field clock again, held while gameoverNoCheck is set (as playTimeCounted, for the
    // field clock).
    union {
        s64 fieldTimeChecked;  // 0x4a70
        s64 fieldTimeCounted;
    };
    f32 fieldTimeStep;
    // The buttons held on each controller (the battle's BtlPadUpdate reads them).
    u32 buttonHold[4];  // 0x4a7c
    // The buttons pressed this frame (the file select reads bit 8 as decide and bit 9 as
    // cancel, 0x30 and 0xc0 as the directions) and the stick directions pushed this frame
    // (0x30000 and 0xc0000).
    // buttonTriggers: the same for each controller.
    union {
        u32 buttonTrigger;
        u32 buttonTriggers[4];
    };
    // The buttons repeating and let go of on each controller.
    u32 buttonRepeat[4];  // 0x4a9c
    u32 buttonRepeatWait[4];  // 0x4aac
    u32 buttonUp[4];          // 0x4abc
    union {
        u8 pad_4acc[0x4adc - 0x4acc];
        u32 stickHold[4];  // 0x4acc
    };
    union {
        struct {
            u32 stickTrigger;
            u8 pad_4ae0[0x4b0c - 0x4ae0];
        };
        struct {
            u32 stickTriggers[4];    // 0x4adc
            u32 stickRepeat[4];      // 0x4aec
            u32 stickRepeatWait[4];  // 0x4afc
        };
    };
    // The sticks and triggers of each controller.
    s8 stickX[4];          // 0x4b0c
    s8 stickY[4];          // 0x4b10
    s8 substickX[4];       // 0x4b14
    s8 substickY[4];       // 0x4b18
    u8 triggerLeft[4];     // 0x4b1c
    u8 triggerRight[4];    // 0x4b20
    // The battle camera's shake, by byte (initGame sets all eight to 1).
    u8 cameraShake[8];
    // The battle being entered and its result. initWork clears them; BattleWork::end keeps them over
    // the Action Command lesson.
    EncountWork encount;  // 0x4b30
    alignas(8) BadgeShopWork badgeShopWork;
    // The casino's records (the save data writes them and the yuu minigames' as "yuugijouWork").
    alignas(8) YuugijouWork yuugijouWork;
    JohoyaSaveData johoyaSaveData;
    s32 gobjItemCount;
};
static_assert(offsetof(PouchData, keyItems) == 0x50, "PouchData layout");
static_assert(offsetof(PouchData, mails) == 0x3778, "PouchData layout");
static_assert(offsetof(PouchData, party) == 0x4788, "PouchData layout");
static_assert(offsetof(PouchData, stageName) == 0x4800, "PouchData layout");
static_assert(offsetof(PouchData, config) == 0x4960, "PouchData layout");
static_assert(offsetof(PouchData, koopaWork) == 0x47f4, "PouchData layout");
static_assert(offsetof(PouchData, titleSeq) == 0x49a8, "PouchData layout");
static_assert(offsetof(PouchData, deathInfo) == 0x48f8, "PouchData layout");
static_assert(sizeof(PouchData::SaveConfig) == 0x38, "SaveConfig layout");
static_assert(offsetof(PouchData, year) == 0x4998, "PouchData layout");
static_assert(offsetof(PouchData, battleEntryFlag) == 0x49a4, "PouchData layout");
static_assert(offsetof(PouchData, cameraShake) == 0x4b24, "PouchData layout");
static_assert(offsetof(PouchData, encount) == 0x4b30, "PouchData layout");
static_assert(offsetof(EncountWork, battleInfo) == 0x30, "EncountWork layout");
static_assert(offsetof(EncountWork, flags) == 0x508, "EncountWork layout");
static_assert(offsetof(PouchData, playTime) == 0x4a50, "PouchData layout");
static_assert(offsetof(PouchData, badgeShopWork) == 0x5040, "PouchData layout");
static_assert(offsetof(PouchData, yuugijouWork) == 0x54d8, "PouchData layout");
static_assert(offsetof(PouchData, johoyaSaveData) == 0x5828, "PouchData layout");
static_assert(offsetof(PouchData, gobjItemCount) == 0x5850, "PouchData layout");
static_assert(sizeof(PouchData) == 0x5858, "PouchData layout");

// The pouch in use (0x7102525040).
extern PouchData* g_PouchData;
// The copy that the script's pouch::Push takes and pouch::Pop puts back (0x7102507c80).
// Hidden: main reaches it directly from the natives.
extern __attribute__((visibility("hidden"))) PouchData g_PushedPouch;
// Set when coins are gained while the purse is full (0x71026047fa; nothing in main reads it
// through this address).
extern __attribute__((visibility("hidden"))) bool g_CoinOverflow;

// Puts item `id` at the top of its list of the pouch in use, moving the others down; fails when the
// list is full or the item is not kept in one (0x71002abca0).
bool AddItem(const char* id);
// Whether the list of item `id` in the pouch in use has an empty slot (0x71002ac090).
bool HasItemRoom(const char* id);

// The partner id (0 to 7) and the extra partner id (8 to 20) of a partner's name (0x71002a950c,
// 0x71002a9600).
s32 GetPartyId(const char* name);
s32 GetExPartyId(const char* name);

}  // namespace pouch
