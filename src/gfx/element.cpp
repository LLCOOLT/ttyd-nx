// gfx::element: the draw elements that models collect each frame (ModelObj::collect) and that the render
// objects pick and sort.

#include "gfx/element.h"

#include "gfx/shape.h"

namespace gfx {
namespace element {

// FAKE: a list that nothing reads. It gives gfx::Shape's type information a definition ahead of the element
// filters' files.
extern const std::type_info* const g_OwnerTypes[] = {
    &typeid(Shape),
};

/**
 * Where the element goes in the scenes' draw order: 0 for the opaque ones, 1 and 2 for the blended ones by
 * blend type, last (0xff) the elements with other render flags.
 */
u32 Element::getBlendRank() const {
    switch (m_RenderFlags & ~static_cast<u32>(RENDER_FLAG_AFTER_REFLECTION | RENDER_FLAG_CHARA)) {
    case 0:
    case RENDER_FLAG_SCENERY:
    case RENDER_FLAG_OMNI_SHADOW:
        switch (m_BlendType) {
        case BLEND_TYPE_TRANSLUCENT_DEPTH_WRITE:
        case BLEND_TYPE_TRANSLUCENT:
        case BLEND_TYPE_OTHER:
        case BLEND_TYPE_MUL:
        case BLEND_TYPE_G_TRANS:
            // FAKE: a conditional, not a case of its own.
            return m_BlendType == BLEND_TYPE_TRANSLUCENT_DEPTH_WRITE ? 1 : 2;
        default:
            return 0;
        }
    default:
        return 0xff;
    }
}

}  // namespace element
}  // namespace gfx
