#include <string.h>

#include "save/manager.h"

namespace save {

const char* g_MountName = "save";

void Storage::open(const char* path, int mode) {
    mount();
    if (mode & nn::fs::OpenMode_Write) {
        {
            // Create every directory on the way to the file ("save:/" is the mount's root).
            char dir[Paths::PATH_SIZE];
            strcpy(dir, path);
            for (size_t i = m_MountNameLength + 2, length = strlen(path); i < length; i++) {
                if (dir[i] == '/') {
                    dir[i] = '\0';
                    nn::Result result = nn::fs::CreateDirectory(dir);
                    dir[i] = '/';
                    m_Result = nn::fs::IsResultPathAlreadyExists(result) ? nn::Result() : result;
                }
            }
            if (m_Result.IsFailure()) {
                return;
            }
        }
        nn::fs::DirectoryEntryType type;
        m_Result = nn::fs::GetEntryType(&type, path);
        if (nn::fs::IsResultPathNotFound(m_Result)) {
            m_Result = nn::fs::CreateFile(path, 0);
        }
        if (m_Result.IsFailure()) {
            return;
        }
    }
    m_Result = nn::fs::OpenFile(&m_File, path, mode);
}

}  // namespace save
