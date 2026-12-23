// snd::data::GetBattleData and the battle sound data module it reads. Main reaches g_BattleElf
// directly only from this unit (it defines it) and through the GOT from snd::Battle's unit.

#include "snd/battle.h"

#include <string.h>

#include "snd/data/data.h"

namespace snd {

// The sound data of the battle `name`, null when there is none or the battle data has none of that name.
// 0x71007ea110
const BattleData* data::GetBattleData(const char* name) {
    const DataList<BattleData>* list = static_cast<const DataList<BattleData>*>(
        g_BattleElf.DynamicCast<data::DataFile>()->FindFunction("snd::data::s_battleDataList"));
    if (list == nullptr) {
        return nullptr;
    }
    for (s32 i = 0; i < list->num; i++) {
        if (strcmp(list->data[i].name, name) == 0) {
            return &list->data[i];
        }
    }
    return nullptr;
}

Handle g_BattleElf;

}  // namespace snd
