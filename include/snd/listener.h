#pragma once

// snd::Listener: where the sounds are heard from (class name from RTTI), the point 3D voices are
// heard from. Like the other sound objects it joins snd::Obj, snd::Param and snd::HandlePtr. It has
// a back-end 3D listener (m_Target) and surround data (snd::data::SurroundData) that sets it up. A
// listener can follow another (m_Follow), taking its parameters every frame; else it moves its
// position a part of the way to where it was put each frame (m_InterpolateFrames). snd::Manager
// makes them by index, uses the one at Manager::m_ListenerIndex and hands out handles to them.

#include "snd/data/data.h"
#include "snd/fnd/list.h"
#include "snd/fnd/runtime_type_info.h"
#include "snd/fnd/vec3.h"
#include "snd/handle_ptr.h"
#include "snd/name.h"
#include "snd/param.h"
#include "types.h"

namespace snd {

namespace target {
class Sound3DListener;
}  // namespace target

class Listener : public Obj, public Param, public HandlePtr {
public:
    Listener(Manager* owner, const char* name, s32 index, s32 type);
    ~Listener() override;

    /** Gives it back to the manager; nothing to do each frame. */
    void Release() override;
    void Update() override;

    SND_RUNTIME_TYPEINFO_ROOT()

    /** The position; a disabled listener is far below everything. */
    void GetPos(f32& x, f32& y, f32& z) const override;
    fnd::Vec3 GetPos() const override;
    void SetPos(f32 x, f32 y, f32 z) override;
    void SetPos(const fnd::Vec3& pos) override;

    /** Moves the parameters on by `frames`, or takes those of the listener it follows. */
    void UpdateParam(f32 frames);
    /** Sends the surround data to the back end if it changed, and the position. */
    void Apply();
    /** The back end's distances and the surround scales. */
    f32 GetInteriorSize() const;
    f32 GetUnitDistance() const;
    f32 GetDepthScale() const;
    f32 GetHeightScale() const;
    /** Hears again, or stops hearing. */
    void Enable();
    void Disable();
    /** The direction it faces. */
    void SetFront(f32 x, f32 y, f32 z);
    /** Sets the surround data, or the surround data called `name`. */
    void SetSurround(const data::SurroundData* data);
    void SetSurround(const char* name);

    fnd::ListNode<Listener> m_Node;
    target::Sound3DListener* m_Target;
    data::SurroundData m_Surround;
    // The listener it follows.
    Handle m_Follow;
    fnd::Vec3 m_Front;
    // Where it was put, and where it was before.
    fnd::Vec3 m_TargetPos;
    fnd::Vec3 m_PrevPos;
    bool m_Interpolate;
    // Set while the position must not change.
    bool m_PosLocked;
    f32 m_InterpolateFrames;
    bool m_SurroundChanged;
    bool m_Disabled;

};

}  // namespace snd
