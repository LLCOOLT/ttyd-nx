#include "sys/proc/proc.h"

namespace sys {
namespace proc {

Proc::~Proc() { m_Name = "<<destructed>>"; }

TProc::~TProc() {}

TProc2::~TProc2() {}

}  // namespace proc
}  // namespace sys
