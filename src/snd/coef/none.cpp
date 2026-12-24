#include "snd/coef/bi_quad_coef.h"

namespace snd {
namespace coef {

/** Passes the signal through unchanged. */
void None::Calc() {
    SetCoef(1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
}

}  // namespace coef
}  // namespace snd
