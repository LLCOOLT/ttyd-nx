#include "wld/cam/manager.h"

namespace wld {
namespace cam {

void Manager::reset(s32 option) {
    if (m_States != nullptr) {
        current()->reset(option);
    }
}

}  // namespace cam
}  // namespace wld
