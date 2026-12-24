// The script namespace `cases`: natives that set up the field's event cases
// (wld::fld::cases::Manager::entry) and change them.

#include <new>
#include <stdio.h>
#include <string.h>
#include <typeinfo>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "fade/fade.h"
#include "script/game.h"
#include "wld/fld/cases/manager.h"
#include "wld/fld/cases/obj.h"
#include "wld/fld/find_function.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/chr/handle.h"
#include "wld/fld/cases/check_npc_other_talk.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/res/res_script.h"

// Kept (possibly original): hidden visibility: the game reaches these directly, as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

using wld::fld::cases::Check_Access;
using wld::fld::cases::Check_CrossObjCenterX;
using wld::fld::cases::Check_DbgTest;
using wld::fld::cases::Check_HitObjPushMsec;
using wld::fld::cases::Check_HitObjRelease;
using wld::fld::cases::Check_HitObjTrigger;
using wld::fld::cases::EntryData;
using wld::fld::cases::Obj;
using wld::fld::cases::ObjHandle;
using wld::fld::cases::any_unique;
using wld::chr::ChrHandle;
using wld::fld::npc::NpcHandle;
using wld::fld::gmap::Gmap;
typedef wld::fld::cases::Check_VariableIsTrue::Param VariableIsTrueParam;

