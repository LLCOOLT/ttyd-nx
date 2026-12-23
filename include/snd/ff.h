#pragma once

// snd::FF: the sound library's fanfare player (RTTI class name). A fanfare is one voice; while it
// plays it can mute or silence the music and the environment music, which Stop restores. The
// library's one instance is reached through the snd::ff functions (include/snd/snd.h).

#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Voice;

class FF {
public:
    FF();
    /** Stops the fanfare. */
    virtual ~FF();
    /**
     * Called with the new voice of a fanfare that started; does nothing here, snd::CustomFF
     * overrides it.
     */
    virtual void OnPlay(Voice* voice, const char* flag_name);

    /** Called once a frame: restores the music once the fanfare has ended. */
    void Update();
    void CheckStop();

    /**
     * Play the fanfare of flag `flag_name`; the variants also mute the music, silence it to `rate`,
     * or leave it alone.
     */
    void Play(const char* flag_name, f32 fade, f32 dly, f32 vol);
    void PlayMuteBGM(const char* flag_name, f32 fade, f32 dly, f32 vol);
    void PlaySilentBGM(const char* flag_name, f32 rate, f32 fade, f32 dly, f32 vol);
    void PlayNoCtrlBGM(const char* flag_name, f32 fade, f32 dly, f32 vol);
    /** Stops the fanfare and restores the music. */
    void Stop(f32 fade);

    // The fanfare's voice.
    Handle m_Voice;
    // Whether it plays, and what it did to the music: kept apart from the control of the music,
    // muted, silenced.
    bool m_Active;
    bool m_NoCtrlBGM;
    bool m_MuteBGM;
    bool m_SilentBGM;
};

namespace ff {

/** The library's FF: set, created, destroyed. */
void SetInstance(FF* ff);
FF* Create();
void Destroy();

}  // namespace ff

}  // namespace snd
