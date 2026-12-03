// The script namespace `fs`: file preloading and the file cache.

#include <cstring>
#include <functional>
#include <mutex>
#include <string>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "nn/nlib/MemoryStream.h"
#include "pouch/pouch.h"
#include "save/data/archive.h"
#include "save/data/config.h"
#include "save/manager.h"
#include "script/game.h"
#include "wld/fld/manager.h"

// The field leaves the CPU boost off.
static void DisableCpuBoost() {
    wld::fld::g_Manager->m_DisableCpuBoost = true;
    as::Context::current()->done();
}

// The maps linked to the current one are no longer loaded ahead.
static void DisableAutoPreLoad() {
    fs::g_Manager->m_AutoPreLoad = false;
    as::Context::current()->done();
}

static void EnableAutoPreLoad() {
    fs::g_Manager->m_AutoPreLoad = true;
    as::Context::current()->done();
}

// Loads the files of the map `mapId` ahead of use, with its object placements.
static void PreLoad(const as::string& mapId) {
    fs::g_Manager->preLoad(mapId.c_str(), true, false, false);
    as::Context::current()->done();
}

static void PreLoadDetail(const as::string& mapId, bool cludeDispos, bool cludeScript, bool decomped) {
    fs::g_Manager->preLoad(mapId.c_str(), cludeDispos, cludeScript, decomped);
    as::Context::current()->done();
}

// Loads the file `path` ahead of use.
static void PreLoadFile(const as::string& path) {
    fs::g_Manager->preLoadFile(path.c_str(), std::function<void(fs::CacheFile*)>(), &fs::g_Memory);
    as::Context::current()->done();
}

static void PreLoadFileDecomped(const as::string& path) {
    fs::g_Manager->preLoadFileDecomped(path.c_str(), std::function<void(fs::CacheFile*)>(), &fs::g_Memory);
    as::Context::current()->done();
}

// Turns the file cache off or on; the cache starts over either way.
static void DisableCache() {
    {
        fs::Manager* manager = fs::g_Manager;
        std::lock_guard<nn::os::ReaderWriterLock> lock(manager->m_CacheLock);
        manager->m_CacheEnabled = false;
    }
    fs::g_Manager->resetCache();
    as::Context::current()->done();
}

static void EnableCache() {
    {
        fs::Manager* manager = fs::g_Manager;
        std::lock_guard<nn::os::ReaderWriterLock> lock(manager->m_CacheLock);
        manager->m_CacheEnabled = true;
    }
    fs::g_Manager->resetCache();
    as::Context::current()->done();
}

// The script API.
static as::RegisterNamespace s_Namespace("fs");
static as::RegisterGlobalFunction s_DisableCpuBoost("fs", asFUNCTION(DisableCpuBoost), "void DisableCpuBoost()");
static as::RegisterGlobalFunction s_DisableAutoPreLoad("fs", asFUNCTION(DisableAutoPreLoad), "void DisableAutoPreLoad()");
static as::RegisterGlobalFunction s_EnableAutoPreLoad("fs", asFUNCTION(EnableAutoPreLoad), "void EnableAutoPreLoad()");
static as::RegisterGlobalFunction s_PreLoad("fs", asFUNCTION(PreLoad), "void PreLoad(const string& map_id)");
static as::RegisterGlobalFunction s_PreLoadDetail("fs", asFUNCTION(PreLoadDetail), "void PreLoadDetail(const string& map_id, bool include_dispos, bool include_script, bool decomped)");
static as::RegisterGlobalFunction s_PreLoadFile("fs", asFUNCTION(PreLoadFile), "void PreLoadFile(const string& path)");
static as::RegisterGlobalFunction s_PreLoadFileDecomped("fs", asFUNCTION(PreLoadFileDecomped), "void PreLoadFileDecomped(const string& path)");
static as::RegisterGlobalFunction s_DisableCache("fs", asFUNCTION(DisableCache), "void DisableCache()");
static as::RegisterGlobalFunction s_EnableCache("fs", asFUNCTION(EnableCache), "void EnableCache()");

// The settings file (save::data::Config). Main places these functions in this unit.
namespace save {
namespace data {

namespace {

const size_t CONFIG_BUFFER_SIZE = 0x100000;

// The settings as one record of the save archives.
// FIXME: main serializes a record at PouchData::loadSlot (0x4960), the fields after it; the
// record's type is not mapped, so this one points at the pouch.
struct ConfigRecord {
    pouch::PouchData* data;