namespace wld {
namespace fld {
namespace cases {

ObjHandle& ObjHandle::operator=(const ObjHandle& h) {
    assign(h.get());
    return *this;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld

using wld::fld::cases::Check_NpcOtherTalk;

// The flags of a case (Obj::m_Flags, EntryFlag), under the names the scripts have for them.
const s32 FLG_ONCE = 0x10;
const s32 FLG_LOCK = 0x20;
const s32 FLG_SYS_STOP = 0x40;
const s32 FLG_WAIT = 0x80;
const s32 FLG_NEAREST_CHECK = 0x100;
const s32 FLG_OVER_WRITE = 0x200;
const s32 FLG_UNIQUE = 0x400;
const s32 FLG_BEGIN_MATCH = 0x800;
const s32 FLG_CONTAINS_CHILD = 0x1000;
const s32 FLG_NONPLAYABLE = 0x2000;
const s32 FLG_FORCE_EXEC = 0x4000;
const s32 FLG_PLAYER_NEAR = 0x8000;

namespace {

// The hit place of a character's body (the body cases answer to the places 0, 1 and 3 too), and
// of the player pressed against a hit object.
const s32 TYPE_BODY = 2;
const s32 TYPE_PRESSED = 0x13;
// The hit place of an NPC that talks to a character.
const s32 TYPE_NPC_OTHER_TALK = 0xd;

/** Gives the case `param`. */
template <class T>
void SetParam(EntryData& data, T* param) {
    any_unique any;
    any.m_Ptr = new any_unique::any_ptr<T>(param);
    data.m_Param = static_cast<any_unique&&>(any);
}

/** The script handle of `context`: the cases run their function in the context's script. */
inline void SetScript(EntryData& data, as::Context* context) {
    data.m_Script = context->m_Script;
}

/** Adds the hit places of a body to the case `handle` names. */
inline void AddBodyPlaces(ObjHandle& handle) {
    if (Obj* obj = handle.get()) {
        obj->m_TypeMask |= 1 << 3;
        handle->m_TypeMask |= 1 << 1;
        handle->m_TypeMask |= 1 << 0;
    }
}

/** The field's cases. */
wld::fld::cases::Manager* CasesManager() {
    return wld::fld::g_Manager->m_CasesManager;
}

/** The enabled case called `name`, or null. */
inline Obj* FindEnabled(const char* name) {
    wld::fld::cases::Manager* manager = CasesManager();
    for (u32 i = 0; i < wld::fld::cases::Manager::OBJ_NUM; i++) {
        Obj* obj = manager->m_Active[i];
        if (obj != nullptr && (obj->m_Flags & Obj::FLAG_ENABLED) != 0 && strcmp(obj->m_Name, name) == 0) {
            return util::GetRegistered(obj);
        }
    }
    return nullptr;
}

/** Whether `context` still owns its slot of the handle table. */
inline bool IsRegistered(as::Context* context) {
    u32 index = context->m_HandleIndex;
    return index != as::HandlePtr::INVALID_INDEX && as::g_HandleTable[index].ptr == context;
}

}  // namespace

/** What scripts run to make and destroy the handle of a case. */
static void ConstructObjHandle(ObjHandle* self) {
    new (self) ObjHandle();
}

static void DestructObjHandle(ObjHandle* self) {
    self->~ObjHandle();
}

/** The enabled case called `name`, or an empty handle. */
static ObjHandle GetHandle(const as::string& name) {
    const char* str = name.c_str();
    wld::fld::cases::Manager* manager = CasesManager();
    Obj* found = nullptr;
    for (u32 i = 0; i < wld::fld::cases::Manager::OBJ_NUM; i++) {
        Obj* obj = manager->m_Active[i];
        if (obj != nullptr && (obj->m_Flags & Obj::FLAG_ENABLED) != 0 && strcmp(obj->m_Name, str) == 0) {
            found = obj;
            break;
        }
    }
    return ObjHandle(found);
}

/** Runs the case at once. */
static void ForceExecute(ObjHandle& handle) {
    as::Context::current()->done();
    handle->m_ForceHit = true;
}

/** Makes a test case. With `class_obj` the function is a method of that object, and `arg` is handed to it. */
ObjHandle DbgEntryTestCore(const as::string& name, CScriptAny* class_obj, const as::string& func_name,
                                  CScriptAny* arg) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = Check_DbgTest::instance();
    data.m_Name = name.c_str();
    data.m_Locate = "";
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    data.m_Type = -1;
    SetScript(data, context);
    data.m_Callback = nullptr;
    return CasesManager()->entry(data);
}

/** Makes a test case that runs a method of an object. */
static ObjHandle DbgEntryTest(const as::string& name, CScriptAny* class_obj, const as::string& func_name) {
    return DbgEntryTestCore(name, class_obj, func_name, nullptr);
}

/** Makes a test case that runs a script function. */
static ObjHandle DbgEntryTest(const as::string& name, const as::string& func_name) {
    return DbgEntryTestCore(name, nullptr, func_name, nullptr);
}

/** Makes a test case that runs a method of an object, with the argument `arg`. */
static ObjHandle DbgEntryTestArg(const as::string& name, CScriptAny* class_obj, const as::string& func_name,
                                 CScriptAny* arg) {
    return DbgEntryTestCore(name, class_obj, func_name, arg);
}

/** Makes a test case that runs a script function with the argument `arg`. */
static ObjHandle DbgEntryTestArg(const as::string& name, const as::string& func_name, CScriptAny* arg) {
    return DbgEntryTestCore(name, nullptr, func_name, arg);
}

/**
 * Makes a case that runs `func_name` when the player touches the hit object `hit_name`. With `class_obj` the
 * function is a method of that object, and `arg` is handed to it.
 */
ObjHandle EntryHitCore(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                              const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = Check_HitObjTrigger::instance();
    SetParam(data, new Check_HitObjTrigger::Param());
    data.m_Name = name.c_str();
    data.m_Locate = hit_name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    data.m_Type = hit_place;
    SetScript(data, context);
    data.m_Callback = nullptr;
    data.m_Flags = FLG_CONTAINS_CHILD;
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs the method `func_name` of an object when the player touches the hit object
 * `hit_name`.
 */
static ObjHandle EntryHit(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                          const as::string& func_name, s32 hit_place) {
    return EntryHitCore(name, hit_name, class_obj, func_name, nullptr, hit_place);
}

/** Makes a case that runs the script function `func_name` when the player touches the hit object `hit_name`. */
static ObjHandle EntryHit(const as::string& name, const as::string& hit_name, const as::string& func_name,
                          s32 hit_place) {
    return EntryHitCore(name, hit_name, nullptr, func_name, nullptr, hit_place);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the player touches
 * the hit object `hit_name`.
 */
static ObjHandle EntryHitArg(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                             const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    return EntryHitCore(name, hit_name, class_obj, func_name, arg, hit_place);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the player touches the
 * hit object `hit_name`.
 */
static ObjHandle EntryHitArg(const as::string& name, const as::string& hit_name, const as::string& func_name,
                             CScriptAny* arg, s32 hit_place) {
    return EntryHitCore(name, hit_name, nullptr, func_name, arg, hit_place);
}

/**
 * Makes a case that runs `func_name` when the player touches the map's hit object `hit_name`. With
 * `class_obj` the function is a method of that object, and `arg` is handed to it.
 */
ObjHandle EntryMapHitCore(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                                 const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    as::Context* context = as::Context::current();
    as::string map_hit_name("map/" + hit_name);
    EntryData data;
    data.m_Check = Check_HitObjTrigger::instance();
    SetParam(data, new Check_HitObjTrigger::Param());
    data.m_Name = name.c_str();
    data.m_Locate = map_hit_name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    data.m_Type = hit_place;
    SetScript(data, context);
    data.m_Callback = nullptr;
    data.m_Flags = FLG_CONTAINS_CHILD;
    as::Context::current()->done();
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs the method `func_name` of an object when the player touches the map's hit object
 * `hit_name`.
 */
static ObjHandle EntryMapHit(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                             const as::string& func_name, s32 hit_place) {
    return EntryMapHitCore(name, hit_name, class_obj, func_name, nullptr, hit_place);
}

/**
 * Makes a case that runs the script function `func_name` when the player touches the map's hit object
 * `hit_name`.
 */
static ObjHandle EntryMapHit(const as::string& name, const as::string& hit_name, const as::string& func_name,
                             s32 hit_place) {
    return EntryMapHitCore(name, hit_name, nullptr, func_name, nullptr, hit_place);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the player touches
 * the map's hit object `hit_name`.
 */
static ObjHandle EntryMapHitArg(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                                const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    return EntryMapHitCore(name, hit_name, class_obj, func_name, arg, hit_place);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the player touches the
 * map's hit object `hit_name`.
 */
static ObjHandle EntryMapHitArg(const as::string& name, const as::string& hit_name, const as::string& func_name,
                                CScriptAny* arg, s32 hit_place) {
    return EntryMapHitCore(name, hit_name, nullptr, func_name, arg, hit_place);
}

/**
 * Makes a case that runs `func_name` when the player touches the hit object `hit_name` with any part of the
 * body. With `class_obj` the function is a method of that object, and `arg` is handed to it.
 */
ObjHandle EntryHitBodyCore(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                                  const as::string& func_name, CScriptAny* arg) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = Check_HitObjTrigger::instance();
    SetParam(data, new Check_HitObjTrigger::Param());
    data.m_Name = name.c_str();
    data.m_Locate = hit_name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    data.m_Type = TYPE_BODY;
    SetScript(data, context);
    data.m_Callback = nullptr;
    data.m_Flags = FLG_CONTAINS_CHILD;
    as::Context::current()->done();
    ObjHandle handle = CasesManager()->entry(data);
    AddBodyPlaces(handle);
    return handle;
}

/**
 * Makes a case that runs the method `func_name` of an object when the player touches the hit object
 * `hit_name` with any part of the body.
 */
static ObjHandle EntryHitBody(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                              const as::string& func_name) {
    return EntryHitBodyCore(name, hit_name, class_obj, func_name, nullptr);
}

/**
 * Makes a case that runs the script function `func_name` when the player touches the hit object `hit_name` with
 * any part of the body.
 */
static ObjHandle EntryHitBody(const as::string& name, const as::string& hit_name, const as::string& func_name) {
    return EntryHitBodyCore(name, hit_name, nullptr, func_name, nullptr);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the player touches
 * the hit object `hit_name` with any part of the body.
 */
static ObjHandle EntryHitBodyArg(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                                 const as::string& func_name, CScriptAny* arg) {
    return EntryHitBodyCore(name, hit_name, class_obj, func_name, arg);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the player touches the
 * hit object `hit_name` with any part of the body.
 */
static ObjHandle EntryHitBodyArg(const as::string& name, const as::string& hit_name, const as::string& func_name,
                                 CScriptAny* arg) {
    return EntryHitBodyCore(name, hit_name, nullptr, func_name, arg);
}

/**
 * Makes a case that runs `func_name` when the player crosses the middle of the hit object `hit_name` from
 * side to side. With `class_obj` the function is a method of that object, and `arg` is handed to it.
 */
ObjHandle EntryCrossCenterXCore(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                                const as::string& func_name, CScriptAny* arg) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = Check_CrossObjCenterX::instance();
    SetParam(data, new Check_CrossObjCenterX::Param());
    data.m_Name = name.c_str();
    data.m_Locate = hit_name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    data.m_Type = TYPE_BODY;
    SetScript(data, context);
    data.m_Callback = nullptr;
    data.m_Flags = FLG_CONTAINS_CHILD;
    as::Context::current()->done();
    ObjHandle handle = CasesManager()->entry(data);
    AddBodyPlaces(handle);
    return handle;
}

/**
 * Makes a case that runs `func_name` when the player leaves the hit object `hit_name`. With `class_obj` the
 * function is a method of that object, and `arg` is handed to it.
 */
ObjHandle EntryReleaseCore(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                           const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = Check_HitObjRelease::instance();
    SetParam(data, new Check_HitObjRelease::Param());
    data.m_Name = name.c_str();
    data.m_Locate = hit_name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    data.m_Type = hit_place;
    SetScript(data, context);
    data.m_Callback = nullptr;
    data.m_Flags = FLG_CONTAINS_CHILD;
    as::Context::current()->done();
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs `func_name` when the player pushes the hit object `hit_name` for `push_msec`
 * milliseconds. With `class_obj` the function is a method of that object, and `arg` is handed to it.
 */
ObjHandle EntryPushMsecCore(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                            const as::string& func_name, CScriptAny* arg, f32 push_msec) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = Check_HitObjPushMsec::instance();
    data.m_Name = name.c_str();
    data.m_Locate = hit_name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    data.m_Type = TYPE_BODY;
    SetScript(data, context);
    data.m_Callback = nullptr;
    SetParam(data, new Check_HitObjPushMsec::Work(push_msec));
    data.m_Flags = FLG_CONTAINS_CHILD;
    as::Context::current()->done();
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs `func_name` when the player leaves the map's hit object `hit_name`. With
 * `class_obj` the function is a method of that object, and `arg` is handed to it.
 */
ObjHandle EntryMapReleaseCore(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                              const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    as::Context* context = as::Context::current();
    as::string map_hit_name("map/" + hit_name);
    EntryData data;
    data.m_Check = Check_HitObjRelease::instance();
    SetParam(data, new Check_HitObjRelease::Param());
    data.m_Name = name.c_str();
    data.m_Locate = map_hit_name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    data.m_Type = hit_place;
    SetScript(data, context);
    data.m_Callback = nullptr;
    data.m_Flags = FLG_CONTAINS_CHILD;
    as::Context::current()->done();
    return CasesManager()->entry(data);
}

namespace {

struct FakeEntryDataUninitFlags {
    FakeEntryDataUninitFlags()
        : m_Type(-1),
          m_Check(nullptr),
          m_Name(nullptr),
          m_Locate(""),
          m_Func(nullptr),
          m_Priority(1),
          m_Callback(nullptr),
          m_Arg(nullptr),
          m_Arg2(nullptr) {
        m_Script.m_Index = as::HandlePtr::INVALID_INDEX;
        m_Script.m_Serial = 0;
        m_Script.m_Ptr = nullptr;
    }

    s32 m_Type;
    u32 m_Flags;
    decltype(EntryData::m_Check) m_Check;
    const char* m_Name;
    const char* m_Locate;
    const char* m_Func;
    as::ScriptHandle m_Script;
    s32 m_Priority;
    EntryData::Callback m_Callback;
    any_unique m_Param;
    CScriptAny* m_Arg;
    CScriptAny* m_Arg2;
};

}  // namespace

/**
 * Makes a case that runs `func_name` when the hit object `hit_name` crushes the player. With `class_obj` the
 * function is a method of that object, and `arg` is handed to it.
 */
ObjHandle EntryPlayerCrushedCore(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                                 const as::string& func_name, CScriptAny* arg) {
    as::Context* context = as::Context::current();
    FakeEntryDataUninitFlags raw_data;
    EntryData& data = reinterpret_cast<EntryData&>(raw_data);
    data.m_Name = name.c_str();
    data.m_Locate = hit_name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    SetScript(data, context);
    data.m_Callback = nullptr;
    data.m_Flags = FLG_CONTAINS_CHILD;
    as::Context::current()->done();
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs `func_name` when the hit object `hit_name` presses on the player. With `class_obj`
 * the function is a method of that object, and `arg` is handed to it.
 */
ObjHandle EntryPlayerPressedCore(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                                 const as::string& func_name, CScriptAny* arg) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = Check_HitObjTrigger::instance();
    SetParam(data, new Check_HitObjTrigger::Param());
    data.m_Name = name.c_str();
    data.m_Locate = hit_name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    data.m_Type = TYPE_PRESSED;
    SetScript(data, context);
    data.m_Callback = nullptr;
    data.m_Flags = FLG_CONTAINS_CHILD;
    as::Context::current()->done();
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs `func_name` when the player opens the menu. With `class_obj` the function is a
 * method of that object, and `arg` is handed to it.
 */
ObjHandle EntryCallMenuCore(const as::string& name, CScriptAny* class_obj, const as::string& func_name,
                            CScriptAny* arg) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = wld::fld::cases::Check_CallMenu::instance();
    data.m_Name = name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    SetScript(data, context);
    data.m_Callback = nullptr;
    as::Context::current()->done();
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs `func_name` when the player calls the partner. With `class_obj` the function is a
 * method of that object, and `arg` is handed to it.
 */
ObjHandle EntryCallPartyCore(const as::string& name, CScriptAny* class_obj, const as::string& func_name,
                             CScriptAny* arg) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = wld::fld::cases::Check_CallParty::instance();
    data.m_Name = name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    SetScript(data, context);
    data.m_Callback = nullptr;
    as::Context::current()->done();
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs `func_name` when the player enters the area `hit_name`. With `class_obj` the
 * function is a method of that object, and `arg` is handed to it.
 */
ObjHandle EntryAreaInCore(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                          const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = wld::fld::cases::Check_HitObjAreaIn::instance();
    SetParam(data, new wld::fld::cases::Check_HitObjAreaIn::Param());
    data.m_Name = name.c_str();
    data.m_Locate = hit_name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    data.m_Type = hit_place;
    SetScript(data, context);
    data.m_Callback = nullptr;
    as::Context::current()->done();
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs `func_name` when the player leaves the area `hit_name`. With `class_obj` the
 * function is a method of that object, and `arg` is handed to it.
 */
ObjHandle EntryAreaOutCore(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                           const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = wld::fld::cases::Check_HitObjAreaOut::instance();
    SetParam(data, new wld::fld::cases::Check_HitObjAreaOut::Param());
    data.m_Name = name.c_str();
    data.m_Locate = hit_name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    data.m_Type = hit_place;
    SetScript(data, context);
    data.m_Callback = nullptr;
    as::Context::current()->done();
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs `func_name` when a script variable is true. With `class_obj` the function is a
 * method of that object, and `arg` is handed to it.
 */
ObjHandle EntryVariableIsTrueCore(const as::string& name, CScriptAny* class_obj, const as::string& func_name,
                                  CScriptAny* arg, bool& flag) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = wld::fld::cases::Check_VariableIsTrue::instance();
    SetParam(data, new VariableIsTrueParam());
    data.m_Name = name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    SetScript(data, context);
    data.m_Callback = nullptr;
    data.m_Param.get<VariableIsTrueParam>()->m_Flag = &flag;
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs `func_name` when a variant script variable is true. With `class_obj` the function
 * is a method of that object, and `arg` is handed to it.
 */
ObjHandle EntryVariableIsTrueVariableCore(const as::string& name, CScriptAny* class_obj,
                                          const as::string& func_name, CScriptAny* arg, as::Variable& flag) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = wld::fld::cases::Check_VariableIsTrue::instance();
    SetParam(data, new VariableIsTrueParam());
    data.m_Name = name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    SetScript(data, context);
    data.m_Callback = nullptr;
    data.m_Param.get<VariableIsTrueParam>()->m_Variable = &flag;
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs `func_name` when a script function returns true. With `class_obj` the function is a
 * method of that object, and `arg` is handed to it.
 */
ObjHandle EntryVariableIsTrueGetterCore(const as::string& name, CScriptAny* class_obj,
                                        const as::string& func_name, CScriptAny* arg,
                                        asIScriptFunction* getter) {
    as::Context* context = as::Context::current();
    EntryData data;
    data.m_Check = wld::fld::cases::Check_VariableIsTrue::instance();
    SetParam(data, new VariableIsTrueParam());
    data.m_Name = name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    SetScript(data, context);
    data.m_Callback = nullptr;
    data.m_Param.get<VariableIsTrueParam>()->setGetter(getter);
    ObjHandle handle = CasesManager()->entry(data);
    getter->Release();
    return handle;
}

/**
 * Makes a case that runs the method `func_name` of an object when the player crosses the middle of the hit
 * object `hit_name` from side to side.
 */
static ObjHandle EntryCrossCenterX(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name) {
    return EntryCrossCenterXCore(name, hit_name, class_obj, func_name, nullptr);
}

/**
 * Makes a case that runs the script function `func_name` when the player crosses the middle of the hit object
 * `hit_name` from side to side.
 */
static ObjHandle EntryCrossCenterX(const as::string& name, const as::string& hit_name, const as::string& func_name) {
    return EntryCrossCenterXCore(name, hit_name, nullptr, func_name, nullptr);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the player crosses
 * the middle of the hit object `hit_name` from side to side.
 */
static ObjHandle EntryCrossCenterXArg(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg) {
    return EntryCrossCenterXCore(name, hit_name, class_obj, func_name, arg);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the player crosses the
 * middle of the hit object `hit_name` from side to side.
 */
static ObjHandle EntryCrossCenterXArg(const as::string& name, const as::string& hit_name, const as::string& func_name, CScriptAny* arg) {
    return EntryCrossCenterXCore(name, hit_name, nullptr, func_name, arg);
}

/**
 * Makes a case that runs the method `func_name` of an object when the player leaves the hit object
 * `hit_name`.
 */
static ObjHandle EntryRelease(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, s32 hit_place) {
    return EntryReleaseCore(name, hit_name, class_obj, func_name, nullptr, hit_place);
}

/** Makes a case that runs the script function `func_name` when the player leaves the hit object `hit_name`. */
static ObjHandle EntryRelease(const as::string& name, const as::string& hit_name, const as::string& func_name, s32 hit_place) {
    return EntryReleaseCore(name, hit_name, nullptr, func_name, nullptr, hit_place);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the player leaves
 * the hit object `hit_name`.
 */
static ObjHandle EntryReleaseArg(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    return EntryReleaseCore(name, hit_name, class_obj, func_name, arg, hit_place);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the player leaves the
 * hit object `hit_name`.
 */
static ObjHandle EntryReleaseArg(const as::string& name, const as::string& hit_name, const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    return EntryReleaseCore(name, hit_name, nullptr, func_name, arg, hit_place);
}

/**
 * Makes a case that runs the method `func_name` of an object when the player pushes the hit object
 * `hit_name` for `push_msec` milliseconds.
 */
static ObjHandle EntryPushMsec(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, f32 push_msec) {
    return EntryPushMsecCore(name, hit_name, class_obj, func_name, nullptr, push_msec);
}

/**
 * Makes a case that runs the script function `func_name` when the player pushes the hit object `hit_name` for
 * `push_msec` milliseconds.
 */
static ObjHandle EntryPushMsec(const as::string& name, const as::string& hit_name, const as::string& func_name, f32 push_msec) {
    return EntryPushMsecCore(name, hit_name, nullptr, func_name, nullptr, push_msec);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the player pushes
 * the hit object `hit_name` for `push_msec` milliseconds.
 */
static ObjHandle EntryPushMsecArg(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg, f32 push_msec) {
    return EntryPushMsecCore(name, hit_name, class_obj, func_name, arg, push_msec);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the player pushes the
 * hit object `hit_name` for `push_msec` milliseconds.
 */
static ObjHandle EntryPushMsecArg(const as::string& name, const as::string& hit_name, const as::string& func_name, CScriptAny* arg, f32 push_msec) {
    return EntryPushMsecCore(name, hit_name, nullptr, func_name, arg, push_msec);
}

/**
 * Makes a case that runs the method `func_name` of an object when the player leaves the map's hit object
 * `hit_name`.
 */
static ObjHandle EntryMapRelease(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, s32 hit_place) {
    return EntryMapReleaseCore(name, hit_name, class_obj, func_name, nullptr, hit_place);
}

/**
 * Makes a case that runs the script function `func_name` when the player leaves the map's hit object
 * `hit_name`.
 */
static ObjHandle EntryMapRelease(const as::string& name, const as::string& hit_name, const as::string& func_name, s32 hit_place) {
    return EntryMapReleaseCore(name, hit_name, nullptr, func_name, nullptr, hit_place);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the player leaves
 * the map's hit object `hit_name`.
 */
static ObjHandle EntryMapReleaseArg(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    return EntryMapReleaseCore(name, hit_name, class_obj, func_name, arg, hit_place);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the player leaves the
 * map's hit object `hit_name`.
 */
static ObjHandle EntryMapReleaseArg(const as::string& name, const as::string& hit_name, const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    return EntryMapReleaseCore(name, hit_name, nullptr, func_name, arg, hit_place);
}

/**
 * Makes a case that runs the method `func_name` of an object when the hit object `hit_name` crushes the
 * player.
 */
static ObjHandle EntryPlayerCrushed(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name) {
    return EntryPlayerCrushedCore(name, hit_name, class_obj, func_name, nullptr);
}

/** Makes a case that runs the script function `func_name` when the hit object `hit_name` crushes the player. */
static ObjHandle EntryPlayerCrushed(const as::string& name, const as::string& hit_name, const as::string& func_name) {
    return EntryPlayerCrushedCore(name, hit_name, nullptr, func_name, nullptr);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the hit object
 * `hit_name` crushes the player.
 */
static ObjHandle EntryPlayerCrushedArg(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg) {
    return EntryPlayerCrushedCore(name, hit_name, class_obj, func_name, arg);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the hit object
 * `hit_name` crushes the player.
 */
static ObjHandle EntryPlayerCrushedArg(const as::string& name, const as::string& hit_name, const as::string& func_name, CScriptAny* arg) {
    return EntryPlayerCrushedCore(name, hit_name, nullptr, func_name, arg);
}

/**
 * Makes a case that runs the method `func_name` of an object when the hit object `hit_name` presses on the
 * player.
 */
static ObjHandle EntryPlayerPressed(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name) {
    return EntryPlayerPressedCore(name, hit_name, class_obj, func_name, nullptr);
}

/**
 * Makes a case that runs the script function `func_name` when the hit object `hit_name` presses on the player.
 */
static ObjHandle EntryPlayerPressed(const as::string& name, const as::string& hit_name, const as::string& func_name) {
    return EntryPlayerPressedCore(name, hit_name, nullptr, func_name, nullptr);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the hit object
 * `hit_name` presses on the player.
 */
static ObjHandle EntryPlayerPressedArg(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg) {
    return EntryPlayerPressedCore(name, hit_name, class_obj, func_name, arg);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the hit object
 * `hit_name` presses on the player.
 */
static ObjHandle EntryPlayerPressedArg(const as::string& name, const as::string& hit_name, const as::string& func_name, CScriptAny* arg) {
    return EntryPlayerPressedCore(name, hit_name, nullptr, func_name, arg);
}

/** Makes a case that runs the method `func_name` of an object when the player opens the menu. */
static ObjHandle EntryCallMenu(const as::string& name, CScriptAny* class_obj, const as::string& func_name) {
    return EntryCallMenuCore(name, class_obj, func_name, nullptr);
}

/** Makes a case that runs the script function `func_name` when the player opens the menu. */
static ObjHandle EntryCallMenu(const as::string& name, const as::string& func_name) {
    return EntryCallMenuCore(name, nullptr, func_name, nullptr);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the player opens
 * the menu.
 */
static ObjHandle EntryCallMenuArg(const as::string& name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg) {
    return EntryCallMenuCore(name, class_obj, func_name, arg);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the player opens the
 * menu.
 */
static ObjHandle EntryCallMenuArg(const as::string& name, const as::string& func_name, CScriptAny* arg) {
    return EntryCallMenuCore(name, nullptr, func_name, arg);
}

/** Makes a case that runs the method `func_name` of an object when the player calls the partner. */
static ObjHandle EntryCallParty(const as::string& name, CScriptAny* class_obj, const as::string& func_name) {
    return EntryCallPartyCore(name, class_obj, func_name, nullptr);
}

/** Makes a case that runs the script function `func_name` when the player calls the partner. */
static ObjHandle EntryCallParty(const as::string& name, const as::string& func_name) {
    return EntryCallPartyCore(name, nullptr, func_name, nullptr);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the player calls
 * the partner.
 */
static ObjHandle EntryCallPartyArg(const as::string& name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg) {
    return EntryCallPartyCore(name, class_obj, func_name, arg);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the player calls the
 * partner.
 */
static ObjHandle EntryCallPartyArg(const as::string& name, const as::string& func_name, CScriptAny* arg) {
    return EntryCallPartyCore(name, nullptr, func_name, arg);
}

/** Makes a case that runs the method `func_name` of an object when the player enters the area `hit_name`. */
static ObjHandle EntryAreaIn(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, s32 hit_place) {
    return EntryAreaInCore(name, hit_name, class_obj, func_name, nullptr, hit_place);
}

/** Makes a case that runs the script function `func_name` when the player enters the area `hit_name`. */
static ObjHandle EntryAreaIn(const as::string& name, const as::string& hit_name, const as::string& func_name, s32 hit_place) {
    return EntryAreaInCore(name, hit_name, nullptr, func_name, nullptr, hit_place);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the player enters
 * the area `hit_name`.
 */
static ObjHandle EntryAreaInArg(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    return EntryAreaInCore(name, hit_name, class_obj, func_name, arg, hit_place);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the player enters the
 * area `hit_name`.
 */
static ObjHandle EntryAreaInArg(const as::string& name, const as::string& hit_name, const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    return EntryAreaInCore(name, hit_name, nullptr, func_name, arg, hit_place);
}

/** Makes a case that runs the method `func_name` of an object when the player leaves the area `hit_name`. */
static ObjHandle EntryAreaOut(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, s32 hit_place) {
    return EntryAreaOutCore(name, hit_name, class_obj, func_name, nullptr, hit_place);
}

/** Makes a case that runs the script function `func_name` when the player leaves the area `hit_name`. */
static ObjHandle EntryAreaOut(const as::string& name, const as::string& hit_name, const as::string& func_name, s32 hit_place) {
    return EntryAreaOutCore(name, hit_name, nullptr, func_name, nullptr, hit_place);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the player leaves
 * the area `hit_name`.
 */
static ObjHandle EntryAreaOutArg(const as::string& name, const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    return EntryAreaOutCore(name, hit_name, class_obj, func_name, arg, hit_place);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the player leaves the
 * area `hit_name`.
 */
static ObjHandle EntryAreaOutArg(const as::string& name, const as::string& hit_name, const as::string& func_name, CScriptAny* arg, s32 hit_place) {
    return EntryAreaOutCore(name, hit_name, nullptr, func_name, arg, hit_place);
}

/** Makes a case that runs the method `func_name` of an object when a script variable is true. */
static ObjHandle EntryVariableIsTrue(const as::string& name, CScriptAny* class_obj, const as::string& func_name, bool& flag) {
    return EntryVariableIsTrueCore(name, class_obj, func_name, nullptr, flag);
}

/** Makes a case that runs the script function `func_name` when a script variable is true. */
static ObjHandle EntryVariableIsTrue(const as::string& name, const as::string& func_name, bool& flag) {
    return EntryVariableIsTrueCore(name, nullptr, func_name, nullptr, flag);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when a script variable
 * is true.
 */
static ObjHandle EntryVariableIsTrueArg(const as::string& name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg, bool& flag) {
    return EntryVariableIsTrueCore(name, class_obj, func_name, arg, flag);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when a script variable is
 * true.
 */
static ObjHandle EntryVariableIsTrueArg(const as::string& name, const as::string& func_name, CScriptAny* arg, bool& flag) {
    return EntryVariableIsTrueCore(name, nullptr, func_name, arg, flag);
}

/** Makes a case that runs the method `func_name` of an object when the script variant `flag` is true. */
static ObjHandle EntryVariableIsTrue(const as::string& name, CScriptAny* class_obj, const as::string& func_name, as::Variable& flag) {
    return EntryVariableIsTrueVariableCore(name, class_obj, func_name, nullptr, flag);
}

/** Makes a case that runs the script function `func_name` when the script variant `flag` is true. */
static ObjHandle EntryVariableIsTrue(const as::string& name, const as::string& func_name, as::Variable& flag) {
    return EntryVariableIsTrueVariableCore(name, nullptr, func_name, nullptr, flag);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the script variant
 * `flag` is true.
 */
static ObjHandle EntryVariableIsTrueArg(const as::string& name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg, as::Variable& flag) {
    return EntryVariableIsTrueVariableCore(name, class_obj, func_name, arg, flag);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the script variant
 * `flag` is true.
 */
static ObjHandle EntryVariableIsTrueArg(const as::string& name, const as::string& func_name, CScriptAny* arg, as::Variable& flag) {
    return EntryVariableIsTrueVariableCore(name, nullptr, func_name, arg, flag);
}

/**
 * Makes a case that runs the method `func_name` of an object when the script function `getter` returns true.
 */
static ObjHandle EntryVariableIsTrue(const as::string& name, CScriptAny* class_obj, const as::string& func_name, asIScriptFunction* getter) {
    return EntryVariableIsTrueGetterCore(name, class_obj, func_name, nullptr, getter);
}

/** Makes a case that runs the script function `func_name` when the script function `getter` returns true. */
static ObjHandle EntryVariableIsTrue(const as::string& name, const as::string& func_name, asIScriptFunction* getter) {
    return EntryVariableIsTrueGetterCore(name, nullptr, func_name, nullptr, getter);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the script function
 * `getter` returns true.
 */
static ObjHandle EntryVariableIsTrueArg(const as::string& name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg, asIScriptFunction* getter) {
    return EntryVariableIsTrueGetterCore(name, class_obj, func_name, arg, getter);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the script function
 * `getter` returns true.
 */
static ObjHandle EntryVariableIsTrueArg(const as::string& name, const as::string& func_name, CScriptAny* arg, asIScriptFunction* getter) {
    return EntryVariableIsTrueGetterCore(name, nullptr, func_name, arg, getter);
}

/** Makes a case that runs the method `func_name` of an object when a constant script variable is true. */
static ObjHandle EntryVariableIsTrueConst(const as::string& name, CScriptAny* class_obj, const as::string& func_name, asIScriptFunction* getter) {
    return EntryVariableIsTrueGetterCore(name, class_obj, func_name, nullptr, getter);
}

/** Makes a case that runs the script function `func_name` when a constant script variable is true. */
static ObjHandle EntryVariableIsTrueConst(const as::string& name, const as::string& func_name, asIScriptFunction* getter) {
    return EntryVariableIsTrueGetterCore(name, nullptr, func_name, nullptr, getter);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when a constant script
 * variable is true.
 */
static ObjHandle EntryVariableIsTrueConstArg(const as::string& name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg, asIScriptFunction* getter) {
    return EntryVariableIsTrueGetterCore(name, class_obj, func_name, arg, getter);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when a constant script
 * variable is true.
 */
static ObjHandle EntryVariableIsTrueConstArg(const as::string& name, const as::string& func_name, CScriptAny* arg, asIScriptFunction* getter) {
    return EntryVariableIsTrueGetterCore(name, nullptr, func_name, arg, getter);
}

/** Lets the case answer to the hit place `hit_place` too. */
static void AddHitPlace(ObjHandle handle, s32 hit_place) {
    if (Obj* obj = handle.get()) {
        obj->m_TypeMask |= 1 << hit_place;
    }
    as::Context::current()->done();
}

/** Disables the cases called `name` that run `func_name` (all of them for an empty name). */
static void Cancel(as::string& name, CScriptAny* class_obj, as::string& func_name) {
    bool has_func = func_name.c_str()[0] != '\0';
    const char* str = name.c_str();
    const char* func = has_func ? func_name.c_str() : nullptr;
    CasesManager()->cancel(str, class_obj, func);
    as::Context::current()->done();
}

/** Disables the cases called `name` that run `func_name` (all of them for an empty name). */
static void Cancel(as::string& name, as::string& func_name) {
    bool has_func = func_name.c_str()[0] != '\0';
    const char* str = name.c_str();
    const char* func = has_func ? func_name.c_str() : nullptr;
    CasesManager()->cancel(str, nullptr, func);
    as::Context::current()->done();
}

/** Disables one case, unless it is marked to be kept. */
static void Cancel(ObjHandle handle) {
    if (Obj* obj = handle.get()) {
        if ((obj->m_Flags & Obj::FLAG_KEEP) == 0) {
            obj->m_Flags &= ~Obj::FLAG_ENABLED;
            obj->m_Check->onCancel(obj);
        }
    }
    as::Context::current()->done();
}

/** Enables an object's cases called `name` that run `func_name` again. */
static void Uncancel(const as::string& name, CScriptAny* class_obj, const as::string& func_name) {
    bool has_func = func_name.c_str()[0] != '\0';
    const char* str = name.c_str();
    const char* func = has_func ? func_name.c_str() : nullptr;
    CasesManager()->uncancel(str, class_obj, func);
    as::Context::current()->done();
}

/** Enables the cases called `name` that run `func_name` again. */
static void Uncancel(const as::string& name, const as::string& func_name) {
    bool has_func = func_name.c_str()[0] != '\0';
    const char* str = name.c_str();
    const char* func = has_func ? func_name.c_str() : nullptr;
    CasesManager()->uncancel(str, nullptr, func);
    as::Context::current()->done();
}

/** Enables one case again. */
static void Uncancel(ObjHandle handle) {
    if (Obj* obj = handle.get()) {
        obj->m_Flags |= Obj::FLAG_ENABLED;
        obj->m_Check->onUncancel(obj);
    }
    as::Context::current()->done();
}

/** Sets `flag` on the enabled case called `name`. */
static void EnableFlag(const as::string& name, s32 flag) {
    const char* str = name.c_str();
    if (Obj* obj = FindEnabled(str)) {
        obj->m_Flags |= flag;
    }
    as::Context::current()->done();
}

/** Sets `flag` on one case. */
static void EnableFlag(ObjHandle handle, s32 flag) {
    if (Obj* obj = handle.get()) {
        obj->m_Flags |= flag;
    }
    as::Context::current()->done();
}

/** Where the access balloon of the case shows, relative to the character. */
static void SetAccessBalloonOffset(ObjHandle handle, math::Vec3 offset) {
    if (Obj* obj = handle.get()) {
        obj->m_Pos = offset;
    }
    as::Context::current()->done();
}

/** Shows the access balloon of the case at `worldpos` instead. */
static void SetAccessBalloonFixedPos(ObjHandle handle, const math::Vec3& worldpos) {
    if (Obj* obj = handle.get()) {
        obj->m_HasPos = true;
        obj->m_PrevPos = worldpos;
    }
    as::Context::current()->done();
}

/** Puts the access balloon of the case back over its object. */
static void UnsetAccessBalloonFixedPos(ObjHandle handle) {
    if (Obj* obj = handle.get()) {
        obj->m_HasPos = false;
    }
    as::Context::current()->done();
}

/** The label the access balloon of the case shows. */
static void SetAccessMonoshiriLabel(ObjHandle handle, const as::string& label) {
    if (Obj* obj = handle.get()) {
        const as::basic_string& text = label;
        const char* p = text.data();
        size_t n = text.size();
        obj->m_Text.assign(p, n);
    }
    as::Context::current()->done();
}

/** Takes the label off the access balloon of the case. */
static void UnsetAccessMonoshiriLabel(ObjHandle handle) {
    if (Obj* obj = handle.get()) {
        obj->m_Text = "";
    }
    as::Context::current()->done();
}

/** Stops the case's function if it is running. */
static void Kill(ObjHandle handle) {
    if (Obj* obj = handle.get()) {
        as::Context* context = obj->m_Running.get();
        if (context != nullptr && IsRegistered(context) && context->m_State == as::Context::STATE_RUNNING) {
            as::g_Manager->stopContext(as::ContextHandle(context), true);
            // Only a killed case ends the native call.
            as::Context::current()->done();
        }
    }
}

/** The declaration of the case's function `func`: it takes the argument when there is one. */
static inline as::string CaseFunctionDecl(const char* func, CScriptAny* arg) {
    if (func != nullptr) {
        char decl[256];
        sprintf(decl, arg != nullptr ? "void %s(any@ arg)" : "void %s(void)", func);
        return as::string(decl);
    }
    return as::string("");
}

/** Moves the parameters of a case from `from` to `to`. */
inline void MoveParam(any_unique& to, any_unique& from) {
    if (&from != &to) {
        delete to.m_Ptr;
        to.m_Ptr = from.m_Ptr;
        from.m_Ptr = nullptr;
    }
}

/** Sets the check of a case and moves its parameters `param` in, through `local`. */
template <class T>
inline void SetCaseCheck(EntryData& data, any_unique& param, any_unique local) {
    MoveParam(local, param);
    data.m_Check = T::instance();
    MoveParam(data.m_Param, local);
}

/**
 * Fills in a case of the check T with the parameters `param`. The function runs in the calling script's map
 * when the map's script has it (a method of the class of `class_obj` when one is given), in the calling
 * script otherwise.
 */
template <class T>
static void SetupCase(as::Context* context, EntryData& data, any_unique&& param, const as::string& name,
               const as::string& hit_name, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg,
               s32 type) {
    Gmap* gmap = util::GetRegistered(static_cast<Gmap*>(context->m_Gmap.get()));
    data.m_Name = name.c_str();
    data.m_Locate = hit_name.c_str();
    if (class_obj != nullptr) {
        data.m_Arg = class_obj;
    }
    if (arg != nullptr) {
        data.m_Arg2 = arg;
    }
    data.m_Func = func_name.c_str();
    data.m_Type = type;
    SetScript(data, context);
    if (gmap != nullptr) {
        asIScriptFunction* func;
        if (class_obj != nullptr) {
            s32 typeId = data.m_Arg->GetTypeId();
            asITypeInfo* classType = as::g_ScriptEngine->GetTypeInfoById(typeId);
            func = as::g_Manager->findMethod(gmap->m_ScriptRes.getAs<wld::res::ResScript>()->getScript(),
                                             classType->GetNamespace(), classType->GetName(),
                                             CaseFunctionDecl(data.m_Func, arg).c_str());
            if (func != nullptr) {
                as::ScriptHandle script = gmap->m_ScriptRes.getAs<wld::res::ResScript>()->getScript();
                // FAKE: dead stores of the empty handle before the assignment.
                data.m_Script.m_Index = as::HandlePtr::INVALID_INDEX;
                data.m_Script.m_Serial = 0;
                data.m_Script = script;
            }
        } else {
            func = as::g_Manager->findFunction(gmap->m_ScriptRes.getAs<wld::res::ResScript>()->getScript(),
                                               CaseFunctionDecl(data.m_Func, arg).c_str());
            if (func != nullptr) {
                as::ScriptHandle script = gmap->m_ScriptRes.getAs<wld::res::ResScript>()->getScript();
                // FAKE: dead stores of the empty handle before the assignment.
                data.m_Script.m_Index = as::HandlePtr::INVALID_INDEX;
                data.m_Script.m_Serial = 0;
                data.m_Script = script;
            }
        }
    }
    data.m_Callback = nullptr;
    data.m_Flags = FLG_CONTAINS_CHILD;
    data.m_Priority = wld::fld::cases::PRIORITY_NORMAL;
    SetCaseCheck<T>(data, param, any_unique());
}

/**
 * A case the player starts by talking: the access balloon of type `balloon_type` shows when the player
 * stands in the hit place `hit_place`.
 */
ObjHandle EntryAccessCore(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                          const as::string& func_name, CScriptAny* arg, s32 balloon_type, s32 hit_place) {
    as::Context* context = as::Context::current();
    Check_Access::Param* param = new Check_Access::Param(balloon_type);
    EntryData data;
    SetupCase<Check_Access>(context, data, any_unique(param), name, hit_name, class_obj, func_name, arg, hit_place);
    ObjHandle handle = CasesManager()->entry(data);
    as::Context::current()->done();
    return handle;
}

/**
 * Makes a case that runs the method `func_name` of an object when the player accesses the hit object
 * `hit_name`.
 */
static ObjHandle EntryAccess(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                             const as::string& func_name, s32 balloon_type, s32 hit_place) {
    return EntryAccessCore(name, hit_name, class_obj, func_name, nullptr, balloon_type, hit_place);
}

/**
 * Makes a case that runs the script function `func_name` when the player accesses the hit object `hit_name`.
 */
static ObjHandle EntryAccess(const as::string& name, const as::string& hit_name, const as::string& func_name,
                             s32 balloon_type, s32 hit_place) {
    return EntryAccessCore(name, hit_name, nullptr, func_name, nullptr, balloon_type, hit_place);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the player accesses
 * the hit object `hit_name`.
 */
static ObjHandle EntryAccessArg(const as::string& name, const as::string& hit_name, CScriptAny* class_obj,
                                const as::string& func_name, CScriptAny* arg, s32 balloon_type, s32 hit_place) {
    return EntryAccessCore(name, hit_name, class_obj, func_name, arg, balloon_type, hit_place);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the player accesses the
 * hit object `hit_name`.
 */
static ObjHandle EntryAccessArg(const as::string& name, const as::string& hit_name, const as::string& func_name,
                                CScriptAny* arg, s32 balloon_type, s32 hit_place) {
    return EntryAccessCore(name, hit_name, nullptr, func_name, arg, balloon_type, hit_place);
}

/** The NPC `talk_npc` talks to the character `target_chr` when the player talks to the NPC. */
ObjHandle EntryNpcOtherTalkCore(const as::string& name, NpcHandle talk_npc, ChrHandle target_chr,
                                CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg) {
    as::Context* context = as::Context::current();
    Check_NpcOtherTalk::Param* param = new Check_NpcOtherTalk::Param();
    param->m_Npc = talk_npc;
    param->m_Chr = target_chr;
    param->m_ByChr = true;
    // FAKE: a call that the link removes. Until then the compiler must look the character up again below.
    if (!reinterpret_cast<fade::Manager*>(param)->main()) {
        FAKE_CLOBBER();
    }
    EntryData data;
    as::string target_name(target_chr.get()->m_Name);
    SetupCase<Check_NpcOtherTalk>(context, data, any_unique(param), name, target_name, class_obj, func_name, arg,
                                  TYPE_NPC_OTHER_TALK);
    as::Context::current()->done();
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs the method `func_name` of an object when the NPC `talk_npc` talks to another
 * character.
 */
static ObjHandle EntryNpcOtherTalk(const as::string& name, NpcHandle talk_npc, ChrHandle target_chr,
                                   CScriptAny* class_obj, const as::string& func_name) {
    return EntryNpcOtherTalkCore(name, talk_npc, target_chr, class_obj, func_name, nullptr);
}

/**
 * Makes a case that runs the script function `func_name` when the NPC `talk_npc` talks to another character.
 */
static ObjHandle EntryNpcOtherTalk(const as::string& name, NpcHandle talk_npc, ChrHandle target_chr,
                                   const as::string& func_name) {
    return EntryNpcOtherTalkCore(name, talk_npc, target_chr, nullptr, func_name, nullptr);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the NPC `talk_npc`
 * talks to another character.
 */
static ObjHandle EntryNpcOtherTalkArg(const as::string& name, NpcHandle talk_npc, ChrHandle target_chr,
                                      CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg) {
    return EntryNpcOtherTalkCore(name, talk_npc, target_chr, class_obj, func_name, arg);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the NPC `talk_npc`
 * talks to another character.
 */
static ObjHandle EntryNpcOtherTalkArg(const as::string& name, NpcHandle talk_npc, ChrHandle target_chr,
                                      const as::string& func_name, CScriptAny* arg) {
    return EntryNpcOtherTalkCore(name, talk_npc, target_chr, nullptr, func_name, arg);
}

/**
 * The NPC `talk_npc` talks to the character with the hit object `target_name` when the player talks to the NPC.
 */
ObjHandle EntryNpcOtherTalkCore(const as::string& name, NpcHandle talk_npc, const as::string& target_name,
                                s32 hit_place, CScriptAny* class_obj, const as::string& func_name, CScriptAny* arg) {
    as::Context* context = as::Context::current();
    Check_NpcOtherTalk::Param* param = new Check_NpcOtherTalk::Param();
    param->m_Npc = talk_npc;
    param->m_Chr.reset();
    param->m_ByChr = false;
    EntryData data;
    SetupCase<Check_NpcOtherTalk>(context, data, any_unique(param), name, target_name, class_obj, func_name, arg,
                                  hit_place);
    as::Context::current()->done();
    return CasesManager()->entry(data);
}

/**
 * Makes a case that runs the method `func_name` of an object when the NPC `talk_npc` talks to the character
 * with the hit object `target_name`.
 */
static ObjHandle EntryNpcOtherTalk(const as::string& name, NpcHandle talk_npc, const as::string& target_name,
                                   s32 hit_place, CScriptAny* class_obj, const as::string& func_name) {
    return EntryNpcOtherTalkCore(name, talk_npc, target_name, hit_place, class_obj, func_name, nullptr);
}

/**
 * Makes a case that runs the script function `func_name` when the NPC `talk_npc` talks to the character with
 * the hit object `target_name`.
 */
static ObjHandle EntryNpcOtherTalk(const as::string& name, NpcHandle talk_npc, const as::string& target_name,
                                   s32 hit_place, const as::string& func_name) {
    return EntryNpcOtherTalkCore(name, talk_npc, target_name, hit_place, nullptr, func_name, nullptr);
}

/**
 * Makes a case that runs the method `func_name` of an object, with the argument `arg`, when the NPC `talk_npc`
 * talks to the character with the hit object `target_name`.
 */
static ObjHandle EntryNpcOtherTalkArg(const as::string& name, NpcHandle talk_npc, const as::string& target_name,
                                      s32 hit_place, CScriptAny* class_obj, const as::string& func_name,
                                      CScriptAny* arg) {
    return EntryNpcOtherTalkCore(name, talk_npc, target_name, hit_place, class_obj, func_name, arg);
}

/**
 * Makes a case that runs the script function `func_name`, with the argument `arg`, when the NPC `talk_npc`
 * talks to the character with the hit object `target_name`.
 */
static ObjHandle EntryNpcOtherTalkArg(const as::string& name, NpcHandle talk_npc, const as::string& target_name,
                                      s32 hit_place, const as::string& func_name, CScriptAny* arg) {
    return EntryNpcOtherTalkCore(name, talk_npc, target_name, hit_place, nullptr, func_name, arg);
}

/** Lets a VariableIsTrue case run again once its value turns true. */
HIDDEN void ResetVariableIsTrue(ObjHandle handle) {
    Obj* obj = handle.get();
    if (obj != nullptr) {
        // The check by reference: typeid is not null-tested.
        const wld::fld::cases::ObjCheck& check = *obj->m_Check;
        if (typeid(check) == typeid(wld::fld::cases::Check_VariableIsTrue)) {
            obj->m_Param.get<VariableIsTrueParam>()->m_Done = false;
        }
    }
    as::Context::current()->done();
}

// Script constants (`const as_s32 cases::Priority_Hurry`, ...): the priorities of the cases and the indices
// of the work variables a case's function gets. The flags are at the top of the file.
const s32 Priority_Hurry = 0;
const s32 Priority_Normal = 1;
const s32 Priority_Delay = 2;
const s32 Priority_END = 3;
const s32 CasesObjLWArg_ObjName = 0;
const s32 CasesObjLWArg_HitName = 1;

/** The script API of namespace `cases`. */
static as::RegisterObjectType s_ObjHandle("cases", "ObjHandle", 0x20, 0x1f02);
static as::RegisterObjectBehaviour s_ObjHandle__construct("cases", "ObjHandle", asFUNCTION(ConstructObjHandle), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_ObjHandle__destruct("cases", "ObjHandle", asFUNCTION(DestructObjHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_ObjHandle_opAssign("cases", "ObjHandle", asMETHODPR(ObjHandle, operator=, (const ObjHandle&), ObjHandle&), "ObjHandle &opAssign(const ObjHandle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_ObjHandle_isValid("cases", "ObjHandle", asMETHOD(util::HandleBase, isValid), "bool isValid(void) const", asCALL_THISCALL);
static as::RegisterGlobalFunction s_GetHandle("cases", asFUNCTIONPR(GetHandle, (const as::string&), ObjHandle), "ObjHandle GetHandle(const string& name)");
static as::RegisterGlobalFunction s_ForceExecute("cases", asFUNCTIONPR(ForceExecute, (ObjHandle&), void), "void ForceExecute(ObjHandle& v)");
static as::RegisterGlobalProperty s_Priority_Hurry("cases", "const as_s32 Priority_Hurry", &Priority_Hurry);
static as::RegisterGlobalProperty s_Priority_Normal("cases", "const as_s32 Priority_Normal", &Priority_Normal);
static as::RegisterGlobalProperty s_Priority_Delay("cases", "const as_s32 Priority_Delay", &Priority_Delay);
static as::RegisterGlobalProperty s_Priority_END("cases", "const as_s32 Priority_END", &Priority_END);
static as::RegisterGlobalProperty s_FLG_ONCE("cases", "const as_s32 FLG_ONCE", &FLG_ONCE);
static as::RegisterGlobalProperty s_FLG_LOCK("cases", "const as_s32 FLG_LOCK", &FLG_LOCK);
static as::RegisterGlobalProperty s_FLG_SYS_STOP("cases", "const as_s32 FLG_SYS_STOP", &FLG_SYS_STOP);
static as::RegisterGlobalProperty s_FLG_WAIT("cases", "const as_s32 FLG_WAIT", &FLG_WAIT);
static as::RegisterGlobalProperty s_FLG_NEAREST_CHECK("cases", "const as_s32 FLG_NEAREST_CHECK", &FLG_NEAREST_CHECK);
static as::RegisterGlobalProperty s_FLG_OVER_WRITE("cases", "const as_s32 FLG_OVER_WRITE", &FLG_OVER_WRITE);
static as::RegisterGlobalProperty s_FLG_UNIQUE("cases", "const as_s32 FLG_UNIQUE", &FLG_UNIQUE);
static as::RegisterGlobalProperty s_FLG_BEGIN_MATCH("cases", "const as_s32 FLG_BEGIN_MATCH", &FLG_BEGIN_MATCH);
static as::RegisterGlobalProperty s_FLG_CONTAINS_CHILD("cases", "const as_s32 FLG_CONTAINS_CHILD", &FLG_CONTAINS_CHILD);
static as::RegisterGlobalProperty s_FLG_NONPLAYABLE("cases", "const as_s32 FLG_NONPLAYABLE", &FLG_NONPLAYABLE);
static as::RegisterGlobalProperty s_FLG_FORCE_EXEC("cases", "const as_s32 FLG_FORCE_EXEC", &FLG_FORCE_EXEC);
static as::RegisterGlobalProperty s_FLG_PLAYER_NEAR("cases", "const as_s32 FLG_PLAYER_NEAR", &FLG_PLAYER_NEAR);
static as::RegisterGlobalProperty s_CasesObjLWArg_ObjName("cases", "const as_s32 CasesObjLWArg_ObjName", &CasesObjLWArg_ObjName);
static as::RegisterGlobalProperty s_CasesObjLWArg_HitName("cases", "const as_s32 CasesObjLWArg_HitName", &CasesObjLWArg_HitName);
static as::RegisterGlobalFunction s_DbgEntryTest("cases", asFUNCTIONPR(DbgEntryTest, (const as::string&, CScriptAny*, const as::string&), ObjHandle), "ObjHandle DbgEntryTest(const ::string& name, const any& class_obj, const ::string& func_name)");
static as::RegisterGlobalFunction s_DbgEntryTest2("cases", asFUNCTIONPR(DbgEntryTest, (const as::string&, const as::string&), ObjHandle), "ObjHandle DbgEntryTest(const ::string& name, const ::string& func_name)");
static as::RegisterGlobalFunction s_DbgEntryTestArg("cases", asFUNCTIONPR(DbgEntryTestArg, (const as::string&, CScriptAny*, const as::string&, CScriptAny*), ObjHandle), "ObjHandle DbgEntryTestArg(const ::string& name, const any& class_obj, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_DbgEntryTestArg2("cases", asFUNCTIONPR(DbgEntryTestArg, (const as::string&, const as::string&, CScriptAny*), ObjHandle), "ObjHandle DbgEntryTestArg(const ::string& name, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryHit("cases", asFUNCTIONPR(EntryHit, (const as::string&, const as::string&, CScriptAny*, const as::string&, s32), ObjHandle), "ObjHandle EntryHit(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, int hit_place)");
static as::RegisterGlobalFunction s_EntryHit2("cases", asFUNCTIONPR(EntryHit, (const as::string&, const as::string&, const as::string&, s32), ObjHandle), "ObjHandle EntryHit(const ::string& name, const ::string& hit_name, const ::string& func_name, int hit_place)");
static as::RegisterGlobalFunction s_EntryHitArg("cases", asFUNCTIONPR(EntryHitArg, (const as::string&, const as::string&, CScriptAny*, const as::string&, CScriptAny*, s32), ObjHandle), "ObjHandle EntryHitArg(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, any& arg, int hit_place)");
static as::RegisterGlobalFunction s_EntryHitArg2("cases", asFUNCTIONPR(EntryHitArg, (const as::string&, const as::string&, const as::string&, CScriptAny*, s32), ObjHandle), "ObjHandle EntryHitArg(const ::string& name, const ::string& hit_name, const ::string& func_name, any& arg, int hit_place)");
static as::RegisterGlobalFunction s_EntryMapHit("cases", asFUNCTIONPR(EntryMapHit, (const as::string&, const as::string&, CScriptAny*, const as::string&, s32), ObjHandle), "ObjHandle EntryMapHit(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, int hit_place)");
static as::RegisterGlobalFunction s_EntryMapHit2("cases", asFUNCTIONPR(EntryMapHit, (const as::string&, const as::string&, const as::string&, s32), ObjHandle), "ObjHandle EntryMapHit(const ::string& name, const ::string& hit_name, const ::string& func_name, int hit_place)");
static as::RegisterGlobalFunction s_EntryMapHitArg("cases", asFUNCTIONPR(EntryMapHitArg, (const as::string&, const as::string&, CScriptAny*, const as::string&, CScriptAny*, s32), ObjHandle), "ObjHandle EntryMapHitArg(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, any& arg, int hit_place)");
static as::RegisterGlobalFunction s_EntryMapHitArg2("cases", asFUNCTIONPR(EntryMapHitArg, (const as::string&, const as::string&, const as::string&, CScriptAny*, s32), ObjHandle), "ObjHandle EntryMapHitArg(const ::string& name, const ::string& hit_name, const ::string& func_name, any& arg, int hit_place)");
static as::RegisterGlobalFunction s_EntryHitBody("cases", asFUNCTIONPR(EntryHitBody, (const as::string&, const as::string&, CScriptAny*, const as::string&), ObjHandle), "ObjHandle EntryHitBody(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name)");
static as::RegisterGlobalFunction s_EntryHitBody2("cases", asFUNCTIONPR(EntryHitBody, (const as::string&, const as::string&, const as::string&), ObjHandle), "ObjHandle EntryHitBody(const ::string& name, const ::string& hit_name, const ::string& func_name)");
static as::RegisterGlobalFunction s_EntryHitBodyArg("cases", asFUNCTIONPR(EntryHitBodyArg, (const as::string&, const as::string&, CScriptAny*, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryHitBodyArg(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryHitBodyArg2("cases", asFUNCTIONPR(EntryHitBodyArg, (const as::string&, const as::string&, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryHitBodyArg(const ::string& name, const ::string& hit_name, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryCrossCenterX("cases", asFUNCTIONPR(EntryCrossCenterX, (const as::string&, const as::string&, CScriptAny*, const as::string&), ObjHandle), "ObjHandle EntryCrossCenterX(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name)");
static as::RegisterGlobalFunction s_EntryCrossCenterX2("cases", asFUNCTIONPR(EntryCrossCenterX, (const as::string&, const as::string&, const as::string&), ObjHandle), "ObjHandle EntryCrossCenterX(const ::string& name, const ::string& hit_name, const ::string& func_name)");
static as::RegisterGlobalFunction s_EntryCrossCenterXArg("cases", asFUNCTIONPR(EntryCrossCenterXArg, (const as::string&, const as::string&, CScriptAny*, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryCrossCenterXArg(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryCrossCenterXArg2("cases", asFUNCTIONPR(EntryCrossCenterXArg, (const as::string&, const as::string&, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryCrossCenterXArg(const ::string& name, const ::string& hit_name, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryRelease("cases", asFUNCTIONPR(EntryRelease, (const as::string&, const as::string&, CScriptAny*, const as::string&, s32), ObjHandle), "ObjHandle EntryRelease(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, int hit_place)");
static as::RegisterGlobalFunction s_EntryRelease2("cases", asFUNCTIONPR(EntryRelease, (const as::string&, const as::string&, const as::string&, s32), ObjHandle), "ObjHandle EntryRelease(const ::string& name, const ::string& hit_name, const ::string& func_name, int hit_place)");
static as::RegisterGlobalFunction s_EntryReleaseArg("cases", asFUNCTIONPR(EntryReleaseArg, (const as::string&, const as::string&, CScriptAny*, const as::string&, CScriptAny*, s32), ObjHandle), "ObjHandle EntryReleaseArg(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, any& arg, int hit_place)");
static as::RegisterGlobalFunction s_EntryReleaseArg2("cases", asFUNCTIONPR(EntryReleaseArg, (const as::string&, const as::string&, const as::string&, CScriptAny*, s32), ObjHandle), "ObjHandle EntryReleaseArg(const ::string& name, const ::string& hit_name, const ::string& func_name, any& arg, int hit_place)");
static as::RegisterGlobalFunction s_EntryPushMsec("cases", asFUNCTIONPR(EntryPushMsec, (const as::string&, const as::string&, CScriptAny*, const as::string&, f32), ObjHandle), "ObjHandle EntryPushMsec(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, float push_msec)");
static as::RegisterGlobalFunction s_EntryPushMsec2("cases", asFUNCTIONPR(EntryPushMsec, (const as::string&, const as::string&, const as::string&, f32), ObjHandle), "ObjHandle EntryPushMsec(const ::string& name, const ::string& hit_name, const ::string& func_name, float push_msec)");
static as::RegisterGlobalFunction s_EntryPushMsecArg("cases", asFUNCTIONPR(EntryPushMsecArg, (const as::string&, const as::string&, CScriptAny*, const as::string&, CScriptAny*, f32), ObjHandle), "ObjHandle EntryPushMsecArg(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, any& arg, float push_msec)");
static as::RegisterGlobalFunction s_EntryPushMsecArg2("cases", asFUNCTIONPR(EntryPushMsecArg, (const as::string&, const as::string&, const as::string&, CScriptAny*, f32), ObjHandle), "ObjHandle EntryPushMsecArg(const ::string& name, const ::string& hit_name, const ::string& func_name, any& arg, float push_msec)");
static as::RegisterGlobalFunction s_EntryMapRelease("cases", asFUNCTIONPR(EntryMapRelease, (const as::string&, const as::string&, CScriptAny*, const as::string&, s32), ObjHandle), "ObjHandle EntryMapRelease(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, int hit_place)");
static as::RegisterGlobalFunction s_EntryMapRelease2("cases", asFUNCTIONPR(EntryMapRelease, (const as::string&, const as::string&, const as::string&, s32), ObjHandle), "ObjHandle EntryMapRelease(const ::string& name, const ::string& hit_name, const ::string& func_name, int hit_place)");
static as::RegisterGlobalFunction s_EntryMapReleaseArg("cases", asFUNCTIONPR(EntryMapReleaseArg, (const as::string&, const as::string&, CScriptAny*, const as::string&, CScriptAny*, s32), ObjHandle), "ObjHandle EntryMapReleaseArg(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, any& arg, int hit_place)");
static as::RegisterGlobalFunction s_EntryMapReleaseArg2("cases", asFUNCTIONPR(EntryMapReleaseArg, (const as::string&, const as::string&, const as::string&, CScriptAny*, s32), ObjHandle), "ObjHandle EntryMapReleaseArg(const ::string& name, const ::string& hit_name, const ::string& func_name, any& arg, int hit_place)");
static as::RegisterGlobalFunction s_EntryAccess("cases", asFUNCTIONPR(EntryAccess, (const as::string&, const as::string&, CScriptAny*, const as::string&, s32, s32), ObjHandle), "ObjHandle EntryAccess(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, s32 balloon_type=chr::BalloonType_access, s32 hit_place=hit::HIT_PLACE_ACCESS_RANGE)");
static as::RegisterGlobalFunction s_EntryAccess2("cases", asFUNCTIONPR(EntryAccess, (const as::string&, const as::string&, const as::string&, s32, s32), ObjHandle), "ObjHandle EntryAccess(const ::string& name, const ::string& hit_name, const ::string& func_name, s32 balloon_type=chr::BalloonType_access, s32 hit_place=hit::HIT_PLACE_ACCESS_RANGE)");
static as::RegisterGlobalFunction s_EntryAccessArg("cases", asFUNCTIONPR(EntryAccessArg, (const as::string&, const as::string&, CScriptAny*, const as::string&, CScriptAny*, s32, s32), ObjHandle), "ObjHandle EntryAccessArg(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, any& arg, s32 balloon_type=chr::BalloonType_access, s32 hit_place=hit::HIT_PLACE_ACCESS_RANGE)");
static as::RegisterGlobalFunction s_EntryAccessArg2("cases", asFUNCTIONPR(EntryAccessArg, (const as::string&, const as::string&, const as::string&, CScriptAny*, s32, s32), ObjHandle), "ObjHandle EntryAccessArg(const ::string& name, const ::string& hit_name, const ::string& func_name, any& arg, s32 balloon_type=chr::BalloonType_access, s32 hit_place=hit::HIT_PLACE_ACCESS_RANGE)");
static as::RegisterGlobalFunction s_EntryNpcOtherTalk("cases", asFUNCTIONPR(EntryNpcOtherTalk, (const as::string&, wld::fld::npc::NpcHandle, wld::chr::ChrHandle, CScriptAny*, const as::string&), ObjHandle), "ObjHandle EntryNpcOtherTalk(const ::string& name, npc::Handle talk_npc, chr::Handle target_chr, const any& class_obj, const ::string& func_name)");
static as::RegisterGlobalFunction s_EntryNpcOtherTalk2("cases", asFUNCTIONPR(EntryNpcOtherTalk, (const as::string&, wld::fld::npc::NpcHandle, wld::chr::ChrHandle, const as::string&), ObjHandle), "ObjHandle EntryNpcOtherTalk(const ::string& name, npc::Handle talk_npc, chr::Handle target_chr, const ::string& func_name)");
static as::RegisterGlobalFunction s_EntryNpcOtherTalkArg("cases", asFUNCTIONPR(EntryNpcOtherTalkArg, (const as::string&, wld::fld::npc::NpcHandle, wld::chr::ChrHandle, CScriptAny*, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryNpcOtherTalkArg(const ::string& name, npc::Handle talk_npc, chr::Handle target_chr, const any& class_obj, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryNpcOtherTalkArg2("cases", asFUNCTIONPR(EntryNpcOtherTalkArg, (const as::string&, wld::fld::npc::NpcHandle, wld::chr::ChrHandle, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryNpcOtherTalkArg(const ::string& name, npc::Handle talk_npc, chr::Handle target_chr, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryNpcOtherTalk3("cases", asFUNCTIONPR(EntryNpcOtherTalk, (const as::string&, wld::fld::npc::NpcHandle, const as::string&, s32, CScriptAny*, const as::string&), ObjHandle), "ObjHandle EntryNpcOtherTalk(const ::string& name, npc::Handle talk_npc, const ::string& target_name, int hit_place, const any& class_obj, const ::string& func_name)");
static as::RegisterGlobalFunction s_EntryNpcOtherTalk4("cases", asFUNCTIONPR(EntryNpcOtherTalk, (const as::string&, wld::fld::npc::NpcHandle, const as::string&, s32, const as::string&), ObjHandle), "ObjHandle EntryNpcOtherTalk(const ::string& name, npc::Handle talk_npc, const ::string& target_name, int hit_place, const ::string& func_name)");
static as::RegisterGlobalFunction s_EntryNpcOtherTalkArg3("cases", asFUNCTIONPR(EntryNpcOtherTalkArg, (const as::string&, wld::fld::npc::NpcHandle, const as::string&, s32, CScriptAny*, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryNpcOtherTalkArg(const ::string& name, npc::Handle talk_npc, const ::string& target_name, int hit_place, const any& class_obj, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryNpcOtherTalkArg4("cases", asFUNCTIONPR(EntryNpcOtherTalkArg, (const as::string&, wld::fld::npc::NpcHandle, const as::string&, s32, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryNpcOtherTalkArg(const ::string& name, npc::Handle talk_npc, const ::string& target_name, int hit_place, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryPlayerCrushed("cases", asFUNCTIONPR(EntryPlayerCrushed, (const as::string&, const as::string&, CScriptAny*, const as::string&), ObjHandle), "ObjHandle EntryPlayerCrushed(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name)");
static as::RegisterGlobalFunction s_EntryPlayerCrushed2("cases", asFUNCTIONPR(EntryPlayerCrushed, (const as::string&, const as::string&, const as::string&), ObjHandle), "ObjHandle EntryPlayerCrushed(const ::string& name, const ::string& hit_name, const ::string& func_name)");
static as::RegisterGlobalFunction s_EntryPlayerCrushedArg("cases", asFUNCTIONPR(EntryPlayerCrushedArg, (const as::string&, const as::string&, CScriptAny*, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryPlayerCrushedArg(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryPlayerCrushedArg2("cases", asFUNCTIONPR(EntryPlayerCrushedArg, (const as::string&, const as::string&, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryPlayerCrushedArg(const ::string& name, const ::string& hit_name, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryPlayerPressed("cases", asFUNCTIONPR(EntryPlayerPressed, (const as::string&, const as::string&, CScriptAny*, const as::string&), ObjHandle), "ObjHandle EntryPlayerPressed(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name)");
static as::RegisterGlobalFunction s_EntryPlayerPressed2("cases", asFUNCTIONPR(EntryPlayerPressed, (const as::string&, const as::string&, const as::string&), ObjHandle), "ObjHandle EntryPlayerPressed(const ::string& name, const ::string& hit_name, const ::string& func_name)");
static as::RegisterGlobalFunction s_EntryPlayerPressedArg("cases", asFUNCTIONPR(EntryPlayerPressedArg, (const as::string&, const as::string&, CScriptAny*, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryPlayerPressedArg(const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryPlayerPressedArg2("cases", asFUNCTIONPR(EntryPlayerPressedArg, (const as::string&, const as::string&, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryPlayerPressedArg(const ::string& name, const ::string& hit_name, const ::string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryCallMenu("cases", asFUNCTIONPR(EntryCallMenu, (const as::string&, CScriptAny*, const as::string&), ObjHandle), "ObjHandle EntryCallMenu(const string& name, const any& class_obj, const string& func_name)");
static as::RegisterGlobalFunction s_EntryCallMenu2("cases", asFUNCTIONPR(EntryCallMenu, (const as::string&, const as::string&), ObjHandle), "ObjHandle EntryCallMenu(const string& name, const string& func_name)");
static as::RegisterGlobalFunction s_EntryCallMenuArg("cases", asFUNCTIONPR(EntryCallMenuArg, (const as::string&, CScriptAny*, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryCallMenuArg(const string& name, const any& class_obj, const string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryCallMenuArg2("cases", asFUNCTIONPR(EntryCallMenuArg, (const as::string&, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryCallMenuArg(const string& name, const string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryCallParty("cases", asFUNCTIONPR(EntryCallParty, (const as::string&, CScriptAny*, const as::string&), ObjHandle), "ObjHandle EntryCallParty(const string& name, const any& class_obj, const string& func_name)");
static as::RegisterGlobalFunction s_EntryCallParty2("cases", asFUNCTIONPR(EntryCallParty, (const as::string&, const as::string&), ObjHandle), "ObjHandle EntryCallParty(const string& name, const string& func_name)");
static as::RegisterGlobalFunction s_EntryCallPartyArg("cases", asFUNCTIONPR(EntryCallPartyArg, (const as::string&, CScriptAny*, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryCallPartyArg(const string& name, const any& class_obj, const string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryCallPartyArg2("cases", asFUNCTIONPR(EntryCallPartyArg, (const as::string&, const as::string&, CScriptAny*), ObjHandle), "ObjHandle EntryCallPartyArg(const string& name, const string& func_name, any& arg)");
static as::RegisterGlobalFunction s_EntryAreaIn("cases", asFUNCTIONPR(EntryAreaIn, (const as::string&, const as::string&, CScriptAny*, const as::string&, s32), ObjHandle), "ObjHandle EntryAreaIn (const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, int hit_place=-1)");
static as::RegisterGlobalFunction s_EntryAreaIn2("cases", asFUNCTIONPR(EntryAreaIn, (const as::string&, const as::string&, const as::string&, s32), ObjHandle), "ObjHandle EntryAreaIn (const ::string& name, const ::string& hit_name, const ::string& func_name, int hit_place=-1)");
static as::RegisterGlobalFunction s_EntryAreaInArg("cases", asFUNCTIONPR(EntryAreaInArg, (const as::string&, const as::string&, CScriptAny*, const as::string&, CScriptAny*, s32), ObjHandle), "ObjHandle EntryAreaInArg (const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, any& arg, int hit_place=-1)");
static as::RegisterGlobalFunction s_EntryAreaInArg2("cases", asFUNCTIONPR(EntryAreaInArg, (const as::string&, const as::string&, const as::string&, CScriptAny*, s32), ObjHandle), "ObjHandle EntryAreaInArg (const ::string& name, const ::string& hit_name, const ::string& func_name, any& arg, int hit_place=-1)");
static as::RegisterGlobalFunction s_EntryAreaOut("cases", asFUNCTIONPR(EntryAreaOut, (const as::string&, const as::string&, CScriptAny*, const as::string&, s32), ObjHandle), "ObjHandle EntryAreaOut (const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, int hit_place=-1)");
static as::RegisterGlobalFunction s_EntryAreaOut2("cases", asFUNCTIONPR(EntryAreaOut, (const as::string&, const as::string&, const as::string&, s32), ObjHandle), "ObjHandle EntryAreaOut (const ::string& name, const ::string& hit_name, const ::string& func_name, int hit_place=-1)");
static as::RegisterGlobalFunction s_EntryAreaOutArg("cases", asFUNCTIONPR(EntryAreaOutArg, (const as::string&, const as::string&, CScriptAny*, const as::string&, CScriptAny*, s32), ObjHandle), "ObjHandle EntryAreaOutArg (const ::string& name, const ::string& hit_name, const any& class_obj, const ::string& func_name, any& arg, int hit_place=-1)");
static as::RegisterGlobalFunction s_EntryAreaOutArg2("cases", asFUNCTIONPR(EntryAreaOutArg, (const as::string&, const as::string&, const as::string&, CScriptAny*, s32), ObjHandle), "ObjHandle EntryAreaOutArg (const ::string& name, const ::string& hit_name, const ::string& func_name, any& arg, int hit_place=-1)");
static as::RegisterGlobalFunction s_EntryVariableIsTrue("cases", asFUNCTIONPR(EntryVariableIsTrue, (const as::string&, CScriptAny*, const as::string&, bool&), ObjHandle), "ObjHandle EntryVariableIsTrue(const string& name, const any& class_obj, const string& func_name, bool& flag)");
static as::RegisterGlobalFunction s_EntryVariableIsTrue2("cases", asFUNCTIONPR(EntryVariableIsTrue, (const as::string&, const as::string&, bool&), ObjHandle), "ObjHandle EntryVariableIsTrue(const ::string& name, const ::string& func_name, bool& flag)");
static as::RegisterGlobalFunction s_EntryVariableIsTrueArg("cases", asFUNCTIONPR(EntryVariableIsTrueArg, (const as::string&, CScriptAny*, const as::string&, CScriptAny*, bool&), ObjHandle), "ObjHandle EntryVariableIsTrueArg(const string& name, const any& class_obj, const string& func_name, any& arg, bool& flag)");
static as::RegisterGlobalFunction s_EntryVariableIsTrueArg2("cases", asFUNCTIONPR(EntryVariableIsTrueArg, (const as::string&, const as::string&, CScriptAny*, bool&), ObjHandle), "ObjHandle EntryVariableIsTrueArg(const ::string& name, const ::string& func_name, any& arg, bool& flag)");
static as::RegisterGlobalFunction s_EntryVariableIsTrue3("cases", asFUNCTIONPR(EntryVariableIsTrue, (const as::string&, CScriptAny*, const as::string&, as::Variable&), ObjHandle), "ObjHandle EntryVariableIsTrue(const string& name, const any& class_obj, const string& func_name, as::Variable& flag)");
static as::RegisterGlobalFunction s_EntryVariableIsTrue4("cases", asFUNCTIONPR(EntryVariableIsTrue, (const as::string&, const as::string&, as::Variable&), ObjHandle), "ObjHandle EntryVariableIsTrue(const ::string& name, const ::string& func_name, as::Variable& flag)");
static as::RegisterGlobalFunction s_EntryVariableIsTrueArg3("cases", asFUNCTIONPR(EntryVariableIsTrueArg, (const as::string&, CScriptAny*, const as::string&, CScriptAny*, as::Variable&), ObjHandle), "ObjHandle EntryVariableIsTrueArg(const string& name, const any& class_obj, const string& func_name, any& arg, as::Variable& flag)");
static as::RegisterGlobalFunction s_EntryVariableIsTrueArg4("cases", asFUNCTIONPR(EntryVariableIsTrueArg, (const as::string&, const as::string&, CScriptAny*, as::Variable&), ObjHandle), "ObjHandle EntryVariableIsTrueArg(const ::string& name, const ::string& func_name, any& arg, as::Variable& flag)");
static as::RegisterFuncdef s_GetterVariableIsTrueCallback("cases", "bool GetterVariableIsTrueCallback()");
static as::RegisterFuncdef s_GetterVariableIsTrueCallback_Const("cases", "const bool GetterVariableIsTrueCallback_Const()");
static as::RegisterGlobalFunction s_EntryVariableIsTrue5("cases", asFUNCTIONPR(EntryVariableIsTrue, (const as::string&, CScriptAny*, const as::string&, asIScriptFunction*), ObjHandle), "ObjHandle EntryVariableIsTrue(const string& name, const any& class_obj, const string& func_name, GetterVariableIsTrueCallback ref getter)");
static as::RegisterGlobalFunction s_EntryVariableIsTrue6("cases", asFUNCTIONPR(EntryVariableIsTrue, (const as::string&, const as::string&, asIScriptFunction*), ObjHandle), "ObjHandle EntryVariableIsTrue(const ::string& name, const ::string& func_name, GetterVariableIsTrueCallback ref getter)");
static as::RegisterGlobalFunction s_EntryVariableIsTrueArg5("cases", asFUNCTIONPR(EntryVariableIsTrueArg, (const as::string&, CScriptAny*, const as::string&, CScriptAny*, asIScriptFunction*), ObjHandle), "ObjHandle EntryVariableIsTrueArg(const string& name, const any& class_obj, const string& func_name, any& arg, GetterVariableIsTrueCallback ref getter)");
static as::RegisterGlobalFunction s_EntryVariableIsTrueArg6("cases", asFUNCTIONPR(EntryVariableIsTrueArg, (const as::string&, const as::string&, CScriptAny*, asIScriptFunction*), ObjHandle), "ObjHandle EntryVariableIsTrueArg(const ::string& name, const ::string& func_name, any& arg, GetterVariableIsTrueCallback ref getter)");
static as::RegisterGlobalFunction s_EntryVariableIsTrue7("cases", asFUNCTIONPR(EntryVariableIsTrueConst, (const as::string&, CScriptAny*, const as::string&, asIScriptFunction*), ObjHandle), "ObjHandle EntryVariableIsTrue(const string& name, const any& class_obj, const string& func_name, GetterVariableIsTrueCallback_Const ref getter)");
static as::RegisterGlobalFunction s_EntryVariableIsTrue8("cases", asFUNCTIONPR(EntryVariableIsTrueConst, (const as::string&, const as::string&, asIScriptFunction*), ObjHandle), "ObjHandle EntryVariableIsTrue(const ::string& name, const ::string& func_name, GetterVariableIsTrueCallback_Const ref getter)");
static as::RegisterGlobalFunction s_EntryVariableIsTrueArg7("cases", asFUNCTIONPR(EntryVariableIsTrueConstArg, (const as::string&, CScriptAny*, const as::string&, CScriptAny*, asIScriptFunction*), ObjHandle), "ObjHandle EntryVariableIsTrueArg(const string& name, const any& class_obj, const string& func_name, any& arg, GetterVariableIsTrueCallback_Const ref getter)");
static as::RegisterGlobalFunction s_EntryVariableIsTrueArg8("cases", asFUNCTIONPR(EntryVariableIsTrueConstArg, (const as::string&, const as::string&, CScriptAny*, asIScriptFunction*), ObjHandle), "ObjHandle EntryVariableIsTrueArg(const ::string& name, const ::string& func_name, any& arg, GetterVariableIsTrueCallback_Const ref getter)");
static as::RegisterGlobalFunction s_ResetVariableIsTrue("cases", asFUNCTIONPR(ResetVariableIsTrue, (ObjHandle), void), "void ResetVariableIsTrue(ObjHandle handle)");
static as::RegisterGlobalFunction s_AddHitPlace("cases", asFUNCTIONPR(AddHitPlace, (ObjHandle, s32), void), "void AddHitPlace(ObjHandle handle, int hit_place)");
static as::RegisterGlobalFunction s_Cancel("cases", asFUNCTIONPR(Cancel, (as::string&, CScriptAny*, as::string&), void), "void Cancel(::string& name, const any& class_obj, ::string& func_name=string())");
static as::RegisterGlobalFunction s_Cancel2("cases", asFUNCTIONPR(Cancel, (as::string&, as::string&), void), "void Cancel(::string& name, ::string& func_name=string())");
static as::RegisterGlobalFunction s_Cancel3("cases", asFUNCTIONPR(Cancel, (ObjHandle), void), "void Cancel(ObjHandle handle)");
static as::RegisterGlobalFunction s_Uncancel("cases", asFUNCTIONPR(Uncancel, (const as::string&, CScriptAny*, const as::string&), void), "void Uncancel(const ::string& name, const any& class_obj, const ::string& func_name=string())");
static as::RegisterGlobalFunction s_Uncancel2("cases", asFUNCTIONPR(Uncancel, (const as::string&, const as::string&), void), "void Uncancel(const ::string& name, const ::string& func_name=string())");
static as::RegisterGlobalFunction s_Uncancel3("cases", asFUNCTIONPR(Uncancel, (ObjHandle), void), "void Uncancel(ObjHandle handle)");
static as::RegisterGlobalFunction s_EnableFlag("cases", asFUNCTIONPR(EnableFlag, (const as::string&, s32), void), "void EnableFlag(const ::string& name, int flag)");
static as::RegisterGlobalFunction s_EnableFlag2("cases", asFUNCTIONPR(EnableFlag, (ObjHandle, s32), void), "void EnableFlag(ObjHandle handle, int flag)");
static as::RegisterGlobalFunction s_SetAccessBalloonOffset("cases", asFUNCTIONPR(SetAccessBalloonOffset, (ObjHandle, math::Vec3), void), "void SetAccessBalloonOffset(ObjHandle handle, math::Vec3 offset)");
static as::RegisterGlobalFunction s_SetAccessBalloonFixedPos("cases", asFUNCTIONPR(SetAccessBalloonFixedPos, (ObjHandle, const math::Vec3&), void), "void SetAccessBalloonFixedPos(ObjHandle handle, const math::Vec3& worldpos)");
static as::RegisterGlobalFunction s_UnsetAccessBalloonFixedPos("cases", asFUNCTIONPR(UnsetAccessBalloonFixedPos, (ObjHandle), void), "void UnsetAccessBalloonFixedPos(ObjHandle handle)");
static as::RegisterGlobalFunction s_SetAccessMonoshiriLabel("cases", asFUNCTIONPR(SetAccessMonoshiriLabel, (ObjHandle, const as::string&), void), "void SetAccessMonoshiriLabel(ObjHandle handle, const string& label)");
static as::RegisterGlobalFunction s_UnsetAccessMonoshiriLabel("cases", asFUNCTIONPR(UnsetAccessMonoshiriLabel, (ObjHandle), void), "void UnsetAccessMonoshiriLabel(ObjHandle handle)");
static as::RegisterGlobalFunction s_Kill("cases", asFUNCTIONPR(Kill, (ObjHandle), void), "void Kill(ObjHandle handle)");
