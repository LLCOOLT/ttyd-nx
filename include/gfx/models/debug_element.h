#pragma once

namespace gfx {
namespace models {

// FAKE (docs/FAKES.md): whether DefaultObj::collect adds an element for debugging; always false. Out of
// line (src/gfx/element_manager.cpp), so the element is dropped at the link only.
bool IsDebugElementShown();

}  // namespace models
}  // namespace gfx
