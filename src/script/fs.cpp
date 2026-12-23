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

/** The field leaves the CPU boost off. */
static void DisableCpuBoost() {
    wld::fld::g_Manager->m_DisableCpuBoost = true;
    as::Context::current()->done();
}

/** The maps linked to the current one are no longer loaded ahead. */
static void DisableAutoPreLoad() {
    fs::g_Manager->m_AutoPreLoad = false;
    as::Context::current()->done();
}

/** Lets the game load the maps that this map's exits lead to ahead of time by itself. */
static void EnableAutoPreLoad() {
    fs::g_Manager->m_AutoPreLoad = true;
    as::Context::current()->done();
}

/** Loads the files of the map `mapId` ahead of use, with its object placements. */
static void PreLoad(const as::string& mapId) {
    fs::g_Manager->preLoad(mapId.c_str(), true, false, false);
    as::Context::current()->done();
}

/**
 * Loads the files of a map ahead of time. The flags choose whether its placement data and scripts are
 * included and whether the files are unpacked at once.
 */
static void PreLoadDetail(const as::string& mapId, bool cludeDispos, bool cludeScript, bool decomped) {
    fs::g_Manager->preLoad(mapId.c_str(), cludeDispos, cludeScript, decomped);
    as::Context::current()->done();
}

/** Loads the file `path` ahead of use. */
static void PreLoadFile(const as::string& path) {
    fs::g_Manager->preLoadFile(path.c_str(), std::function<void(fs::CacheFile*)>(), &fs::g_Memory);
    as::Context::current()->done();
}

/** Loads one file ahead of time and unpacks it. */
static void PreLoadFileDecomped(const as::string& path) {
    fs::g_Manager->preLoadFileDecomped(path.c_str(), std::function<void(fs::CacheFile*)>(), &fs::g_Memory);
    as::Context::current()->done();
}

/** Turns the file cache off or on; the cache starts over either way. */
static void DisableCache() {
    {
        fs::Manager* manager = fs::g_Manager;
        std::lock_guard<nn::os::ReaderWriterLock> lock(manager->m_CacheLock);
        manager->m_CacheEnabled = false;
    }
    fs::g_Manager->resetCache();
    as::Context::current()->done();
}

/** Keeps loaded files in memory for later use, starting with nothing kept. */
static void EnableCache() {
    {
        fs::Manager* manager = fs::g_Manager;
        std::lock_guard<nn::os::ReaderWriterLock> lock(manager->m_CacheLock);
        manager->m_CacheEnabled = true;
    }
    fs::g_Manager->resetCache();
    as::Context::current()->done();
}

/** The script API. */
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

// The settings file (save::data::Config).
namespace save {
namespace data {

namespace {

const size_t CONFIG_BUFFER_SIZE = 0x100000;

/** The settings record of PouchData (PouchData::SaveConfig, 0x4960) with the keys of the save archives. */
struct ConfigRecord {
    s32 loadSlot;
    s32 saveSlot;
    s32 configVibe;
    s32 configBright;
    std::string configGswEvent;
    bool configJoinChuchurina;
    bool configJoinYoshi;
    s32 configLuigiStory;
    s32 configYoshiColor;

