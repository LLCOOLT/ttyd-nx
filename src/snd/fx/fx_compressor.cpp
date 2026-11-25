#include "snd/fx/fx_compressor.h"

namespace snd {
namespace fx {

FxCompressor::FxCompressor(Manager* owner, const char* name, s32 type) : FxBase(owner, name, type, 6) {}

void FxCompressor::Release() { FxBase::Release(); }

}  // namespace fx
}  // namespace snd
