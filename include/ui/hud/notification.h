#pragma once

// ui::hud::NotificationItem and ui::hud::NotificationNews (RTTI names): the HUD items that tell
// of an item got or used, in the window "Info_GetItem", and of a key item got, in the corner
// window "Info_GetKeyItem". The members' names are invented
// (NAME_PROVENANCE.md).

#include <string>

#include "math/interp.h"
#include "math/vector.h"
#include "msg/message.h"
#include "msg/text_writer.h"
#include "types.h"
#include "ui/hud/item.h"
#include "ui/layer.h"
#include "wld/chr/handle.h"

namespace fs {
class BntxFile;
}  // namespace fs

namespace gfx {
class SceneObj;
}  // namespace gfx

namespace ui {

struct SceneNode;

namespace hud {

/**
 * The window of an item got or used. The msg item natives open one (OpenNotification) and keep it in the
 * context's native work until it closes.
 */
class NotificationItem : public Item {
public:
    // Makes the node "NotificationItem" of the 2D scene; drawn into `scene`, or into the world's 2D scene
    // when null.
    NotificationItem(Manager* manager, gfx::SceneObj* scene);
    ~NotificationItem() override;
    // Loads the window, shows the message, waits and closes.
    void update() override;
    // The kind of the notice: 1.
    s32 getNotificationKind() override;
    // Plays the key star's exit and the sound of moving on, and lets the music back up early.
    void close() override;

    // Sets the message `label` about item `itemId`, whose name the message inserts.
    void setMessage(const char* label, const char* itemId);

    wld::chr::ChrHandle m_Chr;  // 0x60: the character the item is got from (msg::GetEvt)
    // 0x80: copied from ConstantZero by the constructor; nothing seen reads it.
    math::Vec3 m_Vec80 = nn::util::Vector3f::ConstantZero;
    SceneNode* m_Node = nullptr;  // 0x90: "NotificationItem"
    u8 pad_98[0xa0 - 0x98];
    Layer m_Layer;  // 0xa0: "Info_GetItem"
    char16_t m_Text[0x400];  // 0x200: the expanded message
    fs::BntxFile* m_IconFile;  // 0xa00: "contents:/ui/icon/icon.bntx"
    gfx::SceneObj* m_Scene;    // 0xa08
    s32 m_State;               // 0xa10: NOTIFICATION_STATE_*
    u8 pad_a14[0xa18 - 0xa14];
    msg::pm2::InsertValues m_Values;  // 0xa18: the item's name
    std::string m_Label;   // 0xb60: the message
    std::string m_ItemId;  // 0xb78
    std::string m_SE;      // 0xb90: played as the window opens
    std::string m_Text2;   // 0xba8: freed by the destructor; nothing seen sets it
    bool m_Use;            // 0xbc0: set by the UseEvt natives
    // The frames until the music, turned down for the jingle, comes back up (-1: not turned
    // down yet).
    s32 m_MuteTimer;  // 0xbc4
    bool m_Badge;     // 0xbc8: a badge (its jingle waits longer)
    s32 m_WaitTimer;  // 0xbcc: the frames before the key star shows
    f32 m_OffsetPosY;  // 0xbd0: OpenNotification's offsetPosY
    f32 m_IconScale;   // 0xbd4: 5 for a badge, 4 otherwise
    u8 pad_bd8[0xbe0 - 0xbd8];
    math::Vec3 m_Pos;  // 0xbe0: where the item appears, when m_PosSet
    bool m_PosSet;     // 0xbf0
    u8 pad_bf1[0xbf4 - 0xbf1];
    f32 m_MuteVolume;  // 0xbf4: the music's volume during the jingle (0.2)
    s32 m_KeyStarKind;  // 0xbf8: KEY_STAR_*
    bool m_Quick;          // 0xbfc: OpenNotification's quick (a shorter wait)
    bool m_Full;           // 0xbfd: OpenNotification's isFull
    bool m_Under;          // 0xbfe: OpenNotification's isTransparent: "Info_GetItem_Pos_Under"
    u8 pad_bff;
};
static_assert(sizeof(NotificationItem) == 0xc00, "NotificationItem layout");

/** NotificationItem::m_State. */
const s32 NOTIFICATION_STATE_LOAD = 0;
const s32 NOTIFICATION_STATE_BUILD = 1;  // waits for the files
const s32 NOTIFICATION_STATE_SHOW = 2;
const s32 NOTIFICATION_STATE_OPEN = 3;
const s32 NOTIFICATION_STATE_WAIT = 4;  // before the key star shows
const s32 NOTIFICATION_STATE_KEY_STAR = 5;  // the star comes in
const s32 NOTIFICATION_STATE_SHOWN = 6;  // until close is called
const s32 NOTIFICATION_STATE_CLOSE = 7;
const s32 NOTIFICATION_STATE_CLOSING = 8;
const s32 NOTIFICATION_STATE_END = 9;

/** The star behind an item got, and the frame of its corner window (NotificationItem::m_KeyStarKind). */
const s32 KEY_STAR_NONE = 0;
const s32 KEY_STAR_FIELD = 1;      // ItemData::statField and fieldUse are set
const s32 KEY_STAR_KEY_ITEM = 2;
const s32 KEY_STAR_ACCESSORY = 3;  // no item gets it
const s32 KEY_STAR_ICON = 5;       // ITEM_KIND_ICON
const s32 KEY_STAR_FIELD_NO_USE = 6;  // statField is set and fieldUse is not

/** NotificationNews::m_State. */
const s32 NEWS_STATE_LOAD = 0;
const s32 NEWS_STATE_SHOW = 1;
const s32 NEWS_STATE_OPENING = 2;
const s32 NEWS_STATE_WAIT = 3;
const s32 NEWS_STATE_LEAVE = 4;
const s32 NEWS_STATE_CLOSING = 5;
const s32 NEWS_STATE_END = 6;

/** The corner window of a key item got. A new one pushes the open ones up. */
class NotificationNews : public Item {
public:
    // Makes the node "NotificationNews" and starts loading "Info_GetKeyItem".
    explicit NotificationNews(Manager* manager);
    ~NotificationNews() override;
    void update() override;
    // The kind of the notice: 2.
    s32 getNotificationKind() override;
    // Another notice opened below: moves up a row and closes sooner. NotificationNews's constructor calls it
    // on every notice open.
    void onNoticeOpened() override;
    // Plays "Get_Out" and closes.
    void close() override;

