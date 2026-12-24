// save::data::Pouch: the save files of the player's progress. The pouch is written as one JSON document, on the save
// thread; reading only fills a buffer, which revert turns back into the pouch.

#include "fake.h"
#include "save/data/pouch.h"

#include <stdio.h>
#include <string.h>

#include <functional>
#include <string>

#include "as/string.h"
#include "nn/nlib/MemoryStream.h"
#include "nn/time/time_Api.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "save/data/archive.h"
#include "save/data/config.h"
#include "save/manager.h"

namespace pouch {

/** The standard maps under Switch's local word and flag maps. */
template <class V>
using SwitchStdMap = std::unordered_map<detail::string, V, std::hash<detail::string>, std::equal_to<detail::string>,
                                        detail::scoped_allocator<std::pair<const detail::string, V>>>;

}  // namespace pouch

// Kept (possibly original): instantiated in src/pouch/switch.cpp, where the original has them.
extern template void pouch::SwitchStdMap<pouch::Switch::ST>::__table::__deallocate_node(pouch::SwitchStdMap<pouch::Switch::ST>::__table::__next_pointer) _NOEXCEPT;
extern template void pouch::SwitchStdMap<pouch::Switch::FT>::__table::__deallocate_node(pouch::SwitchStdMap<pouch::Switch::FT>::__table::__next_pointer) _NOEXCEPT;
extern template void pouch::SwitchStdMap<s32>::__table::__assign_multi<pouch::SwitchStdMap<s32>::__table::const_iterator>(pouch::SwitchStdMap<s32>::__table::const_iterator, pouch::SwitchStdMap<s32>::__table::const_iterator);
extern template void pouch::SwitchStdMap<bool>::__table::__assign_multi<pouch::SwitchStdMap<bool>::__table::const_iterator>(pouch::SwitchStdMap<bool>::__table::const_iterator, pouch::SwitchStdMap<bool>::__table::const_iterator);

