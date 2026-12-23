#pragma once

// What the field camera looks at (wld::cam::Target, derived from wld::HandlePtr): a fixed point
// (wld::cam::StaticTarget) or a character (wld::chr::Target, which every character owns), named through a
// wld::cam::TargetHandle. Member names are invented.

#include "math/vector.h"
#include "types.h"
#include "wld/handle.h"

namespace wld {
namespace chr {
class Chr;
}  // namespace chr

namespace cam {

class Target : public HandlePtr {
public:
    Target() = default;
    /** Takes a slot of the handle table `type`. */
    explicit Target(u32 type) : HandlePtr(type) {}
    /** Slot 2: the position looked at. */
    virtual nn::util::Vector3f getPos();
    /** Slot 3: the same, raised a little (StaticTarget: 0.1 up). */
    virtual nn::util::Vector3f getRaisedPos();
    /** Slots 4 and 5: offsets (0 for a fixed point). */
    virtual f32 getOffsetY();
    virtual f32 getOffsetZ();
    /** Slot 6: the character, or null. */
    virtual chr::Chr* getChr();
};

/** A fixed point. */
class StaticTarget : public Target {
public:
    /** Takes a slot of the world's handle table. */
    StaticTarget() : Target(HANDLE_TYPE_WORLD), m_Pos() {}
    nn::util::Vector3f getPos() override;
    nn::util::Vector3f getRaisedPos() override;
    f32 getOffsetY() override;
    f32 getOffsetZ() override;
    chr::Chr* getChr() override;

    nn::util::Vector3f m_Pos;
};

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
    /** The character's position, and its centre (the Chr virtuals getPosX ... getCenterZ). */
    nn::util::Vector3f getPos() override;
    nn::util::Vector3f getRaisedPos() override;
    /** Half the character's hit offsets. */
    f32 getOffsetY() override;
    f32 getOffsetZ() override;
    chr::Chr* getChr() override;

    Chr* m_Chr;  // 0x10
};
static_assert(sizeof(Target) == 0x18, "Target layout");
static_assert(offsetof(Target, m_Chr) == 0x10, "Target layout");

}  // namespace chr
}  // namespace wld
