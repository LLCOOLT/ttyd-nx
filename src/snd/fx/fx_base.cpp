#include "snd/fx/fx_base.h"

#include "snd/manager.h"

namespace snd {
namespace fx {

/**
 * An effect called `name` for `type` channels, which the audio renderer hands `option` frames of
 * sound at a time.
 */
FxBase::FxBase(Manager* owner, const char* name, s32 type, s32 option)
    : Obj(owner, name), m_Node(), m_Target(nullptr), m_IsAux(false), m_Bus(0), m_Channel(0), m_Type(type), m_Option(option), m_WorkSize(0), m_Work(nullptr) {}

/** Has nothing to free; the back end's classes free what they made. */
// FAKE: the empty statement, so that the compiler does not take the destructor for a trivial one.
FxBase::~FxBase() {
    ;
}

/** Gives the effect back to its manager. */
void FxBase::Release() {
    m_Owner->ReleaseFx(this);
}

/** Switches the effect on. The back end's classes do it. */
void FxBase::Enable() {}

/** Switches the effect off. The back end's classes do it. */
void FxBase::Disable() {}

/** Whether the back end no longer needs the effect, so that it can be deleted. */
bool FxBase::IsRemovable() {
    return true;
}

}  // namespace fx
}  // namespace snd
