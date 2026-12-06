// gfx::element.

#include "gfx/element.h"

#include "gfx/shape.h"

namespace gfx {
namespace element {

// FAKE: in main another unit emits gfx::Shape's std::type_info, so the element filters reach it
// through the GOT. Until that unit is decompiled, this list gives it a definition linked before
// the filters' units.
extern const std::type_info* const g_OwnerTypes[] = {
    &typeid(Shape),
};

u32 Element::getBlendRank() const {
    switch (m_RenderFlags & ~0x48u) {
    case 0:
    case 0x80:
    case 0x20:
        switch (m_BlendType) {
        case 1:
        case 2:
        case 3:
        case 4:
        case 6:
            // Written as a conditional (not a case of its own) so the rank stays a variable after
            // inlining: a rank of constants per path lets InstCombine fold the callers'
            // `rank == 0` tests into the switch, which then builds no lookup table.
            return m_BlendType == 1 ? 1 : 2;
        default:
            return 0;
        }
    default:
        return 0xff;
    }
}

}  // namespace element
}  // namespace gfx
