#pragma once

// gfx::UpdateObj: an object a scene updates with its models but does not draw. The virtual
// functions are named after RenderObj's, which SceneObj's update calls the same way.

#include "types.h"

namespace gfx {

/** An object that a scene updates with its models but does not draw. */
class UpdateObj {
public:
    /** An object called `name`; it belongs to no scene yet. */
    explicit UpdateObj(const char* name = nullptr) : m_State(0) { setName(name); }
    virtual ~UpdateObj();
    /** Deletes the object (wld::base::Model::destroy ends with the deleting destructor as a tail call). */
    virtual void destroy() = 0;
    /** The per-frame update; the scene's update tasks call it. */
    virtual void calc() = 0;

    /** Copies at most 31 characters of `name` ("<noname>" for null) into m_Name. */
    void setName(const char* name);

    char m_Name[0x20];  // 0x08
    u32 m_State;        // 0x28: cleared by the constructor
};
static_assert(sizeof(UpdateObj) == 0x30, "UpdateObj layout");
static_assert(offsetof(UpdateObj, m_State) == 0x28, "UpdateObj layout");

}  // namespace gfx
