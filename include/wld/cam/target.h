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
    nn::util::Vector3f m_Pos;
};

class TargetHandle : public Handle<Target> {
public:
    virtual ~TargetHandle();
};

}  // namespace cam

namespace chr {

// A character as a camera target (vtable 0x7100eccde0).
class Target : public cam::Target {};

}  // namespace chr
}  // namespace wld
