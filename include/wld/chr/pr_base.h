#pragma once

// The swing of a character's "Lct_PrBase_<axis>_<bone>_..." bones (the object at Chr + 0x928).
// The class and its members are named here (NAME_PROVENANCE.md): Chr::updateBefore calls entry
// before the base update and calc after it.
// FIXME: Chr maps the words from 0x958 on as its own (m_BounceTime ... m_BounceEnabled); they are
// m_Time ... m_Flags here.

#include <string>
#include <vector>

#include "math/matrix.h"
#include "types.h"

namespace gfx {
namespace lct {
class Locator;
}  // namespace lct
namespace models {
class DefaultObj;
}  // namespace models
}  // namespace gfx

namespace wld {
namespace chr {

class Chr;

class PrBase {
public:
    // A "Lct_PrBase" bone of one of the models (0xe0 bytes).
    struct Bone {
        gfx::models::DefaultObj* model;  // 0x00
        const void* resBone;             // 0x08: the bone's resource entry
        u8 axis;                         // 0x10: 0 X, 1 Y, 2 Z (the letter after "Lct_PrBase_")
        std::vector<std::string> names;  // 0x18: the bone names after the axis, split at '_'
        gfx::lct::Locator* locator;      // 0x30: the "Lct_PrBase" bone's locator
        std::string target;              // 0x38: the bone it swings (names' first)
        gfx::lct::Locator* targetLocator;  // 0x50: the locator of the bone of that name, once found
        math::Mtx43 baseMtx;             // 0x60: the target's transform when found (identity first)
        math::Mtx43 ownMtx;              // 0xa0: the bone's own
    };

    // 0x71008df8ec: takes in the character's model the first time it is seen: a Bone for each of
    // its "Lct_PrBase" bones, then each bone's target among the others.
    void entry(Chr* chr);
    // 0x71008e095c: one frame of the swing: the time by the frame time, the strength from the
    // curve over the duration, a sine of the speed turning each bone of the current model.
    void calc(Chr* chr);

    std::vector<gfx::models::DefaultObj*> m_Models;  // 0x00: the models taken in
    std::vector<Bone> m_Bones;  // 0x18
    f32 m_Time;      // 0x30: frames since the swing started
    f32 m_Speed;     // 0x34: degrees per frame
    f32 m_Duration;  // 0x38
    s32 m_Curve;     // 0x3c: the intplGetValue curve of the strength (1 to 0)
    f32 m_PowerX;    // 0x40
    f32 m_PowerZ;    // 0x44
    bool m_OnlyX;    // 0x48
    bool m_UseCos;   // 0x49: the cosine of the angle rather than its sine
    bool m_Ended;    // 0x4a: more than 10 frames passed
};
static_assert(sizeof(PrBase) == 0x50, "PrBase layout");
static_assert(offsetof(PrBase, m_Time) == 0x30, "PrBase layout");
static_assert(offsetof(PrBase, m_Ended) == 0x4a, "PrBase layout");
static_assert(sizeof(PrBase::Bone) == 0xe0, "PrBase::Bone layout");
static_assert(offsetof(PrBase::Bone, ownMtx) == 0xa0, "PrBase::Bone layout");

}  // namespace chr
}  // namespace wld
