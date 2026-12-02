#pragma once

// ui::hud::Balloon and ui::hud::MonosiriBalloon (RTTI names): the "access" balloon the HUD shows
// over Mario, a HUD item with a model of its own (the code at 0x71006a0658 onward). Only the
// members the decompiled slots use are mapped; their names are invented (NAME_PROVENANCE.md).

#include <string>

#include "gfx/models/default_obj.h"
#include "math/vector.h"
#include "nn/font/font_TagProcessorBase.h"
#include "types.h"
#include "ui/hud/item.h"

namespace fs {
class File;
}

namespace wld {
namespace fld {
namespace player {
class Player;
}
}  // namespace fld
}  // namespace wld

namespace ui {
struct SceneNode;
class UI;
namespace hud {

class Balloon : public Item {
public:
    ~Balloon() override;  // 0x71006a10a4
    // Slot 2 (0x71006a18d0): follows Mario once built, builds the model until then.
    void update() override;
    // Slot 3 (0x71006a0658): whether the model is built.
    bool prepare() override;
    // Slot 6 (0x71006a101c): plays the closing animation, or hides the model while it closes.
    void close() override;

    // Builds the model "access" and its texts (0x71006a0660).
    void build();
    // Puts the balloon over `player`, moved by `offset` and kept between the screen heights `top`
    // and `bottom` (0x71006a1420).
    void updatePosition(wld::fld::player::Player* player, const math::Vec3& offset, f32 top, f32 bottom);
    // Shows the balloon of button `button` with message `label` over `player` (0x71006a094c;
    // the last parameter is not identified).
    void open(const char* button, const char* label, wld::fld::player::Player* player, const math::Vec3* offset);

    fs::File* m_File;                  // 0x60
    gfx::models::DefaultObj* m_Model;  // 0x68
    u8 pad_70[0x98 - 0x70];
    SceneNode* m_Node;                 // 0x98
    UI* m_ActionUI;                    // 0xa0: "Txt_Action"
    UI* m_KeyUI;                       // 0xa8: "Txt_Key"
    nn::font::TagProcessorBase<u16> m_TagProcessor;  // 0xb0
    u8 pad_b8[0x918 - 0xb8];
    std::string m_ActionText;          // 0x918
    std::string m_KeyText;             // 0x930
    s32 m_State;  // 0x948: STATE_*
};

// Balloon::m_State: open, closing, waiting for its delay to show.
const s32 BALLOON_STATE_OPEN = 0;
const s32 BALLOON_STATE_CLOSING = 2;
const s32 BALLOON_STATE_WAITING = 3;

class MonosiriBalloon : public Balloon {
public:
    void update() override;  // 0x71006a1994
};

}  // namespace hud
}  // namespace ui
