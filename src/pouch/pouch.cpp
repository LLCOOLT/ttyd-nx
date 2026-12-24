// The pouch: Mario's status, items, badges, mail and partners, and everything else a save file keeps.

#include "pouch/pouch.h"

#include <algorithm>
#include <cstring>

#include "font/manager.h"
#include "fs/elf_file.h"
#include "msg/manager.h"
#include "nn/util/util_CharacterEncoding.h"
#include "nn/os/os_Tick.h"
#include "pouch/gsw_event.h"
#include "pouch/serialize.h"
#include "pouch/switch.h"
#include "script/badgeshop.h"
#include "script/game.h"
#include "script/johoya.h"
#include "version.h"
#include "wld/fld/player/manager.h"
#include "sys/qqsort.h"
#include "wld/fld/data/ui_data.h"
#include "wld/fld/data/ui_mail_data.h"
#include "wld/fld/item/data.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace pouch {
/** The standard maps under Switch's local word and flag maps. */
template <class V>
using SwitchStdMap = std::unordered_map<detail::string, V, std::hash<detail::string>, std::equal_to<detail::string>,
                                        detail::scoped_allocator<std::pair<const detail::string, V> > >;

}  // namespace pouch

// Kept (possibly original): instantiated in src/pouch/switch.cpp, where the original has them.
extern template void pouch::SwitchStdMap<pouch::Switch::ST>::__table::__deallocate_node(pouch::SwitchStdMap<pouch::Switch::ST>::__table::__next_pointer) _NOEXCEPT;
extern template void pouch::SwitchStdMap<pouch::Switch::FT>::__table::__deallocate_node(pouch::SwitchStdMap<pouch::Switch::FT>::__table::__next_pointer) _NOEXCEPT;

