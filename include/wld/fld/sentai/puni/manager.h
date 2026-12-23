#pragma once

// The puni squad manager (RTTI wld::fld::sentai::puni::Manager; vtable 0x7100efc258, destructors
// 0x7100a2df6c, 0x7100a2e000), which moves the characters of the puni system. The field manager
// holds it (wld::fld::Manager::m_PuniManager). Only what the mri natives call is declared; the
// method names are invented.

#include <list>

#include "math/vector.h"
#include "types.h"

namespace mri {
struct Puni;
}
struct CollisionResult;

namespace wld {
namespace fld {
namespace sentai {
namespace puni {

// The frames mri::UpdatePuniCallback has counted (0x71026098b0 in 1.0.1). move tests one side of a puni
// on even frames and the other on odd ones.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) u32 g_FrameCount;

class Manager {
public:
    Manager() {}
    virtual ~Manager();

    // Moves `puni` by its velocity against the map (0x7100a2e884).
    void move(mri::Puni* puni, s32 mode);
    // Turns `puni` to face the way it moves (0x7100a3003c).
    void turn(mri::Puni* puni);
    // What is within `distance` of `pos` along `dir` (mri::PUNI_HIT_*, PUNI_HIT_NONE for
    // nothing); the hit goes to `hit` (0x7100a3026c).
    s32 checkFloor(const math::Vec3& pos, const math::Vec3& dir, math::Vec3* hit, f32 distance);
    // Drops `puni` from `pos` by its velocity onto what is below; Puni::m_HitKind gets what it
    // landed on (0x7100a2fc2c; the falling modes call it). `pos` follows the side steps; `dir` and
    // `distance` (the way down and the speed, as checkFloor takes them) are not read.
    void fall(mri::Puni* puni, math::Vec3& pos, math::Vec3 dir, f32 distance);
    // The line tree of the characters (0x7100a2e0b4, 0x7100a2e2f4, 0x7100a2e810; provisional
    // names): every character hangs the nearest leaders of m_Leaders under it.
    void buildLines();
    mri::Puni* takeNearest(mri::Puni* puni);
    static mri::Puni* findLevel(mri::Puni* puni, mri::Puni* other);
    // The collision tests of move (0x7100a2e764, 0x7100a2f8f0, 0x7100a2fa30; provisional names).
    s32 checkHit(math::Vec3 pos, math::Vec3 dir, CollisionResult* result);
    static bool isOutsideQuad(math::Vec3 pos, math::Vec3 delta, const math::Vec3* quad);
    static math::Vec3 RotateEuler(const math::Vec3& v, const math::Vec3& rot);

    // The characters that lead a line of their own (puniModeMass adds those that join no one).
    std::list<mri::Puni*> m_Leaders;
};

// The punies' manager, while a field exists (0x71026098b8; the field's finalize deletes it).
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace puni
}  // namespace sentai
}  // namespace fld
}  // namespace wld