    template <class Archive>
    void serialize(Archive& archive) {
        archive & NameValue<s32>("m_lastSaveSlot", data->saveSlot) &
            NameValue<s32>("m_rumbleLevel", data->configVibe) &
            NameValue<s32>("m_brightnessLevel", data->configBright) &
            NameValue<std::string>("m_gswEvent", data->configGswEvent) &
            NameValue<bool>("m_joinChuchurina", data->configJoinChuchurina) &
            NameValue<bool>("m_joinYoshi", data->configJoinYoshi) &
            NameValue<s32>("m_luigiStory", data->configLuigiStory) &
            NameValue<s32>("m_yoshiColor", data->configYoshiColor);
        data->loadSlot = data->saveSlot;
    }
};

// The settings of a new game. Only inlined copies exist.
inline void ResetConfig(pouch::PouchData* data) {
    data->loadSlot = 0;
    data->saveSlot = 0;
    data->configVibe = 0;
    data->configBright = 0;
    data->configGswEvent = "STG0_00";
    data->configJoinChuchurina = false;
    data->configJoinYoshi = false;
    data->configLuigiStory = 0;
    data->configYoshiColor = 0;
}

}  // namespace

// 0x7100959444
JsonReader::JsonReader(nn::nlib::InputStream* stream) : m_Parser(nullptr), m_Root(nullptr), m_Stack() {
    m_Parser = new nn::nlib::msgpack::JsonStreamParser();
    nn::nlib::msgpack::JsonStreamParserSettings settings = {0x2000, 0x8000, 0x800, 0x10, 0, false};
    m_Parser->Init(settings);
    m_Parser->Open(stream);
    // FIXME: m_Root is nlib's UniquePtr<MpObject> in main (the old root is freed here).
    m_Root = nn::nlib::msgpack::JsonStreamParser::Parse(m_Parser, false);
    m_Stack.push(m_Root);
}

// 0x710095894c
void Config::load(const char* path) {
    char defaultPath[0x100];
    std::strcpy(defaultPath, "save:/cf.bin");
    const char* file = path != nullptr ? path : defaultPath;
    Storage* storage = g_Manager->m_Storage;
    storage->open(file, nn::fs::OpenMode_Read);
    if (storage->m_Result.IsFailure()) {
        g_Manager->m_Storage->close();
        return;
    }
    u8* buffer = new u8[CONFIG_BUFFER_SIZE]();
    size_t size = 0;
    g_Manager->m_Storage->read(buffer, CONFIG_BUFFER_SIZE, &size);
    g_Manager->m_Storage->close();
    {
        nn::nlib::MemoryInputStream stream(buffer, size);
        JsonReader reader(&stream);
        pouch::PouchData* data = pouch::g_PouchData;
        ConfigRecord record = {data};
        reader & NameValue<ConfigRecord>(std::string(), record);
        // FIXME: the parser's word at +8 (read as version) set means the file did not parse.
        if (reader.version() != 0) {
            ResetConfig(pouch::g_PouchData);
        }
    }
    delete[] buffer;
}

// 0x71009595c0
void Config::save(const char* path) {
    char file[] = "save:/cf.bin";
    u8* buffer = new u8[CONFIG_BUFFER_SIZE]();
    nn::nlib::MemoryOutputStream stream(buffer, CONFIG_BUFFER_SIZE);
    {
        JsonWriter writer;
        writer.m_Generator = new JsonWriter::Generator();
        nn::nlib::msgpack::JsonStreamGeneratorSettings settings = {0x100};
        writer.m_Generator->Init(settings);
        writer.m_Generator->Open(&stream);
        ConfigRecord record = {pouch::g_PouchData};
        writer.writeRoot(record);
        if (writer.m_Generator->GetErrorValue() == 0) {
            g_Manager->m_Storage->open(file, nn::fs::OpenMode_Write | nn::fs::OpenMode_AllowAppend);
            g_Manager->m_Storage->write(buffer, stream.Pos());
            g_Manager->m_Storage->close();
        }
    }
    delete[] buffer;
}

// 0x7100959f70
JsonWriter::~JsonWriter() {
    m_Generator->Close();
    // FIXME: main frees the generator after m_Stack, as a std::unique_ptr member declared first.
    delete m_Generator;
}

// 0x710095a158
void Config::remove() {
    char file[0x100] = "save:/cf.bin";
    g_Manager->m_Storage->remove(file);
    ResetConfig(pouch::g_PouchData);
}

}  // namespace data
}  // namespace save
