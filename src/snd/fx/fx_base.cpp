#include "snd/fx/fx_base.h"

#include "snd/manager.h"

namespace snd {
namespace fx {

FxBase::FxBase(Manager* owner, const char* name, s32 type, s32 option)
    : Obj(owner, name), m_Node(), m_Target(nullptr), m_IsAux(false), m_Bus(0), m_Channel(0),
      m_Type(type), m_Option(option), m_WorkSize(0), m_Work(nullptr) {}

// FAKE: the empty statement makes the body non-trivial, so clang keeps the vtable stores that the
// original destructor has (it probably calls something that inlines to nothing).
FxBase::~FxBase() { ; }

void FxBase::Release() { m_Owner->ReleaseFx(this); }

void FxBase::Enable() {}

void FxBase::Disable() {}

/** Whether the back end no longer needs the effect, so that it can be deleted. */
bool FxBase::IsRemovable() { return true; }

}  // namespace fx
}  // namespace snd
