#include "snd/name.h"

namespace snd {

/** An object called `name` that belongs to `owner`. */
Obj::Obj(Manager* owner, const char* name) : Name(name), m_Owner(owner) {}

/** Has nothing to free. */
Obj::~Obj() {}

}  // namespace snd
