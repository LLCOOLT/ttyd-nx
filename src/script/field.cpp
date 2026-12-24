// The script namespace `field`: the field's parameter table, the map cache and the field's own
// script functions.

#include <stdlib.h>
#include <string.h>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/field.h"
#include "script/game.h"
#include "wld/fld/manager.h"
#include "wld/fld/system_event.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"

/** An entry of the table's index by id (wld::fld::data::s_sorted_id_list), sorted by m_Id. */
struct FieldDataId {
    const char* m_Id;
    s32 m_Index;
};

/** The object `name` of the field data module. */
static inline void* GetFieldSymbol(const char* name) {
    return g_Wld->m_FieldData.getAs<wld::res::ResElf>()->getSymbol(name);
}

/** Compares two rows of the field parameter table by id, for the search. */
static int CompareFieldDataId(const void* a, const void* b) {
    return strcmp(static_cast<const FieldDataId*>(a)->m_Id, static_cast<const FieldDataId*>(b)->m_Id);
}

/** The entry `offset` places after the one named `id` (null when there is none). */
const FieldData* GetParameter(const char* id, s32 offset) {
    const FieldData* data = static_cast<const FieldData*>(GetFieldSymbol("wld::fld::data::s_data"));
    s32 num = *static_cast<const s32*>(GetFieldSymbol("wld::fld::data::s_data_num"));
    const FieldDataId* ids = static_cast<const FieldDataId*>(GetFieldSymbol("wld::fld::data::s_sorted_id_list"));
    s32 idNum = *static_cast<const s32*>(GetFieldSymbol("wld::fld::data::s_sorted_id_list_num"));
    FieldDataId key = {id, -1};
    const FieldDataId* found =
        static_cast<const FieldDataId*>(bsearch(&key, ids, idNum, sizeof(FieldDataId), CompareFieldDataId));
    if (found != nullptr) {
        s32 index = found->m_Index + offset;
        if (index >= 0 && index < num) {
            return &data[index];
        }
    }
    return nullptr;
}

/**
 * A number of the field parameter table, 0 when it is missing. `offset` picks a row after the one called
 * `id`.
 */
static f32 GetFloatParameter(const as::string& id, s32 offset) {
    const FieldData* data = GetParameter(id.c_str(), offset);
    as::Context::current()->done();
    return data != nullptr ? data->m_Float : 0.0f;
}

/**
 * A text of the field parameter table, empty when it is missing. `offset` picks a row after the one called
 * `id`.
 */
static as::string GetStringParameter(const as::string& id, s32 offset) {
    const FieldData* data = GetParameter(id.c_str(), offset);
    as::Context::current()->done();
    if (data != nullptr && data->m_String != nullptr) {
        return as::string(data->m_String);
    }
    return as::string("");
}

/** Keeps the files of the map `mapId` in the field's cache. */
static void CacheLoad(const as::string& mapId) {
    wld::fld::g_Manager->cacheLoad(mapId.c_str());
    as::Context::current()->done();
}

/** Drops the maps CacheLoad kept. */
static void CacheUnload() {
    wld::res::g_ResManager->unloadCategory(wld::res::RES_CATEGORY_MAP_CACHE, false);
    as::Context::current()->done();
}

/** Whether a script function the field started is still running. */
static bool IsBusySystemEvent() {
    bool busy = wld::fld::g_Manager->m_SystemEvent->isRunning();
    as::Context::current()->done();
    return busy;
}

/** The script API of namespace `field`. */
static as::RegisterGlobalFunction s_GetFloatParameter("field", asFUNCTION(GetFloatParameter), "f32 GetFloatParameter(const string& id, int offset = 0)");
static as::RegisterGlobalFunction s_GetStringParameter("field", asFUNCTION(GetStringParameter), "string GetStringParameter(const string& id, int offset = 0)");
static as::RegisterGlobalFunction s_CacheLoad("field", asFUNCTION(CacheLoad), "void CacheLoad(const string& map_id)");
static as::RegisterGlobalFunction s_CacheUnload("field", asFUNCTION(CacheUnload), "void CacheUnload()");
static as::RegisterGlobalFunction s_IsBusySystemEvent("field", asFUNCTION(IsBusySystemEvent), "bool IsBusySystemEvent()");
