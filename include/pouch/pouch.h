#pragma once

// The pouch: the player's progress, which the save files keep (story event, HP/FP, coins, party, item lists,
// ...), with the state of the running game beside it. One object is allocated at start-up and reached through
// g_PouchData. Field names follow the `pouch` script natives that read them (GetHP, GetCoin, GetPartyLv,
// ...), and the GameCube release's pouch where the natives give none (audienceCount).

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

/** One party member's entry (index = party id). */
struct PouchParty {
    /** Hands every field to a save archive (include "pouch/serialize.h" to use it). */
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
// The party members by number: the index in PouchData::party and party::Party::m_PartyMemberType (0 for none).
const s32 PARTY_CHRISTINE = 1;
const s32 PARTY_NOKOTARO = 2;
const s32 PARTY_BARREL = 3;
const s32 PARTY_YOSHI = 4;
const s32 PARTY_CLOUD = 5;
const s32 PARTY_VIVIAN = 6;
const s32 PARTY_CHUCHULINA = 7;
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

/** How the game was started (PouchData::startMode). */
enum StartMode {
    START_NEW_GAME = 0,
    START_LOAD_GAME = 1,
    START_AUTO_SAVE = 2,
};

/** What PouchData::getMailState reports. */
enum MailState {
    MAIL_NONE = 0,
    MAIL_RECEIVED = 1,
    MAIL_OPENED = 2,
};

/** Positions the script gave to "EXBB_" bounding shapes, by map. */
class BoundingShapePositions {
public:
    struct Entry {
        char mapName[0x40];
        char shapeName[0x40];
        f32 pos[3];
    };

    /** Sets the position of shape `shapeName` in map `mapName`. */
    bool set(const char* mapName, const char* shapeName, const math::Vec3& pos);
    /** Removes it. */
    bool unset(const char* mapName, const char* shapeName);

    std::vector<Entry> m_Entries;
};

/**
 * The count-down of the sub natives (StartCountDown ... GetCountDownMsec).
 * The save data writes it as "countDownWork" (the keys are in the comments where the names
 * differ).
 */
struct CountDown {
    /** Hands every field to a save archive (include "pouch/serialize.h" to use it). */
    template <class Archive>
    void serialize(Archive& archive);

    u16 flags;  // COUNTDOWN_* ("flag")
    u8 pad_2[0x8 - 0x2];
    s64 elapsed;    // os ticks counted so far ("time")
    s64 startTime;  // PouchData::fieldTime of the last step ("time_t")
    u32 msec;       // the length
    u32 msec2;      // Unknown: StartCountDown's second argument; nothing reads it
    // Where the display slid in from on the GameCube, (180, -180); nothing reads the two here.
    f32 px;
    f32 py;
    /** The position ("x", "y"); StartCountDown clears both as one word (lastTick). */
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
    s32 cnt;     // the frames of the slide in or out
};

// flags of a CountDown.
const u16 COUNTDOWN_RUNNING = 1;
const u16 COUNTDOWN_ENDED = 2;
const u16 COUNTDOWN_STOPPED = 8;
const u16 COUNTDOWN_PAUSED = 0x10;

/**
 * One best result of a yuu minigame. Each minigame has a record type of its own (`Game` is its
 * number): the save data has four identical writers for them.
 */
template <s32 Game>
struct YuuRanking {
    /** Hands every field to a save archive (include "pouch/serialize.h" to use it). */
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

/** The start of the pouch: the current story event (sw::GswEvent), as its name. */
struct PouchEventName {
    // FAKE: the u64 view only changes how the addresses of the fields after it are worked out. Packed, so that
    // the struct keeps its 17 bytes.
    union {
        char gswEvent[GSW_EVENT_LENGTH];  // "sw_event_str"
        u64 pad_0[GSW_EVENT_LENGTH / sizeof(u64)];
    };
    // The version of the save data's layout.
    u8 version;
} __attribute__((packed));
static_assert(sizeof(PouchEventName) == 17, "PouchEventName");

/**
 * Mario's status and belongings: the part of the pouch at 0x18 that the save data writes as one
 * object (the key of a field is in its comment where the name differs).
 */
struct PouchStatus {
    ~PouchStatus();
    PouchStatus& operator=(const PouchStatus& other);

