#include "snd/name.h"

namespace snd {

Obj::Obj(Manager* owner, const char* name) : Name(name), m_Owner(owner) {}

Obj::~Obj() {}

}  // namespace snd
