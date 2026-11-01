// The script namespace `map_param`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace map_param_native {
HIDDEN void GetDataMinigame_Paper_Fan();
HIDDEN void GetDataMinigame_Paper_FanNum();
HIDDEN void GetDataMinigame_Paper_Aiper();
HIDDEN void GetDataMinigame_Paper_AiperNum();
}  // namespace map_param_native

using namespace map_param_native;


// The script API of namespace `map_param`.
static as::RegisterGlobalFunction s_GetDataMinigame_Paper_Fan("map_param", asFUNCTION(GetDataMinigame_Paper_Fan), "void GetDataMinigame_Paper_Fan(const as::string& elf_id, const as::string& data_id, float& m_area_w, float& m_area_h, float& m_area_d, float& m_offset_x, float& m_offset_y, float& m_offset_z)");
static as::RegisterGlobalFunction s_GetDataMinigame_Paper_Fan2("map_param", asFUNCTION(GetDataMinigame_Paper_Fan), "void GetDataMinigame_Paper_Fan(const as::string& elf_id, const int idx, float& m_area_w, float& m_area_h, float& m_area_d, float& m_offset_x, float& m_offset_y, float& m_offset_z)");
static as::RegisterGlobalFunction s_GetDataMinigame_Paper_FanNum("map_param", asFUNCTION(GetDataMinigame_Paper_FanNum), "int GetDataMinigame_Paper_FanNum(const as::string& elf_id)");
static as::RegisterGlobalFunction s_GetDataMinigame_Paper_Aiper("map_param", asFUNCTION(GetDataMinigame_Paper_Aiper), "void GetDataMinigame_Paper_Aiper(const as::string& elf_id, const as::string& data_id, float& m_perA, float& m_perB, float& m_perC, float& m_perD)");
static as::RegisterGlobalFunction s_GetDataMinigame_Paper_Aiper2("map_param", asFUNCTION(GetDataMinigame_Paper_Aiper), "void GetDataMinigame_Paper_Aiper(const as::string& elf_id, const int idx, float& m_perA, float& m_perB, float& m_perC, float& m_perD)");
static as::RegisterGlobalFunction s_GetDataMinigame_Paper_AiperNum("map_param", asFUNCTION(GetDataMinigame_Paper_AiperNum), "int GetDataMinigame_Paper_AiperNum(const as::string& elf_id)");
