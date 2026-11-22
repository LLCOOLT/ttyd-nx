// gfx::util's state helpers.

#include "gfx/util/state.h"

namespace gfx {
namespace util {

void FinalizeBlendState(nn::gfx::BlendState* state) {
    void* memory = state->GetMemory();
    state->Finalize(&g_Manager->m_Device);
    if (memory != nullptr) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(memory);
    }
}

}  // namespace util
}  // namespace gfx
