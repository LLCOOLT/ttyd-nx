#pragma once

// Directory access from the NintendoSDK's nn::fs (imports).

#include <stdint.h>

#include "nn/fs/fs_File.h"
#include "nn/nn_Result.h"

namespace nn {
namespace fs {

struct DirectoryHandle {
    void* handle;
};

enum OpenDirectoryMode {
    OpenDirectoryMode_Directory = 1,
    OpenDirectoryMode_File = 2,
    OpenDirectoryMode_All = 3,
};

// One entry of a directory (0x310 bytes).
struct DirectoryEntry {
    char name[769];
    char reserved[3];
    char type;
    char reserved2[3];
    int64_t fileSize;
};

Result OpenDirectory(DirectoryHandle* outValue, const char* path, int mode);
Result GetDirectoryEntryCount(int64_t* outValue, DirectoryHandle handle);
Result ReadDirectory(int64_t* outValue, DirectoryEntry* entryBuffer, DirectoryHandle handle, int64_t entryBufferCount);
void CloseDirectory(DirectoryHandle handle);

}  // namespace fs
}  // namespace nn
