#pragma once

// mov::Manager (a sys::proc::Proc): the movies being played and prepared, by their path
// ("contents:/movie/<name>.webm"). The names of the movie class and of the members are invented.

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "mov/movie_audio_output_handler.h"
#include "movie/Buffer.h"
#include "movie/Common.h"
#include "nn/os/os_Event.h"
#include "nn/os/os_LightMessageQueue.h"
#include "nn/os/os_Thread.h"
#include "snd/handle_ptr.h"
#include "sys/proc/proc.h"
#include "types.h"
#include "wld/chr/handle.h"

namespace fs {
class File;
}  // namespace fs

namespace mov {

class MovieDrawObj;

/** A character the movies are shown on, in place of its texture `m_Texture` (mov::AddRenderingTarget). */
struct RenderingTarget {
    RenderingTarget() = default;
    RenderingTarget(const wld::chr::ChrHandle& chr, const char* texture)
        : m_Chr(chr), m_Texture(texture) {}
    RenderingTarget(const RenderingTarget&) = default;
    RenderingTarget(RenderingTarget&&) = default;
    RenderingTarget& operator=(RenderingTarget&&) = default;
    RenderingTarget& operator=(const RenderingTarget& other) {
        m_Chr = other.m_Chr;
        m_Texture = other.m_Texture;
        return *this;
    }

    wld::chr::ChrHandle m_Chr;
    std::string m_Texture;  // 0x20
};
static_assert(sizeof(RenderingTarget) == 0x38, "RenderingTarget layout");
static_assert(offsetof(RenderingTarget, m_Texture) == 0x20, "RenderingTarget layout");

/** How a movie is played (Manager::playback builds it; 0x48 bytes). */
struct PlayParam {
    PlayParam() = default;

    bool m_HasTarget = false;      // 0x00: there are rendering targets or a target work
    bool m_DisableAudio = false;   // 0x01
    bool m_ChromakeyMask = false;  // 0x02: mov::Prepare's chromakey_mask
    bool m_Loop = false;  // 0x03: Manager::exec restarts the movie once it has ended
    u8 pad_4 = 0;
    // 0x05: the movie waits; true from mov::Prepare and PrepareBackground, cleared by mov::Start
    // and StartAndPause.
    bool m_Held = false;
    bool m_Gamma = true;        // 0x06: the shader's "gamma" option; nothing clears it
    bool m_Background = false;  // 0x07: true from mov::PrepareBackground
    bool m_Paused = false;      // 0x08: mov::StartAndPause sets it, Restart clears it
    std::vector<RenderingTarget> m_RenderingTargets;  // 0x10
    u64 m_Target = 0;             // 0x28: the layout (a ui::hud::Model) of mov::SetTarget, 0 for none
    std::string m_TargetTexture;  // 0x30: the picture of the layout that the movie takes the place of
};

/** An event the movie owns (initialized and finalized with it). */
struct MovieEvent {
    /** An event that stays signalled until it is cleared. */
    MovieEvent() { nn::os::InitializeEvent(&m_Event, false, nn::os::EventClearMode_ManualClear); }
    ~MovieEvent() { nn::os::FinalizeEvent(&m_Event); }

    nn::os::EventType m_Event;
};

/** A message queue the movie owns, with its buffer (0x430 bytes). */
struct MovieQueue {
    static const s32 CAPACITY = 0x80;

    /** An empty queue. */
    MovieQueue() {
        uintptr_t* buffer = m_Buffer;
        nn::os::InitializeLightMessageQueue(&m_Queue, buffer, CAPACITY);
    }
    ~MovieQueue() { nn::os::FinalizeLightMessageQueue(&m_Queue); }

