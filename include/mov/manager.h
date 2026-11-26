#pragma once

// mov::Manager (RTTI name, a sys::proc::Proc): the movies being played and prepared, by their
// path ("contents:/movie/<name>.webm"). Only the members the `mov` natives use are mapped; the
// names of the movie class and of the members are invented (NAME_PROVENANCE.md).

#include <memory>
#include <string>
#include <vector>

#include "sys/proc/proc.h"
#include "types.h"
#include "wld/chr/handle.h"

namespace mov {

class MovieDrawObj;

// The sound of a movie (the object at Movie + 0x90; the class is not mapped).
struct MovieSound {
    u8 pad_0[0x2b8];
    bool m_IsDone;  // 0x2b8: the sound has played to its end
};

// A movie the manager holds (the class name is not known; its code is from 0x7100952f20).
class Movie {
public:
    ~Movie();     // 0x7100952f20
    void stop();  // 0x71009531d8

    u8 pad_0[0x8];
    std::string m_Path;  // 0x08
    u8 pad_20[0x25 - 0x20];
    bool m_Held;  // 0x25: the movie waits; cleared by mov::Start and StartAndPause
    u8 pad_26[0x28 - 0x26];
    bool m_Paused;  // 0x28: mov::StartAndPause sets it, Restart clears it
    u8 pad_29[0x80 - 0x29];
    MovieDrawObj* m_DrawObj;  // 0x80
    u8 pad_88[0x90 - 0x88];
    MovieSound* m_Sound;  // 0x90
    u8 pad_98[0x1880 - 0x98];
    f32 m_Volume;  // 0x1880 (mov::SetVolume)
};

class Manager : public sys::proc::Proc {
public:
    ~Manager() override;  // 0x7100847a44

    // Plays the movie at `path`, without its sound when `disableAudio` is set (0x7100847e0c).
    void playback(const char* path, bool disableAudio);
    // Stops and releases the movie at `path` (0x710084821c).
    void stop(const char* path);
    // Loads the movie at `path` ahead (0x7100848410); isReadyPreload tells whether it is loaded
    // (0x7100848824), isReadyPreloadAll whether every one is (0x7100848940).
    void preload(const char* path);
    bool isReadyPreload(const char* path);
    bool isReadyPreloadAll();
    // Draws the movie `texture` on the character (0x7100848a2c), or stops it (0x7100848ec0).
    void addRenderingTarget(wld::chr::ChrHandle handle, const char* texture);
    void removeRenderingTarget(wld::chr::ChrHandle handle, const char* texture);
    // Draws the movies into the texture `texture` of the work `target` (mov::SetTarget).
    void setTarget(u64 target, const char* texture) {
        m_Target = target;
        m_TargetTexture = texture;
    }

    std::vector<std::unique_ptr<Movie>> m_Movies;  // 0x58
    u8 pad_70[0xa0 - 0x70];
    u64 m_Target;                 // 0xa0 (mov::SetTarget)
    std::string m_TargetTexture;  // 0xa8
};

// The movie manager (0x7102525088).
extern Manager* g_Manager;

}  // namespace mov
