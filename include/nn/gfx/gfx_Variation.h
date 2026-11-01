#pragma once

// nn::gfx's API selection: every nn::gfx class is a template on an ApiVariation. The game uses
// one, `nn::gfx::ApiVariation<nn::gfx::ApiType<4>, nn::gfx::ApiVersion<8> >` (NVN; the RTTI of
// the game's lambdas names it).

namespace nn {
namespace gfx {

template <int Type>
class ApiType {};

template <int Version>
class ApiVersion {};

template <class TType, class TVersion>
class ApiVariation {};

typedef ApiVariation<ApiType<4>, ApiVersion<8> > DefaultApi;

}  // namespace gfx
}  // namespace nn
