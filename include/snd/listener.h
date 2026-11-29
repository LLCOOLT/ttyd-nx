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
    // (0x710002c894)
    Listener(Manager* owner, const char* name, s32 index, s32 type);
    // (0x710002ca2c, 0x710002cbdc)
    ~Listener() override;

    // Gives it back to the manager (0x710002cda4); nothing to do each frame (0x710002cdb0).
    void Release() override;
    void Update() override;

    SND_RUNTIME_TYPEINFO_ROOT()

    // The position; a disabled listener is far below everything (0x710002d7a4, 0x710002d824,
    // 0x710002d8d0, 0x710002d910).
    void GetPos(f32& x, f32& y, f32& z) const override;
    fnd::Vec3 GetPos() const override;
    void SetPos(f32 x, f32 y, f32 z) override;
    void SetPos(const fnd::Vec3& pos) override;

    // Moves the parameters on by `frames`, or takes those of the listener it follows
    // (0x710002cdb4).
    void UpdateParam(f32 frames);
    // Sends the surround data to the back end if it changed, and the position (0x710002d690).
    void Apply();
    // The back end's distances (0x710002d760, 0x710002d770) and the surround scales
    // (0x710002d780, 0x710002d788).
    f32 GetMaxVolumeDistance() const;
    f32 GetUnitDistance() const;
    f32 GetDepthScale() const;
    f32 GetHeightScale() const;
    // Hears again, or stops hearing (0x710002d790, 0x710002d798).
    void Enable();
    void Disable();
    // The direction it faces (0x710002d95c).
    void SetFront(f32 x, f32 y, f32 z);
    // Sets the surround data, or the surround data called `name` (0x710002d99c, 0x710002d9c8).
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

    // FIXME: the names other code knows the same functions by (the header held one partial
    // definition per user; they are merged here).
    // Slot 9 is GetPos: what the actors call GetListenerPos and the back end GetPosition.
    fnd::Vec3 GetListenerPos() const { return GetPos(); }
    fnd::Vec3 GetPosition() const { return GetPos(); }
    void GetPosition(f32& x, f32& y, f32& z) const { GetPos(x, y, z); }
    void GetPosition(f32* x, f32* y, f32* z) const { GetPos(*x, *y, *z); }
    // 0x710002d780 and 0x710002d788: how much an actor's distance on the X-Z plane and in height
    // count.
    f32 GetScaleXZ() const { return GetDepthScale(); }
    f32 GetScaleY() const { return GetHeightScale(); }
    // 0x710002d760 and 0x710002d770: the distance within which voices play at full volume (the
    // milliseconds before a release starts, to the back end) and the step the decay is applied
    // over (the milliseconds of one release frame).
    f32 GetReleaseDelay() const { return GetMaxVolumeDistance(); }
    f32 GetReleaseFrameTime() const { return GetUnitDistance(); }
    f32 GetDecayDistance() const { return GetUnitDistance(); }
};

}  // namespace snd
