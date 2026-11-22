#pragma once

// FAKE: a lambda turned into a std::function by a function template with a deduced return type,
// which clang instantiates (and mangles with the lambda's type) while the caller is parsed. Main
// numbers some lambdas of a file before all the others (the uniform buffers' fill functions, the
// element filters); this gives that order.

#include <functional>

namespace gfx {

template <class Signature, class F>
auto MakeFunction(F&& function) {
    return std::function<Signature>(static_cast<F&&>(function));
}

}  // namespace gfx
