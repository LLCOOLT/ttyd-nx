#include "save/data/pouch.h"

#include <stdio.h>
#include <string.h>

#include <functional>
#include <string>

#include "pouch/pouch.h"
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

#include "pouch/serialize.h"

template void pouch::PouchStatus::serialize<save::data::JsonReader>(save::data::JsonReader&);
template void pouch::PouchStatus::serialize<save::data::JsonWriter>(save::data::JsonWriter&);
template void save::data::JsonWriter::save<pouch::detail::string, s32>(
    save::data::NameValue<pouch::detail::unordered_map<pouch::detail::string, s32> >&);
template void save::data::JsonWriter::save<pouch::detail::string, bool>(
    save::data::NameValue<pouch::detail::unordered_map<pouch::detail::string, bool> >&);
template void save::data::JsonWriter::save<pouch::PouchParty>(save::data::NameValue<pouch::PouchParty>&);
template void save::data::JsonWriter::save<pouch::YuuRanking<0>>(save::data::NameValue<pouch::YuuRanking<0>>&);
template void save::data::JsonWriter::save<pouch::YuuRanking<1>>(save::data::NameValue<pouch::YuuRanking<1>>&);
template void save::data::JsonWriter::save<pouch::YuuRanking<2>>(save::data::NameValue<pouch::YuuRanking<2>>&);
template void save::data::JsonWriter::save<pouch::YuuRanking<3>>(save::data::NameValue<pouch::YuuRanking<3>>&);
template void save::data::JsonWriter::save<u8, 128>(save::data::NameValue<u8[128]>&);
template void save::data::JsonWriter::save<u8, 13>(save::data::NameValue<u8[13]>&);
namespace save {
namespace data {
#define X(T) template void JsonReader::load<T>(NameValue<T>&); template void JsonWriter::save<T>(NameValue<T>&);
X(bool) X(char) X(s8) X(u8) X(s16) X(u16) X(s32) X(u32) X(s64) X(u64) X(f32) X(std::string)
}
}
template void pouch::PouchData::serialize<save::data::JsonWriter>(save::data::JsonWriter&);
template void save::data::JsonWriter::writeRoot<pouch::PouchData>(pouch::PouchData&);