    /** The names and values that are written to the settings file and read from it. */
    template <class Archive>
    void serialize(Archive& archive) {
        archive & NameValue<s32>("m_lastSaveSlot", saveSlot) & NameValue<s32>("m_rumbleLevel", configVibe) &
            NameValue<s32>("m_brightnessLevel", configBright) &
            NameValue<std::string>("m_gswEvent", configGswEvent) &
            NameValue<bool>("m_joinChuchurina", configJoinChuchurina) &
            NameValue<bool>("m_joinYoshi", configJoinYoshi) & NameValue<s32>("m_luigiStory", configLuigiStory) &
            NameValue<s32>("m_yoshiColor", configYoshiColor);
        loadSlot = saveSlot;
    }
};
static_assert(sizeof(ConfigRecord) == sizeof(pouch::PouchData::SaveConfig), "ConfigRecord layout");
static_assert(offsetof(ConfigRecord, configYoshiColor) == offsetof(pouch::PouchData::SaveConfig, configYoshiColor),
              "ConfigRecord layout");

/** The settings record of `data`. */
inline ConfigRecord& GetConfigRecord(pouch::PouchData* data) {
    return *reinterpret_cast<ConfigRecord*>(&data->config);
}

/** The settings of a new game. */
inline void ResetConfig(pouch::PouchData* data) {
    data->config.loadSlot = 0;
    data->config.saveSlot = 0;
    data->config.configVibe = 0;
    data->config.configBright = 0;
    data->config.configGswEvent = "STG0_00";
    data->config.configJoinChuchurina = false;
    data->config.configJoinYoshi = false;
    data->config.configLuigiStory = 0;
    data->config.configYoshiColor = 0;
}

}  // namespace

JsonReader::JsonReader(nn::nlib::InputStream* stream) : m_Parser(), m_Root(), m_Stack() {
    m_Parser.reset(new nn::nlib::msgpack::JsonStreamParser());
    nn::nlib::msgpack::JsonStreamParserSettings settings;
    settings.max_depth = 0x10;
    settings.max_array_size = 0x2000;
    settings.token_buffer_size = 0x800;
    settings.format = 0;
    settings.strict = false;
    settings.max_map_size = 0x8000;
    m_Parser->Init(settings);
    m_Parser->Open(stream);
    m_Root = nn::nlib::msgpack::JsonStreamParser::Parse(m_Parser.get(), nullptr);
    m_Stack.push(m_Root.get());
}

/** Reads the settings file (`path`, or the usual one) and puts its values into the pouch. */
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
        reader.readRoot(GetConfigRecord(data));
        // Unknown: what the word called `version` really is; when it is not 0 the file did not parse.
        if (reader.version() != 0) {
            ResetConfig(pouch::g_PouchData);
        }
    }
    delete[] buffer;
}

/** Gives `writer` a generator writing into `stream`. */
static inline void OpenWriter(JsonWriter& writer, nn::nlib::OutputStream* stream) {
    writer.m_Generator = new JsonWriter::Generator();
    nn::nlib::msgpack::JsonStreamGeneratorSettings settings = {0x100};
    writer.m_Generator->Init(settings);
    writer.m_Generator->Open(stream);
}

/** Writes the settings of the pouch to the settings file. */
void Config::save() {
    char file[0x100];
    std::strcpy(file, "save:/cf.bin");
    u8* buffer = new u8[CONFIG_BUFFER_SIZE]();
    {
        nn::nlib::MemoryOutputStream stream(buffer, CONFIG_BUFFER_SIZE);
        JsonWriter writer;
        OpenWriter(writer, &stream);
        writer.writeRoot(GetConfigRecord(pouch::g_PouchData));
        if (writer.m_Generator->GetErrorValue() == 0) {
            g_Manager->m_Storage->open(file, nn::fs::OpenMode_Write | nn::fs::OpenMode_AllowAppend);
            g_Manager->m_Storage->write(buffer, stream.Pos());
            g_Manager->m_Storage->close();
        }
    }
    delete[] buffer;
}

JsonWriter::~JsonWriter() { m_Generator->Close(); }

/** Deletes the settings file and sets the pouch's settings back to those of a new game. */
void Config::remove() {
    char file[0x100];
    std::strcpy(file, "save:/cf.bin");
    g_Manager->m_Storage->remove(file);
    ResetConfig(pouch::g_PouchData);
}

/** Asks the storage's thread to load the settings file. */
void Config::requestLoad(const char* path) {
    g_Manager->m_Storage->post(std::bind(&Config::load, this, path), false);
}

/** Inlined into their callers (Pouch::save, the settings windows, C_Load). */
void Config::requestSave() { g_Manager->m_Storage->post(std::bind(&Config::save, this), false); }
/** Deletes the settings file in the background. */
void Config::requestRemove() { g_Manager->m_Storage->post(std::bind(&Config::remove, this), false); }

}  // namespace data
}  // namespace save
