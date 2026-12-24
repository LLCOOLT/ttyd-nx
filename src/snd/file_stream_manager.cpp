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

/** Every file, stream and cache entry starts out free. */
FileStreamManager::FileStreamManager(Manager* manager)
    : m_Files(), m_Streams(), m_Manager(manager), m_StreamCount(0), m_FileCount(0), m_Loading(false), m_Cache() {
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
        // FAKE: a promise to the compiler without any code. It keeps the groups' loops apart; as one clear they would
        // be dropped, since the constructor has cleared the cache before.
        __builtin_assume(m_Cache[i][0] == nullptr);
        for (s32 j = 0; j < CACHE_SIZE; j++) {
            m_Cache[i][j] = nullptr;
        }
    }
}

/** Has nothing to free. */
FileStreamManager::~FileStreamManager() {}

/** Makes the instance in the sound library's memory. */
FileStreamManager* FileStreamManager::Create(Manager* manager) {
    FileStreamManager* instance =
        new (snd::Alloc(sizeof(FileStreamManager), ALLOC_ALIGNMENT)) FileStreamManager(manager);
    s_Instance = instance;
    return instance;
}

/** Starts loading the counted files and releases the others. */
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

/**
 * Opens a stream on the file of the item `name`. The flag is unused (Voice::UpdateVoice passes
 * true).
 */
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

/** Counts the file `name` once more, adding it if new. */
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
    // FAKE: hides `file` from the optimiser, which would drop the case that every file is in use (strcpy then copies
    // to a null pointer).
    FAKE_VALUE(file);
    strcpy(file->m_Name, name);
    file->m_RefCount = 1;
    file->m_Load = true;
    return file;
}

/** Whether the stream's file has loaded. */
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

/**
 * Reads the file of the sound `name` into cache group `group`, where it stays until the group is
 * emptied.
 */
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
    File** slot = cache;
    for (s32 i = 0; i < CACHE_SIZE; i++, slot++) {
        if (cache[i] == nullptr) {
            *slot = file;
            return;
        }
    }
}

/** Reads the file of the sound `name` into the cache that is always kept. */
void FileStreamManager::CacheLoadCommon(const char* name) {
    CacheLoad(CACHE_COMMON, name);
}

/** Reads the file of the sound `name` into the cache of the field. */
void FileStreamManager::CacheLoadField(const char* name) {
    CacheLoad(CACHE_FIELD, name);
}

/** Reads the file of the sound `name` into the cache of the battle. */
void FileStreamManager::CacheLoadBattle(const char* name) {
    CacheLoad(CACHE_BATTLE, name);
}

/** Uncounts every file of a cache group. */
void FileStreamManager::CacheUnloadFull(u32 group) {
    File** cache = m_Cache[group];
    for (s32 i = 0; i < CACHE_SIZE; i++) {
        if (cache[i] != nullptr) {
            cache[i]->m_RefCount--;
            cache[i] = nullptr;
        }
    }
}

/** Empties the cache that is always kept. */
void FileStreamManager::CacheUnloadCommonFull() {
    CacheUnloadFull(CACHE_COMMON);
}

/** Empties the cache of the field. */
void FileStreamManager::CacheUnloadFieldFull() {
    CacheUnloadFull(CACHE_FIELD);
}

/** Empties the cache of the battle. */
void FileStreamManager::CacheUnloadBattleFull() {
    CacheUnloadFull(CACHE_BATTLE);
}

/** Whether every cached file has loaded. */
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
