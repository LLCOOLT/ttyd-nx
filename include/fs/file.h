#pragma once

// fs::File: one file of the game's file system, loaded on the manager's threads and shared by
// reference count. The manager keeps every file in a list sorted by the hash of its name, so
// loading the same name twice returns the same object. Subclasses parse the data once it is in
// memory (font::*FontFile, msg::*File, fs::GfxFile, fs::ElfFile, fs::ArchivePropertyFile).
//
// Data on disk can be compressed with zstd (`<name>.zst`); the file is then read in chunks that
// the manager's decode threads decompress. Files read from the ROM can be copied to a RAM disk
// mounted as "cache:", under a name made from the hash.

#include <atomic>
#include <functional>
#include <memory>

#include "nn/fs/fs_File.h"
#include "nn/nn_MemoryResource.h"
#include "nn/os/os_ReaderWriterLock.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace fs {

class Manager;

// The name of a file in the three forms the loader needs. A missing name is stored as "*".
class FilePath {
public:
    static const size_t LENGTH = 0x100;

    // 0x7100234084. An `absolute` path is not put under the content root.
    FilePath(const char* name, bool absolute);

    const char* getName() const { return m_Name[0] != '*' ? m_Name : nullptr; }
    const char* getPath() const { return m_Path[0] != '*' ? m_Path : nullptr; }
    const char* getCachePath() const { return m_CachePath[0] != '*' ? m_CachePath : nullptr; }

    // The name as given.
    char m_Name[LENGTH];
    // The path that is opened.
    char m_Path[LENGTH];
    // The copy on the RAM disk, "cache:/<hash>".
    char m_CachePath[LENGTH];
    // CRC-32 of the name: the key of the manager's file list.
    u64 m_Hash;
};

// Whether `<path>.zst` exists on disk. Defined in the manager's unit (src/fs/manager.cpp) and
// inlined at link time into the loading tasks, as in main: there the copy of ".zst" is a load
// from the other unit's string, and the buffer and the entry type sit apart from the task's frame.
bool ExistsZst(const char* path);
// The same test as CacheFile's loading task has it: main's frame there holds a path buffer of
// FilePath::LENGTH bytes, File's holds a longer one.
bool CacheExistsZst(const char* path);

// Data owned by a file, released through the deleter of whoever allocated it.
typedef std::unique_ptr<u8, std::function<void(u8*)> > FileData;

class File : public nn::util::IntrusiveListBaseNode<File> {
public:
    enum Flag {
        // Loaded ahead of use by a fs::CacheFile.
        FLAG_PRELOAD = 1 << 1,
        // The data is loaded and set up.
        FLAG_READY = 1 << 2,
        // The last reference was released before the file was ready: it is dropped once loaded.
        FLAG_DISCARD = 1 << 3,
        // The data is registered with the graphics code (a GfxFile or font file's setup).
        FLAG_REGISTERED = 1 << 4,
        // The data on disk is zstd-compressed (the `.zst` file exists).
        FLAG_COMPRESSED = 1 << 5,
        // Created by the manager and queued for loading.
        FLAG_QUEUED = 1 << 6,
        // A copy was found on the RAM disk and is read instead.
        FLAG_CACHED = 1 << 7,
        // The copy on the RAM disk is kept when the cache runs out of room.
        FLAG_CACHE_KEEP = 1 << 8,
        // The copy on the RAM disk holds the data already decompressed.
        FLAG_CACHE_DECOMPRESSED = 1 << 9,
    };

    File(Manager* manager, const char* name, nn::MemoryResource* memory, u32 flags = 0)
        : m_Manager(manager), m_RefCount(0), m_Path(name, false), m_Memory(memory), m_Size(0), m_Flags(flags),
          m_LoadTicks() {
        setFlags(flags);
    }

    virtual ~File();                    // 0x7100301f60
    // Reads the data, on a loading thread (0x7100302054).
    virtual void _loadingTask();
    // Finishes the file on the main thread once it is loaded (0x7100302834).
    virtual void _setupTask();
    // Whether the data is in use by the GPU, so freeing it waits for the frame (0x7100233524).
    virtual bool _isGpuResource() { return false; }
    // Whether the file is ready only after _setupTask (0x710023352c).
    virtual bool _needsSetup() { return false; }

    bool isFlag(u32 flag) const { return (m_Flags & flag) != 0; }
    void setFlags(u32 flags) {
        m_Lock.AcquireWriteLock();
        m_Flags = flags;
        m_Lock.ReleaseWriteLock();
    }
    void onFlag(u32 flag) {
        m_Lock.AcquireWriteLock();
        m_Flags |= flag;
        m_Lock.ReleaseWriteLock();
    }
    void offFlag(u32 flag) {
        m_Lock.AcquireWriteLock();
        m_Flags &= ~flag;
        m_Lock.ReleaseWriteLock();
    }

    const char* getName() const { return m_Path.getName(); }
    u8* getData() const { return m_Data.get(); }
    s64 getSize() const { return m_Size; }

    Manager* m_Manager;
    std::atomic<s32> m_RefCount;
    FilePath m_Path;
    nn::MemoryResource* m_Memory;
    s64 m_Size;
    FileData m_Data;
    u32 m_Flags;
    // Zeroed when loading starts; the second goes into the cache entry. Nothing else writes them.
    s64 m_LoadTicks[4];
    nn::os::ReaderWriterLock m_Lock;

private:
    // Reads a zstd file in chunks and waits until the decode threads have filled m_Data.
    void _uncompZst(nn::fs::FileHandle& handle);

protected:
    // Deletes cache copies, least recently used first, until `size` bytes fit (0x71003028bc).
    void _reserveCache(s64 size);
};

}  // namespace fs
