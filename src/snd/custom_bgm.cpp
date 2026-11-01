#include "snd/custom_bgm.h"

#include "snd/voice.h"

namespace snd {

void CustomBGM::StopMusicBox(f32 fade) {
    if (m_MusicBox.isValid()) {
        m_MusicBox.Get<Voice>()->Stop(Fade(fade), false);
    }
}

}  // namespace snd
