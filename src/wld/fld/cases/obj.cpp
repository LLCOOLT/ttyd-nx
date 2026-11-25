// One event case of the field: wld::fld::cases::Obj (0x710056cfec-0x710056e994).

#include "wld/fld/cases/obj.h"

#include <new>

#include "as/variable.h"

namespace wld {
namespace fld {
namespace cases {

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

void Obj::reset() {
    m_Flags = 0;
    m_Context.reset();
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
    m_Context = data.m_Context;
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
