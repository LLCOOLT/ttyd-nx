// The field's system events (wld::fld::SystemEvent).

#include "wld/fld/system_event.h"

#include <algorithm>
#include <string>

#include "as/manager.h"

namespace wld {
namespace fld {

// 0x710055483c
void SystemEvent::run(std::string name) {
    // `name` is the function's whole declaration; its context is "SystemEvent_<name>".
    std::string contextName = "SystemEvent_" + name;
    as::ContextHandle context = as::g_Manager->createNamedContext(
        contextName.c_str(), as::ScriptHandle(), name.c_str(), 0, 0x40, 2);
    // A function started again replaces its entry.
    auto it = std::find_if(m_Entries.begin(), m_Entries.end(),
                           [&](const Entry& entry) { return entry.m_Name == name; });
    if (it != m_Entries.end()) {
        *it = Entry{name, as::ContextHandle(context.get())};
    } else {
        m_Entries.emplace_back(Entry{name, as::ContextHandle(context.get())});
    }
}

}  // namespace fld
}  // namespace wld
