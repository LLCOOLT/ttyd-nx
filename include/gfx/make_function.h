#pragma once

// FAKE: a template that only turns a lambda into its std::function; it keeps the numbering of the file's
// lambdas.

#include <functional>

namespace gfx {

template <class Signature, class F>
auto MakeFunction(F&& function) {
    return std::function<Signature>(static_cast<F&&>(function));
}

}  // namespace gfx
