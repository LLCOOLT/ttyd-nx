#pragma once

// gfx::UpdateObj (RTTI name): an object a scene updates with its models but does not draw. Its
// unit is not decompiled; the virtual names are invented after RenderObj's slots 2 and 3, which
// SceneObj's update calls the same way (NAME_PROVENANCE.md).

#include "types.h"

namespace gfx {

class UpdateObj {
public:
    // Inlined into wld::base::Model's constructor (0x71003c7354).
    explicit UpdateObj(const char* name = nullptr) : m_State(0) { setName(name); }
    virtual ~UpdateObj();  // 0x71003c91bc
    // Deletes the object (wld::base::Model::destroy ends with the deleting destructor as a tail call).
    virtual void destroy() = 0;
    // The per-frame update; the scene's update tasks call it.
    virtual void calc() = 0;

    // Copies at most 31 characters of `name` ("<noname>" for null) into m_Name (0x71003c8eac).
    void setName(const char* name);

    char m_Name[0x20];  // 0x08
    u32 m_State;        // 0x28: cleared by the constructor
};
static_assert(sizeof(UpdateObj) == 0x30, "UpdateObj layout");
static_assert(offsetof(UpdateObj, m_State) == 0x28, "UpdateObj layout");

}  // namespace gfx
