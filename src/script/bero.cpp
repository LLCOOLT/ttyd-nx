// The script namespace `bero`.

#include <string.h>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "util/handle.h"
#include "wld/fld/cases/manager.h"
#include "wld/fld/manager.h"

const f32 BERO_SINGLE_DEGREE = 8e+01f;  // 0x7100d315c0
const f32 BERO_DOUBLE_DEGREE = 7e+01f;  // 0x7100d315c4
const f32 BERO_OUT_SPEED = 1.5e+02f;  // 0x7100d315c8
const f32 BERO_IN_SPEED = 1.5e+02f;  // 0x7100d315cc

// Sets the script functions the link `id` runs when the player enters and leaves by it (an empty
// name keeps the link's own). A new exit function is also given to the link's case, the one
// called `id` at the link's locator.
// 0x7100671330
static void UpdateMapLink(const as::string& id, const as::string& enterEvt, const as::string& exitEvt) {
    wld::fld::maplink::LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(id.c_str());
    if (link != nullptr) {
        // The size tests are basic_string's, inline.
        const as::basic_string& enter = enterEvt;
        const as::basic_string& exit = exitEvt;
        if (!enter.empty()) {
            link->m_EnterFunc = enterEvt.c_str();
        }
        if (!exit.empty()) {
            link->m_ExitFunc = exitEvt.c_str();
            wld::fld::cases::Manager* cases = wld::fld::g_Manager->m_CasesManager;
            const char* name = id.c_str();
            for (u32 i = 0; i < wld::fld::cases::Manager::OBJ_NUM; i++) {
                wld::fld::cases::Obj* obj = cases->m_Active[i];
                if (obj == nullptr || (obj->m_Flags & wld::fld::cases::Obj::FLAG_ENABLED) == 0 ||
                    strcmp(obj->m_Name, name) != 0) {
                    continue;
                }
                obj = util::GetRegistered(obj);
                if (obj != nullptr) {
                    // The case is looked up again by its slot's serial number after the
                    // comparison, as a handle would (no handle object is kept).
                    u32 type = obj->m_Type;
                    u32 index = obj->m_Index;
                    u64 serial = util::g_HandleSlots[type][index].serial;
                    if (as::string(obj->m_Locate) == as::string(link->locateOrNull())) {
                        util::HandleSlot& slot = util::g_HandleSlots[type][index];
                        wld::fld::cases::Obj* target =
                            (slot.object != nullptr && slot.serial == serial)
                                ? static_cast<wld::fld::cases::Obj*>(slot.object)
                                : nullptr;
                        const char* func = exitEvt.c_str();
                        strcpy(target->m_Func, func);
                    }
                }
                break;
            }
        }
    }
    as::Context::current()->done();
}

// The script API of namespace `bero`.
static as::RegisterGlobalProperty s_BERO_SINGLE_DEGREE("bero", "const float BERO_SINGLE_DEGREE", &BERO_SINGLE_DEGREE);
static as::RegisterGlobalProperty s_BERO_DOUBLE_DEGREE("bero", "const float BERO_DOUBLE_DEGREE", &BERO_DOUBLE_DEGREE);
static as::RegisterGlobalProperty s_BERO_OUT_SPEED("bero", "const float BERO_OUT_SPEED", &BERO_OUT_SPEED);
static as::RegisterGlobalProperty s_BERO_IN_SPEED("bero", "const float BERO_IN_SPEED", &BERO_IN_SPEED);
static as::RegisterGlobalFunction s_UpdateMapLink("bero", asFUNCTION(UpdateMapLink), "void UpdateMapLink(const string& id, const string& enter_evt, const string& exit_evt)");
