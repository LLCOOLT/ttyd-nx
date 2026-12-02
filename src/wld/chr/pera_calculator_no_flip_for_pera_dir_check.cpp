// The characters' action scripts (wld::chr::ScriptFunc, ActionScripts), the character lookups by
// name, the model helpers the setups share and the map objects' base (wld::mobj::MobjBase).
// They follow wld::chr::PeraCalculator_NoFlip_ForPeraDirCheck in the game (0x710050eb48-0x710051371c).

#include <cstdio>
#include <cstring>
#include <functional>
#include <string>

#include "angelscript.h"
#include "as/manager.h"
#include "as/variable.h"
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
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/mobj/mobj_base.h"

namespace wld {
namespace chr {

// 0x71005103e8
// `a` + "_" + `b`: the name of a character's own copy of an action function.
static std::string JoinName(const std::string& a, const std::string& b) {
    return a + "_" + b;
}

namespace {

// The component of type T of `obj` (T::KIND), or null; unlike getComponent, none is made.
template <class T>
T* FindComponent(gfx::models::DefaultObj* obj) {
    auto it = obj->m_Components.find(T::KIND);
    return it != obj->m_Components.end() ? static_cast<T*>(it->second) : nullptr;
}

// The character of `manager` called `name`, as a handle (empty when there is none).
template <class M>
ChrHandle FindByName(M* manager, const char* name) {
    for (Chr& chr : manager->m_ChrList) {
        if (std::strcmp(chr.m_Name, name) == 0) {
            return ChrHandle(&chr);
        }
    }
    return ChrHandle();
}

// The action flag of action `type` (ActionScripts::m_RunWords).
inline void SetRunFlag(ActionScripts& scripts, u32 type) {
    scripts.m_RunWords[type >> 3] |= 1u << (type & 7);
}
inline void ClearRunFlag(ActionScripts& scripts, u32 type) {
    scripts.m_RunWords[type >> 3] &= ~(1u << (type & 7));
}

// The context of `func` is running.
inline bool IsFuncRunning(const ScriptFunc& func) {
    as::Context* context = func.m_Context.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

}  // namespace

// 0x710050eb48
void ScriptFunc::set(const char* category, const char* funcName, const as::ScriptHandle& script, bool replace,
                     bool check, CScriptAny* arg) {
    if (funcName == nullptr) {
        return;
    }
    if (check) {
        char decl[0x108];
        asIScriptFunction* func;
        if (arg == nullptr) {
            std::sprintf(decl, "void %s(void)", funcName);
            func = as::g_Manager->findFunction(script.get(), std::string(decl).c_str(), nullptr, false);
        } else {
            // A function taking the argument's object type: looked up as a method of that type.
            asITypeInfo* type = as::g_ScriptEngine->GetTypeInfoById(arg->GetTypeId());
            std::sprintf(decl, "void %s(void)", funcName);
            func = as::g_Manager->findMethod(script.get(), type->GetNamespace(), type->GetName(),
                                             std::string(decl).c_str());
        }
        if (func == nullptr) {
            // FIXME: main clears the caller's handle here although it is passed as const.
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

// 0x710050ef0c
ActionScripts::~ActionScripts() {
    m_Last = nullptr;
    stop(0);
    // m_Args are destroyed here (their strings and any objects released).
}

// 0x710050f0a0
void ActionScripts::releaseEnded(s32 mode) {
    m_Stopped = as::ContextHandle();
    for (u32 word = 0; word < 16; word++) {
        u32 first = word * 8;
        if ((s32)m_Num <= (s32)first) {
            return;
        }
        u32 end = first + 8 < m_Num ? first + 8 : m_Num;
        if (m_RunWords[word] == 0) {
            continue;
        }
        for (u32 i = first; i < end; i++) {
            ScriptFunc& func = m_Funcs[i];
            if (func.m_Started && !IsFuncRunning(func)) {
                func.m_Context = as::ContextHandle();
                func.m_Started = false;
                ClearRunFlag(*this, i);
                start(mode);
            }
        }
    }
}

// 0x710050f208
void ActionScripts::start(s32 mode) {
    ScriptFunc* func = m_Last;
    if (func == nullptr) {
        return;
    }
    if (!func->m_FuncName.empty()) {
        Chr* chr = m_Owner.get();
        const char* chrName = chr != nullptr ? chr->m_Name : "noname";
        if (m_Pending.get() == nullptr) {
            // The character's own copy "<chr>_<func>" first, then the function itself.
            std::string name = JoinName(std::string(chrName), func->m_FuncName);
            std::string decl = std::string("void ") + func->m_FuncName + "(void)";
            if (func->m_Arg != nullptr) {
                m_Pending = as::g_Manager->createNamedMethodContext(name.c_str(), func->m_Script,
                                                                    func->m_Arg->GetValueObject(),
                                                                    nullptr, nullptr, decl.c_str(), 0, 0, 0);
            } else {
                m_Pending = as::g_Manager->createNamedContext(name.c_str(), func->m_Script, decl.c_str(), 0, 0, 0);
            }
        }
        // TODO: 0x710050f6c0-0x710050fa2c: the context's owner (the character cast to a map object
        // or an item, else the character), the three arguments set as its variables (m_Args),
        // executeContext with `mode`, executeInherited, and the move of m_Pending into the
        // function's m_Context and into m_Current.
    }
    // TODO: 0x710050fa2c: the end (m_Last cleared, the function-local static of the empty
    // context, guard 0x71025...).
    m_Last = nullptr;
}

// 0x710050fbcc
void ActionScripts::request(u32 type, bool force, const as::Variable& arg0, const as::Variable& arg1,
                            const as::Variable& arg2) {
    if (m_Last != nullptr && !force) {
        ScriptFunc& pending = *m_Last;
        if (pending.m_Arg != nullptr) {
            // TODO: 0x710050fc4c-0x710050fe28: the pending function takes an argument object: the
            // three arguments are handed to it (its type's method) instead of replacing it.
            return;
        }
    } else if (m_Funcs != nullptr && m_Funcs[type].m_Arg != nullptr) {
        // TODO: the same hand-over when the requested function takes an argument object.
    }
    if (m_Last == nullptr || force) {
        m_Last = &m_Funcs[type];
        m_Last->m_Started = true;
        m_LastType = type;
        SetRunFlag(*this, type);
        m_Args[0].setVariable(arg0);
        m_Args[1].setVariable(arg1);
        m_Args[2].setVariable(arg2);
    }
    m_Pending = as::ContextHandle();
}

// 0x710050ff38
void ActionScripts::run(u32 type, s32 stopMode) {
    request(type, true, as::Variable(), as::Variable(), as::Variable());
    stop(stopMode);
    m_Current = m_Funcs[type].m_Context;
}

// 0x7100510164
void ActionScripts::stop(s32 mode) {
    for (u32 i = 0; i < m_Num; i++) {
        ScriptFunc& func = m_Funcs[i];
        if (IsFuncRunning(func)) {
            m_Stopped = func.m_Context;
            as::g_Manager->stopContext(func.m_Context, true);
        }
        func.m_Context = as::ContextHandle();
        func.m_Started = false;
        ClearRunFlag(*this, i);
    }
    start(mode);
}

// 0x71005102ac
void ActionScripts::reset() {
    for (u32 i = 0; i < m_Num; i++) {
        ScriptFunc& func = m_Funcs[i];
        if (IsFuncRunning(func)) {
            m_Stopped = func.m_Context;
            as::g_Manager->stopContext(func.m_Context, true);
        }
        func.m_Context = as::ContextHandle();
        func.m_Started = false;
        ClearRunFlag(*this, i);
    }
}

// 0x7100510550
template fld::item::Item* DynamicCast<fld::item::Item>(Chr* chr);

// 0x7100510690
ChrHandle GetFieldHandle(const char* name, ChrHandle owner) {
    if (name == nullptr) {
        return ChrHandle();
    }
    // "me" is the owner.
    if (owner.get() != nullptr && std::strcmp(name, "me") == 0) {
        return owner;
    }
    ChrHandle handle = FindByName(fld::player::g_Manager, name);
    if (handle.get() == nullptr) {
        handle = FindByName(fld::party::g_Manager, name);
    }
    if (handle.get() == nullptr) {
        handle = FindByName(fld::npc::g_Manager, name);
    }
    if (handle.get() == nullptr) {
        handle = FindByName(chr::g_Manager, name);
    }
    if (handle.get() == nullptr) {
        handle = FindByName(fld::item::g_Manager, name);
    }
    if (handle.get() == nullptr) {
        handle = FindByName(fld::gmap::g_Manager, name);
    }
    return handle;
}

// 0x7100510b60
ChrHandle GetManagerHandle(const char* name, ChrHandle owner) {
    if (name == nullptr) {
        return ChrHandle();
    }
    if (owner.get() != nullptr && std::strcmp(name, "me") == 0) {
        return owner;
    }
    fld::Manager* field = fld::g_Manager;
    ChrHandle handle = FindByName(field->m_PlayerManager, name);
    if (handle.get() == nullptr) {
        handle = FindByName(field->m_PartyManager, name);
    }
    if (handle.get() == nullptr) {
        handle = FindByName(field->m_NpcManager, name);
    }
    if (handle.get() == nullptr) {
        handle = FindByName(field->m_MobjManager, name);
    }
    if (handle.get() == nullptr) {
        handle = FindByName(field->m_ItemManager, name);
    }
    if (handle.get() == nullptr) {
        handle = FindByName(field->m_GmapManager, name);
    }
    return handle;
}

// 0x71005109f0
math::Vec3 Param::getDirVec() const {
    f32 angle = nn::util::DegreeToRadian(m_Dir);
    math::Vec3 dir(0.0f, 0.0f, 0.0f);
    dir.set_x(nn::util::SinEst(angle));
    dir.set_z(-nn::util::CosEst(angle));
    return dir;
}

// 0x7100510ec0
void ForEachModel(Chr* chr, const std::function<void(gfx::models::DefaultObj*)>& func) {
    if (chr == nullptr) {
        return;
    }
    base::Model* model = chr->m_ModelLoads.m_Model.get();
    s32 current = model->m_CurrentObj;
    for (s32 i = 0; i < (s32)model->m_Objs.size(); i++) {
        model->m_CurrentObj = i;
        gfx::models::DefaultObj* obj = model->getCurrentObj();
        if (obj != nullptr) {
            func(obj);
        }
    }
    model->m_CurrentObj = current;
}

// 0x7100510fb0
void SetupAfterReflection(Chr* chr, const char* kind, s32 category, s32 flags, s32 priority) {
    base::Model* model = chr->m_ModelLoads.m_Model.get();
    gfx::models::DefaultObj* first = model->getObj();
    // Nothing to do once the models have the component.
    if (FindComponent<gfx::AfterReflectionComponent>(first) != nullptr) {
        return;
    }
    for (s32 i = 0; i < (s32)model->m_Objs.size(); i++) {
        gfx::models::DefaultObj* obj = model->m_Objs[i]->obj;
        if (obj == nullptr) {
            continue;
        }
        // TODO: getComponent<gfx::AfterReflectionComponent>() (its attach takes the source
        // component and an InitArg); 0x7100511174-0x71005114a8: the component's setting (category, flags, priority),
        // the texture "<model>_FrontReflectionImage" found in the model's textures (0x7100a838d0),
        // and the shapes registered with the reflection (0x7100a8ce1c).
        (void)kind;
        (void)category;
        (void)flags;
        (void)priority;
    }
}

// 0x71005114e0
void SetupItemAfterReflection(Chr* chr) {
    SetupAfterReflection(chr, "item", 4, 0, 0x14);
    gfx::models::DefaultObj* obj = chr->m_ModelLoads.m_Model.get()->getCurrentObj();
    gfx::AfterReflectionComponent* component =
        obj != nullptr ? FindComponent<gfx::AfterReflectionComponent>(obj) : nullptr;
    if (component != nullptr) {
        // The item's reflection starts switched off.
        component->m_Setting->m_Enable = false;
        // TODO: the flag at 0x164 of the setting's first word's object (not mapped).
    }
}

// 0x71005115c0
void EnablePeraShadow(Chr* chr, bool castShadow) {
    base::Model* model = chr->m_ModelLoads.m_Model.get();
    gfx::models::DefaultObj* first = model->getObj();
    if (FindComponent<gfx::PeraShadowComponent>(first) != nullptr) {
        return;
    }
    for (s32 i = 0; i < (s32)model->m_Objs.size(); i++) {
        gfx::models::DefaultObj* obj = model->m_Objs[i]->obj;
        if (obj == nullptr) {
            continue;
        }
        gfx::PeraShadowComponent* component = obj->getComponent<gfx::PeraShadowComponent>();
        component->m_CastShadow = true;
        component->m_Disabled = 1;
        // TODO: 0x71005117e0: the component's model, its kind 2 at 0x50 and the flags at 0x74
        // (0x100) and 0x76 (`castShadow`).
        (void)castShadow;
    }
}

// 0x7100511820
void SetupMapTextures(Chr* chr) {
    gfx::models::DefaultObj* obj = chr->m_ModelLoads.m_Model.get()->getObj();
    std::string chrName(chr->m_Name);
    (void)obj;
    // TODO: 0x710051190c-0x7100512e4c (5.6 KB): for each material of the model, the textures
    // whose names end in "_MM" or "_DM" are swapped for the field's versions
    // ("<chr>_<map>_<n>", gfx::TextureLibrary::findTexture), and materials whose textures are
    // picked at draw time get ReplaceMapTexture as their callback with the character as its user
    // data.
}

// 0x7100512e50
static void ReplaceMapTexture(void* material, u32 index) {
    (void)material;
    (void)index;
    // TODO: 0x7100512e50-0x71005135b8: builds "<chr>_<map>_<index>" from the character's name
    // (the material's user data at 0x68) and the field's map name, finds it with
    // gfx::TextureLibrary::findTexture and binds it to the material.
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
void MobjBase::setupModel(const char* name, const char* group, const char* modelId) {
    if (m_UpdateEnabled) {
        return;
    }
    std::strcpy(m_Name, name);
    // TODO: the model data (0x7100567dc0, not named) is loaded into m_ModelLoads
    // (0x7100505a84, not named) with an empty std::function, and its files are set up for the
    // model (0x710050a65c, not named).
    (void)group;
    (void)modelId;
    m_UpdateEnabled = true;
}

}  // namespace mobj
}  // namespace wld
