#pragma once

// snd::target::SoundHandle (the back end's sound behind a voice) and SoundHandleNX are in
// snd/target/base_nx.h. Its slots 16-18 are StartTimer, Update and GetPlayTime, without
// arguments (SoundHandleNX::GetPlayTime 0x7100060d40, Update 0x7100060ba0).

#include "snd/target/base_nx.h"