    /** Hands every field to a save archive (include "pouch/serialize.h" to use it). */
    template <class Archive>
    void serialize(Archive& archive);

    /** Puts `id` in the first slot of the storage, moving the others down; fails when it is full. */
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
    u8 majinaiEffect;  // "majinai_effect_type"
    char yoshiName[YOSHI_NAME_LENGTH];
    // FAKE: names the padding at the end, which only changes how a pouch is copied (C_Load::setupSlot).
    s32 : 32;
};

/** The maps of the last game overs, as the save data writes them ("deathInfo"). */
struct DeathInfo {
    /** Hands every field to a save archive (include "pouch/serialize.h" to use it). */
    template <class Archive>
    void serialize(Archive& archive);

    std::string mapIdLog[2];
    std::string clearMapId;
};

/** One entry of the badge shop's bargain table. */
struct BadgeBargain {
    /** Hands every field to a save archive (include "pouch/serialize.h" to use it). */
    template <class Archive>
    void serialize(Archive& archive);

    s32 itemNo;  // "item_no"
};
const s32 BADGE_SHOP_TABLE_COUNT = 128;

/**
 * The badge shops' stock ("badgeShopWork"; each field is saved under its name with the words
 * split by '_', e.g. "badge_table_special").
 */
struct BadgeShopWork {
    /** Hands every field to a save archive (include "pouch/serialize.h" to use it). */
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

/** The information shop's tables ("johoyaSaveData"; "johoya_table_keti", ...). */
struct JohoyaSaveData {
    /** Hands every field to a save archive (include "pouch/serialize.h" to use it). */
    template <class Archive>
    void serialize(Archive& archive);

    u8 johoyaTableKeti[13];
    u8 johoyaTablePerfect[13];
    u8 johoyaTableLuigi[13];
};

/**
 * How the battle being entered started: the NPC met (copied by NpcHandle's copy constructor, which
 * looks the NPC up again: C_Load::setupSlot) and the words of npc::Manager::entryBattle.
 */
struct EncountEntry {
    wld::fld::npc::NpcHandle handle;
    s32 type;  // the kind of the encounter (btl::GetEncountType)
    s32 attackMode;
    s32 flag;  // 0x28
};
static_assert(sizeof(EncountEntry) == 0x30, "EncountEntry layout");
static_assert(offsetof(EncountEntry, flag) == 0x28, "EncountEntry layout");

struct EncountFlags {
    // The coin charm was drawn: the battle leaves twice the coins.
    bool battleFlag;
    // Set by btl::DisableMajinaiCoinUp.
    bool majinaiCoinUpDisabled;
};

/**
 * The battle being entered and its result. PouchData's copy constructor copies the flags on their
 * own, apart from the badge shop's record after them (C_Load::setupSlot).
 */
struct EncountWork {
    EncountEntry entry;                    // 0x0
    wld::btl::FieldBattleInfo battleInfo;  // 0x30
    EncountFlags flags;                    // 0x508
};

struct PouchData : PouchEventName, PouchStatus {
    /**
     * Hands every field to a save archive (include "pouch/serialize.h" to use it); the keys of the
     * fields are in serialize.h.
     */
    template <class Archive>
    void serialize(Archive& archive);
    // The groups of fields the save data writes as one object (serialize.h).
    struct FollowerWork;
    /**
     * The koopa minigame's coins and score (koopa::GetCoin, GetScore). Its constructor is in
     * script/koopa.cpp.
     */
    struct KoopaWork {
        KoopaWork();
        template <class Archive>
        void serialize(Archive& archive);

        u8 coin;
        u32 score;
    };
    /**
     * The settings record (save:/cf.bin, save::data::Config): the save slots, the settings menu
     * and the progress over all save slots (the furthest story event, who has joined, Yoshi's color).
     */
    struct SaveConfig {
        /** The starting event of a new game. */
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
    /** The fade to run next (fade::Manager::setNextRun): its name and length in msec. */
    struct NextFadeInfo {
        /** Hands every field to a save archive (include "pouch/serialize.h" to use it). */
        template <class Archive>
        void serialize(Archive& archive);

