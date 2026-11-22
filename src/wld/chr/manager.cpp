// The base of the field's character managers (wld::chr::Manager).

#include <list>

#include "wld/chr/chr.h"
#include "wld/chr/manager.h"

namespace wld {
namespace chr {

std::list<Chr*> Manager::getChrList() {
    std::list<Chr*> list;
    for (Chr& chr : m_ChrList) {
        bool active = chr.m_ExistState != EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            const ChrType* type = static_cast<const ChrType*>(chr.getDefaultParam());
            Chr* found = &chr;
            if (!type->isKindOf(Chr::GetStaticType())) {
                found = nullptr;
            }
            list.push_back(found);
        }
    }
    return list;
}

}  // namespace chr
}  // namespace wld
