// The field map's manager (wld::fld::gmap::Manager, 0x7100515558-0x71005158f8).

#include <cstring>

#include "wld/fld/gmap/manager.h"

namespace wld {
namespace fld {
namespace gmap {

Gmap* Manager::find(const char* name) {
    for (chr::Chr& chr : m_ChrList) {
        if (std::strcmp(chr.m_Name, name) == 0) {
            // The character's type node, then its bases, until Gmap's.
            const chr::ChrType* type = static_cast<const chr::ChrType*>(chr.getDefaultParam());
            const chr::ChrType* target = Gmap::GetStaticType();
            if (type != target) {
                do {
                    type = type->m_Parent;
                } while (type != nullptr && type != target);
            }
            return type != nullptr ? static_cast<Gmap*>(&chr) : nullptr;
        }
    }
    return nullptr;
}

Gmap* Manager::getGmap() {
    // The list's size (the SDK's IntrusiveList::size walks the list).
    s32 count = 0;
    for (auto it = m_ChrList.begin(), end = m_ChrList.end(); it != end; ++it) {
        count++;
    }
    Gmap* gmap = nullptr;
    if (count != 0) {
        chr::Chr& chr = m_ChrList.front();
        const chr::ChrType* type = static_cast<const chr::ChrType*>(chr.getDefaultParam());
        const chr::ChrType* target = Gmap::GetStaticType();
        gmap = static_cast<Gmap*>(&chr);
        if (type != target) {
            do {
                type = type->m_Parent;
            } while (type != nullptr && type != target);
            if (type == nullptr) {
                gmap = nullptr;
            }
        }
    }
    return gmap;
}

}  // namespace gmap
}  // namespace fld
}  // namespace wld
