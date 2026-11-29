#pragma once

// The NintendoSDK's abort on a failed result. Release builds reduce NN_ABORT_UNLESS_RESULT_SUCCESS
// to a test and a call of nn::diag::detail::AbortImpl(const Result*) (an import).

#include "nn/nn_Result.h"

namespace nn {
namespace diag {
namespace detail {

[[noreturn]] void AbortImpl(const Result* result);

}  // namespace detail
}  // namespace diag
}  // namespace nn

#define NN_ABORT_UNLESS_RESULT_SUCCESS(expr)                 \
    do {                                                     \
        const ::nn::Result nnAbortResult = (expr);           \
        if (!nnAbortResult.IsSuccess()) {                    \
            ::nn::diag::detail::AbortImpl(&nnAbortResult);   \
        }                                                    \
    } while (0)

// The plain abort of a failed NN_ABORT_UNLESS, and the null test of NN_ABORT_UNLESS_NOT_NULL
// (imports).
namespace nn {
namespace diag {
namespace detail {

[[noreturn]] void AbortImpl();
bool NotNullImpl(unsigned long pointer);

}  // namespace detail
}  // namespace diag
}  // namespace nn

#define NN_ABORT_UNLESS(condition)               \
    do {                                         \
        if (!(condition)) {                      \
            ::nn::diag::detail::AbortImpl();     \
        }                                        \
    } while (0)

#define NN_ABORT_UNLESS_NOT_NULL(pointer)                                                    \
    do {                                                                                     \
        if (!::nn::diag::detail::NotNullImpl(reinterpret_cast<unsigned long>(pointer))) {    \
            ::nn::diag::detail::AbortImpl();                                                 \
        }                                                                                    \
    } while (0)

namespace nn {
namespace detail {
[[noreturn]] void UnexpectedDefaultImpl(const char* condition, const char* function, const char* file, int line);
}  // namespace detail
}  // namespace nn

// The SDK's NN_UNEXPECTED_DEFAULT: aborts from a default case that cannot be reached.
#define NN_UNEXPECTED_DEFAULT ::nn::detail::UnexpectedDefaultImpl("", "", "", 0)
