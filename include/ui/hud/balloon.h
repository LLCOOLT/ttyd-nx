#pragma once

// ui::hud::Balloon and ui::hud::MonosiriBalloon (RTTI names): the "access" balloon the HUD shows
// over Mario, a HUD item with a model of its own. The members' names are invented
// (NAME_PROVENANCE.md).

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
namespace chr {
class Chr;
}
}  // namespace wld

namespace ui {
struct SceneNode;
class UI;
namespace hud {

class Balloon : public Item {
public:
    // Out of line (src/ui/hud/balloon.cpp): inline here, every constructing unit emits an
    // available_externally copy of the vtable, which then loses dso_local and ~Balloon reaches it
    // through the GOT. LTO still inlines it into Manager::loadFiles.
    explicit Balloon(Manager* manager);
    ~Balloon() override;
    // Follows Mario once built, builds the model until then.
    void update() override;
    // Whether the model is built.
    bool prepare() override;
    // Plays the closing animation, or hides the model while it closes.
    void close() override;

    // Builds the model "access" and its texts.
    void build();
    // Puts the balloon over `chr`, moved by `offset` and kept between the screen heights `top` and
    // `bottom`.
    void updatePosition(wld::chr::Chr* chr, math::Vec3 offset, f32 top, f32 bottom);
    // Shows the balloon of button `button` with message `label`, keeping the two vectors in m_Pos0 and
    // m_Pos1.
    void open(const char* button, const char* label, const math::Vec3* pos0, const math::Vec3* pos1);

    fs::File* m_File;                  // 0x60
    gfx::models::DefaultObj* m_Model;  // 0x68
    nn::util::Vector3f m_Pos0;         // 0x70
    nn::util::Vector3f m_Pos1;         // 0x80
    bool m_HasOwnPosition;             // 0x90: m_Pos1 is a place in the world, not an offset from `chr`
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
    f32 m_ScreenZ;                     // 0x8f4: the depth it is drawn at
    u8 pad_8f8[0x900 - 0x8f8];
    math::Vec3 m_ScreenPos;            // 0x900: where the balloon was last placed
    s32 m_OpenDelay;                   // 0x910: the frames left before a waiting balloon shows
    std::string m_ActionText;          // 0x918
    std::string m_KeyText;             // 0x930
    s32 m_State;  // 0x948: STATE_*
};
static_assert(offsetof(Balloon, m_State) == 0x948, "Balloon layout");
static_assert(sizeof(Balloon) == 0x950, "Balloon layout");

/** Balloon::m_State: open, closing, waiting for its delay to show. */
const s32 BALLOON_STATE_OPEN = 0;
const s32 BALLOON_STATE_CLOSING = 2;
const s32 BALLOON_STATE_WAITING = 3;

class MonosiriBalloon : public Balloon {
public:
    explicit MonosiriBalloon(Manager* manager) : Balloon(manager) { m_ScreenZ = -2.0f; }
    void update() override;
};

}  // namespace hud
}  // namespace ui
