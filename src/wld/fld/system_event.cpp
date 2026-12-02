// The field's system events (wld::fld::SystemEvent).

#include "wld/fld/system_event.h"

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
    for (Entry& entry : m_Entries) {
        if (entry.m_Name == name) {
            entry = Entry{name, as::ContextHandle(context.get())};
            return;
        }
    }
    m_Entries.push_back(Entry{name, as::ContextHandle(context.get())});
}

}  // namespace fld
}  // namespace wld
