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
