#include "snd/fx/fx_base.h"

#include "snd/manager.h"

namespace snd {
namespace fx {

FxBase::FxBase(Manager* owner, const char* name, s32 type, s32 option)
    : Obj(owner, name), m_Node(), m_Target(nullptr), m_IsAux(false), m_Bus(0), m_Channel(0),
      m_Type(type), m_Option(option), m_WorkSize(0), m_Work(nullptr) {}

// FAKE: the empty statement, so that the compiler does not take the destructor for a trivial one.
FxBase::~FxBase() { ; }

/** Gives the effect back to its manager. */
void FxBase::Release() { m_Owner->ReleaseFx(this); }

/** Switch the effect on and off in the back end. */
void FxBase::Enable() {}

void FxBase::Disable() {}

/** Whether the back end no longer needs the effect, so that it can be deleted. */
bool FxBase::IsRemovable() { return true; }

}  // namespace fx
}  // namespace snd
