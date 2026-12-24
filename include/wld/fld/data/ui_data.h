#pragma once

// The tables of data_ui.elf (g_Wld->m_UiData) that the shops, the pause menu's gallery and the collection
// pages read, and the lookups over them (beside the field manager). Each table ends with an entry whose first
// pointer is null.

#include <string>

#include "types.h"

namespace wld {
namespace fld {
namespace data {

/**
 * One item of a shop (wld::fld::data::s_UIShopData): a shop's items follow each other, and the
 * table ends with a shop called "END".
 */
struct UIShopData {
    const char* shop;  // 0x0
    const char* item;  // 0x8: the item's id (ItemData::id)
    s32 price;         // 0x10
    bool soldOut;      // 0x14
    u8 pad_15[0x18 - 0x15];
};
static_assert(sizeof(UIShopData) == 0x18, "UIShopData layout");

// The number of languages UIIconData has a file for.
const s32 UI_ICON_LANGUAGE_NUM = 13;

/** An icon and its file for each language (wld::fld::data::s_UIIconData). */
struct UIIconData {
    const char* name;                         // 0x0
    const char* files[UI_ICON_LANGUAGE_NUM];  // 0x8: null where the language uses the first
};
static_assert(sizeof(UIIconData) == 0x70, "UIIconData layout");

/** One picture of the gallery (wld::fld::data::s_UIGalleryArtData), by chapter. */
struct UIGalleryArtData {
    const char* chapter;  // 0x0: the chapter's name (GetChapterName)
    // The picture's texture in the HUD's art file (the art gallery binds it to "Cmn_Dummy_AM").
    const char* texture;  // 0x8
    // The full picture the viewer shows (bound to its "Cmn_Dummy_AM" too), and how much the zoom
    // adds to its scale.
    const char* picture;  // 0x10
    f32 zoomScale;        // 0x18
    u8 pad_1c[0x20 - 0x1c];
};
static_assert(sizeof(UIGalleryArtData) == 0x20, "UIGalleryArtData layout");

/** One tune of the gallery (wld::fld::data::s_UIGallerySoundData), by chapter. */
struct UIGallerySoundData {
    const char* chapter;  // 0x0
    const char* title;    // 0x8: the message label of its title
    const char* name;     // 0x10: the text the "unknown" title message shows while it is locked
    const char* flag;     // 0x18: the GSWF flag that opens it, or null
    const char* music;    // 0x20: the music box sound the player plays
    const char* musicLocalized;  // 0x28: the one played in a language other than Japanese, or null
    bool nostalgic;       // 0x30: a tune of the nostalgic list (the Nostalgic Tunes badge), not of the normal one
    bool both;            // 0x31: both lists hold it
    u8 pad_32[0x34 - 0x32];
    s32 recordType;       // 0x34: the frame of the player's record animation (channel 6)
};
static_assert(sizeof(UIGallerySoundData) == 0x38, "UIGallerySoundData layout");

/**
 * A star piece or a shine sprite of the collection pages (wld::fld::data::s_UIStarpieceData,
 * s_UIShineData).
 */
struct UICollectData {
    const char* flag;     // 0x0: the GSWF flag set once it is found
    const char* chapter;  // 0x8
    const char* area;     // 0x10: the area's map group (GetAreaName)
    const char* event;    // 0x18: the story event the fortune teller tells of it from
    const char* label;    // 0x20: the message label of its fortune
};
static_assert(sizeof(UICollectData) == 0x28, "UICollectData layout");

/**
 * A fortune of the fortune teller's "next" kind (wld::fld::data::s_UIUranaisiNextData): what
 * the story event `event` leads to.
 */
struct UIUranaisiNextData {
    const char* event;  // 0x0: the story event it is told at
    s32 no;             // 0x8: the number in its message label (<prefix>_%04d)
    u8 pad_c[0x18 - 0xc];
};
static_assert(sizeof(UIUranaisiNextData) == 0x18, "UIUranaisiNextData layout");

/** A picture of the action command master (wld::fld::data::s_UIAcMasterData). */
struct UIAcMasterData {
    const char* name;       // 0x0: null ends the table
    const char* message;    // 0x8: the label of its message (GetAcMasterMessage)
    const char* event;    // 0x10: the story event it opens after, or null
    const char* flag;       // 0x18: the GSWF flag it needs, or null; AcMasterSetFlag sets them
    s32 level;              // 0x20: Mario's level it needs
    bool needMowz;          // 0x24: it needs Ms. Mowz in the party
    u8 pad_25[0x30 - 0x25];
    s32 pictureIndex;       // 0x30: GetAcMasterPictureIndex
    u8 pad_34[0x38 - 0x34];
};
static_assert(sizeof(UIAcMasterData) == 0x38, "UIAcMasterData layout");

/** A map place on the log's world map (wld::fld::data::s_UIMapData). */
struct UIMapData {
    const char* name;     // 0x00
    const char* locator;  // 0x08
    const char* texts[2];  // 0x10: the messages of its title and its explanation
};
static_assert(sizeof(UIMapData) == 0x20, "UIMapData layout");

// The index of Ms. Mowz in PouchData::party.
const s32 PARTY_MOWZ = 7;

// The number of map groups GetAreaIndex knows ("gor" to "las").
const s32 AREA_NUM = 26;

/** The price of item `itemIndex` (an index into the item table) at the shop `shop`, or 0. */
s32 GetShopPrice(const char* shop, s32 itemIndex);
/** The number of items of the shop `shop` (badgeshop::GetBottakuruKinds). */
s32 GetShopItemCount(const char* shop);
/** The file of the icon `name` in the game's language, or null. */
const char* GetIconFile(const char* name);
/** The index of the map group `area` (the first three or four letters of a map name), or AREA_NUM. */
s32 GetAreaIndex(const std::string& area);
/** The index of the map group of the current map, with the maps that belong to another group. */
s32 GetCurrentAreaIndex();
/** Place `index` of the log's world map, or null. */
const UIMapData* GetUIMapData(s32 index);
/** The log's world map place of the map group `area` (GetAreaIndex), or null. */
const UIMapData* GetUIMapPlace(s32 area);
/**
 * Picture `index` of chapter `chapter` (0 the prologue town, 1-8, 9 the specials), or null, and the number of
 * them.
 */
const UIGalleryArtData* GetGalleryArt(s32 chapter, s32 index);
s32 GetGalleryArtCount(s32 chapter);
/** The same for the tunes, of the nostalgic list (the one shown with the Nostalgic Tunes badge) or the normal one. */
const UIGallerySoundData* GetGallerySound(s32 chapter, bool nostalgic, s32 index);
s32 GetGallerySoundCount(s32 chapter, bool nostalgic);
/** Clears every star piece's flag (uranaisi::TableClear). */
void ClearStarpieceFlags();
/** The star pieces of map group `area`, and how many of them are found. */
s32 GetStarpieceCount(s32 area);
s32 GetStarpieceGotCount(s32 area);
/** Every star piece of chapter `chapter` (0-8) is found. */
bool IsStarpieceAllGot(s32 chapter);
/** The same for the shine sprites. */
void ClearShineFlags();
s32 GetShineCount(s32 area);
s32 GetShineGotCount(s32 area);
bool IsShineAllGot(s32 chapter);
/** The action command master's picture `index` can be seen. */
bool IsAcMasterOpen(s32 index);
/** The numbers a message can show (GetMessageValue); the texts name them by these values. */
enum MessageValueKind {
    MESSAGE_VALUE_ENEMY_HP = 0,
    MESSAGE_VALUE_ENEMY_ATTACK = 1,
    MESSAGE_VALUE_ENEMY_DEFENCE = 2,
    MESSAGE_VALUE_ITEM_HP = 3,      // the HP the item gives
    MESSAGE_VALUE_ITEM_FP = 4,      // the FP it gives
    MESSAGE_VALUE_ITEM_ATTACK = 5,  // the power of its attack
    MESSAGE_VALUE_ITEM_VALUE = 6,   // the number its attack has for the message (WEAPON::m_ItemValue)
};
/**
 * A number (MESSAGE_VALUE_*) that a message about an enemy or an item shows (msg::pm2::ExpandText). `name` is the enemy,
 * with `sub` one of its units, or the label of the item's text.
 */
s32 GetMessageValue(const char* name, s32 kind, const char* sub);

}  // namespace data
}  // namespace fld
}  // namespace wld
