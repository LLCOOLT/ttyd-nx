#pragma once

// snd::Slot: a mixer slot (class name from RTTI), a group of voices with its own parameters that
// add to theirs (the "slot" data, "snd::data::s_slotDataList"). The script reaches slots by name
// through the snd::slot functions (include/snd/snd.h). Only the parts decompiled so far are
// declared.

#include "snd/handle_ptr.h"
#include "snd/name.h"
#include "snd/param.h"
#include "types.h"

namespace snd {

class Slot : public Obj, public Param, public HandlePtr {
public:
    // (0x710004cb1c)
    ~Slot() override;

    // Mute, pause and silence the slot's voices over `fade` milliseconds (0x710004f86c,
    // 0x710004f934, 0x710004f9c4, 0x710004fa88, 0x710004fb40).
    void Mute(f32 fade, bool force);
    void ResumeMute(f32 fade);
    void Pause(f32 fade);
    void ResumePause(f32 fade);
    void Silent(f32 rate, f32 fade);
};

}  // namespace snd
