#pragma once

// dbg::Manager: the debug tools' manager. The start-up runs its main every frame as the process
// "dbg->main" (through a std::bind of the member, as main's RTTI names it); in this build main
// does nothing.

namespace dbg {

class Manager {
public:
    // Runs the debug tools of the frame; returns whether the frame goes on (0x7100329608).
    bool main();
};

}  // namespace dbg
