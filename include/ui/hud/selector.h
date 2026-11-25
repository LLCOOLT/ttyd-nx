#pragma once

// The HUD's level-up and counter helpers (unit ui/hud/selector, 0x71009702a0).

#include "types.h"
#include <string>

#include "ui/hud/item.h"
#include "ui/ui.h"

namespace ui {
namespace hud {

// Sets Mario's level stats (0x7100970630).
void SetMarioLevel(s16 hp, s16 fp, s16 bp, bool* badgeClear);

// The selector (RTTI ui::hud::Selector; its code follows 0x710097bb50). Only its slots are declared.
class Selector : public Item {
public:
    // One cell of the selector (RTTI ui::hud::Selector::Cell); only the destructor is mapped.
    class Cell {
    public:
        virtual ~Cell();  // 0x710097b848

        u8 pad_8[0x10 - 0x8];
        SceneNode* m_Node;  // 0x10: null until the cell has its node
        u8 pad_18[0x38 - 0x18];
        std::string m_Texts[2];  // 0x38
    };

    bool prepare() override;  // 0x710097c04c (nothing to wait for)

    // The choice the cursor is on (0x710097eff4), and the place of choice `choice` among the
    // offered ones, -1 for none (0x710097f324). Not decompiled yet.
    s32 getChoice();
    s32 getChoiceIndex(s32 choice);

    u8 pad_60[0x6c0 - 0x60];
    s32 m_State;  // 0x6c0: 4 once the selector has closed
    u8 pad_6c4[0x6f2 - 0x6c4];
    bool m_Decided;  // 0x6f2: a choice was made
};

// Closes the open message windows showing message `msg` (0x710097a7f0), and whether none shows
// it any more (0x710097aae0). Not decompiled yet.
void CloseMessage(const char* msg);
bool IsMessageClosed(const char* msg);

// The animations the speaker of message window `window` plays while talking and while waiting
// (0x7100977c20). Not decompiled yet.
void SetMessageTalkPose(s32 window, const char* talk, const char* stay);

}  // namespace hud
}  // namespace ui
