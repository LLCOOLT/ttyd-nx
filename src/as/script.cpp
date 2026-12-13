// as::Script: the members other units call (0x710020797c, 0x7100208108).

#include "as/script.h"

#include "as/context.h"
#include "as/file.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/memory_stream.h"
#include "as/variable.h"
#include "mem/manager.h"

namespace as {

void Script::finalize() {
    for (s32 i = 0; i < SHARED_WORK_COUNT; i++) {
        m_SharedWork[i].reset();
    }
    MemoryStream* stream = m_Stream;
    if (stream != nullptr) {
        Manager* manager = m_Manager;
        stream->~MemoryStream();
        manager->m_StreamAlloc.m_List.free(stream);
        m_Stream = nullptr;
    }
    File* file = m_File;
    if (file != nullptr) {
        file->~File();
        mem::g_Manager->GetAllocator(SCRIPT_HEAP)->Free(file);
        m_File = nullptr;
    }
}

// 0x7100208108
bool Script::isLoaded() {
    if (m_Loaded) {
        return true;
    }
    // u32 counter: the decrement has no nsw, so IndVars cannot compute the trip count and does not
    // rewrite the exit test (LFTR); LSR then keeps main's count-down IV.
    for (u32 n = m_ImportCount, i = 0; (s32)n > 0; n--, i++) {
        Script* script = m_Imports[i].get();
        if (script == nullptr || !script->isLoaded()) {
            return false;
        }
    }
    return false;
}

}  // namespace as