    uintptr_t m_Buffer[CAPACITY];          // 0x000
    nn::os::LightMessageQueueType m_Queue;  // 0x400
};
static_assert(sizeof(MovieQueue) == 0x430, "MovieQueue layout");
static_assert(offsetof(MovieQueue, m_Queue) == 0x400, "MovieQueue layout");

/** A thread of the movie and its stack (0x1c8 bytes). */
struct MovieThread {
    nn::os::ThreadType m_Thread;   // 0x000
    std::unique_ptr<u8[]> m_Stack;  // 0x1c0
};
static_assert(sizeof(MovieThread) == 0x1c8, "MovieThread layout");
static_assert(offsetof(MovieThread, m_Stack) == 0x1c0, "MovieThread layout");

/**
 * A movie the manager holds (the game does not show the class's name). The extractor splits the file into the
 * samples of its video and audio tracks; one thread per track (videoExtractorThread, audioExtractorThread)
 * hands them to the track's decoder when the decoder has a free input buffer, and eventThread waits for the
 * decoders' events.
 */
class Movie {
public:
    // What the extractor threads' queues are sent: 0 to read the next sample, 1 to quit.
    static const uintptr_t COMMAND_READ = 0;
    static const uintptr_t COMMAND_QUIT = 1;
    // The size of each thread's stack.
    static const size_t THREAD_STACK_SIZE = 0x40000;

    /** A movie that plays nothing yet. */
    Movie();
    /** Stops the movie. */
    ~Movie();
    /** Stops the threads and the decoders, gives the targets their textures back and releases the file. */
    void stop();
    /** Starts playing the movie at `path`. */
    void play(const char* path, const PlayParam& param);
    /** Plays the movie again from its start once it has ended. */
    void restart();
    /** Whether the picture or the sound is still playing. */
    // FAKE: defined in a source file, so that the compiler inlines it only at the link.
    bool isPlaying() const;

    /** The thread that hands the picture samples to the decoder (`arg` is the movie). */
    static void videoExtractorThread(void* arg);
    /** The thread that hands the sound samples to the decoder (`arg` is the movie). */
    static void audioExtractorThread(void* arg);
    /** The thread that answers the decoders' events (`arg` is the movie). */
    static void eventThread(void* arg);

    fs::File* m_File = nullptr;  // 0x00: the movie file, open while it plays
    std::string m_Path;  // 0x08
    PlayParam m_Param;   // 0x20: what the movie was played with
    std::unique_ptr<movie::Extractor> m_Extractor;    // 0x68
    std::unique_ptr<movie::Decoder> m_VideoDecoder;   // 0x70
    std::unique_ptr<movie::Decoder> m_AudioDecoder;   // 0x78
    MovieDrawObj* m_DrawObj = nullptr;                // 0x80: owned by the renderer
    std::unique_ptr<MovieClock> m_Clock;              // 0x88
    std::unique_ptr<MovieAudioOutputHandler> m_Sound;  // 0x90
    s32 m_SampleRate = 0;    // 0x98: of the audio track
    s32 m_ChannelCount = 0;  // 0x9c
    s32 m_VideoTrack = -1;   // 0xa0
    s32 m_AudioTrack = -1;   // 0xa4
    bool m_IsEnded = false;  // 0xa8: set by eventThread
    snd::Handle m_SeHandle;  // 0xb0: stopped with the movie
    movie::DecoderEvents m_VideoEvents;  // 0xc0: point at the four decoder events below
    MovieEvent m_VideoInputEvent;     // 0xe0
    MovieEvent m_VideoOutputEvent;
    MovieEvent m_VideoFormatEvent;
    MovieEvent m_VideoErrorEvent;
    movie::DecoderEvents m_AudioEvents;  // 0x180
    MovieEvent m_AudioInputEvent;     // 0x1a0
    MovieEvent m_AudioOutputEvent;
    MovieEvent m_AudioFormatEvent;
    MovieEvent m_AudioErrorEvent;
    MovieEvent m_QuitEvent;              // 0x240: ends eventThread
    MovieThread m_VideoExtractorThread;  // 0x268
    MovieThread m_AudioExtractorThread;  // 0x430
    MovieThread m_EventThread;           // 0x5f8
    MovieQueue m_VideoCommands;  // 0x7c0: what videoExtractorThread is told
    MovieQueue m_AudioCommands;  // 0xbf0
    // The input buffers of the decoders that are free, by index.
    MovieQueue m_VideoInputBuffers;  // 0x1020
    MovieQueue m_AudioInputBuffers;  // 0x1450
    f32 m_Volume = 1.0f;      // 0x1880 (mov::SetVolume)
    f32 reserved_1884 = 1.0f;  // 0x1884: set with m_Volume by play
};

/**
 * The allocator the movie library is given (movie::SetAllocator at start-up): heap 1 of the memory manager.
 */
// Hidden visibility, here and below, decides how the other files reach it; the original may have had it too.
__attribute__((visibility("hidden"))) void* MovieAllocate(size_t size, size_t alignment, void* userData);
/** Frees a block of the movie library. */
__attribute__((visibility("hidden"))) void MovieFree(void* p, void* userData);
/** Changes the size of a block of the movie library. */
__attribute__((visibility("hidden"))) void* MovieReallocate(void* p, size_t size, void* userData);

/** Holds the movies being played and the files loaded ahead for them. */
class Manager : public sys::proc::Proc {
public:
    /** Hands the movie library its allocator and the cores it may use. */
    Manager();
    /** Stops the movies and releases the files (stopForExit). */
    ~Manager() override;

