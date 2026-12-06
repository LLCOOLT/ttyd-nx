#pragma once

// ui::hud::Balloon and ui::hud::MonosiriBalloon (RTTI names): the "access" balloon the HUD shows
// over Mario, a HUD item with a model of its own (the code at 0x71006a0658 onward). Only the
// members the decompiled slots use are mapped; their names are invented (NAME_PROVENANCE.md).

#include <string>

#include "fs/file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/models/default_obj.h"
#include "math/vector.h"
#include "msg/text_writer.h"
#include "nn/util/util_Vector.h"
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
    explicit Balloon(Manager* manager)
        : Item(manager),
          m_File(nullptr),
          m_Model(nullptr),
          m_Pos0(nn::util::Vector3f::ConstantZero),
          m_Pos1(nn::util::Vector3f::ConstantZero),
          m_Flag90(false),
          m_Node(nullptr),
          m_ActionUI(nullptr),
          m_KeyUI(nullptr),
          m_TagProcessor(),
          m_Unk8f4(0.0f),
          m_Unk900(0),
          m_Unk908(0),
          m_Unk910(0),
          m_State(0) {
        m_FirstY = 0.0f;
        m_FirstX = 0.0f;
        m_KeepFirstPos = false;
        m_File = fs::g_Manager->open<fs::ResFile>("contents:/ui/cmn/Info_Access.bfres", &fs::g_Memory);
    }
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
    // Shows the balloon of button `button` with message `label`, keeping the two vectors in
    // m_Pos0 and m_Pos1 (0x71006a094c).
    void open(const char* button, const char* label, const math::Vec3* pos0, const math::Vec3* pos1);

    fs::File* m_File;                  // 0x60
    gfx::models::DefaultObj* m_Model;  // 0x68
    nn::util::Vector3f m_Pos0;         // 0x70
    nn::util::Vector3f m_Pos1;         // 0x80
    bool m_Flag90;                     // 0x90
    u8 pad_91[0x98 - 0x91];
    SceneNode* m_Node;                 // 0x98
    UI* m_ActionUI;                    // 0xa0: "Txt_Action"
    UI* m_KeyUI;                       // 0xa8: "Txt_Key"
    msg::TagProcessor m_TagProcessor;  // 0xb0
    u8 pad_e8[0x8e8 - 0xe8];
    // The balloon's screen position, kept by the first updatePosition after m_KeepFirstPos is set.
    f32 m_FirstY;                      // 0x8e8
    f32 m_FirstX;                      // 0x8ec
    bool m_KeepFirstPos;               // 0x8f0
    f32 m_Unk8f4;                      // 0x8f4
    u8 pad_8f8[0x900 - 0x8f8];
    union {
        math::Vec3 m_TargetPos;            // 0x900
        struct {
            u64 m_Unk900;                  // 0x900
            u64 m_Unk908;                  // 0x908
        };
    };
    s32 m_Unk910;                      // 0x910
    std::string m_ActionText;          // 0x918
    std::string m_KeyText;             // 0x930
    s32 m_State;  // 0x948: STATE_*
};
static_assert(offsetof(Balloon, m_State) == 0x948, "Balloon layout");
static_assert(sizeof(Balloon) == 0x950, "Balloon layout");

// Balloon::m_State: open, closing, waiting for its delay to show.
const s32 BALLOON_STATE_OPEN = 0;
const s32 BALLOON_STATE_CLOSING = 2;
const s32 BALLOON_STATE_WAITING = 3;

class MonosiriBalloon : public Balloon {
public:
    explicit MonosiriBalloon(Manager* manager) : Balloon(manager) { m_Unk8f4 = -2.0f; }
    void update() override;  // 0x71006a1994
};

}  // namespace hud
}  // namespace ui