        std::string name;
        s32 msec;
    };
    struct YuugijouWork {
        ~YuugijouWork();
        YuugijouWork& operator=(const YuugijouWork& other);

        /** Clears the records. */
        void init();

        /** Hands every field to a save archive (include "pouch/serialize.h" to use it). */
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

    PouchData();
    // Kept (possibly original): hidden visibility, so that gsw_event.cpp reaches it directly.
    __attribute__((visibility("hidden"))) ~PouchData();
    PouchData& operator=(const PouchData& other);

    /** How many of item `id` the pouch holds. */
    s32 checkItem(const char* id);
    /**
     * Picks up item `id`: coins, hearts, flowers, star pieces and the like add to their counts, the
     * boots and hammers raise their levels, a new badge sets its "GSWF_" flag; the others go in
     * their list. False when the list is full.
     */
    bool getItem(const char* id);
    /** How many of the usable item slots are empty. */
    s32 getEmptyHaveItemCount();
    /**
     * Whether item `id` can be picked up: coins, hearts, flowers and the like always can, the others
     * when their list has an empty slot.
     */
    bool canGetItem(const char* id);
    /** Takes one item `id` away; false when there is none. */
    bool removeItem(const char* id);
    /** Takes one `id` away, one that is not worn if it can; false when there is none. */
    bool removeItemNoEq(const char* id);
    /** Takes `id` away from slot `index`; false when something else is there. */
    bool removeItemIndex(const char* id, s32 index);
    /** Takes `id` out of slot `index` of the stored items. */
    bool removeKeepItemIndex(const char* id, s32 index);
    /** Takes one `id` out of the stored items. */
    bool removeKeepItem(const char* id);
    /** Marks mail `id` as opened and seen. */
    void openMail(const std::string& id);
    /** Marks mail `id` as seen. */
    void lookMail(const std::string& id);
    /** Whether mail `id` has been marked as seen. */
    bool isMailLook(const std::string& id);
    /** Whether mail `id` has come and has been opened (MAIL_*). */
    s32 getMailState(const std::string& id);
    /** How many of badge `id` are equipped. */
    s32 equipCheckBadge(const char* id);
    /** Equips the badge in slot `index` of haveBadges; false when the slot is empty. */
    bool equipBadgeIndex(s32 index);
    /** Takes off the badge in slot `index`; false when none is worn there. */
    bool unequipBadgeIndex(s32 index);
    /** Equips the first badge `id`; false when Mario has none. */
    bool equipBadge(const char* id);
    /** Takes off badge `id`; false when it is not worn. */
    bool unequipBadge(const char* id);
    /**
     * The message label of the Yoshi's name: the name it was given when the current language can
     * show it, else the default.
     */
    const char* getYoshiName();
    /** The Yoshi's name as text, or the default name's text. */
    const char* getYoshiNameText();
    /** The message label of partner `id`'s name (the Yoshi's from getYoshiName). */
    const char* getPartyName(s32 id);
    /** How many badges the pouch holds. */
    s32 getHaveBadgeCount();
    /** Whether the W Emblem is equipped. */
    bool isWEmblemEquipped();
    /** Whether both the L and the W Emblem are equipped. */
    bool isLWEmblemEquipped();
    /**
     * Whether Mario walks slowly: the Slow Go badge is equipped, Mario is playing and no lecture or
     * minigame is running.
     */
    bool isSlowGo();
    /** How many partners joined the party and are not away. */
    s32 getPartyCount();
    /**
     * Names the Yoshi (the default name when `name` is blank); `registerFont` has the fonts prepare
     * its characters.
     */
    void setYoshiName(const char* name, bool registerFont);
    /**
     * Resets the pouch for a new game: the switches, Mario's status and belongings, the work and the clocks, then
     * the boots, the hammer and the stats (both parameters are unused).
     */
    void initGame(const char* gswEvent, bool flag);
    /** Resets Mario's status and belongings and the partners, and names the Yoshi. */
    void initStatus();
    /** Resets everything but the status and the clocks. */
    void initWork();
    /**
     * Brings a loaded pouch up to date: a version 0 pouch gets its work reset and the switches
     * cleared, and HP is at least 1. 1.0.1 also repairs saves that a fault of 1.0.0 left stuck.
     */
    void upgrade();
    /** Whether every picture of gallery group `group` is open. */
    bool isGalleryArtAllOpen(s32 group);
    /** Works out Mario's largest HP and FP and his free badge points from the badges he wears. */
    void reviseMarioParam();
    /** Works out the largest HP of every partner from its rank and the badges, and lowers its HP to it. */
    void revisePartyParam();
    /** Sorts the items, the important things or the badges (POUCH_SORT_*). */
    void sortItems(s32 type);

