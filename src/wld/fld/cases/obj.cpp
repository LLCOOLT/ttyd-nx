// One event case of the field: wld::fld::cases::Obj (0x710056cfec-0x710056e994).

#include "wld/fld/cases/obj.h"

#include <new>

#include "as/context.h"
#include "as/manager.h"
#include "as/string.h"
#include "as/variable.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace cases {

namespace {

// After the check: a case met (or forced by m_Done) becomes FLAG_HIT with `chr` kept, unless
// its running function holds it (FLAG_WAIT_RUN) or is stopped for it (FLAG_RESTART).
inline bool Hit(Obj* obj, chr::Chr* chr, bool met) {
    if (obj->m_Done) {
        obj->m_Done = false;
    } else if (!met) {
        if ((obj->m_Flags & Obj::FLAG_HIT) == 0) {
            return false;
        }
        return (obj->m_Flags & Obj::FLAG_STAY_HIT) != 0;
    }
    as::Context* running = obj->m_Running.get();
    if (running != nullptr && running->m_State == as::Context::STATE_RUNNING) {
        if ((obj->m_Flags & Obj::FLAG_RESTART) != 0) {
            as::g_Manager->stopContext(obj->m_Running, true);
            obj->m_Running.reset();
        } else if ((obj->m_Flags & Obj::FLAG_WAIT_RUN) != 0) {
            return true;
        }
    }
    // FIXME: checkChr keeps any character here, not only a player; main copies the handle of
    // `chr` with no type check.
    obj->m_Player = player::PlayerHandle(static_cast<player::Player*>(chr));
    obj->m_Flags |= Obj::FLAG_HIT;
    return true;
}

}  // namespace

// 0x710056d628
bool Obj::checkPlayer(player::Player* player) {
    if ((m_Flags & FLAG_NOT_PLAYER) != 0) {
        return false;
    }
    if ((m_Flags & FLAG_ANY_STATE) == 0 && !player->isFree()) {
        return false;
    }
    if ((m_Flags & FLAG_ENABLED) == 0) {
        return false;
    }
    bool met = m_Check->check(this, player);
    return Hit(this, player, met);
}

// 0x710056d794
bool Obj::checkChr(chr::Chr* chr) {
    if ((~m_Flags & (FLAG_NOT_PLAYER | FLAG_ENABLED)) != 0) {
        return false;
    }
    bool met = m_Check->check(this, chr);
    return Hit(this, chr, met);
}

// The function m_Func of m_Script runs in a new context named "<name>_cases": a method of the
// script argument's object ("void %s(any@ arg)" with m_Arg2, or "void %s(void)") when the case
// has one, else a global function of the same declarations.
// 0x710056d8f4
void Obj::run() {
    // TODO: the 3.2 KB body. Known from the draft: the declaration is picked by the type of m_Arg2
    // (CScriptAny::GetTypeId); with m_Arg the method is looked up on its value object
    // (as::Manager::findMethod) and the context made by createNamedMethodContext, else the
    // function (findFunction) by createNamedContext; the new context goes to m_Running, its
    // argument is set, m_Check->run(this, the met character) gives it the case's name and
    // locator, and m_Callback(this) is called.
}

namespace {

// Lets go of `arg`.
inline void ReleaseArg(CScriptAny*& arg) {
    if (arg != nullptr) {
        arg->Release();
        arg = nullptr;
    }
}

// Makes `arg` a copy of `value` (none when it is null).
inline void SetArg(CScriptAny*& arg, CScriptAny* const& value) {
    if (value != nullptr) {
        ReleaseArg(arg);
        arg = new (userAlloc(sizeof(CScriptAny))) CScriptAny(as::g_Engine);
        *arg = *value;
    } else {
        ReleaseArg(arg);
    }
}

// The callback of a case set up without one.
void DefaultCallback(Obj*) {}

}  // namespace

// 0x710056cfec
Obj::Obj()
    : m_Flags(0),
      m_Player(),
      m_Chr(),
      m_Param(),
      m_Arg(nullptr),
      m_Arg2(nullptr),
      m_Pos(math::Vec3Static::Zero()),
      m_HasPos(false),
      m_PrevPos(math::Vec3Static::Zero()),
      m_Text(),
      m_HitPos(math::Vec3Static::Zero()) {
    reset();
}

// 0x710056d294
void Obj::reset() {
    m_Flags = 0;
    m_Script.reset();
    m_Running.reset();
    m_Count = 1;
    m_Name[0] = 0;
    m_Locate[0] = 0;
    m_Func[0] = 0;
    m_Player.reset();
    m_CaseType = -1;
    m_TypeMask = 0;
    m_Check = nullptr;
    m_Chr = chr::ChrHandle();
    m_Callback = nullptr;
    m_Param.reset();
    m_HasPos = false;
    m_Pos = math::Vec3Static::Zero();
    m_PrevPos = math::Vec3Static::Zero();
    m_Text = "";
    m_Done = false;
    ReleaseArg(m_Arg);
    ReleaseArg(m_Arg2);
}

Obj::~Obj() {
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
    if ((data.m_Flags & FLAG_OPTION_MASK) != 0) {
        data.m_Flags |= FLAG_HAS_OPTION;
    }
    m_Flags |= data.m_Flags;
    m_Script = data.m_Script;
    m_Count = data.m_Count;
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
