#pragma once

// The list of voices a CustomBGM keeps for Update (custom_bgm.cpp's OnPrepare and OnPlay,
// GogoS::ChangeBadgeBGM).

#include <string.h>

#include <list>

#include "snd/custom_bgm.h"
#include "snd/voice.h"

namespace snd {

/** Keeps `voice` with `flag_name` for Update. */
static inline void PushPendingVoice(std::list<CustomBGM::PendingVoice*>& list, Voice* voice,
                                    const char* flag_name) {
    CustomBGM::PendingVoice* pending = new CustomBGM::PendingVoice;
    Handle handle;
    handle.Invalidate();
    if (voice != nullptr) {
        handle.Set(voice);
    }
    pending->m_Voice = handle;
    strcpy(pending->m_FlagName, flag_name);
    list.push_back(pending);
}

}  // namespace snd
