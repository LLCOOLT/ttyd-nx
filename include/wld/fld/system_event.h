#pragma once

// The field's system events: script functions the field itself starts ("SystemEvent_" plus a
// name, or a whole declaration), kept with their contexts until the field clears them. The field
// manager owns one at m_SystemEvent.

#include <string>
#include <vector>

#include "as/context.h"
#include "as/handle.h"
#include "types.h"

namespace wld {
namespace fld {

/** The script functions the field itself starts, such as the game over's, and whether they still run. */
class SystemEvent {
public:
    /** One started function (0x30 bytes). */
    struct Entry {
        /** The handle is taken again from the context the caller's handle names. */
        Entry(const std::string& name, const as::ContextHandle& context)
            : m_Name(name), m_Context(context.get()) {}
        /** Moving an entry (the vector growing) takes the handle again too. */
        Entry(Entry&& entry) noexcept
            : m_Name(std::move(entry.m_Name)), m_Context(entry.m_Context.get()) {}
        Entry& operator=(Entry&& entry) = default;

        std::string m_Name;
        as::ContextHandle m_Context;
    };

    /** Starts the script function `name` and keeps its context. */
    void run(std::string name);

    /** Whether a started function is still running. */
    bool isRunning() const {
        for (const Entry& entry : m_Entries) {
            as::Context* context = entry.m_Context.get();
            if (context != nullptr && context->m_State == 1) {
                return true;
            }
        }
        return false;
    }

    std::vector<Entry> m_Entries;
};
static_assert(sizeof(SystemEvent::Entry) == 0x30, "SystemEvent::Entry layout");

}  // namespace fld
}  // namespace wld
