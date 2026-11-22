// The field's partner manager (wld::fld::party::Manager).

#include <list>

#include "wld/chr/chr.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"

namespace wld {
namespace fld {
namespace party {

std::list<Party*> Manager::getActivePartyList() {
    std::list<Party*> list;
    for (chr::Chr& chr : m_ChrList) {
        bool active = chr.m_ExistState != chr::EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            const chr::ChrType* type = static_cast<const chr::ChrType*>(chr.getDefaultParam());
            Party* party = static_cast<Party*>(&chr);
            if (!type->isKindOf(Party::GetStaticType())) {
                party = nullptr;
            }
            list.push_back(party);
        }
    }
    return list;
}

}  // namespace party
}  // namespace fld
}  // namespace wld
