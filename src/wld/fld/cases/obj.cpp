// One event case of the field: wld::fld::cases::Obj.

#include "wld/fld/cases/obj.h"

#include <cstdio>
#include <functional>
#include <new>

#include "angelscript.h"
#include "as/context.h"
#include "as/manager.h"
#include "as/string.h"
#include "as/variable.h"
#include "collision/hit/hit_place.h"
#include "wld/fld/constants.h"
#include "wld/fld/find_function.h"
#include "wld/fld/item/item.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace cases {

/** The held object's type (typeid(void) when empty). */
// FAKE: a function of its own, so that Check_Access::ShowBalloon keeps the test for an empty holder.
const std::type_info& any_unique::type() const {
    return m_Ptr != nullptr ? m_Ptr->type() : typeid(void);
}

namespace {

/**
 * After the check: a case met (or forced by m_ForceHit) becomes FLAG_HIT with `chr` kept, unless
 * its function still runs and FLG_UNIQUE is set. With FLG_OVER_WRITE the running function is stopped instead.
 */
inline bool Hit(Obj* obj, chr::Chr* chr, bool met) {
    if (obj->m_ForceHit) {
        obj->m_ForceHit = false;
    } else if (!met) {
        goto miss;
    }
    {
        as::Context* running = obj->m_Running.get();
        if (running != nullptr && running->m_State == as::Context::STATE_RUNNING) {
            if ((obj->m_Flags & Obj::FLG_OVER_WRITE) != 0) {
                as::g_Manager->stopContext(obj->m_Running, true);
                obj->m_Running.reset();
            } else if ((obj->m_Flags & Obj::FLG_UNIQUE) != 0) {
                return true;
            }
        }
        // checkChr comes here too: then the character kept is no player.
        obj->m_Player = player::PlayerHandle(static_cast<player::Player*>(chr));
        obj->m_Flags |= Obj::FLAG_HIT;
        return true;
    }
miss:
    if ((obj->m_Flags & Obj::FLAG_HIT) == 0) {
        return false;
    }
    return (obj->m_Flags & Obj::FLG_WAIT) != 0;
}

}  // namespace

// FAKE: noinline keeps the call in cases::Manager::checkPlayer.
__attribute__((noinline)) bool Obj::checkPlayer(player::Player* player) {
    if ((m_Flags & FLG_FORCE_EXEC) != 0) {
        return false;
    }
    if ((m_Flags & FLG_NONPLAYABLE) == 0 && !player->isFree()) {
        return false;
    }
    if ((m_Flags & FLAG_ENABLED) == 0) {
        return false;
    }
    bool met = m_Check->check(this, player);
    return Hit(this, player, met);
}

// FAKE: noinline keeps the call in fld::Manager::update.
__attribute__((noinline)) bool Obj::checkChr(chr::Chr* chr) {
    if ((~m_Flags & (FLG_FORCE_EXEC | FLAG_ENABLED)) != 0) {
        return false;
    }
    bool met = m_Check->check(this, chr);
    return Hit(this, chr, met);
}

/**
 * The function m_Func of m_Script runs in a new context named "<name>_cases": a method of the
 * script argument's object ("void %s(any@ arg)" with m_Arg2, or "void %s(void)") when the case
 * has one, else a global function of the same declarations.
 */
