#pragma once

// gfx::models::ScissorObj (RTTI; derived from gfx::ModelObj): an object that, when drawn, sets
// the viewport to the whole scene and the scissor to a rectangle given in 1920x1080 screen
// units, scaled to the scene's size. Member names are invented (NAME_PROVENANCE.md).

#include "gfx/model_obj.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {
namespace models {

class ScissorObj : public ModelObj {
public:
    // What a scissor object is created from.
    struct InitArg {
        const char* m_Name;
        s32 m_Scissor[4];  // 0x08: x, y, width, height in 1920x1080 units
        bool m_Enable;     // 0x18: the scissor test is on (clear: the object turns it off again)
    };

    // Enters `scene` and builds m_State for the scene's size (0x71009609cc).
    ScissorObj(Manager* manager, SceneObj* scene, const InitArg& arg);
    ~ScissorObj() override;  // 0x7100960d28

    // Empty (slot 18; thunk slot 3, 0x7100960eac).
    void calc() override;  // 0x7100960ea8
    // Sets the viewport and scissor (slot 19; thunk slot 7, 0x7100960f8c).
    void draw(CommandBuffer& buffer) override;  // 0x7100960eb0

    bool m_Reserved;  // 0x5d0: cleared by ModelObj's constructor; nothing else reads it (as BatchObj)
    u8 pad_5d1[0x5d8 - 0x5d1];
    // The work memory of m_State (none is needed for one viewport).
    u8 m_StateMemory[8];                    // 0x5d8
    // FAKE: in an anonymous union so that the constructor builds it in its body.
    union {
        nn::gfx::ViewportScissorState m_State;  // 0x5e0
    };
    // The scissor rectangle in 1920x1080 units: x, y, width, height.
    s32 m_Scissor[4];  // 0x628
};
static_assert(sizeof(ScissorObj) == 0x640, "ScissorObj layout");
static_assert(offsetof(ScissorObj, m_StateMemory) == 0x5d8, "ScissorObj layout");
static_assert(offsetof(ScissorObj, m_Scissor) == 0x628, "ScissorObj layout");
static_assert(sizeof(ScissorObj::InitArg) == 0x20, "ScissorObj::InitArg layout");
static_assert(offsetof(ScissorObj::InitArg, m_Enable) == 0x18, "ScissorObj::InitArg layout");

}  // namespace models
}  // namespace gfx
