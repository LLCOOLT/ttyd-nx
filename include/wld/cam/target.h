#pragma once

// What the field camera looks at (wld::cam::Target, derived from wld::HandlePtr): a fixed point
// (wld::cam::StaticTarget) or a character (wld::chr::Target, which every character owns), named through a
// wld::cam::TargetHandle.

#include "math/vector.h"
#include "types.h"
#include "wld/handle.h"

namespace wld {
namespace chr {
class Chr;
}  // namespace chr

namespace cam {

/** Something the camera can look at. */
class Target : public HandlePtr {
public:
    Target() = default;
    /** Takes a slot of the handle table `type`. */
    explicit Target(u32 type) : HandlePtr(type) {}
    /** The position looked at. */
    virtual nn::util::Vector3f getPos();
    /** The point from which the floor under it is looked for: a little above getPos. */
    virtual nn::util::Vector3f getRaisedPos();
    /**
     * Where the target is heading, from -1 to 1: to the side of the view and into its depth. The camera's
     * shifts follow it.
     */
    virtual f32 getOffsetY();
    virtual f32 getOffsetZ();
    /** The character, or null. */
    virtual chr::Chr* getChr();
};

/** A fixed point. It heads nowhere: its offsets are 0. */
class StaticTarget : public Target {
public:
    /** Takes a slot of the world's handle table. */
    StaticTarget() : Target(HANDLE_TYPE_WORLD), m_Pos() {}
    nn::util::Vector3f getPos() override;
    /** 0.1 above the point. */
    nn::util::Vector3f getRaisedPos() override;
    f32 getOffsetY() override;
    f32 getOffsetZ() override;
    chr::Chr* getChr() override;

    nn::util::Vector3f m_Pos;
};

/** Names what the camera looks at; it is empty once that is gone. */
class TargetHandle : public Handle<Target> {
public:
    virtual ~TargetHandle();
};

}  // namespace cam

namespace chr {

/** A character as a camera target (every character makes one, Chr::m_CamTarget). */
class Target : public cam::Target {
public:
    ~Target() override;
    /** The character's position, and its centre. */
    nn::util::Vector3f getPos() override;
    nn::util::Vector3f getRaisedPos() override;
    /** Half of how far the character asks the camera to look ahead (Chr::getHitOffsetY and getHitOffsetZ). */
    f32 getOffsetY() override;
    f32 getOffsetZ() override;
    chr::Chr* getChr() override;

    Chr* m_Chr;  // 0x10
};
static_assert(sizeof(Target) == 0x18, "Target layout");
static_assert(offsetof(Target, m_Chr) == 0x10, "Target layout");

}  // namespace chr
}  // namespace wld
