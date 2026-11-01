#pragma once

// gfx::SceneObj (RTTI name): a render object that draws a scene of models into its own frame
// buffer. Eight classes derive from it (SceneObjForwardDefault, SceneObjForwardOpaque,
// SceneObjAfterPP, SceneObjAfterPP2D, SceneObjAfterReflection, SceneObjOrthoClipZ,
// SceneObjOffscreen, VirtualScene). Only the members that decompiled code reads are mapped;
// their names are invented except where noted (NAME_PROVENANCE.md).

#include "gfx/render_obj.h"
#include "types.h"

namespace gfx {

namespace element {
class Manager;
}

class SceneObj : public RenderObj {
public:
    ~SceneObj() override;                          // 0x7100337a3c
    bool destroy() override;                       // 0x710032f8a8
    void calc() override;                          // 0x710032fbbc
    void makeUpdateTask() override;                // 0x7100330460
    void waitUpdateTask() override;                // 0x7100330670
    void draw(CommandBuffer& buffer) override;     // 0x7100330700
    void prepareDraw() override;                   // 0x7100330740
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;  // 0x71003307ec
    void drawPost(CommandBuffer& buffer) override;  // 0x7100330f58
    void exchangeParams(ParamArchive& archive) override;  // 0x71003313e8
    // The size the scene is drawn at: the custom size, or the manager's screen size (slot 15,
    // 0x7100331344, and slot 16, 0x7100331394).
    virtual f32 getWidth() const;
    virtual f32 getHeight() const;
    // Picks the draw elements of the scene from `manager` (slot 17, 0x7100330f5c; name from a
    // lambda).
    virtual bool _pickupCore(const element::Manager* manager);

    u8 pad_598[0x680 - 0x598];
    bool m_HasCustomSize;  // 0x680
    s32 m_CustomWidth;     // 0x684
    s32 m_CustomHeight;    // 0x688
    u8 pad_68c[0x6e8 - 0x68c];
};

}  // namespace gfx