    /**
     * Stops the movies before the application exits: stops and deletes the movies, releases the preloaded
     * files and forgets the targets.
     */
    void stopForExit();
    /** Restarts the looping movies that have ended. */
    bool exec() override;
    /** Creates a movie and plays the movie at `path` with `param`. */
    void prepare(const char* path, const PlayParam& param);

    /** Plays the movie at `path`, without its sound when `disableAudio` is set. */
    void playback(const char* path, bool disableAudio);
    /** Stops and releases the movie at `path`. */
    void stop(const char* path);
    /** Starts loading the file of the movie at `path` ahead. */
    void preload(const char* path);
    /** Whether the file `path`, loaded ahead, is ready. */
    bool isReadyPreload(const char* path);
    /** Whether every file loaded ahead is ready. */
    bool isReadyPreloadAll();
    /** Shows the movies on the character `handle`, in place of its texture `texture`. */
    void addRenderingTarget(wld::chr::ChrHandle handle, const char* texture);
    /** Gives the character `handle` its texture `texture` back. */
    void removeRenderingTarget(wld::chr::ChrHandle handle, const char* texture);
    /** Shows the movies in place of the picture `texture` of the layout `target` (mov::SetTarget). */
    void setTarget(u64 target, const char* texture) {
        m_Target = target;
        m_TargetTexture = texture;
    }

    std::vector<std::unique_ptr<Movie>> m_Movies;  // 0x58
    std::map<std::string, fs::File*> m_Preloads;   // 0x70: the files preload loads, by path
    std::vector<RenderingTarget> m_RenderingTargets;  // 0x88
    u64 m_Target = 0;             // 0xa0: the layout of mov::SetTarget, 0 for none
    std::string m_TargetTexture;  // 0xa8
};
static_assert(sizeof(Manager) == 0xc0, "Manager layout");
static_assert(offsetof(Manager, m_Movies) == 0x58, "Manager layout");
static_assert(offsetof(Manager, m_TargetTexture) == 0xa8, "Manager layout");

/** The movie manager. */
extern Manager* g_Manager;

}  // namespace mov

static_assert(sizeof(mov::PlayParam) == 0x48, "PlayParam layout");
static_assert(offsetof(mov::PlayParam, m_RenderingTargets) == 0x10, "PlayParam layout");
static_assert(offsetof(mov::Movie, m_Param) == 0x20, "Movie layout");
static_assert(offsetof(mov::Movie, m_Extractor) == 0x68, "Movie layout");
static_assert(offsetof(mov::Movie, m_SeHandle) == 0xb0, "Movie layout");
static_assert(offsetof(mov::Movie, m_VideoEvents) == 0xc0, "Movie layout");
static_assert(offsetof(mov::Movie, m_VideoInputEvent) == 0xe0, "Movie layout");
static_assert(offsetof(mov::Movie, m_AudioEvents) == 0x180, "Movie layout");
static_assert(offsetof(mov::Movie, m_QuitEvent) == 0x240, "Movie layout");
static_assert(offsetof(mov::Movie, m_VideoExtractorThread) == 0x268, "Movie layout");
static_assert(offsetof(mov::Movie, m_EventThread) == 0x5f8, "Movie layout");
static_assert(offsetof(mov::Movie, m_VideoCommands) == 0x7c0, "Movie layout");
static_assert(offsetof(mov::Movie, m_AudioCommands) == 0xbf0, "Movie layout");
static_assert(offsetof(mov::Movie, m_VideoInputBuffers) == 0x1020, "Movie layout");
static_assert(offsetof(mov::Movie, m_AudioInputBuffers) == 0x1450, "Movie layout");
static_assert(offsetof(mov::Movie, m_Volume) == 0x1880, "Movie layout");
