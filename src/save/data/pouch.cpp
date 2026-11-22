#include "save/data/pouch.h"

#include <stdio.h>
#include <string.h>

#include <functional>
#include <string>

#include "save/manager.h"

namespace save {
namespace data {

namespace {

const s32 BACKUP_COUNT = 16;

// The file of slot `slot`: `path` without its "_<slot>" suffix, then "_<slot>.bin" (0x71009f8af0).
std::string MakeFileName(const char* path, s32 slot) {
    char name[Paths::PATH_SIZE];
    strcpy(name, path);
    for (size_t i = strlen(name) - 1; i != 0; i--) {
        if (name[i] == '_') {
            name[i] = '\0';
            break;
        }
    }
    sprintf(name, "%s_%d.bin", std::string(name).c_str(), slot);
    return name;
}

}  // namespace

void Pouch::initSlot() {
    {
        std::string path(g_Manager->m_Paths->m_BasePath);
        size_t pos = path.find('_');
        m_Slot = pos == std::string::npos ? 0 : static_cast<s8>(path[pos + 1]) - '0';
    }
    m_WriteSlot = m_Slot;
}

void Pouch::readTask() {
    if (m_Slot == SLOT_TEMP) {
        return;
    }
    std::string path = MakeFileName(g_Manager->m_Paths->m_Path, m_Slot);
    Storage* storage = g_Manager->m_Storage;
    storage->open(path.c_str(), nn::fs::OpenMode_Read);
    if (storage->m_Result.IsSuccess()) {
        size_t size = 0;
        g_Manager->m_Storage->read(m_Buffer, BUFFER_SIZE, &size);
        if (size != 0) {
            m_IsLoaded = true;
        } else {
            m_IsMissing = true;
        }
        m_Buffer[size] = '\0';
    } else {
        m_IsMissing = true;
    }
    g_Manager->m_Storage->close();
}

const char* Pouch::remove(s32 slot, const char* path) {
    g_Manager->m_Paths->setPath(path);
    m_RemoveSlot = slot;
    g_Manager->m_Storage->post(std::bind(&Pouch::removeTask, this), false);
    return g_Manager->m_Paths->m_Path;
}

void Pouch::removeTask() {
    std::string path = MakeFileName(g_Manager->m_Paths->m_Path, m_RemoveSlot);
    g_Manager->m_Storage->remove(path.c_str());
    char backup[Paths::PATH_SIZE];
    for (s32 i = 0; i < BACKUP_COUNT; i++) {
        snprintf(backup, sizeof(backup), "%s.%02d", path.c_str(), i);
        g_Manager->m_Storage->remove(backup);
    }
}

const char* Pouch::copy(s32 slot, s32 fromSlot) {
    static std::string s_FromPath;
    static std::string s_ToPath;
    s_FromPath = MakeFileName(g_Manager->m_Paths->m_BasePath, fromSlot);
    s_ToPath = MakeFileName(g_Manager->m_Paths->m_BasePath, slot);
    g_Manager->m_Paths->setCopyPath(s_FromPath.c_str());
    g_Manager->m_Paths->setPath(s_ToPath.c_str());
    if (slot != SLOT_CURRENT) {
        m_Slot = slot;
    }
    g_Manager->m_Storage->post(std::bind(&Pouch::copyTask, this), false);
    return g_Manager->m_Paths->m_Path;
}

const char* Pouch::check(s32 slot, const char* path) {
    m_IsMissing = false;
    m_CheckSlot = slot != SLOT_CURRENT ? slot : m_Slot;
    g_Manager->m_Paths->setPath(path);
    g_Manager->m_Storage->post(std::bind(&Pouch::checkTask, this), false);
    return g_Manager->m_Paths->m_Path;
}

void Pouch::checkTask() {
    if (m_CheckSlot == SLOT_TEMP) {
        return;
    }
    std::string path = MakeFileName(g_Manager->m_Paths->m_Path, m_CheckSlot);
    Storage* storage = g_Manager->m_Storage;
    storage->open(path.c_str(), nn::fs::OpenMode_Read);
    m_IsMissing = storage->m_Result.IsFailure();
    g_Manager->m_Storage->close();
}

}  // namespace data
}  // namespace save
