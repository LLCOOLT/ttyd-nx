#pragma once

// What the field camera looks at (RTTI wld::cam::Target, derived from wld::HandlePtr): a fixed
// point (wld::cam::StaticTarget) or a character (wld::chr::Target, which every character owns),
// named through a wld::cam::TargetHandle. Member names are invented (NAME_PROVENANCE.md).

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
    // Takes a slot of the handle table `type`.
    explicit Target(u32 type) : HandlePtr(type) {}
    // Slot 2: the position looked at.
    virtual nn::util::Vector3f getPos();
    // Slot 3: the same, raised a little (StaticTarget: 0.1 up).
    virtual nn::util::Vector3f getRaisedPos();
    // Slots 4 and 5: offsets (0 for a fixed point).
    virtual f32 getOffsetY();
    virtual f32 getOffsetZ();
    // Slot 6: the character, or null.
    virtual chr::Chr* getChr();
};

// A fixed point (vtable 0x7100ecb2a0).
class StaticTarget : public Target {
public:
    // Takes a slot of the world's handle table.
    StaticTarget() : Target(HANDLE_TYPE_WORLD), m_Pos() {}
    nn::util::Vector3f getPos() override;        // 0x71003ccad4
    nn::util::Vector3f getRaisedPos() override;  // 0x71003ccadc
    f32 getOffsetY() override;                   // 0x71003ccb0c
    f32 getOffsetZ() override;                   // 0x71003ccb14
    chr::Chr* getChr() override;                 // 0x71003ccb1c

    nn::util::Vector3f m_Pos;
};

class TargetHandle : public Handle<Target> {
public:
    virtual ~TargetHandle();
};

}  // namespace cam

namespace chr {

// A character as a camera target (vtable 0x7100eccde0; every character makes one, Chr::m_CamTarget).
class Target : public cam::Target {
public:
    ~Target() override;  // 0x710041d518 (deleting)
    // The character's position, and its centre (the Chr virtuals getPosX ... getCenterZ).
    nn::util::Vector3f getPos() override;        // 0x710041d5a8
    nn::util::Vector3f getRaisedPos() override;  // 0x710041d620
    // Half the character's hit offsets.
    f32 getOffsetY() override;                   // 0x710041d698
    f32 getOffsetZ() override;                   // 0x710041d6c0
    chr::Chr* getChr() override;                 // 0x710041d6e8

    Chr* m_Chr;  // 0x10
};
static_assert(sizeof(Target) == 0x18, "Target layout");
static_assert(offsetof(Target, m_Chr) == 0x10, "Target layout");

}  // namespace chr
}  // namespace wld
