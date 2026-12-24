// The script namespace `map_param`: the parameters of the race of the 700 (yuu_03.cpp), read from the data
// modules of its map: the fans beside the course and the AI patterns of the runners.

#include <string.h>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "fs/elf_file.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/fld/manager.h"

namespace {

/** An entry of a fan table (data::minigame::paper::s_data of a fan map's module). */
struct PaperFanData {
    const char* m_Id;
    f32 m_AreaW;
    f32 m_AreaH;
    f32 m_AreaD;
    f32 m_OffsetX;
    f32 m_OffsetY;
    f32 m_OffsetZ;
};

/**
 * An entry of the module "AIper" (data::minigame::paper::s_data): the share of each of the four AI patterns among
 * the runners, in per cent.
 */
struct PaperAiperData {
    const char* m_Id;
    f32 m_PerA;
    f32 m_PerB;
    f32 m_PerC;
    f32 m_PerD;
};

/** The object `name` of the data module `elfId`. */
inline void* GetSymbol(fs::ElfFile* elf, const char* name) {
    return static_cast<fs::Elf*>(elf)->getSymbol(name);
}

}  // namespace

/** The fan `dataId` of the module `elfId`; it must be in the table. */
static void GetDataMinigame_Paper_Fan(const as::string& elfId, const as::string& dataId, f32& areaW, f32& areaH,
                                      f32& areaD, f32& offsetX, f32& offsetY, f32& offsetZ) {
    as::Context::current()->done();
    fs::ElfFile* elf = wld::fld::g_Manager->getElf(elfId.c_str());
    const char* id = dataId.c_str();
    const PaperFanData* data = static_cast<const PaperFanData*>(GetSymbol(elf, "data::minigame::paper::s_data"));
    while (strcmp(data->m_Id, id) != 0) {
        data++;
    }
    areaW = data->m_AreaW;
    areaH = data->m_AreaH;
    areaD = data->m_AreaD;
    offsetX = data->m_OffsetX;
    offsetY = data->m_OffsetY;
    offsetZ = data->m_OffsetZ;
}

/** The fan `idx` of the module `elfId`. */
static void GetDataMinigame_Paper_Fan(const as::string& elfId, s32 idx, f32& areaW, f32& areaH, f32& areaD,
                                      f32& offsetX, f32& offsetY, f32& offsetZ) {
    as::Context::current()->done();
    const PaperFanData* table = static_cast<const PaperFanData*>(
        GetSymbol(wld::fld::g_Manager->getElf(elfId.c_str()), "data::minigame::paper::s_data"));
    const PaperFanData* data = table != nullptr ? &table[idx] : nullptr;
    areaW = data->m_AreaW;
    areaH = data->m_AreaH;
    areaD = data->m_AreaD;
    offsetX = data->m_OffsetX;
    offsetY = data->m_OffsetY;
    offsetZ = data->m_OffsetZ;
}

/** The number of fans of the module `elfId` (0 without a table). */
static s32 GetDataMinigame_Paper_FanNum(const as::string& elfId) {
    as::Context::current()->done();
    const s32* num = static_cast<const s32*>(
        GetSymbol(wld::fld::g_Manager->getElf(elfId.c_str()), "data::minigame::paper::kNum"));
    return num != nullptr ? *num : 0;
}

/**
 * The shares of the four AI patterns among the runners, in per cent, of the entry `dataId` of the module `elfId`;
 * it must be in the table.
 */
static void GetDataMinigame_Paper_Aiper(const as::string& elfId, const as::string& dataId, f32& perA, f32& perB,
                                        f32& perC, f32& perD) {
    as::Context::current()->done();
    fs::ElfFile* elf = wld::fld::g_Manager->getElf(elfId.c_str());
    const char* id = dataId.c_str();
    const PaperAiperData* data = static_cast<const PaperAiperData*>(GetSymbol(elf, "data::minigame::paper::s_data"));
    while (strcmp(data->m_Id, id) != 0) {
        data++;
    }
    perA = data->m_PerA;
    perB = data->m_PerB;
    perC = data->m_PerC;
    perD = data->m_PerD;
}

/**
 * The shares of the four AI patterns among the runners, in per cent, of entry number `idx` of the module `elfId`.
 */
static void GetDataMinigame_Paper_Aiper(const as::string& elfId, s32 idx, f32& perA, f32& perB, f32& perC,
                                        f32& perD) {
    as::Context::current()->done();
    const PaperAiperData* table = static_cast<const PaperAiperData*>(
        GetSymbol(wld::fld::g_Manager->getElf(elfId.c_str()), "data::minigame::paper::s_data"));
    const PaperAiperData* data = table != nullptr ? &table[idx] : nullptr;
    perA = data->m_PerA;
    perB = data->m_PerB;
    perC = data->m_PerC;
    perD = data->m_PerD;
}

/** How many entries of shares of the runners' AI patterns the module `elfId` has. */
static s32 GetDataMinigame_Paper_AiperNum(const as::string& elfId) {
    as::Context::current()->done();
    const s32* num = static_cast<const s32*>(
        GetSymbol(wld::fld::g_Manager->getElf(elfId.c_str()), "data::minigame::paper::kNum"));
    return num != nullptr ? *num : 0;
}

/** The script API of namespace `map_param`. */
static as::RegisterGlobalFunction s_GetDataMinigame_Paper_Fan("map_param", asFUNCTIONPR(GetDataMinigame_Paper_Fan, (const as::string&, const as::string&, f32&, f32&, f32&, f32&, f32&, f32&), void), "void GetDataMinigame_Paper_Fan(const as::string& elf_id, const as::string& data_id, float& m_area_w, float& m_area_h, float& m_area_d, float& m_offset_x, float& m_offset_y, float& m_offset_z)");
static as::RegisterGlobalFunction s_GetDataMinigame_Paper_Fan2("map_param", asFUNCTIONPR(GetDataMinigame_Paper_Fan, (const as::string&, s32, f32&, f32&, f32&, f32&, f32&, f32&), void), "void GetDataMinigame_Paper_Fan(const as::string& elf_id, const int idx, float& m_area_w, float& m_area_h, float& m_area_d, float& m_offset_x, float& m_offset_y, float& m_offset_z)");
static as::RegisterGlobalFunction s_GetDataMinigame_Paper_FanNum("map_param", asFUNCTION(GetDataMinigame_Paper_FanNum), "int GetDataMinigame_Paper_FanNum(const as::string& elf_id)");
static as::RegisterGlobalFunction s_GetDataMinigame_Paper_Aiper("map_param", asFUNCTIONPR(GetDataMinigame_Paper_Aiper, (const as::string&, const as::string&, f32&, f32&, f32&, f32&), void), "void GetDataMinigame_Paper_Aiper(const as::string& elf_id, const as::string& data_id, float& m_perA, float& m_perB, float& m_perC, float& m_perD)");
static as::RegisterGlobalFunction s_GetDataMinigame_Paper_Aiper2("map_param", asFUNCTIONPR(GetDataMinigame_Paper_Aiper, (const as::string&, s32, f32&, f32&, f32&, f32&), void), "void GetDataMinigame_Paper_Aiper(const as::string& elf_id, const int idx, float& m_perA, float& m_perB, float& m_perC, float& m_perD)");
static as::RegisterGlobalFunction s_GetDataMinigame_Paper_AiperNum("map_param", asFUNCTION(GetDataMinigame_Paper_AiperNum), "int GetDataMinigame_Paper_AiperNum(const as::string& elf_id)");
