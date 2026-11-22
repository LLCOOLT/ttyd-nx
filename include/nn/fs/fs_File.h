#pragma once

// File access from the NintendoSDK's nn::fs (imports).

#include <stddef.h>
#include <stdint.h>

#include "nn/nn_Result.h"

namespace nn {
namespace fs {

struct FileHandle {
    void* handle;
};

enum OpenMode {
    OpenMode_Read = 1,
    OpenMode_Write = 2,
    OpenMode_AllowAppend = 4,
};

enum DirectoryEntryType {
    DirectoryEntryType_Directory = 0,
    DirectoryEntryType_File = 1,
};

struct WriteOption {
    int flags;

    static WriteOption MakeValue(int flags) {
        WriteOption option = {flags};
        return option;
    }
};

// The module of nn::fs results.
const int ResultModule = 2;
// The path does not exist.
inline bool IsResultPathNotFound(Result result) { return result.Is(ResultModule, 1); }
// The path exists already.
inline bool IsResultPathAlreadyExists(Result result) { return result.Is(ResultModule, 2); }

Result OpenFile(FileHandle* handle, const char* path, int mode);
void CloseFile(FileHandle handle);
Result FlushFile(FileHandle handle);
Result GetFileSize(int64_t* size, FileHandle handle);
Result SetFileSize(FileHandle handle, int64_t size);
Result ReadFile(FileHandle handle, int64_t offset, void* buffer, size_t size);
Result ReadFile(size_t* readSize, FileHandle handle, int64_t offset, void* buffer, size_t size);
Result WriteFile(FileHandle handle, int64_t offset, const void* buffer, size_t size,
                 const WriteOption& option);
Result CreateFile(const char* path, int64_t size);
Result DeleteFile(const char* path);
Result GetEntryType(DirectoryEntryType* type, const char* path);
Result GetFreeSpaceSize(int64_t* size, const char* path);

}  // namespace fs
}  // namespace nn
