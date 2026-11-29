#include "snd/name.h"

namespace snd {

Obj::Obj(Manager* owner, const char* name) : Name(name), m_Owner(owner) {}

// 0x7100040a60 is the deleting destructor.
Obj::~Obj() {}

}  // namespace snd