// FAKE: noinline keeps the call in fld::Manager::update.
__attribute__((noinline)) void Obj::run() {
    if ((m_Flags & FLAG_HIT) == 0) {
        return;
    }
    if ((m_Flags & FLG_ONCE) != 0) {
        m_Flags &= ~FLAG_ENABLED;
        m_Check->onCancel(this);
    }
    // The run control bit of the function's context: a system flag holds the contexts of the bits it covers
    // (GetRunCtrl in src/main_loop.cpp). 0x2 is held by every flag, RUN_CTRL_FIELD_ENV only by the item get, the
    // menu and higher.
    u32 runCtrl = (m_Flags & FLG_SYS_STOP) != 0 ? 0x2 : RUN_CTRL_FIELD_ENV;
    auto formatStr = [](const char* fmt, const char* a, const char* b = nullptr) -> as::string {
        char buf[0x100];
        if (b != nullptr) {
            std::sprintf(buf, fmt, a, b);
        } else {
            std::sprintf(buf, fmt, a);
        }
        return as::string(buf);
    };
    // The declaration of the function `func`, with or without the argument.
    auto makeDecl = [&](const char* func) -> as::string {
        return formatStr(m_Arg2 != nullptr ? "void %s(any@ arg)" : "void %s(void)", func);
    };
    if (m_Arg != nullptr) {
        s32 typeId = m_Arg->GetTypeId();
        asITypeInfo* typeInfo = as::g_Engine->GetTypeInfoById(typeId);
        if (as::g_Manager->findMethod(m_Script, typeInfo->GetNamespace(), typeInfo->GetName(),
                                      makeDecl(m_Func)
                                          .c_str()) != nullptr) {
            m_Running = as::g_Manager->createNamedMethodContext(
                formatStr("%s_%s", m_Name, "cases").c_str(), m_Script, m_Arg->GetValueObject(),
                typeInfo->GetNamespace(), typeInfo->GetName(),
                makeDecl(m_Func).c_str(),
                m_Priority, runCtrl, as::CONTEXT_MAIN_THREAD);
        } else {
            m_Running = as::g_Manager->createNamedMethodContext(
                formatStr("%s_%s", m_Name, "cases").c_str(), as::ScriptHandle(), m_Arg->GetValueObject(),
                typeInfo->GetNamespace(), typeInfo->GetName(),
                makeDecl(m_Func).c_str(),
                m_Priority, runCtrl, as::CONTEXT_MAIN_THREAD);
        }
    } else {
        if (as::g_Manager->findFunction(m_Script, makeDecl(m_Func).c_str()) != nullptr) {
            m_Running = as::g_Manager->createNamedContext(
                formatStr("%s_%s", m_Name, "cases").c_str(), m_Script,
                makeDecl(m_Func).c_str(),
                m_Priority, runCtrl, as::CONTEXT_MAIN_THREAD);
        } else {
            m_Running = as::g_Manager->createNamedContext(
                formatStr("%s_%s", m_Name, "cases").c_str(), as::ScriptHandle(),
                makeDecl(m_Func).c_str(),
                m_Priority, runCtrl, as::CONTEXT_MAIN_THREAD);
        }
    }
    if (m_Arg2 != nullptr && m_Running.get() != nullptr) {
        m_Running.get()->m_ScriptContext->SetArgObject(0, m_Arg2);
    }
    // FAKE: the argument is not set, as in the original: no run() reads its character.
    chr::Chr* unspecified;
    m_Check->run(this, unspecified);
    m_Callback(this);
    if (m_Running.get() != nullptr) {
        // The character the case met, as each kind; without one, the player it was set up with.
        // FAKE: the last kind's handle is copied field by field, so that both branches share the store of its object.
        util::HandlePtr** slot;
        util::HandlePtr* object;
        if (chr::Chr* chr = m_Chr.get()) {
            m_Running.get()->m_Player = player::PlayerHandle(chr::DynamicCast<player::Player>(chr));
            m_Running.get()->m_Npc = npc::NpcHandle(chr::DynamicCast<npc::Npc>(m_Chr.get()));
            m_Running.get()->m_Party = party::PartyHandle(chr::DynamicCast<party::Party>(m_Chr.get()));
            m_Running.get()->m_Mobj = mobj::MobjHandle(chr::DynamicCast<mobj::Mobj>(m_Chr.get()));
            item::ItemHandle item(chr::DynamicCast<item::Item>(m_Chr.get()));
            util::HandleBase& kept = m_Running.get()->m_Item;
            kept.m_Serial = item.m_Serial;
            kept.m_Index = item.m_Index;
            kept.m_Type = item.m_Type;
            slot = &kept.m_Object;
            object = item.m_Object;
        } else {
            util::HandleBase& kept = m_Running.get()->m_Player;
            kept.m_Serial = m_Player.m_Serial;
            kept.m_Index = m_Player.m_Index;
            kept.m_Type = m_Player.m_Type;
            slot = &kept.m_Object;
            object = m_Player.m_Object;
        }
        *slot = object;
        as::g_Manager->executeContext(m_Running);
    }
    m_Flags &= ~FLAG_HIT;
}

namespace {

/** Lets go of `arg`. */
inline void ReleaseArg(CScriptAny*& arg) {
    if (arg != nullptr) {
        arg->Release();
        arg = nullptr;
    }
}

/** Makes `arg` a copy of `value` (none when it is null). */
inline void SetArg(CScriptAny*& arg, CScriptAny* const& value) {
    if (value != nullptr) {
        ReleaseArg(arg);
        arg = new (userAlloc(sizeof(CScriptAny))) CScriptAny(as::g_Engine);
        *arg = *value;
    } else {
        ReleaseArg(arg);
    }
}

/** The callback of a case set up without one. */
void DefaultCallback(Obj*) {}

}  // namespace

Obj::Obj()
    : HandlePtr(HANDLE_TYPE_WORLD),
      m_Flags(0),
      m_Player(),
      m_Chr(),
      m_Param(),
      m_Pos(math::Vec3Static::Zero()),
      m_HasPos(false),
      m_PrevPos(math::Vec3Static::Zero()),
      m_Text(),
      m_HitPos(math::Vec3Static::Zero()) {
    m_Arg = nullptr;
    m_Arg2 = nullptr;
    reset();
}

void Obj::reset() {
    m_Flags = 0;
    m_Name[0] = 0;
    m_Locate[0] = 0;
    m_Func[0] = 0;
    m_Script.reset();
    m_Running.reset();
    m_Priority = PRIORITY_NORMAL;
    m_Player.reset();
    m_CaseType = collision::hit::HIT_PLACE_NONE;
    m_TypeMask = 0;
    m_Check = nullptr;
    m_Callback = nullptr;
    m_Chr = chr::ChrHandle();
    m_Param.reset();
    m_Pos = math::Vec3Static::Zero();
    m_HasPos = false;
    m_PrevPos = math::Vec3Static::Zero();
    m_Text = "";
    m_ForceHit = false;
    ReleaseArg(m_Arg);
    ReleaseArg(m_Arg2);
}

inline Obj::~Obj() {
    ReleaseArg(m_Arg);
    ReleaseArg(m_Arg2);
}

void Obj::setup(EntryData& data) {
    m_Check = data.m_Check;
    strcpy(m_Name, data.m_Name);
    strcpy(m_Locate, data.m_Locate);
    strcpy(m_Func, data.m_Func);
    s32 type = data.m_Type;
    m_CaseType = type;
    m_TypeMask |= 1u << type;
    if ((data.m_Flags & FLAG_SYSTEM_FLAGS_MASK) != 0) {
        data.m_Flags |= FLG_LOCK;
    }
    m_Flags |= data.m_Flags;
    m_Script = data.m_Script;
    m_Priority = data.m_Priority;
    EntryData::Callback callback = DefaultCallback;
    if (data.m_Callback != nullptr) {
        callback = data.m_Callback;
    }
    m_Flags |= FLAG_ENABLED;
    m_Callback = callback;
    m_Param = static_cast<any_unique&&>(data.m_Param);
    SetArg(m_Arg, data.m_Arg);
    SetArg(m_Arg2, data.m_Arg2);
    m_Check->onEntry(this);
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
