#include "snd/file_stream_manager.h"

#include <stdio.h>
#include <string.h>

#include <new>

#include "snd/file_manager.h"
#include "snd/manager.h"
#include "snd/name.h"
#include "snd/proxy.h"
#include "snd/target/base.h"
#include "snd/target/file.h"

namespace snd {

FileStreamManager* FileStreamManager::s_Instance;

// 0x710003dc7c
FileStreamManager::FileStreamManager(Manager* manager)
    : m_Files(), m_Streams(), m_Manager(manager), m_StreamCount(0), m_FileCount(0), m_Loading(false),
      m_Cache() {
    for (s32 i = 0; i < FILE_COUNT; i++) {
        memset(m_Files[i].m_Name, 0, sizeof(m_Files[i].m_Name));
        m_Files[i].m_Handle.clear();
        m_Files[i].m_RefCount = 0;
        m_Files[i].m_Load = false;
    }
    for (s32 i = 0; i < STREAM_COUNT; i++) {
        m_Streams[i].m_Name[0] = '\0';
        m_Streams[i].m_File = nullptr;
        m_Streams[i].m_Release = false;
    }
    for (s32 i = 0; i < CACHE_GROUP_COUNT; i++) {
        // FAKE: the read keeps the groups' clears from merging into one memset, removed as a repeat
        // of m_Cache()'s.
        __builtin_assume(m_Cache[i][0] == nullptr);
        for (s32 j = 0; j < CACHE_SIZE; j++) {
            m_Cache[i][j] = nullptr;
        }
    }
}

// 0x710003f7a0 (and the deleting destructor, 0x710003f7bc)
FileStreamManager::~FileStreamManager() {}

// 0x710003f7f8
FileStreamManager* FileStreamManager::Create(Manager* manager) {
    FileStreamManager* instance =
        new (snd::Alloc(sizeof(FileStreamManager), ALLOC_ALIGNMENT)) FileStreamManager(manager);
    s_Instance = instance;
    return instance;
}

// 0x710003f84c
void FileStreamManager::Update() {
    m_Mutex.Lock();
    m_StreamCount = 0;
    m_FileCount = 0;
    for (s32 i = 0; i < STREAM_COUNT; i++) {
        Stream& stream = m_Streams[i];
        if (stream.m_Name[0] == '\0') {
            continue;
        }
        m_StreamCount++;
        if (stream.m_File != nullptr) {
            Handle& handle = stream.m_File->m_Handle;
            if (handle.isValid() && handle.Get<target::File>()->IsLoaded() && stream.m_Release) {
                stream.m_File->m_RefCount--;
                stream.m_Name[0] = '\0';
                stream.m_File = nullptr;
                stream.m_Release = false;
            }
        }
    }

    m_Loading = false;
    for (s32 i = 0; i < FILE_COUNT; i++) {
        File& file = m_Files[i];
        if (file.m_RefCount == 0) {
            continue;
        }
        m_FileCount++;
        if (!file.m_Handle.isValid()) {
            char path[0x80];
            Sprintf(path, sizeof(path), "%s%s", g_Proxy->GetStreamDirectory(), file.m_Name);
            if (file.m_Load) {
                file.m_Handle = m_Manager->m_FileManager->OpenFile(path, 0x40);
                file.m_Handle.Get<target::File>()->Load();
            }
            file.m_Load = false;
        } else if (file.m_Handle.Get<target::File>()->IsLoaded()) {
            continue;
        }
        m_Loading = true;
    }

    for (s32 i = 0; i < FILE_COUNT; i++) {
        File& file = m_Files[i];
        if (file.m_RefCount < 1 && file.m_Handle.isValid()) {
            m_Manager->m_FileManager->CloseFile(file.m_Handle);
            memset(&file, 0, sizeof(File));
        }
    }
    m_Mutex.Unlock();
}

// 0x710003fa84
FileStreamManager::Stream* FileStreamManager::OpenStream(const char* name, bool) {
    m_Mutex.Lock();
    Stream* stream = nullptr;
    for (s32 i = 0; i < STREAM_COUNT; i++) {
        if (m_Streams[i].m_Name[0] == '\0') {
            stream = &m_Streams[i];
            break;
        }
    }
    strcpy(stream->m_Name, name);
    s32 archive;
    void* data;
    s32 id = g_Target->GetItemIdArchive(name, &archive, &data);
    stream->m_File = AddFile(static_cast<const char*>(g_Target->GetFileAddress(id, archive)));
    m_Mutex.Unlock();
    return stream;
}

// 0x710003fc4c
FileStreamManager::File* FileStreamManager::AddFile(const char* name) {
    for (s32 i = 0; i < FILE_COUNT; i++) {
        File& file = m_Files[i];
        if (file.m_RefCount != 0 && strcmp(file.m_Name, name) == 0) {
            file.m_RefCount++;
            return &file;
        }
    }
    File* file = nullptr;
    for (s32 i = 0; i < FILE_COUNT; i++) {
        if (m_Files[i].m_RefCount == 0 && !m_Files[i].m_Handle.isValid()) {
            file = &m_Files[i];
            break;
        }
    }
    // FAKE: clang 13 marks strcpy's arguments nonnull and drops the not-found (null) path; main
    // keeps it (x21 = 0 into strcpy).
    FAKE_VALUE(file);
    strcpy(file->m_Name, name);
    file->m_RefCount = 1;
    file->m_Load = true;
    return file;
}

// 0x710004008c
bool FileStreamManager::IsStreamReady(Stream* stream) {
    m_Mutex.Lock();
    File* file = stream->m_File;
    if (file != nullptr && file->m_Handle.isValid()) {
        bool loaded = file->m_Handle.Get<target::File>()->IsLoaded();
        m_Mutex.Unlock();
        return loaded;
    }
    m_Mutex.Unlock();
    return false;
}

// 0x7100040110
void FileStreamManager::CacheLoad(u32 group, const char* name) {
    s32 archive;
    void* data;
    s32 id = g_Target->GetItemIdArchive(name, &archive, &data);
    if (data != nullptr || !g_Target->IsLoaded(id, archive)) {
        return;
    }
    id = g_Target->GetItemIdArchive(name, &archive, &data);
    const char* fileName = static_cast<const char*>(g_Target->GetFileAddress(id, archive));
    File* file = AddFile(fileName);
    File** cache = m_Cache[group];
    for (s32 i = 0; i < CACHE_SIZE; i++) {
        if (cache[i] != nullptr && strcmp(cache[i]->m_Name, fileName) == 0) {
            return;
        }
    }
    // The free slot is tested by index and written through a walking pointer: main reuses every
    // slot loaded above and keeps the unrolled tests as a branch chain into one store.
    File** slot = cache;
    for (s32 i = 0; i < CACHE_SIZE; i++, slot++) {
        if (cache[i] == nullptr) {
            *slot = file;
            return;
        }
    }
}

// 0x7100040484
void FileStreamManager::CacheLoadCommon(const char* name) { CacheLoad(CACHE_COMMON, name); }

// 0x7100040490
void FileStreamManager::CacheLoadField(const char* name) { CacheLoad(CACHE_FIELD, name); }

// 0x710004049c
void FileStreamManager::CacheLoadBattle(const char* name) { CacheLoad(CACHE_BATTLE, name); }

// 0x71000404a8
void FileStreamManager::CacheUnloadFull(u32 group) {
    File** cache = m_Cache[group];
    for (s32 i = 0; i < CACHE_SIZE; i++) {
        if (cache[i] != nullptr) {
            cache[i]->m_RefCount--;
            cache[i] = nullptr;
        }
    }
}

// 0x71000406b4
void FileStreamManager::CacheUnloadCommonFull() { CacheUnloadFull(CACHE_COMMON); }

// 0x71000406bc
void FileStreamManager::CacheUnloadFieldFull() { CacheUnloadFull(CACHE_FIELD); }

// 0x71000406c4
void FileStreamManager::CacheUnloadBattleFull() { CacheUnloadFull(CACHE_BATTLE); }

// 0x71000406cc
bool FileStreamManager::IsReadyCache() {
    for (s32 group = 0; group < CACHE_GROUP_COUNT; group++) {
        for (s32 i = 0; i < CACHE_SIZE; i++) {
            File* file = m_Cache[group][i];
            if (file == nullptr) {
                continue;
            }
            if (!file->m_Handle.isValid() || !file->m_Handle.Get<target::File>()->IsLoaded()) {
                return false;
            }
        }
    }
    return true;
}

}  // namespace snd
