// The characters' action scripts (wld::chr::ScriptFunc, ActionScripts), the character lookups by name, the
// model helpers the setups share and the map objects' base (wld::mobj::MobjBase). They follow
// wld::chr::PeraCalculator_NoFlip_ForPeraDirCheck in the game.

#include <cstdio>
#include <cstring>
#include <functional>
#include <sstream>
#include <string>
#include <string_view>

#include "angelscript.h"
#include "as/manager.h"
#include "as/variable.h"
#include "gfx/combine_albedo_scene.h"
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "math/angle.h"
#include "nn/util/util_MathEst.h"
#include "script/game.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/chr/manager.h"
#include "wld/chr/script_func.h"
#include "wld/fld/data.h"
#include "wld/fld/find_function.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/mobj/mobj_base.h"

namespace wld {
namespace chr {

/** `a` + "_" + `b`: the name of a character's own copy of an action function. */
std::string JoinName(const std::string& a, const std::string& b) {
    return a + "_" + b;
}

namespace {

/** The component of type T of `obj` (T::KIND), or null; unlike getComponent, none is made. */
template <class T>
T* FindComponent(gfx::models::DefaultObj* obj) {
    auto it = obj->m_Components.find(T::KIND);
    return it != obj->m_Components.end() ? static_cast<T*>(it->second) : nullptr;
}

/**
 * The first character of `manager` called `name`, as a handle (empty when there is none, or
 * when that character no longer owns its handle slot).
 */
template <class M>
ChrHandle FindHandleByName(M* manager, const char* name) {
    for (Chr& chr : manager->m_ChrList) {
        if (std::strcmp(chr.m_Name, name) == 0) {
            return ChrHandle(&chr);
        }
    }
    return ChrHandle();
}

/** The character of `manager` called `name` that still owns its handle slot, or null. */
template <class M>
Chr* FindByName(M* manager, const char* name) {
    for (Chr& chr : manager->m_ChrList) {
        if (std::strcmp(chr.m_Name, name) == 0 && ChrHandle(&chr).get() != nullptr) {
            return &chr;
        }
    }
    return nullptr;
}

/** Marks action `type` as asked for (ActionScripts::m_RunWords). */
inline void SetRunFlag(ActionScripts& scripts, u32 type) {
    auto& word = scripts.m_RunWords[type >> 3];
    word |= 1u << (type & 7);
}
/** Takes the mark of action `type` away. */
inline void ClearRunFlag(ActionScripts& scripts, u32 type) {
    scripts.m_RunWords[type >> 3] &= ~(1u << (type & 7));
}

/** The context of `func` is running. */
inline bool IsFuncRunning(const ScriptFunc& func) {
    as::Context* context = func.m_Context.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** The declaration `void <funcName>(void)` of a script function. */
inline std::string MakeVoidDecl(const char* funcName) {
    char decl[0x100];
    std::sprintf(decl, "void %s(void)", funcName);
    return std::string(decl);
}

}  // namespace

void ScriptFunc::set(const char* category, const char* funcName, const as::ScriptHandle& script, bool replace,
                     bool check, CScriptAny* arg) {
    if (funcName == nullptr) {
        return;
    }
    if (arg != nullptr) {
        if (check) {
            // A function taking the argument's object type: looked up as a method of that type.
            asITypeInfo* type = as::g_ScriptEngine->GetTypeInfoById(arg->GetTypeId());
            // The type's namespace and name are read but the method is looked up without them.
            type->GetNamespace();
            type->GetName();
            asIScriptFunction* func =
                as::g_Manager->findMethod(script, nullptr, nullptr, MakeVoidDecl(funcName).c_str());
            if (func == nullptr) {
                // The caller's handle is cleared here although it is passed as const.
                const_cast<as::ScriptHandle&>(script) = as::ScriptHandle();
            }
        }
    } else if (check) {
        asIScriptFunction* func = as::g_Manager->findFunction(script, MakeVoidDecl(funcName).c_str());
        if (func == nullptr) {
            const_cast<as::ScriptHandle&>(script) = as::ScriptHandle();
        }
    }
    // Without `replace` a slot that has a function keeps it.
    if (replace || m_FuncName.empty()) {
        m_Arg = arg;
        m_FuncName.assign(funcName);
        m_Script = script;
    }
    m_Category.assign(category);
}

/** Whether one of `actions`' running scripts is held: paused, stopped by the run control or held by its flags. */
// FAKE: what npc::IsPausedAction does, in this file and not in the script function's, so that its test for a missing
// character stays in front.
bool IsActionPaused(const ActionScripts* actions) {
    for (u32 i = 0; i < actions->m_Num; i++) {
        as::Context* context = actions->m_Funcs[i].m_Context.get();
        if (context == nullptr || context->m_State != as::Context::STATE_RUNNING) {
            continue;
        }
        if (context->m_PauseCount != 0) {
            return true;
        }
        if ((context->m_RunCtrl & context->m_FrameRunCtrl) != 0) {
            return true;
        }
        if ((context->m_HeldRunCtrl & context->m_RunCtrl) != 0) {
            return true;
        }
        if ((context->m_Flags & as::Context::FLAG_HOLD) != 0) {
            return true;
        }
        if ((context->m_Flags & (as::Context::FLAG_SUSPENDED | as::Context::FLAG_STEP)) != 0) {
            return true;
        }
    }
    return false;
}

ActionScripts::~ActionScripts() {
    m_Last = nullptr;
    stop(0);
    // m_Args are destroyed here (their strings and any objects released).
}

void ActionScripts::releaseEnded(s32 mode) {
    m_Stopped.reset();
    s32 first = 0;
    s32 end = 8;
    for (s32 word = 0; word < 16; word++, first += 8, end += 8) {
        if (first >= static_cast<s32>(m_Num)) {
            return;
        }
        if (end > static_cast<s32>(m_Num)) {
            end = static_cast<s32>(m_Num);
        }
        if (m_RunWords[word] == 0) {
            continue;
        }
        for (s32 i = first; i < end; i++) {
            if (m_Funcs[i].m_Started && !IsFuncRunning(m_Funcs[i])) {
                m_Funcs[i].m_Context = as::ContextHandle();
                m_Funcs[i].m_Started = false;
                ClearRunFlag(*this, i);
                start(mode);
            }
        }
    }
}

/** The declaration "void <func>(void)". */
static std::string JoinDecl(const std::string& func) {
    std::string decl = "void " + func + "(void)";
    return std::move(decl);
}

/** The declaration of `func`, empty without a name. */
static std::string MakeDecl(const std::string& func) {
    return func.empty() ? std::string() : JoinDecl(func);
}

void ActionScripts::start(s32 mode) {
    if (m_Last == nullptr) {
        return;
    }
    if (!m_Last->m_FuncName.empty()) {
        const char* chrName = m_Owner.get() != nullptr ? m_Owner.get()->m_Name : "noname";
        // m_Pending is read as the object, namespace and type of a method call (request keeps the object in
        // its first word and clears the rest).
        void** words = reinterpret_cast<void**>(&m_Pending);
        if (words[0] != nullptr) {
            m_Last->m_Context = as::g_Manager->createNamedMethodContext(
                JoinName(std::string(chrName), m_Last->m_Category).c_str(), m_Last->m_Script, words[0],
                (const char*)words[1], (const char*)words[2], MakeDecl(m_Last->m_FuncName).c_str(), 0,
                mode, as::CONTEXT_MAIN_THREAD);
        } else {
            m_Last->m_Context = as::g_Manager->createNamedContext(
                JoinName(std::string(chrName), m_Last->m_Category).c_str(), m_Last->m_Script,
                MakeDecl(m_Last->m_FuncName).c_str(), 0, mode, as::CONTEXT_MAIN_THREAD);
        }
        as::Context* ctx = m_Last->m_Context.get();
        if (ctx != nullptr) {
            m_Last->m_Started = true;
            // SetRunFlag's word with the bit computed in the compound assignment.
            u32 word = m_LastType >> 3;
            m_RunWords[word] |= 1u << (m_LastType & 7);
            // Without an owner the context keeps its handles.
            Chr* owner = m_Owner.get();
            if (owner != nullptr) {
                ctx->m_Player = fld::player::PlayerHandle(DynamicCast<fld::player::Player>(owner));
                ctx->m_Npc = fld::npc::NpcHandle(DynamicCast<fld::npc::Npc>(owner));
                ctx->m_Party = fld::party::PartyHandle(DynamicCast<fld::party::Party>(owner));
                ctx->m_Mobj = fld::mobj::MobjHandle(DynamicCast<fld::mobj::Mobj>(owner));
                ctx->m_Item = fld::item::ItemHandle(DynamicCast<fld::item::Item>(owner));
            }
            // Assignments (the arguments' addresses are formed first).
            ctx->m_LocalWork[0] = m_Args[0];
            ctx->m_LocalWork[1] = m_Args[1];
            ctx->m_LocalWork[2] = m_Args[2];
            as::g_Manager->executeContext(m_Last->m_Context);
        }
    }
    m_Last = nullptr;
}

/** A copy of a script variable. */
// FAKE: a function that returns the copy, so that each argument of RequestWithArgs is a copy of its own.
static as::Variable CopyVariable(const as::Variable& variable) {
    as::Variable copy;
    copy.setVariable(variable);
    return copy;
}

/** Asks for the script function of action `type` with three arguments. */
static void RequestWithArgs(ActionScripts& scripts, u32 type, bool force, void* obj, as::Variable var0,
                            as::Variable var1, as::Variable var2) {
    if (scripts.m_Last == nullptr || force) {
        ScriptFunc* f = &scripts.m_Funcs[type];
        scripts.m_Last = f;
        f->m_Started = true;
        // FAKE: an empty asm uses the flag's address, so that the store works it out.
        FAKE_USE_VOLATILE(&f->m_Started);
        scripts.m_LastType = type;
        SetRunFlag(scripts, type);
        scripts.m_Args[0].setVariable(var0);
        scripts.m_Args[1].setVariable(var1);
        scripts.m_Args[2].setVariable(var2);
        u64* words = reinterpret_cast<u64*>(&scripts.m_Pending);
        words[0] = reinterpret_cast<u64>(obj);
        words[1] = 0;
        words[2] = 0;
    }
    // FAKE: two empty asms that use `scripts` and `type` once more; they only set where the two are kept.
    FAKE_USE_VOLATILE(&scripts);
    FAKE_USE_VOLATILE(type);
}

void ActionScripts::request(u32 type, bool force, const as::Variable& firstArg, const as::Variable& secondArg,
                            const as::Variable& thirdArg) {
    ScriptFunc* target = nullptr;
    if (!force & (m_Last != nullptr)) {
        target = m_Last;
    } else if (m_Funcs != nullptr) {
        target = &m_Funcs[type];
    }

    if (target != nullptr && target->m_Arg != nullptr) {
        asITypeInfo* typeInfo = as::g_Engine->GetTypeInfoById(target->m_Arg->GetTypeId());
        typeInfo->GetNamespace();
        typeInfo->GetName();
        void* obj = target->m_Arg != nullptr ? target->m_Arg->GetValueObject() : nullptr;

        RequestWithArgs(*this, type, force, obj, CopyVariable(firstArg), CopyVariable(secondArg), CopyVariable(thirdArg));
    } else {
        if (m_Last == nullptr || force) {
            ScriptFunc* f = &m_Funcs[type];
            m_Last = f;
            f->m_Started = true;
            // FAKE: an empty asm uses the flag's address, so that the store works it out.
            FAKE_USE_VOLATILE(&f->m_Started);
            m_LastType = type;
            SetRunFlag(*this, type);
            m_Args[0].setVariable(firstArg);
            // FAKE: an empty asm that uses `firstArg` once more; it only sets where it is kept.
            FAKE_USE_VOLATILE(&firstArg);
            m_Args[1].setVariable(secondArg);
            m_Args[2].setVariable(thirdArg);
        }
        // FAKE: an empty asm that uses `type` once more; it only sets where it is kept.
        FAKE_USE_VOLATILE(type);
        std::memset(&m_Pending, 0, sizeof(m_Pending));
    }
}

/** Asks for the script function of action `type`, replacing one that runs; the callers pass three empty variables. */
static void RequestNoArgs(ActionScripts& scripts, u32 type, as::Variable firstArg, as::Variable secondArg, as::Variable thirdArg) {
    scripts.request(type, true, firstArg, secondArg, thirdArg);
}

void ActionScripts::run(u32 type, s32 stopMode) {
    RequestNoArgs(*this, type, as::Variable(), as::Variable(), as::Variable());
    stop(stopMode);
    m_Current = m_Funcs[type].m_Context;
}

void ActionScripts::stop(s32 mode) {
    for (u32 i = 0; i < m_Num; i++) {
        if (IsFuncRunning(m_Funcs[i])) {
            m_Stopped = m_Funcs[i].m_Context;
            as::g_Manager->stopContext(m_Funcs[i].m_Context, true);
        }
        // The index is cleared first, as in as::Handle's constructor.
        as::ContextHandle& context = m_Funcs[i].m_Context;
        context.m_Index = as::HandlePtr::INVALID_INDEX;
        context.m_Serial = 0;
        context.m_Ptr = nullptr;
        m_Funcs[i].m_Started = false;
        ClearRunFlag(*this, i);
    }
    start(mode);
}

void ActionScripts::reset() {
    for (u32 i = 0; i < m_Num; i++) {
        if (IsFuncRunning(m_Funcs[i])) {
            m_Stopped = m_Funcs[i].m_Context;
            as::g_Manager->stopContext(m_Funcs[i].m_Context, true);
        }
        // The index is cleared first, as in as::Handle's constructor.
        as::ContextHandle& context = m_Funcs[i].m_Context;
        context.m_Index = as::HandlePtr::INVALID_INDEX;
        context.m_Serial = 0;
        context.m_Ptr = nullptr;
        m_Funcs[i].m_Started = false;
        ClearRunFlag(*this, i);
    }
}

ChrHandle GetFieldHandle(const char* name, ChrHandle owner) {
    if (name == nullptr) {
        return ChrHandle();
    }
    // "me" is the owner.
    if (owner.get() != nullptr && std::strcmp(name, "me") == 0) {
        return owner;
    }
    ChrHandle chr = FindHandleByName(fld::player::g_Manager, name);
    if (chr.m_Index == util::HANDLE_INDEX_NONE) {
        static_cast<util::HandleBase&>(chr) = FindHandleByName(fld::party::g_Manager, name);
    }
    if (chr.m_Index == util::HANDLE_INDEX_NONE) {
        static_cast<util::HandleBase&>(chr) = FindHandleByName(fld::npc::g_Manager, name);
    }
    if (chr.m_Index == util::HANDLE_INDEX_NONE) {
        static_cast<util::HandleBase&>(chr) = FindHandleByName(fld::mobj::g_Manager, name);
    }
    if (chr.m_Index == util::HANDLE_INDEX_NONE) {
        static_cast<util::HandleBase&>(chr) = FindHandleByName(fld::item::g_Manager, name);
    }
    if (chr.m_Index == util::HANDLE_INDEX_NONE) {
        static_cast<util::HandleBase&>(chr) = FindHandleByName(fld::gmap::g_Manager, name);
    }
    ChrHandle result;
    result.m_Object = chr.m_Object;
    result.m_Index = chr.m_Index;
    result.m_Type = chr.m_Type;
    result.m_Serial = chr.m_Serial;
    return result;
}

/**
 * FindHandleByName with the search ending at the first match and the handle made after the loop, which keeps the
 * empty handle apart from "not found".
 */
template <class M>
ChrHandle FindManagerHandleByName(M* manager, const char* name) {
    Chr* found = nullptr;
    for (Chr& chr : manager->m_ChrList) {
        if (std::strcmp(chr.m_Name, name) == 0) {
            found = &chr;
            break;
        }
    }
    if (found == nullptr) {
        return ChrHandle();
    }
    return ChrHandle(found);
}

/** The character `name`; "me" is `owner` when there is one. A null handle without a name. */
ChrHandle GetManagerHandle(const char* name, ChrHandle owner) {
    if (name == nullptr) {
        return ChrHandle();
    }
    if (owner.get() != nullptr && std::strcmp(name, "me") == 0) {
        return owner;
    }
    // Each manager in turn, until one has a character of that name.
    fld::Manager* field = fld::g_Manager;
    ChrHandle chr = FindManagerHandleByName(field->m_PlayerManager, name);
    if (chr.m_Index == util::HANDLE_INDEX_NONE) {
        static_cast<util::HandleBase&>(chr) = FindManagerHandleByName(field->m_PartyManager, name);
    }
    if (chr.m_Index == util::HANDLE_INDEX_NONE) {
        static_cast<util::HandleBase&>(chr) = FindManagerHandleByName(field->m_NpcManager, name);
    }
    if (chr.m_Index == util::HANDLE_INDEX_NONE) {
        static_cast<util::HandleBase&>(chr) = FindManagerHandleByName(field->m_MobjManager, name);
    }
    if (chr.m_Index == util::HANDLE_INDEX_NONE) {
        static_cast<util::HandleBase&>(chr) = FindManagerHandleByName(field->m_ItemManager, name);
    }
    if (chr.m_Index == util::HANDLE_INDEX_NONE) {
        static_cast<util::HandleBase&>(chr) = FindManagerHandleByName(field->m_GmapManager, name);
    }
    ChrHandle result;
    result.m_Object = chr.m_Object;
    result.m_Serial = chr.m_Serial;
    result.m_Type = chr.m_Type;
    result.m_Index = chr.m_Index;
    return result;
}

math::Vec3 Param::getDirVec() const {
    f32 angle = nn::util::DegreeToRadian(m_Dir);
    math::Vec3 dir(0.0f, 0.0f, 0.0f);
    dir.set_x(nn::util::SinEst(angle));
    dir.set_z(-nn::util::CosEst(angle));
    return dir;
}

/** How many elements `v` has. */
// FAKE: the number of elements is worked out from the size in bytes, which only changes how the loop's end is tested.
template <typename T>
static inline s32 RawCount(const std::vector<T>& v) {
    return static_cast<s32>((reinterpret_cast<uintptr_t>(v.data() + v.size()) -
                             reinterpret_cast<uintptr_t>(v.data())) /
                            sizeof(T));
}

/** Defined in chr.cpp. */
base::Model* ForEachModelGetModel(Chr* chr);
gfx::models::DefaultObj* ForEachModelGetObj(base::Model* model);

void ForEachModel(Chr* chr, const std::function<void(gfx::models::DefaultObj*)>& func) {
    if (chr == nullptr) {
        return;
    }
    base::Model* model = ForEachModelGetModel(chr);
    s32 current = model->m_CurrentObj;
    for (size_t i = 0; (s32)i < (s32)model->m_Objs.size(); i++) {
        model->m_CurrentObj = i;
        gfx::models::DefaultObj* obj = ForEachModelGetObj(model);
        if (obj != nullptr) {
            func(obj);
        }
    }
    model->m_CurrentObj = current;
}

static gfx::models::DefaultObj* GetShownObj(base::Model* model);

/** Defined in chr.cpp. */
const char* SetupAfterReflectionGetName(Chr* chr);

void SetupAfterReflection(Chr* chr, const char* kind, size_t category, s32 priority, s32 flags) {
    base::Model* model = chr->m_ModelLoads.m_Model.get();
    gfx::models::DefaultObj* first = GetShownObj(model);
    // Nothing to do once the models have the component.
    if (FindComponent<gfx::AfterReflectionComponent>(first) != nullptr) {
        return;
    }

    f32 renderHeight = chr->m_RenderHeight;
    gfx::CombineAlbedoComponent* firstCombine = nullptr;
    gfx::AfterReflectionComponent* firstReflect = nullptr;
    for (s64 i = 0; i < RawCount(model->m_Objs); i++) {
        auto at = [model](size_t n) -> base::ModelUnit* { return n < model->m_Objs.size() ? model->m_Objs[n] : nullptr; };
        base::ModelUnit* unit = at(i);
        if (unit == nullptr) {
            continue;
        }

        // The map is named before each component is made, so the component is created inside the emplace's
        // argument list.
        gfx::AfterReflectionComponent* reflect;
        unit->obj->m_Components.emplace(
            gfx::AfterReflectionComponent::KIND,
            reflect = new (::operator new(sizeof(gfx::AfterReflectionComponent))) gfx::AfterReflectionComponent);
        gfx::CombineAlbedoComponent* combine = nullptr;
        if (priority >= 1) {
            unit->obj->m_Components.emplace(
                gfx::CombineAlbedoComponent::KIND,
                combine = new (::operator new(sizeof(gfx::CombineAlbedoComponent))) gfx::CombineAlbedoComponent);
            gfx::CombineAlbedoCore::InitArg combineArg = {};
            std::string texName = SetupAfterReflectionGetName(chr);
            texName += "_FrontReflectionImage";
            combineArg.m_Name = texName.c_str();
            combineArg.m_Width = priority;
            combineArg.m_Height = priority;
            combineArg.m_Size = math::Vec2(5.0f, 5.8f);
            combineArg.m_Center = math::Vec2(0.0f, 2.9f);
            combineArg.m_MipCount = 4;
            combineArg.m_FitBounds = true;
            combineArg.m_Flip = true;
            combineArg.m_FollowModel = true;
            combineArg.m_ForAfterReflection = true;
            combine->setup(unit->obj, firstCombine, combineArg);
            if (firstCombine == nullptr) {
                firstCombine = combine;
                combine->m_Core->m_IsDrawn = true;
            }
        }

        gfx::AfterReflectionCore::InitArg reflectArg = {};
        reflectArg.m_Link = reinterpret_cast<gfx::AfterReflectionCore::Link*>(combine);
        reflectArg.m_HasHeight = true;
        reflectArg.m_Kind = std::string_view(kind, category);
        reflectArg.m_Order = flags;
        reflectArg.m_Height = renderHeight;
        reflect->attach(unit->obj, firstReflect, reflectArg);
        if (firstReflect == nullptr) {
            firstReflect = reflect;
            gfx::AfterReflectionSetting* setting = reflect->m_Setting.get();
            setting->m_Enable = true;
            if (setting->m_Link != nullptr) {
                setting->m_Link->m_Target->m_Enable = true;
            }
        }
    }
}

/** Gives an item's model the drawing after the reflections, switched off for now. */
void SetupItemAfterReflection(Chr* chr) {
    SetupAfterReflection(chr, "item", 4, 0, 0x14);
    gfx::models::DefaultObj* obj = chr->m_ModelLoads.m_Model->getCurrentObj();
    gfx::AfterReflectionComponent* component = FindComponent<gfx::AfterReflectionComponent>(obj);
    if (component != nullptr) {
        // The item's reflection starts switched off, and so does what it is drawn through.
        gfx::AfterReflectionSetting* setting = component->m_Setting.get();
        setting->m_Enable = false;
        if (setting->m_Link != nullptr) {
            setting->m_Link->m_Target->m_Enable = false;
        }
    }
}

/** The render object `model` shows now. */
static gfx::models::DefaultObj* GetShownObj(base::Model* model) {
    base::ModelUnit* const* objs = model->m_Objs.data();
    base::ModelUnit* unit = objs[model->m_CurrentObj];
    return unit->obj;
}

/**
 * Gives every model of the character a paper shadow for the field, unless the first one has one already.
 * `castShadow` has the shadows that fall on it fade with the darkness (PeraShadowComponent::m_UsesDarknessFade).
 */
void EnablePeraShadow(Chr* chr, bool castShadow) {
    base::Model* model = chr->m_ModelLoads.m_Model.get();
    gfx::models::DefaultObj* first = GetShownObj(model);
    if (FindComponent<gfx::PeraShadowComponent>(first) != nullptr) {
        return;
    }
    for (s64 i = 0; i < RawCount(model->m_Objs); i++) {
        auto at = [model](size_t n) -> base::ModelUnit* { return n < model->m_Objs.size() ? model->m_Objs[n] : nullptr; };
        base::ModelUnit* unit = at(i);
        if (unit == nullptr) {
            continue;
        }
        gfx::models::DefaultObj* obj = unit->obj;
        // A new component each time: when the model has one already the map keeps the old one, and
        // the new one is set up but not kept.
        gfx::PeraShadowComponent* component = new gfx::PeraShadowComponent;
        obj->m_Components.emplace(gfx::PeraShadowComponent::KIND, component);
        gfx::models::DefaultObj* owner = unit->obj;
        component->m_CastShadow = true;
        component->m_Channel = 1;
        component->m_UsesDarknessFade = castShadow;
        component->m_Model = owner;
        component->m_Kind = gfx::PeraShadowComponent::CASTER_SCRIPT;
        component->m_FitsCircle = false;
        component->m_CastsAfterReflection = true;
    }
}

static void ReplaceMapTexture(nn::g3d::MaterialObj* mat, int index);

/** Puts the field's own versions of the textures whose names end in "_MM" and "_DM" on the character's model. */
void SetupMapTextures(Chr* chr) {
    gfx::models::DefaultObj* obj = chr->m_ModelLoads.m_Model.get()->getObj();
    nn::g3d::ModelObj* modelObj = static_cast<nn::g3d::ModelObj*>(obj->getG3dModel());
    std::string chrName(chr->m_Name);
    s32 matCount = modelObj->GetMaterialCount();
    for (s32 i = 0; i < matCount; i++) {
        nn::g3d::MaterialObj* mat = modelObj->GetMaterial(i);
        s32 texCount = mat->GetResource()->GetTextureCount();
        for (s32 j = 0; j < texCount; j++) {
            const char* texName = mat->GetResource()->GetTextureName(j);
            size_t len = std::strlen(texName);
            const char* dot = std::strchr(texName, '.');
            if (dot != nullptr) {
                const char* lastDot = dot;
                while ((dot = std::strchr(lastDot + 1, '.')) != nullptr) {
                    lastDot = dot;
                }
                len = static_cast<size_t>(lastDot - texName);
            }
            const char* suffix = texName + len - 3;
            bool replaced = false;
            if (std::strncmp(suffix, "_MM", 3) == 0) {
                // The library name: "<map>_<chr>_<material>", bytes from 0x80 up written in hex.
                std::string mapName(fld::g_Manager->m_MapData->m_ModelName);
                std::string base = mapName + "_" + chrName + "_" + mat->GetResource()->GetName();
                std::stringstream ss;
                for (u8 c : base) {
                    if ((c & 0x80) == 0) {
                        ss << static_cast<char>(c);
                    } else {
                        ss << std::hex << static_cast<s32>(c);
                    }
                }
                base = ss.str();
                nn::g3d::TextureRef found =
                    gfx::g_Manager->m_TextureLibrary->findTexture(4, base, std::string("_MM"));
                if (found.pTextureView != nullptr && found.descriptorSlot.IsValid()) {
                    nn::g3d::TextureRef texRef = {found.pTextureView, found.descriptorSlot};
                    mat->SetTexture(j, texRef);
                    replaced = true;
                }
            }
            if (std::strncmp(suffix, "_DM", 3) == 0) {
                std::string mapName(fld::g_Manager->m_MapData->m_ModelName);
                std::string base = mapName + "_" + chrName + "_" + mat->GetResource()->GetName();
                std::stringstream ss;
                for (u8 c : base) {
                    if ((c & 0x80) == 0) {
                        ss << static_cast<char>(c);
                    } else {
                        ss << std::hex << static_cast<s32>(c);
                    }
                }
                base = ss.str();
                nn::g3d::TextureRef found =
                    gfx::g_Manager->m_TextureLibrary->findTexture(5, base, std::string("_DM"));
                if (found.pTextureView != nullptr && found.descriptorSlot.IsValid()) {
                    nn::g3d::TextureRef texRef = {found.pTextureView, found.descriptorSlot};
                    mat->SetTexture(j, texRef);
                    replaced = true;
                }
            }
            if (replaced) {
                mat->SetUserPtr(chr);
                mat->SetTextureChangeCallback(ReplaceMapTexture);
            }
        }
    }
}

/** Gives a character's material the map's own texture when the map has one for it. */
static void ReplaceMapTexture(nn::g3d::MaterialObj* mat, int index) {
    Chr* chr = static_cast<Chr*>(mat->GetUserPtr());
    std::string chrName(chr->m_Name);
    std::string mapName(fld::g_Manager->m_MapData->m_ModelName);
    std::string base = mapName + "_" + chrName + "_" + mat->GetResource()->GetName();
    std::stringstream ss;
    for (u8 c : base) {
        if ((c & 0x80) == 0) {
            ss << static_cast<char>(c);
        } else {
            ss << std::hex << static_cast<s32>(c);
        }
    }
    base = ss.str();
    nn::g3d::TextureRef foundMm =
        gfx::g_Manager->m_TextureLibrary->findTexture(4, base, std::string("_MM"));
    if (foundMm.pTextureView != nullptr && foundMm.descriptorSlot.IsValid()) {
        nn::g3d::TextureRef texRef = {foundMm.pTextureView, foundMm.descriptorSlot};
        mat->SetTextureChangeCallback(nullptr);
        mat->SetTexture(index, texRef);
        mat->SetTextureChangeCallback(ReplaceMapTexture);
    }
    nn::g3d::TextureRef foundDm =
        gfx::g_Manager->m_TextureLibrary->findTexture(5, base, std::string("_DM"));
    if (foundDm.pTextureView != nullptr && foundDm.descriptorSlot.IsValid()) {
        nn::g3d::TextureRef texRefDm = {foundDm.pTextureView, foundDm.descriptorSlot};
        mat->SetTextureChangeCallback(nullptr);
        mat->SetTexture(index, texRefDm);
        mat->SetTextureChangeCallback(ReplaceMapTexture);
    }
}

// FAKE: a condition that is never true, for SetAlbedoAndEmission_Internal (src/script/chr_model.cpp): defined here, so
// that that file's code is compiled as if it could be.
bool IsAlbedoPrelinkGuard() {
    return false;
}

}  // namespace chr

namespace mobj {

void MobjBase::updateModel() {
    if (m_UpdateEnabled) {
        Chr::updateModel();
    }
}

void MobjBase::updateMove() {
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

void MobjBase::updateHit() {
    if (m_UpdateEnabled) {
        Chr::updateHit();
    }
}

void MobjBase::setupModel(const char* name, const char* group, const char* modelId, bool isAobj) {
    if (m_UpdateEnabled) {
        return;
    }
    std::strcpy(m_Name, name);
    (void)group;
    chr::ModelCtrl* loads = &m_ModelLoads;
    const fld::data::ModelSet* data = fld::data::FindModelMobj(modelId, isAobj);
    loads->setup(data, true, nullptr, false, nullptr);
    m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), m_Name, 0);
    m_UpdateEnabled = true;
}

}  // namespace mobj
}  // namespace wld
