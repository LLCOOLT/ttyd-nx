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
    ScriptHandle* import = m_Imports;
    for (s32 i = m_ImportCount; i > 0; i--, import++) {
        Script* script = import->get();
        if (script == nullptr || !script->isLoaded()) {
            return false;
        }
    }
    return false;
}

}  // namespace as
