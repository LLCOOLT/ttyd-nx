#pragma once

// ui::hud::NotificationNews (RTTI name): a HUD item that shows a notice in a layout (the code at
// 0x71006b1224 onward). Only the members the decompiled slots use are mapped; their names are
// invented (NAME_PROVENANCE.md).

#include "types.h"
#include "ui/hud/item.h"
#include "ui/layer.h"

namespace ui {
namespace hud {

class NotificationNews : public Item {
public:
    ~NotificationNews() override;  // 0x71006b1760
    void update() override;        // 0x71006b19c4
    // Slot 6 (0x71006b171c): plays "Get_Out" and closes.
    void close() override;

    u8 pad_60[0xa0 - 0x60];
    Layer m_Layer;  // 0xa0
    u8 pad_200[0xa4c - 0x200];
    s32 m_State;  // 0xa4c: NEWS_STATE_*
};

// NotificationNews::m_State once close() has run.
const s32 NEWS_STATE_CLOSING = 5;

}  // namespace hud
}  // namespace ui
