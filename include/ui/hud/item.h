#pragma once

// ui::hud::Item (RTTI): the base of every HUD element the HUD manager runs (Caption, Telop, Selector,
// SelectWindow, ...). The manager keeps its items on an intrusive list (RTTI
// nn::util::IntrusiveListBaseNode<ui::hud::Item, ui::hud::Item> at 0x8). Its code is in src/ui/hud/status_bar.cpp, the
// constructor is inlined into every derived one. The virtual slots' names are invented (NAME_PROVENANCE.md).

#include <arm_neon.h>

#include <string>

#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace ui {
namespace hud {

class Manager;

class Item : public nn::util::IntrusiveListBaseNode<Item> {
public:
    explicit Item(Manager* manager) : m_Manager(manager) {}
    virtual ~Item();
    // Runs the element for a frame.
    virtual void update() = 0;
    // Finishes setting the element up once its layouts have loaded; true when done.
    virtual bool prepare();
    // The kind of a notice: 1 for NotificationItem, 2 for NotificationNews, 0 for the other items.
    virtual s32 getNotificationKind();
    // Another notice opened below this one (NotificationNews); the other items do nothing.
    virtual void onNoticeOpened();
    // Starts closing the element (slot 6).
    virtual void close() = 0;

    Manager* m_Manager;  // 0x18: the HUD manager whose list the item is on
    // Set to have the HUD manager destroy the element.
    bool m_Destroy = false;  // 0x20
    u8 pad_21[0x30 - 0x21];
    // Where the element shows; the item-use window puts its window's model there.
    float32x4_t m_Pos = {};  // 0x30
    bool m_Prepared = false;  // 0x40: prepare has finished
    // The field's releaseMap closes the element when it leaves the map.
    bool m_CloseOnMapChange = false;  // 0x41
    u8 pad_42[0x48 - 0x42];
    std::string m_Name;  // 0x48
};
static_assert(sizeof(Item) == 0x60, "Item layout");
static_assert(offsetof(Item, m_CloseOnMapChange) == 0x41, "Item layout");

}  // namespace hud
}  // namespace ui
