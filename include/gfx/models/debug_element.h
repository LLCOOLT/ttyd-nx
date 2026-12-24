#pragma once

namespace gfx {
namespace models {

// Whether DefaultObj::collect adds an element for debugging; always false.
// FAKE: defined in src/gfx/element_manager.cpp, so that the element is only dropped at the link.
bool IsDebugElementShown();

}  // namespace models
}  // namespace gfx
