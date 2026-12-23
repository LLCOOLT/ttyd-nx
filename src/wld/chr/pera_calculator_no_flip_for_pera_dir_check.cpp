// The characters' action scripts (wld::chr::ScriptFunc, ActionScripts), the character lookups by
// name, the model helpers the setups share and the map objects' base (wld::mobj::MobjBase).
// They follow wld::chr::PeraCalculator_NoFlip_ForPeraDirCheck in the game (0x710050eb48-0x710051371c).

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

// 0x71005103e8
// `a` + "_" + `b`: the name of a character's own copy of an action function.
std::string JoinName(const std::string& a, const std::string& b) {
    return a + "_" + b;
}

namespace {

// The component of type T of `obj` (T::KIND), or null; unlike getComponent, none is made.
template <class T>
T* FindComponent(gfx::models::DefaultObj* obj) {
    auto it = obj->m_Components.find(T::KIND);
    return it != obj->m_Components.end() ? static_cast<T*>(it->second) : nullptr;
}

// The first character of `manager` called `name`, as a handle (empty when there is none, or
// when that character no longer owns its handle slot).
template <class M>
ChrHandle FindHandleByName(M* manager, const char* name) {
    for (Chr& chr : manager->m_ChrList) {
        if (std::strcmp(chr.m_Name, name) == 0) {
            return ChrHandle(&chr);
        }
    }
    return ChrHandle();
}

// The character of `manager` called `name` that still owns its handle slot, or null.
template <class M>
Chr* FindByName(M* manager, const char* name) {
    for (Chr& chr : manager->m_ChrList) {
        if (std::strcmp(chr.m_Name, name) == 0 && ChrHandle(&chr).get() != nullptr) {
            return &chr;
        }
    }
    return nullptr;
}

// The action flag of action `type` (ActionScripts::m_RunWords).
inline void SetRunFlag(ActionScripts& scripts, u32 type) {
    auto& word = scripts.m_RunWords[type >> 3];
    word |= 1u << (type & 7);
}
inline void ClearRunFlag(ActionScripts& scripts, u32 type) {
    scripts.m_RunWords[type >> 3] &= ~(1u << (type & 7));
}

// The context of `func` is running.
inline bool IsFuncRunning(const ScriptFunc& func) {
    as::Context* context = func.m_Context.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

// The declaration `void <funcName>(void)` of a script function.
inline std::string MakeVoidDecl(const char* funcName) {
    char decl[0x100];
    std::sprintf(decl, "void %s(void)", funcName);
    return std::string(decl);
}

}  // namespace

// 0x710050eb48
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
                // FIXME: main clears the caller's handle here although it is passed as const.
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

// FAKE: whether one of `actions`' running scripts is held (paused, stopped by the run control or
// held by its flags; the native npc::IsPausedAction): inlined only at the link after the native's
// handle lookup, its accesses keep the lookup's null path in front of them.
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

// 0x710050ef0c
ActionScripts::~ActionScripts() {
    m_Last = nullptr;
    stop(0);
    // m_Args are destroyed here (their strings and any objects released).
}

// 0x710050f0a0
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

// The declaration "void <func>(void)" (moved out through a local, so the joining temporary is gone
// before the declaration is stored, as in main).
static std::string JoinDecl(const std::string& func) {
    std::string decl = "void " + func + "(void)";
    return std::move(decl);
}

// The declaration of `func`, empty without a name.
static std::string MakeDecl(const std::string& func) {
    return func.empty() ? std::string() : JoinDecl(func);
}

// 0x710050f208
void ActionScripts::start(s32 mode) {
    if (m_Last == nullptr) {
        return;
    }
    if (!m_Last->m_FuncName.empty()) {
        const char* chrName = m_Owner.get() != nullptr ? m_Owner.get()->m_Name : "noname";
        // FIXME: m_Pending is read as the object, namespace and type of a method call (request
        // keeps the object in its first word and clears the rest).
        void** words = reinterpret_cast<void**>(&m_Pending);
        if (words[0] != nullptr) {
            m_Last->m_Context = as::g_Manager->createNamedMethodContext(
                JoinName(std::string(chrName), m_Last->m_Category).c_str(), m_Last->m_Script, words[0],
                (const char*)words[1], (const char*)words[2], MakeDecl(m_Last->m_FuncName).c_str(), 0, mode, 2);
        } else {
            m_Last->m_Context = as::g_Manager->createNamedContext(
                JoinName(std::string(chrName), m_Last->m_Category).c_str(), m_Last->m_Script,
                MakeDecl(m_Last->m_FuncName).c_str(), 0, mode, 2);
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

// The copies are by-value arguments: such temporaries get no lifetime markers, so main keeps the stores of
// their destructors' clear().
static as::Variable CopyVariable(const as::Variable& variable) {
    as::Variable copy;
    copy.setVariable(variable);
    return copy;
}

static void RequestWithArgs(ActionScripts& scripts, u32 type, bool force, void* obj, as::Variable var0,
                            as::Variable var1, as::Variable var2) {
    if (scripts.m_Last == nullptr || force) {
        ScriptFunc* f = &scripts.m_Funcs[type];
        scripts.m_Last = f;
        f->m_Started = true;
        FAKE_USE_VOLATILE(&f->m_Started);  // FAKE: a use of the address, so that the store forms it
        // (pre-indexed, as in main)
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
    FAKE_USE_VOLATILE(&scripts);  // FAKE: keep this in x19 before destructors
    FAKE_USE_VOLATILE(type);  // FAKE: bump type regalloc priority above arg2
}

// 0x710050fbcc
void ActionScripts::request(u32 type, bool force, const as::Variable& arg0, const as::Variable& arg1,
                            const as::Variable& arg2) {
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

        RequestWithArgs(*this, type, force, obj, CopyVariable(arg0), CopyVariable(arg1), CopyVariable(arg2));
    } else {
        if (m_Last == nullptr || force) {
            ScriptFunc* f = &m_Funcs[type];
            m_Last = f;
            f->m_Started = true;
            FAKE_USE_VOLATILE(&f->m_Started);  // FAKE: a use of the address, so that the store
            // forms it (pre-indexed, as in main)
            m_LastType = type;
            SetRunFlag(*this, type);
            m_Args[0].setVariable(arg0);
            FAKE_USE_VOLATILE(&arg0);  // FAKE: bump arg0 regalloc priority above force
            m_Args[1].setVariable(arg1);
            m_Args[2].setVariable(arg2);
        }
        FAKE_USE_VOLATILE(type);  // FAKE: bump type regalloc priority above arg2
        std::memset(&m_Pending, 0, sizeof(m_Pending));
    }
}

// The empty variables are by-value arguments of a helper: such temporaries get no lifetime markers, so
// main keeps the stores of their inlined reset().
static void RequestNoArgs(ActionScripts& scripts, u32 type, as::Variable arg0, as::Variable arg1, as::Variable arg2) {
    scripts.request(type, true, arg0, arg1, arg2);
}

// 0x710050ff38
void ActionScripts::run(u32 type, s32 stopMode) {
    RequestNoArgs(*this, type, as::Variable(), as::Variable(), as::Variable());
    stop(stopMode);
    m_Current = m_Funcs[type].m_Context;
}

// 0x7100510164
void ActionScripts::stop(s32 mode) {
    for (u32 i = 0; i < m_Num; i++) {
        if (IsFuncRunning(m_Funcs[i])) {
            m_Stopped = m_Funcs[i].m_Context;
            as::g_Manager->stopContext(m_Funcs[i].m_Context, true);
        }
        // Cleared the index first, as in as::Handle's constructor.
        as::ContextHandle& context = m_Funcs[i].m_Context;
        context.m_Index = as::HandlePtr::INVALID_INDEX;
        context.m_Serial = 0;
        context.m_Ptr = nullptr;
        m_Funcs[i].m_Started = false;
        ClearRunFlag(*this, i);
    }
    start(mode);
}

// 0x71005102ac
void ActionScripts::reset() {
    for (u32 i = 0; i < m_Num; i++) {
        if (IsFuncRunning(m_Funcs[i])) {
            m_Stopped = m_Funcs[i].m_Context;
            as::g_Manager->stopContext(m_Funcs[i].m_Context, true);
        }
        // Cleared the index first, as in as::Handle's constructor.
        as::ContextHandle& context = m_Funcs[i].m_Context;
        context.m_Index = as::HandlePtr::INVALID_INDEX;
        context.m_Serial = 0;
        context.m_Ptr = nullptr;
        m_Funcs[i].m_Started = false;
        ClearRunFlag(*this, i);
    }
}

// 0x7100510690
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

// FindHandleByName with the search ending at the first match and the handle built after the
// loop: the found path then comes after the loop in block order, which keeps the empty handle's
// stale path from tail-merging with the not-found path (see GetManagerHandle).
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

// 0x7100510b60
ChrHandle GetManagerHandle(const char* name, ChrHandle owner) {
    if (name == nullptr) {
        return ChrHandle();
    }
    if (owner.get() != nullptr && std::strcmp(name, "me") == 0) {
        return owner;
    }
    // Each manager in turn, until one has a character of that name. The handles are copied with
    // HandleBase's assignment: ChrHandle's own looks the object up again (assign(get())), which
    // main does not do here.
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
    // The copy order sets the order of GVN's phis, and so main's constant moves on the empty
    // handle's paths (type before index).
    ChrHandle result;
    result.m_Object = chr.m_Object;
    result.m_Serial = chr.m_Serial;
    result.m_Type = chr.m_Type;
    result.m_Index = chr.m_Index;
    return result;
}

// 0x71005109f0
math::Vec3 Param::getDirVec() const {
    f32 angle = nn::util::DegreeToRadian(m_Dir);
    math::Vec3 dir(0.0f, 0.0f, 0.0f);
    dir.set_x(nn::util::SinEst(angle));
    dir.set_z(-nn::util::CosEst(angle));
    return dir;
}

// FAKE: the element count taken from the raw byte span. The shift is then not known to be exact, so the
// loop guard compares the shifted span with 0x100000000 as in main.
template <typename T>
static inline s32 RawCount(const std::vector<T>& v) {
    return static_cast<s32>((reinterpret_cast<uintptr_t>(v.data() + v.size()) -
                             reinterpret_cast<uintptr_t>(v.data())) /
                            sizeof(T));
}

// Defined in chr.cpp and inlined at link time (see the note there).
base::Model* ForEachModelGetModel(Chr* chr);
gfx::models::DefaultObj* ForEachModelGetObj(base::Model* model);

// 0x71005110f0. The index is size_t so the bound test is the 32-bit `cmp w22, w10` of main.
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

// 0x71005111e0
static gfx::models::DefaultObj* GetShownObj(base::Model* model);

// Defined in chr.cpp and inlined at link time (see the note there).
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

        // The map is named before each component is made (main reads unit->obj ahead of the
        // allocation), so the component is created inside the emplace's argument list.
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
            combineArg.m_Unk2f = true;
            combine->setup(unit->obj, firstCombine, combineArg);
            if (firstCombine == nullptr) {
                firstCombine = combine;
                combine->m_Core->m_IsDrawn = true;
            }
        }

        gfx::AfterReflectionCore::InitArg reflectArg = {};
        reflectArg.m_Link = reinterpret_cast<gfx::AfterReflectionCore::Link*>(combine);
        reflectArg.m_Flag = true;
        reflectArg.m_Kind = std::string_view(kind, category);
        reflectArg.m_Flags = flags;
        reflectArg.m_Priority = renderHeight;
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

// 0x71005114e0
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

// 0x71005115c0
// Gives every model of the character a field-kind pera shadow on channel 1, unless the first one
// has one already. `castShadow` turns on the darkness-fade variant of its receive draw
// (PeraShadowComponent::m_UsesDarknessFade).
// The render object `model` shows now.
static gfx::models::DefaultObj* GetShownObj(base::Model* model) {
    base::ModelUnit* const* objs = model->m_Objs.data();
    base::ModelUnit* unit = objs[model->m_CurrentObj];
    return unit->obj;
}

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
        component->m_Disabled = 2;
        component->m_FitsCircle = false;
        component->m_Flag75 = true;
    }
}

static void ReplaceMapTexture(void* material, u32 index);

// 0x7100511820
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
                reinterpret_cast<void**>(mat)[0x68 / sizeof(void*)] = chr;
                reinterpret_cast<void (**)(nn::g3d::MaterialObj*, int)>(mat)[0x78 / sizeof(void*)] =
                    reinterpret_cast<void (*)(nn::g3d::MaterialObj*, int)>(ReplaceMapTexture);
            }
        }
    }
}

