#pragma once

// snd::FileStreamManager: the files the sound library streams from (class name from RTTI). A
// stream names a file of the stream directory; the files are counted by their streams and their
// cache groups, loaded through the snd::FileManager while counted and released once not. The
// caches are the lists the snd::Cache* functions load for the common, field and battle sounds.

#include "snd/fnd/mutex.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Manager;

class FileStreamManager {
public:
    static const s32 FILE_COUNT = 32;
    static const s32 STREAM_COUNT = 16;
    static const s32 CACHE_GROUP_COUNT = 5;
    static const s32 CACHE_SIZE = 16;

    /** The cache groups of the snd::Cache* functions. */
    enum CacheGroup {
        CACHE_COMMON,
        CACHE_FIELD,
        CACHE_BATTLE,
    };

    struct File {
        File() : m_Name(), m_Handle(), m_RefCount(0), m_Load(false) {}

        char m_Name[0x80];
        // The snd::target::File once loading has started.
        Handle m_Handle;
        s32 m_RefCount;
        // Set when added, cleared once loading has started.
        bool m_Load;
    };

    struct Stream {
        Stream() : m_File(nullptr), m_Name(), m_Release(false) {}

        File* m_File;
        // Empty for a free stream.
        char m_Name[0x80];
        // Gives the file back once it has loaded.
        bool m_Release;
    };

    explicit FileStreamManager(Manager* manager);
    virtual ~FileStreamManager();

    /** Makes the instance in the sound library's memory. */
    static FileStreamManager* Create(Manager* manager);
    /** Starts loading the counted files and releases the others. */
    void Update();
    /**
     * Opens a stream on the file of the item `name`. The flag is unused (Voice::UpdateVoice passes
     * true).
     */
    Stream* OpenStream(const char* name, bool cache);
    /** Counts the file `name` once more, adding it if new. */
    File* AddFile(const char* name);
    /** Whether the stream's file has loaded. */
    bool IsStreamReady(Stream* stream);
    /** Adds the file of the list `name` to cache group `group`, and the wrappers for each group. */
    void CacheLoad(u32 group, const char* name);
    void CacheLoadCommon(const char* name);
    void CacheLoadField(const char* name);
    void CacheLoadBattle(const char* name);
    /** Uncounts every file of a cache group. */
    void CacheUnloadFull(u32 group);
    void CacheUnloadCommonFull();
    void CacheUnloadFieldFull();
    void CacheUnloadBattleFull();
    /** Whether every cached file has loaded. */
    bool IsReadyCache();

    // The instance.
    // Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
    static __attribute__((visibility("hidden"))) FileStreamManager* s_Instance;

    File m_Files[FILE_COUNT];
    Stream m_Streams[STREAM_COUNT];
    Manager* m_Manager;
    // The streams and files in use at the last Update, and whether a file was still loading.
    s32 m_StreamCount;
    s32 m_FileCount;
    bool m_Loading;
    fnd::Mutex m_Mutex;
    File* m_Cache[CACHE_GROUP_COUNT][CACHE_SIZE];
};

}  // namespace snd
