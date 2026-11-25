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

class SystemEvent {
public:
    // One started function (0x30 bytes).
    struct Entry {
        std::string m_Name;
        as::ContextHandle m_Context;
    };

    // Starts the script function `name` and keeps its context (0x710055483c).
    void run(std::string name);

    // Whether a started function is still running.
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

}  // namespace fld
}  // namespace wld
