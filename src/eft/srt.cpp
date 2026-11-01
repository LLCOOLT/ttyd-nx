#include "eft/srt.h"

namespace eft {

Srt::~Srt() {
    clearOrders();
    operator delete(m_BindWork);
}

SrtBind::~SrtBind() {}

void SrtBind::finalize() {}

}  // namespace eft