namespace pouch {

using namespace wld::fld::item;

namespace {

// The partners' names (index = party id), the message labels of their display names, and the
// extra partners' names (party ids from PARTY_COUNT on).
const char* const s_PartyNames[PARTY_COUNT] = {
    "なし",
    "クリスチーヌ",
    "ノコタロウ",
    "バレル",
    "チビヨッシー",
    "クラウダ",
    "ビビアン",
    "チュチュリーナ",
};
const char* const s_PartyLabels[PARTY_COUNT] = {
    "name_party0",
    "name_party0",
    "name_party1",
    "name_party2",
    "name_party3",
    "name_party4",
    "name_party5",
    "name_party6",
};
const s32 EX_PARTY_COUNT = 13;
const char* const s_ExPartyNames[EX_PARTY_COUNT] = {
    "なし",
    "タマゴ",
    "EXPARTY_MARCO",
    "EXPARTY_GUIDE",
    "フランクリ",
    "盗賊段子分",
    "EXPARTY_CHRISTINE",
    "EXPARTY_NOKOTARO",
    "EXPARTY_BARREL",
    "EXPARTY_YOSHI",
    "EXPARTY_CLOUD",
    "EXPARTY_VIVIAN",
    "EXPARTY_CHUCHULINA",
};

/** Empties a ranking place of a yuu minigame. */
template <s32 Game>
inline void ClearRanking(YuuRanking<Game>& ranking) {
    ranking.rank = 0;
    ranking.record = 0.0f;
    ranking.monte = 0;
    ranking.date = "";
}

// Yoshi's default name, as text.
char s_YoshiNameText[0xa00];

/**
 * Whether Yoshi's name can be shown in the current language: it was typed in a language that
 * uses the same fonts.
 */
inline bool IsYoshiNameShown() {
    s32 language = g_Switch->hasGsw("GSW_YOSHI_NAME_LANGUAGE") ? g_Switch->getGsw("GSW_YOSHI_NAME_LANGUAGE")
                                                               : sys::g_Language;
    return font::GetLanguageFonts(sys::g_Language).files == font::g_LanguageFonts[language].files;
}

/** Yoshi's default name, as text. */
inline const char* GetDefaultYoshiName(u16* text) {
    msg::g_Manager->copyLabelText(text, 0x800, "name_party3", false, false, false);
    nn::util::ConvertStringUtf16NativeToUtf8(s_YoshiNameText, sizeof(s_YoshiNameText), text);
    return s_YoshiNameText;
}

/** The message label of the Yoshi's name of `pouch`: the name itself when it is set and can be shown. */
inline const char* YoshiNameLabel(const PouchData& pouch) {
    if (std::strlen(pouch.yoshiName) != 0 && IsYoshiNameShown()) {
        return "name_party3_naming";
    }
    return "name_party3";
}

/**
 * The Yoshi's name of `pouch` as text, or the default name's when it is empty or cannot be shown
 * (`text` is the space to convert the default name in).
 */
inline const char* GetYoshiNameText(PouchData& pouch, u16* text) {
    if (std::strlen(pouch.yoshiName) != 0 && IsYoshiNameShown()) {
        return pouch.yoshiName;
    }
    return GetDefaultYoshiName(text);
}

// The base maximum HP of each partner by level (PouchParty::lv).
const u16 s_PartyMaxHp[PARTY_COUNT][4] = {
    {0, 0, 0, 0},
    {10, 20, 30, 200},
    {10, 15, 25, 200},
    {20, 30, 40, 200},
    {10, 20, 30, 200},
    {15, 25, 35, 200},
    {15, 20, 30, 200},
    {15, 20, 25, 200},
};

/**
 * Whether the game's language sorts names by their places in the message sort table instead of
 * by their text: Chinese and Korean.
 */
inline bool IsSortTableLanguage() {
    switch (sys::g_Language) {
    case nn::settings::Language_Chinese:
    case nn::settings::Language_Korean:
    case nn::settings::Language_Taiwanese:
    case nn::settings::Language_SimplifiedChinese:
    case nn::settings::Language_TraditionalChinese:
        return true;
    default:
        return false;
    }
}

/** The place of item `id`'s name in the message sort table (0 when it has no name). */
inline u32 GetSortIndex(const std::string& id) {
    const ItemData* data = GetData(id.c_str());
    if (data->labelName == nullptr) {
        return 0;
    }
    return msg::g_Manager->getSortIndex(data->labelName);
}

/** Item `id`'s name as text, in `name` (`size` bytes; empty when it has no name). */
inline void GetItemName(char* name, s32 size, const std::string& id) {
    msg::Manager* manager = msg::g_Manager;
    const ItemData* data = GetData(id.c_str());
    if (data->labelName == nullptr) {
        name[0] = '\0';
        return;
    }
    u16 text[0x400];
    manager->copyLabelText(text, sizeof(text), data->labelName, false, true, false);
    nn::util::ConvertStringUtf16NativeToUtf8(name, size, text);
}

/**
 * The list of the pouch that items of one kind go in: the important things, the items or the
 * badges (with the badges' equipped list and new marks).
 */
struct ItemList {
    std::string* items;
    bool* isNew;
    std::string* equipped;
    s32 count;
};

/** The list of item `id`; false for an unknown item or a kind the pouch does not keep. */
inline bool GetItemList(const char* id, ItemList& list) {
    PouchData* pouch = g_PouchData;
    const ItemData* data = GetData(id);
    if (data == nullptr) {
        return false;
    }
    switch (data->kind) {
    case ITEM_KIND_KEY_NORMAL:
    case ITEM_KIND_KEY_KEY:
    case ITEM_KIND_KEY_STAGE:
    case ITEM_KIND_KEY_STARSTONE:
        list.items = pouch->keyItems;
        list.equipped = nullptr;
        list.isNew = nullptr;
        list.count = KEY_ITEM_COUNT;
        return true;
    case ITEM_KIND_USE_NORMAL:
    case ITEM_KIND_USE_ATTACK:
    case ITEM_KIND_USE_DEFENCE:
    case ITEM_KIND_USE_SUPPORT:
    case ITEM_KIND_USE_RECOVERY:
    case ITEM_KIND_USE_OTHER:
    case ITEM_KIND_USE_COOK:
        list.items = pouch->haveItems;
        list.equipped = nullptr;
        list.isNew = nullptr;
        list.count = g_PouchData->checkItem("ITEM_KEY_POUCH") != 0 ? HAVE_ITEM_COUNT : HAVE_ITEM_COUNT_SMALL;
        return true;
    case ITEM_KIND_BADGE_JUMP:
    case ITEM_KIND_BADGE_HAMMER:
    case ITEM_KIND_BADGE_COMMAND:
    case ITEM_KIND_BADGE_PARAM:
    case ITEM_KIND_BADGE_STATUS:
    case ITEM_KIND_BADGE_OTHER:
        list.items = pouch->haveBadges;
        list.equipped = pouch->equipBadges;
        list.isNew = pouch->newBadge;
        list.count = BADGE_COUNT;
        return true;
    }
    return false;
}

/** The data of the letter called `name`, or null. */
inline const wld::fld::data::UIMailData* FindMailData(const char* name) {
    if (name == nullptr) {
        return nullptr;
    }
    fs::ElfFile* file = g_Wld->m_UiData.getAs<wld::res::ResElf>()->m_File;
    if (file == nullptr) {
        return nullptr;
    }
    const wld::fld::data::UIMailData* data =
        static_cast<const wld::fld::data::UIMailData*>(file->getSymbol("wld::fld::data::s_UIMailData"));
    if (data == nullptr) {
        return nullptr;
    }
    for (; data->name != nullptr; data++) {
        if (std::strcmp(data->name, name) == 0) {
            return data;
        }
    }
    return nullptr;
}

}  // namespace

// The comparisons sortItems gives to qqsort; `a` and `b` are the std::strings of two items.

/** Sorts items by the place of their names in the language's sort table. */
s32 CompareSortIndex(const void* a, const void* b) {
    u32 indexA = GetSortIndex(*static_cast<const std::string*>(a));
    u32 indexB = GetSortIndex(*static_cast<const std::string*>(b));
    if (indexA > indexB) {
        return 1;
    }
    return -(indexA < indexB);
}

/** Sorts items by the place of their names in the language's sort table, backwards. */
s32 CompareSortIndexReverse(const void* a, const void* b) {
    u32 indexA = GetSortIndex(*static_cast<const std::string*>(a));
    u32 indexB = GetSortIndex(*static_cast<const std::string*>(b));
    if (indexA > indexB) {
        return -1;
    }
    return indexA < indexB;
}

/** Sorts items by the name the player sees. */
s32 CompareName(const void* a, const void* b) {
    char nameA[0x80];
    char nameB[0x80];
    GetItemName(nameA, sizeof(nameA), *static_cast<const std::string*>(a));
    GetItemName(nameB, sizeof(nameB), *static_cast<const std::string*>(b));
    return std::strcmp(nameA, nameB);
}

/** Sorts items by the name the player sees, backwards. */
s32 CompareNameReverse(const void* a, const void* b) {
    char nameA[0x80];
    char nameB[0x80];
    GetItemName(nameA, sizeof(nameA), *static_cast<const std::string*>(a));
    GetItemName(nameB, sizeof(nameB), *static_cast<const std::string*>(b));
    return std::strcmp(nameB, nameA);
}

/** Sorts items by the order of their kinds. */
s32 CompareKind(const void* a, const void* b) {
    const ItemData* dataA = GetData(static_cast<const std::string*>(a)->c_str());
    const ItemData* dataB = GetData(static_cast<const std::string*>(b)->c_str());
    if (dataA->kindOrder > dataB->kindOrder) {
        return 1;
    }
    return -(dataA->kindOrder < dataB->kindOrder);
}

/** Sorts items by the order of their kinds, backwards. */
s32 CompareKindReverse(const void* a, const void* b) {
    const ItemData* dataA = GetData(static_cast<const std::string*>(a)->c_str());
    const ItemData* dataB = GetData(static_cast<const std::string*>(b)->c_str());
    if (dataA->kindOrder < dataB->kindOrder) {
        return 1;
    }
    return -(dataA->kindOrder > dataB->kindOrder);
}

/** How many partners joined the party and are not away. */
s32 PouchData::getPartyCount() {
    s32 count = 0;
    for (s32 id = 1; id < PARTY_COUNT; id++) {
        if (party[id].joined) {
            count += !party[id].away;
        }
    }
    return count;
}

/** How many of item `id` the pouch holds. */
s32 PouchData::checkItem(const char* id) {
    const ItemData* data = GetData(id);
    s32 count = 0;
    if (data == nullptr) {
        return count;
    }
    switch (data->kind) {
    case ITEM_KIND_KEY_NORMAL:
    case ITEM_KIND_KEY_KEY:
    case ITEM_KIND_KEY_STAGE:
    case ITEM_KIND_KEY_STARSTONE:
        for (s32 i = 0; i < KEY_ITEM_COUNT; i++) {
            if (keyItems[i] == id) {
                count++;
            }
        }
        break;
    case ITEM_KIND_USE_NORMAL:
    case ITEM_KIND_USE_ATTACK:
    case ITEM_KIND_USE_DEFENCE:
    case ITEM_KIND_USE_SUPPORT:
    case ITEM_KIND_USE_RECOVERY:
    case ITEM_KIND_USE_OTHER:
    case ITEM_KIND_USE_COOK:
        for (s32 i = 0; i < HAVE_ITEM_COUNT; i++) {
            if (haveItems[i] == id) {
                count++;
            }
        }
        break;
    case ITEM_KIND_BADGE_JUMP:
    case ITEM_KIND_BADGE_HAMMER:
    case ITEM_KIND_BADGE_COMMAND:
    case ITEM_KIND_BADGE_PARAM:
    case ITEM_KIND_BADGE_STATUS:
    case ITEM_KIND_BADGE_OTHER:
        for (s32 i = 0; i < BADGE_COUNT; i++) {
            if (haveBadges[i] == id) {
                count++;
            }
        }
        break;
    }
    return count;
}

/** The label `label` in UTF-8 into `name` (0x80 bytes); empty without a label. */
static inline void CopyLabelUtf8(msg::Manager* manager, char* name, const char* label) {
    u16 text[0x400];
    if (label != nullptr) {
        manager->copyLabelText(text, sizeof(text), label, false, true, false);
        nn::util::ConvertStringUtf16NativeToUtf8(name, 0x80, text);
    } else {
        name[0] = '\0';
    }
}

/** The name of the badge `data` in UTF-8 into `name` (0x80 bytes); empty without a label. */
inline void CopyBadgeName(char* name, const ItemData* data) {
    CopyLabelUtf8(msg::g_Manager, name, data->labelName);
}

/**
 * Sorts the items, the important things or the badges by name, kind or (badges) BP, `type` is a POUCH_SORT_* number.
 * Empty slots go to the end; a badge keeps its equipped state and its new mark.
 */
void PouchData::sortItems(s32 type) {
    PouchData* pouch = g_PouchData;
    bool sortTable = IsSortTableLanguage();
    if (type == POUCH_SORT_ITEM_AIUEO || type == POUCH_SORT_ITEM_KIND ||
        type == POUCH_SORT_ITEM_AIUEO + POUCH_SORT_REVERSE || type == POUCH_SORT_ITEM_KIND + POUCH_SORT_REVERSE) {
        std::string items[HAVE_ITEM_COUNT];
        s32 count = 0;
        for (s32 i = 0; i < HAVE_ITEM_COUNT; i++) {
            if (pouch->haveItems[i] != ITEM_NULL) {
                items[count++] = pouch->haveItems[i];
            }
        }
        for (s32 i = count; i < HAVE_ITEM_COUNT; i++) {
            items[i] = ITEM_NULL;
        }
        switch (type) {
        case POUCH_SORT_ITEM_AIUEO:
            if (sortTable) {
                qqsort(items, count, sizeof(items[0]), CompareSortIndex);
            } else {
                qqsort(items, count, sizeof(items[0]), CompareName);
            }
            break;
        case POUCH_SORT_ITEM_KIND:
            qqsort(items, count, sizeof(items[0]), CompareKind);
            break;
        case POUCH_SORT_ITEM_AIUEO + POUCH_SORT_REVERSE:
            if (sortTable) {
                qqsort(items, count, sizeof(items[0]), CompareSortIndexReverse);
            } else {
                qqsort(items, count, sizeof(items[0]), CompareNameReverse);
            }
            break;
        case POUCH_SORT_ITEM_KIND + POUCH_SORT_REVERSE:
            qqsort(items, count, sizeof(items[0]), CompareKindReverse);
            break;
        }
        for (s32 i = 0; i < HAVE_ITEM_COUNT; i++) {
            pouch->haveItems[i] = items[i];
        }
    }
    if (type == POUCH_SORT_KEY_AIUEO || type == POUCH_SORT_KEY_KIND ||
        type == POUCH_SORT_KEY_AIUEO + POUCH_SORT_REVERSE || type == POUCH_SORT_KEY_KIND + POUCH_SORT_REVERSE) {
        std::string items[KEY_ITEM_COUNT];
        s32 count = 0;
        for (s32 i = 0; i < KEY_ITEM_COUNT; i++) {
            if (pouch->keyItems[i] != ITEM_NULL) {
                items[count++] = pouch->keyItems[i];
            }
        }
        for (s32 i = count; i < KEY_ITEM_COUNT; i++) {
            items[i] = ITEM_NULL;
        }
        switch (type) {
        case POUCH_SORT_KEY_AIUEO:
            if (sortTable) {
                qqsort(items, count, sizeof(items[0]), CompareSortIndex);
            } else {
                qqsort(items, count, sizeof(items[0]), CompareName);
            }
            break;
        case POUCH_SORT_KEY_KIND:
            qqsort(items, count, sizeof(items[0]), CompareKind);
            break;
        case POUCH_SORT_KEY_AIUEO + POUCH_SORT_REVERSE:
            if (sortTable) {
                qqsort(items, count, sizeof(items[0]), CompareSortIndexReverse);
            } else {
                qqsort(items, count, sizeof(items[0]), CompareNameReverse);
            }
            break;
        case POUCH_SORT_KEY_KIND + POUCH_SORT_REVERSE:
            qqsort(items, count, sizeof(items[0]), CompareKindReverse);
            break;
        }
        for (s32 i = 0; i < KEY_ITEM_COUNT; i++) {
            pouch->keyItems[i] = items[i];
        }
    }
    if (type == POUCH_SORT_BADGE_AIUEO || type == POUCH_SORT_BADGE_KIND || type == POUCH_SORT_BADGE_BP ||
        type == POUCH_SORT_BADGE_AIUEO + POUCH_SORT_REVERSE || type == POUCH_SORT_BADGE_KIND + POUCH_SORT_REVERSE ||
        type == POUCH_SORT_BADGE_BP + POUCH_SORT_REVERSE) {
        std::string badges[BADGE_COUNT];
        std::string equipped[BADGE_COUNT];
        bool isNew[BADGE_COUNT];
        s32 count = 0;
        for (s32 i = 0; i < BADGE_COUNT; i++) {
            if (pouch->haveBadges[i] != ITEM_NULL) {
                badges[count] = pouch->haveBadges[i];
                equipped[count] = pouch->equipBadges[i];
                isNew[count] = pouch->newBadge[i];
                count++;
            }
        }
        for (s32 i = count; i < BADGE_COUNT; i++) {
            badges[i] = ITEM_NULL;
            equipped[i] = ITEM_NULL;
            isNew[i] = false;
        }
        // An exchange sort, which keeps each badge's equipped entry and new mark with it.
        for (s32 i = 0; i < count - 1; i++) {
            for (s32 j = i + 1; j < count; j++) {
                std::string a = badges[i];
                std::string b = badges[j];
                const ItemData* dataA = GetData(a.c_str());
                const ItemData* dataB = GetData(b.c_str());
                char nameA[0x80];
                char nameB[0x80];
                CopyBadgeName(nameA, dataA);
                CopyBadgeName(nameB, dataB);
                u16 indexA = 0;
                u16 indexB = 0;
                if (sortTable) {
                    indexA = msg::g_Manager->getSortIndex(dataA->labelName);
                    indexB = msg::g_Manager->getSortIndex(dataB->labelName);
                }
                // The BP costs are read before the order is chosen.
                s32 bpA = dataA->needBp;
                s32 bpB = dataB->needBp;
                bool swap = false;
                switch (type) {
                case POUCH_SORT_BADGE_AIUEO:
                    if (sortTable ? indexA > indexB : std::strcmp(nameA, nameB) > 0) {
                        swap = true;
                    }
                    break;
                case POUCH_SORT_BADGE_KIND:
                    swap = dataA->kindOrder > dataB->kindOrder;
                    break;
                case POUCH_SORT_BADGE_BP:
                    if (bpA > bpB) {
                        swap = true;
                    } else if (bpA == bpB) {
                        swap = dataA->kindOrder > dataB->kindOrder;
                    }
                    break;
                case POUCH_SORT_BADGE_AIUEO + POUCH_SORT_REVERSE:
                    if (sortTable) {
                        swap = indexA < indexB;
                    } else {
                        swap = std::strcmp(nameA, nameB) < 0;
                    }
                    break;
                case POUCH_SORT_BADGE_KIND + POUCH_SORT_REVERSE:
                    swap = dataA->kindOrder < dataB->kindOrder;
                    break;
                case POUCH_SORT_BADGE_BP + POUCH_SORT_REVERSE:
                    if (bpA < bpB) {
                        swap = true;
                    } else if (bpA == bpB) {
                        swap = dataA->kindOrder < dataB->kindOrder;
                    }
                    break;
                }
                if (swap) {
                    std::string temp;
                    temp = badges[i];
                    badges[i] = badges[j];
                    badges[j] = temp;
                    temp = equipped[i];
                    equipped[i] = equipped[j];
                    equipped[j] = temp;
                    bool flag = isNew[i];
                    isNew[i] = isNew[j];
                    isNew[j] = flag;
                }
            }
        }
        for (s32 i = 0; i < BADGE_COUNT; i++) {
            pouch->haveBadges[i] = badges[i];
            pouch->equipBadges[i] = equipped[i];
            pouch->newBadge[i] = isNew[i];
        }
    }
}

/** How many of the usable item slots are empty. */
s32 PouchData::getEmptyHaveItemCount() {
    s32 slots = checkItem("ITEM_KEY_POUCH") != 0 ? HAVE_ITEM_COUNT : HAVE_ITEM_COUNT_SMALL;
    s32 count = 0;
    for (s32 i = 0; i < slots; i++) {
        if (haveItems[i] == ITEM_NULL) {
            count++;
        }
    }
    return count;
}

/**
 * Puts item `id` at the top of its list of the pouch in use, moving the others down; fails when the list
 * is full or the item is not kept in one.
 */
bool AddItem(const char* id) {
    ItemList list;
    if (!GetItemList(id, list)) {
        return false;
    }
    for (s32 i = list.count - 1; i >= 0; i--) {
        if (list.items[i] == ITEM_NULL) {
            for (; i > 0; i--) {
                list.items[i] = list.items[i - 1];
                if (list.equipped != nullptr) {
                    list.equipped[i] = list.equipped[i - 1];
                }
                if (list.isNew != nullptr) {
                    list.isNew[i] = list.isNew[i - 1];
                }
            }
            list.items[0] = id;
            if (list.equipped != nullptr) {
                list.equipped[0] = ITEM_NULL;
            }
            if (list.isNew != nullptr) {
                list.isNew[0] = true;
            }
            return true;
        }
    }
    return false;
}

/** Whether the list of item `id` in the pouch in use has an empty slot. */
bool HasItemRoom(const char* id) {
    ItemList list;
    if (!GetItemList(id, list)) {
        return false;
    }
    for (s32 i = list.count - 1; i >= 0; i--) {
        if (list.items[i] == ITEM_NULL) {
            return true;
        }
    }
    return false;
}

/**
 * Picks up item `id`: coins, hearts, flowers, star pieces and the like add to their counts, the boots
 * and hammers raise their levels, a new badge sets its "GSWF_" flag; the others go in their list. False
 * when the list is full.
 */
bool PouchData::getItem(const char* id) {
    s32 kind = GetData(id)->kind;
    if (std::strcmp(id, "ITEM_USE_COIN") == 0 || std::strcmp(id, "ITEM_USE_COIN_LONG") == 0 ||
        std::strcmp(id, "ITEM_IMM_COIN") == 0) {
        if (coin == COIN_MAX) {
            g_CoinOverflow = true;
        }
        coin = std::min<s16>(std::max<s16>(coin + 1, 0), COIN_MAX);
        return true;
    }
    if (std::strcmp(id, "ITEM_USE_COIN_KPA") == 0 || std::strcmp(id, "ITEM_IMM_COIN_KPA") == 0 ||
        std::strcmp(id, "ITEM_USE_COIN_EVT") == 0 || std::strcmp(id, "ITEM_USE_MONTE") == 0 ||
        std::strcmp(id, "ITEM_USE_MONTE_S") == 0 || std::strcmp(id, "ITEM_USE_MONTE_L") == 0) {
        return true;
    }
    if (std::strcmp(id, "ITEM_USE_HEART") == 0) {
        s32 follower = followingParty;
        hp = std::min<s16>(hp + 1, maxHp);
        if (follower != 0) {
            PouchParty& member = party[follower];
            member.hp = std::min<s16>(member.hp + 1, member.maxHp);
        }
        return true;
    }
    if (std::strcmp(id, "ITEM_USE_FLOWER") == 0) {
        fp = std::min<s16>(fp + 1, maxFp);
        return true;
    }
    if (std::strcmp(id, "ITEM_USE_STARPIECE") == 0) {
        starPiece++;
        return true;
    }
    if (std::strcmp(id, "ITEM_KEY_POWERUP") == 0) {
        superCoin++;
        return true;
    }
    if (std::strcmp(id, "ITEM_KEY_BOOTS_LV1") == 0) {
        bootsLv = 1;
    } else if (std::strcmp(id, "ITEM_KEY_BOOTS_LV2") == 0) {
        bootsLv = 2;
    } else if (std::strcmp(id, "ITEM_KEY_BELLOWS") == 0) {
        bootsLv = 3;
    } else if (std::strcmp(id, "ITEM_KEY_HAMMER_LV1") == 0) {
        hammerLv = 1;
    } else if (std::strcmp(id, "ITEM_KEY_KAITEN_HAMMER") == 0) {
        hammerLv = 2;
    } else if (std::strcmp(id, "ITEM_KEY_HAMMER_LV3") == 0) {
        hammerLv = 3;
    } else if (std::strcmp(id, "ITEM_KEY_POWER_UP_MEAT") == 0) {
        return true;
    } else if (kind >= ITEM_KIND_BADGE_JUMP && kind <= ITEM_KIND_BADGE_OTHER) {
        g_Switch->setGswf(("GSWF_" + std::string(id)).c_str(), true);
    }
    return AddItem(id);
}

/**
 * Whether item `id` can be picked up: coins, hearts, flowers and the like always can, the others when
 * their list has an empty slot.
 */
bool PouchData::canGetItem(const char* id) {
    GetData(id);
    if (std::strcmp(id, "ITEM_USE_COIN") == 0 || std::strcmp(id, "ITEM_USE_COIN_LONG") == 0 ||
        std::strcmp(id, "ITEM_IMM_COIN") == 0 || std::strcmp(id, "ITEM_USE_COIN_EVT") == 0 ||
        std::strcmp(id, "ITEM_USE_COIN_KPA") == 0 || std::strcmp(id, "ITEM_IMM_COIN_KPA") == 0 ||
        std::strcmp(id, "ITEM_USE_MONTE") == 0 || std::strcmp(id, "ITEM_USE_MONTE_S") == 0 ||
        std::strcmp(id, "ITEM_USE_MONTE_L") == 0 || std::strcmp(id, "ITEM_USE_HEART") == 0 ||
        std::strcmp(id, "ITEM_USE_FLOWER") == 0 || std::strcmp(id, "ITEM_USE_STARPIECE") == 0 ||
        std::strcmp(id, "ITEM_KEY_POWERUP") == 0) {
        return true;
    }
    return HasItemRoom(id);
}

/** Takes the first `id` out of its list and closes the gap. False when Mario has none. */
bool PouchData::removeItem(const char* id) {
    ItemList list;
    if (!GetItemList(id, list)) {
        return false;
    }
    s32 i;
    for (i = 0; i < list.count; i++) {
        if (list.items[i] == id) {
            break;
        }
    }
    if (i >= list.count) {
        return false;
    }
    list.items[i] = ITEM_NULL;
    if (list.equipped != nullptr) {
        list.equipped[i] = ITEM_NULL;
    }
    if (list.isNew != nullptr) {
        list.isNew[i] = false;
    }
    for (; i < list.count - 1; i++) {
        list.items[i] = list.items[i + 1];
        list.items[i + 1] = ITEM_NULL;
        if (list.equipped != nullptr) {
            list.equipped[i] = list.equipped[i + 1];
            list.equipped[i + 1] = ITEM_NULL;
        }
        if (list.isNew != nullptr) {
            list.isNew[i] = list.isNew[i + 1];
            list.isNew[i + 1] = false;
        }
    }
    return true;
}

/** Takes one `id` out of its list and closes the gap; a badge that is not worn goes first. False when there is none. */
bool PouchData::removeItemNoEq(const char* id) {
    ItemList list;
    if (!GetItemList(id, list)) {
        return false;
    }
    s32 equippedIndex = -1;
    for (s32 i = 0; i < list.count; i++) {
        if (list.items[i] == id) {
            if (list.equipped == nullptr || list.equipped[i] == ITEM_NULL) {
                list.items[i] = ITEM_NULL;
                if (list.equipped != nullptr) {
                    list.equipped[i] = ITEM_NULL;
                }
                if (list.isNew != nullptr) {
                    list.isNew[i] = false;
                }
                for (; i < list.count - 1; i++) {
                    list.items[i] = list.items[i + 1];
                    list.items[i + 1] = ITEM_NULL;
                    if (list.equipped != nullptr) {
                        list.equipped[i] = list.equipped[i + 1];
                        list.equipped[i + 1] = ITEM_NULL;
                    }
                    if (list.isNew != nullptr) {
                        list.isNew[i] = list.isNew[i + 1];
                        list.isNew[i + 1] = false;
                    }
                }
                return true;
            }
            if (equippedIndex == -1) {
                equippedIndex = i;
            }
        }
    }
    if (equippedIndex == -1) {
        return false;
    }
    list.items[equippedIndex] = ITEM_NULL;
    if (list.equipped != nullptr) {
        list.equipped[equippedIndex] = ITEM_NULL;
    }
    if (list.isNew != nullptr) {
        list.isNew[equippedIndex] = false;
    }
    for (; equippedIndex < list.count - 1; equippedIndex++) {
        list.items[equippedIndex] = list.items[equippedIndex + 1];
        list.items[equippedIndex + 1] = ITEM_NULL;
        if (list.equipped != nullptr) {
            list.equipped[equippedIndex] = list.equipped[equippedIndex + 1];
            list.equipped[equippedIndex + 1] = ITEM_NULL;
        }
        if (list.isNew != nullptr) {
            list.isNew[equippedIndex] = list.isNew[equippedIndex + 1];
            list.isNew[equippedIndex + 1] = false;
        }
    }
    return true;
}

/** Takes the item in slot `index` out of its list and closes the gap. False when that isn't `id`. */
bool PouchData::removeItemIndex(const char* id, s32 index) {
    ItemList list;
    if (!GetItemList(id, list)) {
        return false;
    }
    if (list.items[index] != id) {
        return false;
    }
    bool removed = false;
    for (s32 i = index; i < list.count; i++) {
        if (list.items[i] == id) {
            list.items[i] = ITEM_NULL;
            if (list.equipped != nullptr) {
                list.equipped[i] = ITEM_NULL;
            }
            if (list.isNew != nullptr) {
                list.isNew[i] = false;
            }
            for (; i < list.count - 1; i++) {
                list.items[i] = list.items[i + 1];
                list.items[i + 1] = ITEM_NULL;
                if (list.equipped != nullptr) {
                    list.equipped[i] = list.equipped[i + 1];
                    list.equipped[i + 1] = ITEM_NULL;
                }
                if (list.isNew != nullptr) {
                    list.isNew[i] = list.isNew[i + 1];
                    list.isNew[i + 1] = false;
                }
            }
            removed = true;
            break;
        }
    }
    return removed;
}

/** Takes the item in slot `index` out of the storage and closes the gap. False when that isn't `id`. */
bool PouchData::removeKeepItemIndex(const char* id, s32 index) {
    if (keepItems[index] != id) {
        return false;
    }
    bool removed = false;
    for (s32 i = index; i < KEEP_ITEM_COUNT; i++) {
        if (keepItems[i] == id) {
            keepItems[i] = ITEM_NULL;
            for (; i < KEEP_ITEM_COUNT - 1; i++) {
                keepItems[i] = keepItems[i + 1];
                keepItems[i + 1] = ITEM_NULL;
            }
            removed = true;
            break;
        }
    }
    return removed;
}

/** Takes one `id` out of the stored items and closes the gap. */
bool PouchData::removeKeepItem(const char* id) {
    for (s32 i = 0; i < KEEP_ITEM_COUNT; i++) {
        if (keepItems[i] == id) {
            keepItems[i] = ITEM_NULL;
            for (; i < KEEP_ITEM_COUNT - 1; i++) {
                keepItems[i] = keepItems[i + 1];
                keepItems[i + 1] = ITEM_NULL;
            }
            return true;
        }
    }
    return false;
}

/** The slot of mail `id` among the letters received, or -1. */
s32 PouchData::findMail(const std::string& id) {
    for (s32 i = 0; i < MAIL_COUNT; i++) {
        if (mails[i] == id) {
            return i;
        }
    }
    return -1;
}

/** Marks mail `id` as opened and seen. */
void PouchData::openMail(const std::string& id) {
    s32 index = findMail(id);
    if (index >= 0) {
        mailOpen[index] = true;
    }
    lookMail(id);
}

/** Marks mail `id` as seen. */
void PouchData::lookMail(const std::string& id) {
    if (isMailLook(id)) {
        return;
    }
    s32 index = findMail(id);
    if (index >= 0) {
        mailLook[index] = true;
    }
}

/** Whether the mail `id` has been looked at in the list. */
bool PouchData::isMailLook(const std::string& id) {
    s32 index = findMail(id);
    if (index < 0) {
        return false;
    }
    return mailLook[index];
}

/** Whether the mail `id` has come and has been opened (MAIL_*). */
s32 PouchData::getMailState(const std::string& id) {
    if (FindMailData(id.c_str()) == nullptr) {
        return MAIL_NONE;
    }
    s32 index = findMail(id);
    if (index < 0) {
        return MAIL_NONE;
    }
    return mailOpen[index] ? MAIL_OPENED : MAIL_RECEIVED;
}

/** How many of badge `id` are equipped. */
s32 PouchData::equipCheckBadge(const char* id) {
    s32 count = 0;
    for (s32 i = 0; i < BADGE_COUNT; i++) {
        if (equipBadges[i] == id) {
            count++;
        }
    }
    return count;
}

/** Equips the badge in slot `index` of haveBadges; false when the slot is empty. */
bool PouchData::equipBadgeIndex(s32 index) {
    if (haveBadges[index] == ITEM_NULL) {
        return false;
    }
    equipBadges[index] = haveBadges[index];
    return true;
}

/** Takes off the badge at place `index`. False when none is worn there. */
bool PouchData::unequipBadgeIndex(s32 index) {
    if (equipBadges[index] == ITEM_NULL) {
        return false;
    }
    equipBadges[index] = ITEM_NULL;
    return true;
}

/** Equips the first badge `id`; false when Mario has none. */
bool PouchData::equipBadge(const char* id) {
    for (s32 i = 0; i < BADGE_COUNT; i++) {
        if (haveBadges[i] == id) {
            equipBadgeIndex(i);
            return true;
        }
    }
    return false;
}

/** Takes off the first badge `id` that is worn. False when there is none. */
bool PouchData::unequipBadge(const char* id) {
    for (s32 i = 0; i < BADGE_COUNT; i++) {
        if (equipBadges[i] == id) {
            unequipBadgeIndex(i);
            return true;
        }
    }
    return false;
}

// FAKE: the original also has getHammerLv as a function of its own; this use of its address makes the compiler write it.
__attribute__((used)) static s32 (PouchData::* const sKeepGetHammerLv)() = &PouchData::getHammerLv;

/**
 * Works out what follows from the badges Mario wears: his largest HP and FP (5 more for each HP Plus and FP Plus), to
 * which HP and FP are lowered, and the badge points left.
 */
void PouchData::reviseMarioParam() {
    maxHp = maxHpBase;
    maxFp = maxFpBase;
    for (s32 i = 0; i < BADGE_COUNT; i++) {
        std::string badge = equipBadges[i];
        if (badge == ITEM_NULL) {
            continue;
        }
        if (badge == "ITEM_BADGE_HEART_FUERU") {
            maxHp += 5;
        } else if (badge == "ITEM_BADGE_FLOWER_FUERU") {
            maxFp += 5;
        }
    }
    if (hp > maxHp) {
        hp = maxHp;
    }
    if (fp > maxFp) {
        fp = maxFp;
    }
    unallocatedBp = maxBp;
    for (s32 i = 0; i < BADGE_COUNT; i++) {
        std::string badge = equipBadges[i];
        if (badge != ITEM_NULL) {
            unallocatedBp -= GetData(badge.c_str())->needBp;
        }
    }
}

/**
 * Works out the largest HP of every partner from its rank and the HP Plus P badges, and lowers its HP to
 * it.
 */
void PouchData::revisePartyParam() {
    s32 count = equipCheckBadge("ITEM_BADGE_HEART_FUERU_P");
    for (s32 id = 1; id < PARTY_COUNT; id++) {
        PouchParty& member = party[id];
        s32 base = s_PartyMaxHp[id][member.lv];
        member.maxHpBase = base;
        s32 newMaxHp = count * 5 + base;
        // FAKE: an empty asm without effect, so that the compiler doesn't work out the comparison below ahead.
        FAKE_VALUE(newMaxHp);
        member.maxHp = newMaxHp;
        if (member.hp > static_cast<s16>(newMaxHp)) {
            member.hp = newMaxHp;
        }
    }
}

/** How many badges the pouch holds. */
s32 PouchData::getHaveBadgeCount() {
    s32 count = 0;
    for (s32 i = 0; i < BADGE_COUNT; i++) {
        if (haveBadges[i] != ITEM_NULL) {
            count++;
        }
    }
    return count;
}

/** The number (PARTY_*) of the partner called `name`, 0 when there is none. */
s32 GetPartyId(const char* name) {
    for (s32 i = 0; i < PARTY_COUNT; i++) {
        if (std::strcmp(s_PartyNames[i], name) == 0) {
            return i;
        }
    }
    return 0;
}

/** The number (8 to 20) of the guest `name`, who follows Mario for a while (a script's EXPARTY_*); 0 when unknown. */
s32 GetExPartyId(const char* name) {
    for (s32 i = 0; i < EX_PARTY_COUNT; i++) {
        if (std::strcmp(s_ExPartyNames[i], name) == 0) {
            return PARTY_COUNT + i;
        }
    }
    return 0;
}

/** The message label of partner `id`'s name (the Yoshi's from getYoshiName). */
// FAKE: noinline: the original's party::GetPartyNameLabel calls it.
__attribute__((noinline)) const char* PouchData::getPartyName(s32 id) {
    if ((u32)id >= PARTY_COUNT) {
        return "不明";
    }
    if (id == PARTY_YOSHI) {
        return YoshiNameLabel(*this);
    }
    return s_PartyLabels[id];
}

/** The message label of the Yoshi's name: the one it was given when it can be shown, else the default. */
// FAKE: noinline: the original's pouch::GetYoshiName calls it.
__attribute__((noinline)) const char* PouchData::getYoshiName() {
    return YoshiNameLabel(*this);
}

/** The Yoshi's name as text, or the default name's text. */
const char* PouchData::getYoshiNameText() {
    u16 text[0x400];
    return GetYoshiNameText(*this, text);
}

/**
 * Names the Yoshi (the default name when `name` is blank); `registerFont` has the fonts prepare its
 * characters.
 */
void PouchData::setYoshiName(const char* name, bool registerFont) {
    u16 text[0x400];
    nn::util::ConvertStringUtf8ToUtf16Native(text, 0x80, name);
    bool blank = true;
    for (s32 i = 0; i < 0x80; i++) {
        if (text[i] == u' ' || text[i] == 0x3000) {
            continue;
        }
        if (text[i] != 0) {
            blank = false;
        }
        break;
    }
    if (blank) {
        std::strcpy(yoshiName, GetDefaultYoshiName(text));
    } else {
        std::strcpy(yoshiName, name);
    }
    if (registerFont) {
        font::g_Manager->registerText(GetYoshiNameText(*this, text), -1);
    }
}

/** Whether the W Emblem is equipped. */
bool PouchData::isWEmblemEquipped() {
    return equipCheckBadge("ITEM_BADGE_SUPER_EMBLEM_W") > 0;
}

/** Whether Mario wears both the L and the W Emblem. */
bool PouchData::isLWEmblemEquipped() {
    return equipCheckBadge("ITEM_BADGE_SUPER_EMBLEM_L") > 0 && equipCheckBadge("ITEM_BADGE_SUPER_EMBLEM_W") > 0;
}

/**
 * Whether Mario walks slowly: the Slow Go badge is equipped, Mario is playing and no lecture or minigame
 * is running.
 */
bool PouchData::isSlowGo() {
    if (side != SIDE_MARIO) {
        return false;
    }
    if (wld::fld::player::g_Manager != nullptr && wld::fld::player::GetMario() != nullptr) {
        if (wld::fld::player::GetMario()->m_LectureMode) {
            return false;
        }
        if (wld::fld::player::GetMario()->m_MinigameMode) {
            return false;
        }
    }
    return equipCheckBadge("ITEM_BADGE_NORONORO_ARUUKU") != 0;
}

/** Whether every picture of gallery group `group` is open. */
bool PouchData::isGalleryArtAllOpen(s32 group) {
    s32 count = wld::fld::data::GetGalleryArtCount(group);
    if (count < 1) {
        return true;
    }
    const bool* open = &galleryArtOpen[group * GALLERY_GROUP_SIZE];
    for (s32 i = 0; i < count; i++) {
        if (!open[i]) {
            return false;
        }
    }
    return true;
}

/** Only the followers, the settings and the blink time get values here; initGame sets the rest. */
PouchData::PouchData() : followingParty(0), exParty(0), followerPartyId(0) {
    statusBlinkTime = 60;
}

PouchData::~PouchData() = default;

// FAKE: the member-wise copy written out, with some members copied as words: the default copy is the same but
// for the order of the words within three groups.
PouchData& PouchData::operator=(const PouchData& other) {
    u64 g0, g1;
    std::memcpy(&g0, other.gswEvent, 8);
    std::memcpy(&g1, other.gswEvent + 8, 8);
    version = other.version;
    std::memcpy(gswEvent, &g0, 8);
    std::memcpy(gswEvent + 8, &g1, 8);
    PouchStatus::operator=(other);
    const u64* srcP = reinterpret_cast<const u64*>(other.party);
    u64* dstP = reinterpret_cast<u64*>(party);
    u64 p12 = srcP[12];
    u64 p13 = srcP[13];
    u32 p14 = *reinterpret_cast<const u32*>(reinterpret_cast<uintptr_t>(&other) + offsetof(PouchData, koopaWork) + 4);
    u64 p11 = srcP[11];
    *reinterpret_cast<u32*>(reinterpret_cast<uintptr_t>(this) + offsetof(PouchData, koopaWork) + 4) = p14;
    u64 p2 = srcP[2];
    u64 p1 = srcP[1];
    u64 p0 = srcP[0];
    dstP[0] = p0;
    dstP[1] = p1;
    dstP[2] = p2;
    u64 p4 = srcP[4];
    u64 p5 = srcP[5];
    u64 p6 = srcP[6];
    u64 p3 = srcP[3];
    dstP[3] = p3;
    dstP[6] = p6;
    dstP[5] = p5;
    dstP[4] = p4;
    u64 p8 = srcP[8];
    u64 p9 = srcP[9];
    u64 p10 = srcP[10];
    u64 p7 = srcP[7];
    dstP[11] = p11;
    dstP[13] = p13;
    dstP[12] = p12;
    dstP[9] = p9;
    dstP[7] = p7;
    dstP[10] = p10;
    dstP[8] = p8;
    stageName.operator=(other.stageName);
    courseName.operator=(other.courseName);
    mapName.operator=(other.mapName);
    beroName.operator=(other.beroName);
    std::memcpy(&side, &other.side, 0x98);
    deathInfo.operator=(other.deathInfo);
    nextFadeInfo.name.operator=(other.nextFadeInfo.name);
    nextFadeInfo.msec = other.nextFadeInfo.msec;
    config.operator=(other.config);
    std::memcpy(&year, &other.year, 0x9d);
    boundingShapes.operator=(other.boundingShapes);
    std::memcpy(&playTime, &other.playTime, 0xdc);
    encount.entry = other.encount.entry;
    encount.battleInfo.reserved_0 = other.encount.battleInfo.reserved_0;
    encount.battleInfo.m_PartyKind.operator=(other.encount.battleInfo.m_PartyKind);
    std::memcpy(&encount.battleInfo.m_FirstAttack, &other.encount.battleInfo.m_FirstAttack, 0x10);
    encount.battleInfo.m_BattleSetData.operator=(other.encount.battleInfo.m_BattleSetData);
    u64 params, rule, result;
    std::memcpy(&params, &other.encount.battleInfo.m_RuleParam, 8);
    std::memcpy(&rule, &other.encount.battleInfo.m_ArenaMatch, 8);
    std::memcpy(&result, &other.encount.battleInfo.m_Result, 8);
    std::memcpy(&encount.battleInfo.m_Result, &result, 8);
    std::memcpy(&encount.battleInfo.m_ArenaMatch, &rule, 8);
    std::memcpy(&encount.battleInfo.m_RuleParam, &params, 8);
    encount.battleInfo.m_StageModelName.operator=(other.encount.battleInfo.m_StageModelName);
    encount.battleInfo.m_SubStageModelName.operator=(other.encount.battleInfo.m_SubStageModelName);
    encount.battleInfo.m_EndPartyKind = other.encount.battleInfo.m_EndPartyKind;
    encount.flags = other.encount.flags;
    badgeShopWork.operator=(other.badgeShopWork);
    yuugijouWork.operator=(other.yuugijouWork);
    const u64* srcJ = reinterpret_cast<const u64*>(&other.johoyaSaveData);
    u64* dstJ = reinterpret_cast<u64*>(&johoyaSaveData);
    s32 gobj = *reinterpret_cast<const s32*>(reinterpret_cast<uintptr_t>(&other) + offsetof(PouchData, gobjItemCount));
    u64 j3 = srcJ[3];
    u64 j4 = srcJ[4];
    u64 j2 = srcJ[2];
    *reinterpret_cast<s32*>(reinterpret_cast<uintptr_t>(this) + offsetof(PouchData, gobjItemCount)) = gobj;
    u64 j1 = srcJ[1];
    u64 j0 = srcJ[0];
    dstJ[2] = j2;
    dstJ[4] = j4;
    dstJ[3] = j3;
    dstJ[0] = j0;
    dstJ[1] = j1;
    return *this;
}

// FAKE: noinline: the original's PouchData destructor calls it.
__attribute__((noinline)) PouchStatus::~PouchStatus() = default;

// FAKE: noinline: the original's PouchData::operator= calls it.
__attribute__((noinline)) PouchStatus& PouchStatus::operator=(const PouchStatus& other) = default;

PouchData::YuugijouWork::~YuugijouWork() = default;

// FAKE: noinline: the original's PouchData::operator= calls it.
__attribute__((noinline)) PouchData::YuugijouWork& PouchData::YuugijouWork::operator=(const YuugijouWork& other) = default;

/** Clears the Pianta tokens (the "monte" fields) and the records of the four minigames. */
void PouchData::YuugijouWork::init() {
    flag = 0;
    monteKeep = 0;
    monte = 0;
    monteCount = 0;
    monteDisp = 0;
    yuu00PlayCount = 0;
    yuu01PlayCount = 0;
    yuu02PlayCount = 0;
    yuu03PlayCount = 0;
    for (s32 i = 0; i < YUU_RANKING_COUNT; i++) {
        ClearRanking(yuu00Ranking[i]);
        ClearRanking(yuu01Ranking[i]);
        ClearRanking(yuu02Ranking[i]);
        ClearRanking(yuu03Ranking[i]);
    }
}

/**
 * Resets everything but the status and the clocks: the map, who follows, the battle being entered, the minigames, the
 * count-down and the story event.
 */
void PouchData::initWork() {
    version = 1;
    stageName = "";
    courseName = "";
    mapName = "";
    beroName = "";
    side = SIDE_MARIO;
    requestSide = SIDE_MARIO;
    entryMode = 0;
    kagemarioMode = false;
    deathInfo.mapIdLog[0] = "";
    deathInfo.mapIdLog[1] = "";
    deathInfo.clearMapId = "";
    nextFadeInfo.name = "";
    followingParty = 0;
    exParty = 0;
    nextFadeInfo.msec = 0;
    boundingShapes.m_Entries.clear();
    encount.entry.handle.reset();
    encount.battleInfo.reserved_0 = 0;
    encount.entry.flag = 0;
    encount.entry.type = 0;
    encount.entry.attackMode = 0;
    encount.battleInfo.m_PartyKind = "UNITKIND_NULL";
    encount.battleInfo.m_SetData = nullptr;
    encount.battleInfo.m_FirstAttack = 0;
    encount.battleInfo.m_BattleSetData.clear();
    encount.battleInfo.m_RuleParam = 0;
    encount.battleInfo.m_RuleParam2 = 0;
    encount.battleInfo.m_ArenaMatch = 0;
    encount.battleInfo.m_RuleKeepResult = 0;
    encount.battleInfo.m_Result = 0;
    encount.battleInfo.m_StoredCoin = 0;
    encount.battleInfo.m_StageModelName = "";
    encount.battleInfo.m_SubStageModelName = "";
    encount.battleInfo.m_EndPartyKind = 0;
    encount.flags.battleFlag = false;
    encount.flags.majinaiCoinUpDisabled = false;
    yuugijouWork.init();
    koopaWork.score = 0;
    koopaWork.coin = 0;
    titleSeq = 0;
    countDown.flags = 0;
    u8* yearPtr = reinterpret_cast<u8*>(&year);
    std::memset(yearPtr, 0, 4);
    s64 smOff = offsetof(PouchData, startMode);
    // FAKE: an empty asm, so that the offset of startMode stays a value of its own; with FAKE_BARRIER below it fixes
    // where startMode is set.
    FAKE_VALUE_DEP(smOff, yearPtr);
    std::memset(yearPtr + 3, 0, 4);
    gobjItemCount = 0;
    countDown.state = 0;
    countDown.cnt = 0;
    countDown.elapsed = 0;
    countDown.startTime = 0;
    countDown.msec = 0;
    countDown.msec2 = 0;
    countDown.px = 0.0f;
    countDown.py = 0.0f;
    countDown.lastTick = 0;
    reinterpret_cast<u8*>(this)[smOff] = START_LOAD_GAME;
    // FAKE: an empty asm: startMode is set before the story event (see above).
    FAKE_BARRIER();
    std::strcpy(gswEvent, "STG0_00");
}

/**
 * Brings a loaded pouch up to date: a version 0 pouch gets its work reset and the switches cleared, and HP is at
 * least 1. Version 1.0.1 of the game also repairs older saves: one made in gra_02 without ITEM_KEY_ROLL starts at a
 * fixed position, and flags of the chapter 2 maps mri_08 and mri_09 are set again, the key's at STG2_18, STG2_19 and
 * STG2_19_01, all three from STG2_20 on.
 */
void PouchData::upgrade() {
    if (version == 0) {
        initWork();
        Switch* sw = g_Switch;
        sw->clearGlobal();
        sw->m_Lsw.clear();
        sw->m_Lswf.clear();
    }
    if (hp < 1) {
        hp = 1;
    }
#if TTYD_VERSION >= 101
    if (mapName == "gra_02" && checkItem("ITEM_KEY_ROLL") <= 0) {
        beroName = "*0.00,-0.06,0.00,150.00";
    }
    GswEvent event;
    if (event.CompareE(as::string("STG2_18")) || event.CompareE(as::string("STG2_19")) ||
        event.CompareE(as::string("STG2_19_01"))) {
        g_Switch->setGswf("GSWF_MRI_09_KEY", true);
    }
    if (event.CompareLE(as::string("STG2_20"))) {
        g_Switch->setGswf("GSWF_MRI_08_START", true);
        g_Switch->setGswf("GSWF_MRI_08_WIN", true);
        g_Switch->setGswf("GSWF_MRI_09_KEY", true);
    }
#endif
}

/** Resets Mario's status and belongings and the partners, and gives Yoshi his default name. */
void PouchData::initStatus() {
    starRank = 0;
    audienceCount = 0.0f;
    batStageSet = 0;
    level = 0;
    starStones = 0;
    hp = 0;
    maxHp = 0;
    fp = 0;
    maxFp = 0;
    coin = 0;
    ap = 0;
    maxAp = 0;
    pp = 0;
    maxHpBase = 0;
    maxFpBase = 0;
    unallocatedBp = 0;
    maxBp = 0;
    starPoint = 0;
    bootsLv = 0;
    hammerLv = 0;
    starPiece = 0;
    superCoin = 0;
    renzokuJumpRecord = 0;
    escapeRate = 0;
    for (s32 i = 0; i < KEY_ITEM_COUNT; i++) {
        keyItems[i] = "";
    }
    for (s32 i = 0; i < HAVE_ITEM_COUNT; i++) {
        haveItems[i] = "";
    }
    for (s32 i = 0; i < KEEP_ITEM_COUNT; i++) {
        keepItems[i] = "";
    }
    for (s32 i = 0; i < BADGE_COUNT;) {
        haveBadges[i++] = "";
    }
    for (s32 i = 0; i < BADGE_COUNT;) {
        equipBadges[i++] = "";
    }
    for (s32 i = 0; i < BADGE_COUNT; i++) {
        newBadge[i] = false;
    }
    for (s32 i = 0; i < MAIL_COUNT; i++) {
        mails[i] = "";
        mailOpen[i] = false;
        mailLook[i] = false;
    }
    // The gallery, the shop points and the majinai fields.
    for (s32 i = 0; i < GALLERY_COUNT; i++) {
        galleryArtOpen[i] = false;
        gallerySoundOpen[i] = false;
        gallerySoundNostalgicOpen[i] = false;
    }
    shopPoint = 0;
    shopPointExchanged = 0;
    majinaiCount = 0;
    majinaiLeft = 0;
    majinaiEffect = 0;
    yoshiName[0] = 0;
    for (s32 i = 0; i < KEY_ITEM_COUNT; i++) {
        keyItems[i] = ITEM_NULL;
    }
    for (s32 i = 0; i < HAVE_ITEM_COUNT; i++) {
        haveItems[i] = ITEM_NULL;
    }
    for (s32 i = 0; i < KEEP_ITEM_COUNT; i++) {
        keepItems[i] = ITEM_NULL;
    }
    for (s32 i = 0; i < BADGE_COUNT; i++) {
        haveBadges[i] = ITEM_NULL;
        newBadge[i] = false;
    }
    for (s32 i = 0; i < BADGE_COUNT; i++) {
        equipBadges[i] = ITEM_NULL;
    }
    unallocatedBp = 3;
    maxHpBase = 10;
    maxHp = 10;
    maxFpBase = 5;
    maxBp = 3;
    hp = 10;
    maxFp = 5;
    batStageSet = 0;
    audienceCount = 0.0f;
    level = 1;
    ap = 0;
    maxAp = 0;
    pp = 0;
    starRank = 0;
    fp = 5;
    bootsLv = 0;
    hammerLv = 0;
    for (s32 id = 1; id < PARTY_COUNT; id++) {
        PouchParty& member = party[id];
        member.joined = false;
        member.away = false;
        member.color = 0;
        member.maxHpBase = 10;
        member.maxHp = 10;
        member.hp = 10;
        member.lv = 0;
    }
    u16 text[0x400];
    setYoshiName(GetDefaultYoshiName(text), true);
}

#if TTYD_VERSION < 101
// FAKE: an invented function that nothing calls. It only makes the compiler write GswEvent's destructor here, where
// 1.0.0 has it; in 1.0.1 upgrade uses it.
bool IsGswEventReached(const as::string& name) {
    GswEvent event;
    return event.CompareLE(name);
}
#endif

/**
 * Resets the pouch for a new game: the switches, Mario's status and belongings, the clocks and the work. Mario starts
 * at level 1 with 10 HP, 5 FP, 3 BP, 100 coins, the first boots and the first hammer. Both parameters are unused.
 */
void PouchData::initGame(const char* gswEvent, bool flag) {
    Switch* sw = g_Switch;
    sw->clearGlobal();
    sw->m_Lsw.clear();
    sw->m_Lswf.clear();
    std::strcpy(g_PouchData->gswEvent, "STG0_00");
    initStatus();
    playTime = 0;
    newGame = true;
    for (s32 i = 0; i < 8; i++) {
        cameraShake[i] = 1;
    }
    frameTicks = 0;
    gameTime = nn::os::GetSystemTick().m_Value;
    fieldTime = 0;
    fieldTimeNoBattle = 0;
    statusBlinkTime = 60;
    badgeshop::Init();
    johoya::g_Data.m_ReadFlags = reinterpret_cast<johoya::Flags*>(&g_PouchData->johoyaSaveData);
    PouchData* pouch = g_PouchData;
    pouch->johoyaSaveData = JohoyaSaveData();
    pouch->countDown.flags = 0;
    pouch->countDown.elapsed = 0;
    pouch->countDown.startTime = 0;
    pouch->countDown.msec = 0;
    pouch->countDown.msec2 = 0;
    pouch->countDown.px = 0.0f;
    pouch->countDown.py = 0.0f;
    pouch->countDown.lastTick = 0;
    pouch->countDown.state = 0;
    pouch->countDown.cnt = 0;
    initWork();
    pp = 0;
    coin = 100;
    maxHpBase = 10;
    maxFpBase = 5;
    maxBp = 3;
    hp = 10;
    maxHp = 10;
    fp = 5;
    maxFp = 5;
    level = 1;
    ap = 0;
    if (ap > maxAp) {
        ap = maxAp;
    }
    getItem("ITEM_KEY_BOOTS_LV1");
    getItem("ITEM_KEY_HAMMER_LV1");
    getBootsLv();
    getHammerLv();
    reviseMarioParam();
    revisePartyParam();
    s16 oldHp = hp;
    hp = maxHp;
    if (oldHp > 0 && maxHp < 1) {
        if (inBattle) {
            gameoverIsLeft = false;
        } else if (wld::fld::player::g_Manager != nullptr &&
                   wld::fld::player::g_Manager->find("mario") != nullptr) {
            gameoverIsLeft = wld::fld::player::g_Manager->find("mario")->m_Direction.isLeft();
        } else {
            gameoverIsLeft = false;
        }
    }
    batStageSet = 0;
    fp = maxFp;
}

}  // namespace pouch