// 0x7100512e50
static void ReplaceMapTexture(void* material, u32 index) {
    nn::g3d::MaterialObj* mat = static_cast<nn::g3d::MaterialObj*>(material);
    Chr* chr = reinterpret_cast<Chr**>(mat)[0x68 / sizeof(Chr*)];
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
        reinterpret_cast<void (**)(nn::g3d::MaterialObj*, int)>(mat)[0x78 / sizeof(void*)] = nullptr;
        mat->SetTexture(index, texRef);
        reinterpret_cast<void (**)(nn::g3d::MaterialObj*, int)>(mat)[0x78 / sizeof(void*)] =
            reinterpret_cast<void (*)(nn::g3d::MaterialObj*, int)>(ReplaceMapTexture);
    }
    nn::g3d::TextureRef foundDm =
        gfx::g_Manager->m_TextureLibrary->findTexture(5, base, std::string("_DM"));
    if (foundDm.pTextureView != nullptr && foundDm.descriptorSlot.IsValid()) {
        nn::g3d::TextureRef texRefDm = {foundDm.pTextureView, foundDm.descriptorSlot};
        reinterpret_cast<void (**)(nn::g3d::MaterialObj*, int)>(mat)[0x78 / sizeof(void*)] = nullptr;
        mat->SetTexture(index, texRefDm);
        reinterpret_cast<void (**)(nn::g3d::MaterialObj*, int)>(mat)[0x78 / sizeof(void*)] =
            reinterpret_cast<void (*)(nn::g3d::MaterialObj*, int)>(ReplaceMapTexture);
    }
}

