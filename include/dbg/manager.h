#pragma once

// dbg::Manager: the debug tools' manager. The start-up runs its main every frame as the process "dbg->main"; in the
// released game main does nothing.

namespace dbg {

class Manager {
public:
    /** The frame's step of the debug tools: does nothing and returns true, so that it goes on running. */
    bool main();
};

}  // namespace dbg
