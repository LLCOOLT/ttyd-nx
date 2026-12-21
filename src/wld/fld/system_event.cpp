// The field's system events (wld::fld::SystemEvent).

#include "wld/fld/system_event.h"

#include <algorithm>
#include <string>

#include "as/manager.h"

namespace wld {
namespace fld {

// The entry started as `name`, or the end. A function of its own: its `name` reference lets the
// search keep the name's size and characters out of the loop, as in main.
static std::vector<SystemEvent::Entry>::iterator FindEntry(std::vector<SystemEvent::Entry>& entries,
                                                           const std::string& name) {
    return std::find_if(entries.begin(), entries.end(),
                        [&](const SystemEvent::Entry& entry) { return entry.m_Name == name; });
}

// 0x710055483c
void SystemEvent::run(std::string name) {
    // `name` is the function's whole declaration; its context is "SystemEvent_<name>".
    std::string contextName = "SystemEvent_" + name;
    as::ContextHandle context = as::g_Manager->createNamedContext(
        contextName.c_str(), as::ScriptHandle(), name.c_str(), 0, 0x40, 2);
    // A function started again replaces its entry.
    auto it = FindEntry(m_Entries, name);
    if (it == m_Entries.end()) {
        m_Entries.emplace_back(name, context);
    } else {
        *it = Entry(name, context);
    }
}

}  // namespace fld
}  // namespace wld