// FAKE: opaque pre-link guard for SetAlbedoAndEmission_Internal (src/script/chr_11.cpp); ThinLTO
// folds it to false before post-link GVN/PostGenericScheduler, keeping each(model) virtual via
// mem::Manager::Alloc non-noalias without leaving an inline asm in bb.9.
bool IsAlbedoPrelinkGuard() {
    return false;
}

}  // namespace chr

namespace mobj {

// 0x71005135dc
void MobjBase::updateChildren() {
    if (m_UpdateEnabled) {
        Chr::updateChildren();
    }
}

// 0x71005135ec
void MobjBase::updateMove() {
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

// 0x71005135fc
void MobjBase::updateHit() {
    if (m_UpdateEnabled) {
        Chr::updateHit();
    }
}

// 0x710051360c
void MobjBase::setupModel(const char* name, const char* group, const char* modelId, bool isAobj) {
    if (m_UpdateEnabled) {
        return;
    }
    std::strcpy(m_Name, name);
    (void)group;
    chr::ModelCtrl* loads = &m_ModelLoads;
    const fld::data::ModelData* data = fld::data::FindModelMobj(modelId, isAobj);
    loads->setup(reinterpret_cast<const chr::ModelData*>(data), true, nullptr, false, nullptr);
    m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), m_Name, 0);
    m_UpdateEnabled = true;
}

}  // namespace mobj
}  // namespace wld