    /** The hammer level from the hammers held, also stored in hammerLv. */
    // FAKE: always_inline: the original has a copy at every use.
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

    /** The boots' level from the boots held (3 with ITEM_KEY_BELLOWS), also stored in bootsLv. */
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

    /** The slot of mail `id`, or -1. */
    s32 findMail(const std::string& id);

    /** Stores mail `id` after the mail received so far. */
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
    // Who walks behind Mario: the partner (PARTY_*), the guest (GetExPartyId), and the partner before ("partyID_prev").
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
    // 0x4862: how Mario enters the next map: 0 normally; fld::maplink::Manager sets 1 to 3.
    // player::RequestEntryNormalMode clears it.
    u8 entryMode;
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
    // A battle is running: set as the field hands over to the battle, cleared as it ends (fld::EndBattle).
    bool inBattle;
    u8 pad_49a6[2];
    s32 titleSeq;
    bool gameoverIsLeft;
    bool gameoverIsSkip;
    u8 pad_49ae[0x49b0 - 0x49ae];
    // vCount before this frame's update (sys::time::Manager::Update).
    s32 prevVCount;  // 0x49b0
    s32 vCount;  // btl GetVCount
    // Set by initGame. Unknown: what reads it.
    bool newGame;  // 0x49b8
    u8 pad_49b9[0x4a34 - 0x49b9];
    // How the game was started (StartMode).
    u8 startMode;
    BoundingShapePositions boundingShapes;
    s64 playTime;
    // This frame's step of the base timer as os ticks, and the clock that adds it every frame
    // (sys::time::Manager::Update). initGame starts the clock at the system's tick.
    s64 frameTicks;  // 0x4a58
    s64 gameTime;    // 0x4a60
    // The field clock (an os tick count) and its step per frame (the field scripts scale their
    // movement by it).
    s64 fieldTime;  // "time"
    // The field clock without the time spent in battles.
    s64 fieldTimeNoBattle;  // 0x4a70
    f32 fieldTimeStep;
    // The buttons held on each controller (the battle's BtlPadUpdate reads them).
    u32 buttonHold[4];  // 0x4a7c
    /**
     * The buttons pressed this frame (the file select reads bit 8 as decide and bit 9 as
     * cancel, 0x30 and 0xc0 as the directions) and the stick directions pushed this frame
     * (0x30000 and 0xc0000).
     * buttonTriggers: the same for each controller.
     */
    union {
        u32 buttonTrigger;
        u32 buttonTriggers[4];
    };
    // The buttons repeating and let go of on each controller.
    u32 buttonRepeat[4];  // 0x4a9c
    u32 buttonRepeatWait[4];  // 0x4aac
    u32 buttonUp[4];          // 0x4abc
    // The same for the directions the sticks are pushed in.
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

// The pouch in use.
extern PouchData* g_PouchData;
// The copy that the script's pouch::Push takes and pouch::Pop puts back.
// Kept (possibly original): hidden visibility, here and below: other files reach it directly.
extern __attribute__((visibility("hidden"))) PouchData g_PushedPouch;
// Set when coins are gained while the purse is full.
extern __attribute__((visibility("hidden"))) bool g_CoinOverflow;

/**
 * Puts item `id` at the top of its list of the pouch in use, moving the others down; fails when the list
 * is full or the item is not kept in one.
 */
bool AddItem(const char* id);
/** Whether the list of item `id` in the pouch in use has an empty slot. */
bool HasItemRoom(const char* id);

/** The number (PARTY_*) of the partner called `name`, 0 when there is none. */
s32 GetPartyId(const char* name);
/** The number (8 to 20) of the guest `name`, who follows Mario for a while; 0 when unknown. */
s32 GetExPartyId(const char* name);

}  // namespace pouch