namespace save {
namespace data {

namespace {

// Numbered copies of a save file ("<file>.00" to "<file>.15"), which removeTask deletes too. Nothing here writes them.
const s32 BACKUP_COUNT = 16;

/** The file of slot `slot`: `path` without its "_<slot>" suffix, then "_<slot>.bin". */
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

/** Takes the slot from the base path's "_<digit>" suffix. */
void Pouch::initSlot() {
    {
        std::string path(g_Manager->m_Paths->m_BasePath);
        size_t pos = path.find('_');
        m_Slot = pos == std::string::npos ? 0 : static_cast<s8>(path[pos + 1]) - '0';
    }
    m_WriteSlot = m_Slot;
}

/**
 * Reads slot `slot`'s file (SLOT_CURRENT: m_Slot, which `slot` becomes otherwise) into m_Buffer on the
 * save thread; readTask does it.
 */
const char* Pouch::read(s32 slot, const char* path) {
    m_IsMissing = false;
    if (slot != SLOT_CURRENT) {
        m_Slot = slot;
    }
    g_Manager->m_Paths->setPath(path);
    g_Manager->m_Storage->post(std::bind(&Pouch::readTask, this), false);
    return g_Manager->m_Paths->m_Path;
}

/** Reads the save file of the slot into the buffer (save thread). */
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

/**
 * Deletes slot `slot`'s file and its backups `path` names (null: the base path), on the save thread;
 * removeTask does it.
 */
const char* Pouch::remove(s32 slot, const char* path) {
    g_Manager->m_Paths->setPath(path);
    m_RemoveSlot = slot;
    g_Manager->m_Storage->post(std::bind(&Pouch::removeTask, this), false);
    return g_Manager->m_Paths->m_Path;
}

/** Deletes the save file of the slot and its backups (save thread). */
void Pouch::removeTask() {
    std::string path = MakeFileName(g_Manager->m_Paths->m_Path, m_RemoveSlot);
    g_Manager->m_Storage->remove(path.c_str());
    char backup[Paths::PATH_SIZE];
    for (s32 i = 0; i < BACKUP_COUNT; i++) {
        snprintf(backup, sizeof(backup), "%s.%02d", path.c_str(), i);
        g_Manager->m_Storage->remove(backup);
    }
}

/**
 * Copies slot `fromSlot`'s file to slot `slot` (SLOT_CURRENT: m_Slot, which `slot` becomes otherwise) on
 * the save thread; copyTask does it.
 */
const char* Pouch::copy(s32 slot, s32 fromSlot) {
    static std::string s_FromPath;
    static std::string s_ToPath;
    s_FromPath = MakeFileName(g_Manager->m_Paths->m_BasePath, fromSlot);
    s_ToPath = MakeFileName(g_Manager->m_Paths->m_BasePath, slot);
    Manager* manager = g_Manager;
    const char* from = s_FromPath.c_str();
    // FAKE: setCopyPath makes the same choice of "" again; made here too, it comes before the copy path's address.
    manager->m_Paths->setCopyPath(from != nullptr ? from : "");
    const char* to = s_ToPath.c_str();
    g_Manager->m_Paths->setPath(to);
    if (slot != SLOT_CURRENT) {
        m_Slot = slot;
    }
    g_Manager->m_Storage->post(std::bind(&Pouch::copyTask, this), false);
    return g_Manager->m_Paths->m_Path;
}

/**
 * Checks on the save thread that slot `slot` (SLOT_CURRENT: m_Slot) has a file; checkTask does it and
 * sets m_IsMissing when it has not.
 */
const char* Pouch::check(s32 slot, const char* path) {
    m_IsMissing = false;
    m_CheckSlot = slot != SLOT_CURRENT ? slot : m_Slot;
    g_Manager->m_Paths->setPath(path);
    g_Manager->m_Storage->post(std::bind(&Pouch::checkTask, this), false);
    return g_Manager->m_Paths->m_Path;
}

/** Finds out whether the slot has a save file (save thread). */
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

/** Reads a text field: an empty one clears the text, a missing one leaves it as it is. */
template <>
void JsonReader::load<std::string>(NameValue<std::string>& field) {
    MpObject* object = find(field);
    if (object != nullptr) {
        u32 size = GetSize(object);
        std::string* value = field.m_Value;
        if (size == 0) {
            value->clear();
            return;
        }
        // FAKE: the string is moved by its bytes, which only fixes the order of the loads and stores.
        void* s_ptr;
        u8 s_b0;
        u8 s_b1;
        alignas(2) u8 s_mid[14];
        if (object->IsString()) {
            std::string tmp(GetString(object), GetSize(object));
            const u8* raw = reinterpret_cast<const u8*>(&tmp);
            s_b0 = raw[0];
            s_b1 = raw[1];
            __builtin_memcpy(s_mid, raw + 2, 14);
            __builtin_memcpy(&s_ptr, raw + 16, 8);
            __builtin_memset(&tmp, 0, 2);
        } else {
            s_ptr = nullptr;
            s_b0 = 0;
            s_b1 = 0;
            __builtin_memset(s_mid, 0, 14);
        }
        alignas(std::string) u8 dstBuf[sizeof(std::string)];
        dstBuf[0] = s_b0;
        dstBuf[1] = s_b1;
        __builtin_memcpy(dstBuf + 2, s_mid, 14);
        __builtin_memcpy(dstBuf + 16, &s_ptr, 8);
        *value = std::move(*reinterpret_cast<std::string*>(dstBuf));
    }
}

}  // namespace data
}  // namespace save

#include "pouch/serialize.h"

template void pouch::PouchStatus::serialize<save::data::JsonReader>(save::data::JsonReader&);
template void pouch::PouchStatus::serialize<save::data::JsonWriter>(save::data::JsonWriter&);
template void save::data::JsonWriter::save<pouch::detail::string, s32>(
    save::data::NameValue<pouch::detail::unordered_map<pouch::detail::string, s32>>&);
template void save::data::JsonWriter::save<pouch::detail::string, bool>(
    save::data::NameValue<pouch::detail::unordered_map<pouch::detail::string, bool>>&);
template void save::data::JsonWriter::save<pouch::PouchParty>(save::data::NameValue<pouch::PouchParty>&);
template void save::data::JsonWriter::save<pouch::YuuRanking<0>>(save::data::NameValue<pouch::YuuRanking<0>>&);
template void save::data::JsonWriter::save<pouch::YuuRanking<1>>(save::data::NameValue<pouch::YuuRanking<1>>&);
template void save::data::JsonWriter::save<pouch::YuuRanking<2>>(save::data::NameValue<pouch::YuuRanking<2>>&);
template void save::data::JsonWriter::save<pouch::YuuRanking<3>>(save::data::NameValue<pouch::YuuRanking<3>>&);
template void save::data::JsonWriter::save<u8, 128>(save::data::NameValue<u8[128]>&);
template void save::data::JsonWriter::save<u8, 13>(save::data::NameValue<u8[13]>&);
namespace save {
namespace data {
#define X(T)                                          \
    template void JsonReader::load<T>(NameValue<T>&); \
    template void JsonWriter::save<T>(NameValue<T>&);
X(bool)
X(char) X(s8) X(u8) X(s16) X(u16) X(s32) X(u32) X(s64) X(u64) X(f32) template void JsonWriter::save<std::string>(NameValue<std::string>&);
}  // namespace data
}  // namespace save
template void pouch::PouchData::serialize<save::data::JsonWriter>(save::data::JsonWriter&);
template void save::data::JsonWriter::writeRoot<pouch::PouchData>(pouch::PouchData&);

namespace save {
namespace data {

namespace {

/** Reads `data` as the document's root. */
static inline void ReadRoot(JsonReader& reader, pouch::PouchData& data) {
    reader& NameValue<pouch::PouchData>("", data);
}

}  // namespace

/** Sets the story event the settings remember. */
static inline void SetGswEvent(pouch::PouchData::SaveConfig& config, const std::string& event) {
    config.configGswEvent = event;
}

/** Has the save thread write the settings. */
static inline void PostConfigSave() {
    g_Manager->m_Config->requestSave();
}

/**
 * Writes the pouch to slot `slot` (SLOT_CURRENT: m_Slot, SLOT_TEMP: only into memory) with the time of the save;
 * writeTask does it on the save thread. A real save also updates the settings: the furthest story event, whether Yoshi
 * and Ms. Mowz have joined, Yoshi's color, and whether Luigi's fifth book was found. (The function's name is invented.)
 */
const char* Pouch::save(s32 slot, const char* path) {
    m_IsMissing = false;
    s32 saveSlot;
    if ((slot & ~1) == SLOT_TEMP) {
        saveSlot = m_Slot;
    } else {
        m_Slot = slot;
        saveSlot = slot;
    }
    m_WriteSlot = slot == SLOT_CURRENT ? saveSlot : slot;
    {
        pouch::PouchData* data = pouch::g_PouchData;
        data->config.saveSlot = saveSlot;

        // The time of the save.
        nn::time::PosixTime now;
        nn::time::StandardUserSystemClock::GetCurrentTime(&now);
        nn::time::CalendarTime calendar;
        nn::time::CalendarAdditionalInfo info;
        nn::time::ToCalendarTime(&calendar, &info, now);
        data->year = calendar.year;
        data->month = calendar.month;
        data->day = calendar.day;
        data->hour = calendar.hour;
        data->minute = calendar.minute;
        data->second = calendar.second;
    }
    g_Manager->m_Paths->setPath(path);

    if (slot != SLOT_TEMP) {
        // The settings remember the furthest story progress and who has joined.
        pouch::PouchData::SaveConfig& config = pouch::g_PouchData->config;
        // FAKE: the event has no value: CompareNo never reads its object.
        const pouch::GswEvent* gsw;
        bool changed = gsw->CompareNo(as::string(std::string(config.configGswEvent).c_str()).c_str()) == 1;
        if (changed) {
            SetGswEvent(config, as::string(pouch::g_PouchData->gswEvent).c_str());
        }
        if (!config.configJoinChuchurina && pouch::g_PouchData->party[pouch::PARTY_CHUCHULINA].joined) {
            changed = true;
            config.configJoinChuchurina = true;
            // FAKE: an empty asm, so that g_PouchData is read again after this branch.
            FAKE_BARRIER();
        }
        if (!config.configJoinYoshi && pouch::g_PouchData->party[pouch::PARTY_YOSHI].joined) {
            changed = true;
            config.configJoinYoshi = true;
        }
        if (pouch::g_PouchData->party[pouch::PARTY_YOSHI].joined) {
            changed = true;
            config.configYoshiColor = pouch::g_PouchData->party[pouch::PARTY_YOSHI].color;
        }
        if (config.configLuigiStory == 0 && pouch::g_PouchData->checkItem("ITEM_KEY_LUIGI__BOOK5") != 0) {
            config.configLuigiStory = 1;
            changed = true;
        }
        if (config.loadSlot != config.saveSlot || changed) {
            PostConfigSave();
        }
    }
    g_Manager->m_Storage->post(std::bind(&Pouch::writeTask, this), false);
    return g_Manager->m_Paths->m_Path;
}

/** Writes the pouch as JSON into the save file of the slot (save thread). */
void Pouch::writeTask() {
    // FAKE: the generator's settings as a plain u32, which only changes the order of the locals in memory.
    u32 flags;
    std::string path = MakeFileName(g_Manager->m_Paths->m_Path, m_WriteSlot);
    u8* buffer = m_WriteSlot != SLOT_TEMP ? m_Buffer : m_TempBuffer;
    nn::nlib::MemoryOutputStream stream(buffer, BUFFER_SIZE);
    JsonWriter writer;
    writer.m_Generator = new JsonWriter::Generator();
    flags = 0x100;
    writer.m_Generator->Init(reinterpret_cast<const nn::nlib::msgpack::JsonStreamGeneratorSettings&>(flags));
    writer.m_Generator->Open(&stream);
    writer.writeRoot(*pouch::g_PouchData);
    if (writer.m_Generator->GetErrorValue() != 0 || m_IsMissing) {
        return;
    }
    if (m_WriteSlot == SLOT_TEMP) {
        m_HasTemp = true;
        return;
    }
    m_IsLoaded = true;
    g_Manager->m_Storage->open(path.c_str(), nn::fs::OpenMode_Write | nn::fs::OpenMode_AllowAppend);
    g_Manager->m_Storage->write(buffer, stream.Pos());
    g_Manager->m_Storage->close();
}

/**
 * Copies a save file to another slot: the pouch is read and written again, with its own title sequence
 * kept (save thread).
 */
void Pouch::copyTask() {
    Paths* paths = g_Manager->m_Paths;
    const char* toPath = paths->m_Path;
    const char* copyPath = paths->m_CopyPath;
    u8* buffer = new u8[BUFFER_SIZE]();
    size_t size = 0;
    {
        std::string fromPath = copyPath;
        g_Manager->m_Storage->open(fromPath.c_str(), nn::fs::OpenMode_Read);
        g_Manager->m_Storage->read(buffer, BUFFER_SIZE, &size);
        g_Manager->m_Storage->close();
        if (size != 0) {
            // The copy is the pouch read back and written again, keeping the title sequence.
            nn::nlib::MemoryInputStream stream(buffer, BUFFER_SIZE);
            JsonReader reader(&stream);
            s32 titleSeq = pouch::g_PouchData->titleSeq;
            pouch::g_PouchData->initGame("DEMO", false);
            pouch::g_PouchData->titleSeq = titleSeq;
            reader& NameValue<pouch::PouchData>("", *pouch::g_PouchData);
            if (reader.error() == 0) {
                nn::nlib::MemoryOutputStream outStream(buffer, BUFFER_SIZE);
                JsonWriter writer;
                writer.m_Generator = new JsonWriter::Generator();
                {
                    nn::nlib::msgpack::JsonStreamGeneratorSettings settings = {0x100};
                    writer.m_Generator->Init(settings);
                }
                writer.m_Generator->Open(&outStream);
                writer.writeRoot(*pouch::g_PouchData);
                if (writer.m_Generator->GetErrorValue() == 0) {
                    std::string file = MakeFileName(toPath, m_Slot);
                    g_Manager->m_Storage->open(file.c_str(), nn::fs::OpenMode_Write | nn::fs::OpenMode_AllowAppend);
                    g_Manager->m_Storage->write(buffer, outStream.Pos());
                    g_Manager->m_Storage->close();
                }
            }
        }
    }
    delete[] buffer;
}

/** Reads the pouch back from m_Buffer, the last slot read. */
// FAKE: noinline: the original calls it, where the compiler would copy it into its callers.
__attribute__((noinline)) void Pouch::revert() {
    if (m_IsMissing || !m_IsLoaded) {
        return;
    }
    nn::nlib::MemoryInputStream stream(m_Buffer, BUFFER_SIZE);
    JsonReader reader(&stream);
    ReadRoot(reader, *pouch::g_PouchData);
    if (reader.error() == 0) {
        pouch::g_PouchData->upgrade();
    }
}

/** Reads the pouch back from m_TempBuffer when it holds one. */
void Pouch::revertTemp() {
    if (!m_HasTemp) {
        return;
    }
    nn::nlib::MemoryInputStream stream(m_TempBuffer, BUFFER_SIZE);
    JsonReader reader(&stream);
    ReadRoot(reader, *pouch::g_PouchData);
}

}  // namespace data
}  // namespace save