namespace wld {
namespace btl {

BattleSetData::~BattleSetData() = default;

BattleSetData& BattleSetData::operator=(const BattleSetData& other) = default;

/** Empties the setup: no group, and "ITEM_NULL" in every item string. */
void BattleSetData::clear() {
    m_IsSet = false;
    m_BgSetAttack = nullptr;
    m_Flags = 0;
    m_SetItem0 = pouch::ITEM_NULL;
    m_SetItem1 = pouch::ITEM_NULL;
    m_SetWork = 0;
    m_Group = nullptr;
    for (s32 i = 0; i < 8; i++) {
        m_PossessionItem[i] = pouch::ITEM_NULL;
        m_PossessionItemSub[i] = pouch::ITEM_NULL;
        m_PartyWork[i] = 0;
        m_StolenItem[i] = pouch::ITEM_NULL;
        m_StolenWork[i] = 0;
        m_StolenItemSub[i] = pouch::ITEM_NULL;
    }
    for (s32 i = 0; i < 9; i++) {
        m_Work[i] = 0;
    }
    m_WorkCount = 0;
    m_Work2[0] = 0;
    m_Work2[1] = 0;
    m_WorkFlags = 0;
}

}  // namespace btl
}  // namespace wld

// Kept (possibly original): an explicit instantiation: PouchData::operator= calls this.
template void std::vector<pouch::BoundingShapePositions::Entry>::assign<pouch::BoundingShapePositions::Entry*>(
    pouch::BoundingShapePositions::Entry*, pouch::BoundingShapePositions::Entry*);