    // Sets the message `label` about item `itemId`, whose name the message inserts; with `flag` the text
    // takes the message's colour and the full-pouch note shows, without it the text is red.
    void setMessage(const char* label, const char* itemId, bool flag);

    // Moves the notice a quarter of the way to m_TargetPos and starts a fade to shown, or to
    // hidden while the menu is open (every state of update calls it).
    void step();

    math::Vec3 m_Offset = nn::util::Vector3f::ConstantZero;  // 0x60
    // 0x70: starts at (1200, -222), off screen to the right
    math::Vec3 m_CurPos = nn::util::Vector3f::ConstantZero;
    // 0x80: (650, -222); y goes up 90 and z down 1 for each newer notice, x back to 1200 to close.
    math::Vec3 m_TargetPos = nn::util::Vector3f::ConstantZero;
    SceneNode* m_Node = nullptr;  // 0x90: "NotificationNews"
    u8 pad_98[0xa0 - 0x98];
    Layer m_Layer;  // 0xa0: "Info_GetKeyItem"
    fs::BntxFile* m_IconFile = nullptr;  // 0x200: "contents:/ui/icon/icon.bntx"
    msg::TagProcessor m_TagProcessor;  // 0x208
    char16_t m_Text[0x400];  // 0x240: the expanded message
    s32 m_Frame = 0;    // 0xa40
    s32 m_Timer = 0;    // 0xa44: the frames it stays (60; the third newer notice clears it)
    s32 m_Row = 0;      // 0xa48: the newer notices opened below it
    s32 m_State = NEWS_STATE_LOAD;  // 0xa4c
    msg::pm2::InsertValues m_Values;  // 0xa50: the item's name
    std::string m_Label;   // 0xb98
    std::string m_ItemId;  // 0xbb0
    std::string m_Text2;   // 0xbc8: freed by the destructor; nothing seen sets it
    bool m_Flag = true;    // 0xbe0: setMessage's `flag` (true until set)
    u8 pad_be1[0xbe4 - 0xbe1];
    // The fade of the notice's opacity: from `from` to `to` over `frames` along curve `type` (a
    // math::MOVE_TYPE_*), `value` now.
    struct Fade {
        f32 frame = 0.0f;
        f32 frames = 0.0f;
        f32 from = 1.0f;
        f32 to = 1.0f;
        f32 value = 1.0f;
        s32 type = math::MOVE_TYPE_SIN;
    };
    Fade m_Fade;  // 0xbe4
    u8 pad_bfc[0xc00 - 0xbfc];
};
static_assert(sizeof(NotificationNews) == 0xc00, "NotificationNews layout");


}  // namespace hud
}  // namespace ui
