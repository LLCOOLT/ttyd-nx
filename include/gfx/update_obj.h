#pragma once

// gfx::UpdateObj (RTTI name): an object a scene updates with its models but does not draw. Its
// unit is not decompiled; the virtual names are invented after RenderObj's slots 2 and 3, which
// SceneObj's update calls the same way (NAME_PROVENANCE.md).

namespace gfx {

class UpdateObj {
public:
    virtual ~UpdateObj();  // 0x71003c91bc
    virtual bool destroy() = 0;
    // The per-frame update; the scene's update tasks call it.
    virtual void calc() = 0;
};

}  // namespace gfx
