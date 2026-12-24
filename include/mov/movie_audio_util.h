#pragma once

// Helpers the two files of the movie player's sound share. The names are invented.

#include "mem/manager.h"
#include "mov/manager.h"
#include "snd/target/audio_system.h"
#include "types.h"

namespace mov {

/** The rate the movies' sound is played at; sound of another rate is resampled. */
static const s32 OUTPUT_SAMPLE_RATE = 48000;

/** The volume of the movies' sound: the master volume times the first movie's volume. */
static inline f32 GetMovieVolume() {
    f32 master = snd::target::AudioSystem::GetInstance()->GetMasterVolume();
    std::vector<std::unique_ptr<Movie>>& movies = g_Manager->m_Movies;
    f32 volume = movies.empty() ? 0.0f : movies.front()->m_Volume;
    return master * volume;
}

/** Frees the block `p`, if there is one, and sets `p` to null. */
static inline void FreeAndClear(void*& p) {
    if (p != nullptr) {
        mem::g_Manager->Free(p);
        p = nullptr;
    }
}

}  // namespace mov
