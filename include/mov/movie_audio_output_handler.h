#pragma once

// The audio side of the movie player: MovieAudioOutputHandler takes the decoded audio of a movie
// (movie::Decoder output buffers), packs it into chunks and feeds an nn::audio audio output from its own
// thread (MovieAudioOutputHandlerThread); MovieAudioOut owns the audio output, its buffers and an optional
// resampler. The class names other than the thread's and every member name are invented.

#include <stddef.h>

#include <vector>

#include "movie/Buffer.h"
#include "nn/audio/audio_AudioOut.h"
#include "nn/os/os_Event.h"
#include "nn/os/os_Mutex.h"
#include "nn/os/os_Thread.h"
#include "types.h"

namespace mov {

/** The results the movie code returns (movie::Status values). */
enum MovieStatus : s32 {
    MOVIE_STATUS_OK = 0,
    MOVIE_STATUS_ERROR = 0x1000,
    MOVIE_STATUS_OUT_OF_MEMORY = 0x1002,
    MOVIE_STATUS_NULL_POINTER = 0x100b,
};

/** The clock the audio drives: the media time at a system time (microseconds), under a mutex. */
struct MovieClock {
    /** A clock without times. */
    MovieClock() {
        nn::os::InitializeMutex(&m_Mutex, false, 0);
        m_MediaTime = -1;
        m_SystemTime = -1;
        m_LastPts = 0x7fffffffffffffffLL;
        m_StartPts = -1;
    }
    ~MovieClock() { nn::os::FinalizeMutex(&m_Mutex); }
    /** Forgets the times. */
    void reset() {
        nn::os::LockMutex(&m_Mutex);
        m_MediaTime = -1;
        m_SystemTime = -1;
        nn::os::UnlockMutex(&m_Mutex);
    }

    nn::os::MutexType m_Mutex;
    s64 m_MediaTime;   // 0x20
    s64 m_SystemTime;  // 0x28
    s64 m_LastPts;     // 0x30
    s64 m_StartPts;    // 0x38
};
static_assert(sizeof(MovieClock) == 0x40, "MovieClock layout");
static_assert(offsetof(MovieClock, m_StartPts) == 0x38, "MovieClock layout");

/** The number of buffers the audio output cycles through. */
const s32 MOVIE_AUDIO_OUT_BUFFER_COUNT = 4;

/** An nn::audio audio output, its buffers and the resampler for a movie of another rate. */
class MovieAudioOut {
public:
    /** An output that is not open yet. */
    MovieAudioOut()
        : m_ChannelCount(-1), m_SampleRate(-1), m_InputChannelCount(-1), m_FrameSize(0),
          m_Started(false), m_Opened(false), m_Position(0), m_SampleByteSize(0),
          m_BufferSize(0x8000), m_Buffers(), m_Data(), m_ResamplerWork(nullptr),
          m_ResampledData(), m_Resample(false), m_InputSampleRate(48000), m_InputChannels(2),
          m_ResampledSize(0) {}

    /**
     * Opens the default audio output for `sampleRate` and `channelCount` (and a resampler when the output's
     * rate differs) and queues its silent buffers, each `chunkSize` bytes of input.
     */
    MovieStatus open(s32 sampleRate, s32 channelCount, bool* resample, s32 chunkSize);
    /** Queues `buffer` with `data` and sets the volume from the master and movie volumes. */
    MovieStatus appendBuffer(nn::audio::AudioOutBuffer* buffer, void* data, size_t bufferSize,
                             size_t dataSize);
    /** Closes the audio output and frees the buffers. */
    MovieStatus close();

    s32 m_ChannelCount;        // 0x00: the output's
    s32 m_SampleRate;          // 0x04: the input's
    s32 m_InputChannelCount;   // 0x08
    s32 m_FrameSize;           // 0x0c: bytes per output frame
    bool m_Started;            // 0x10
    bool m_Opened;             // 0x11
    u8 pad_12[0x18 - 0x12];
    u64 m_Position;            // 0x18: cleared when the handler is set up
    size_t m_SampleByteSize;   // 0x20
    size_t m_BufferSize;       // 0x28: 0x8000
    nn::audio::AudioOutBuffer m_Buffers[MOVIE_AUDIO_OUT_BUFFER_COUNT];  // 0x30
    // In a union, so that the constructor leaves it as it is.
    union {
        nn::audio::AudioOut m_AudioOut;  // 0xd0
    };
    nn::audio::SampleFormat m_SampleFormat;                             // 0x238
    u8 pad_23c[0x240 - 0x23c];
    nn::audio::ResamplerType m_Resampler;                     // 0x240
    void* m_Data[MOVIE_AUDIO_OUT_BUFFER_COUNT];               // 0x260
    void* m_ResamplerWork;                                    // 0x280
    void* m_ResampledData[MOVIE_AUDIO_OUT_BUFFER_COUNT];      // 0x288
    bool m_Resample;                                          // 0x2a8
    u8 pad_2a9[0x2ac - 0x2a9];
    s32 m_InputSampleRate;     // 0x2ac: 48000 until opened
    s32 m_InputChannels;       // 0x2b0: 2 until opened
    u8 pad_2b4[0x2b8 - 0x2b4];
    size_t m_ResampledSize;    // 0x2b8
};
static_assert(sizeof(MovieAudioOut) == 0x2c0, "MovieAudioOut layout");
static_assert(offsetof(MovieAudioOut, m_Position) == 0x18, "MovieAudioOut layout");
static_assert(offsetof(MovieAudioOut, m_Data) == 0x260, "MovieAudioOut layout");
static_assert(offsetof(MovieAudioOut, m_ResampledSize) == 0x2b8, "MovieAudioOut layout");

/** One decoded output buffer the decoder announced: its index, presentation time and flags. */
struct MovieAudioOutputBuffer {
    s32 m_Index;
    s64 m_PresentationTime;
    u32 m_Flags;
};

/** Plays the sound of a movie: takes the decoder's buffers and feeds the audio output from its own thread. */
class MovieAudioOutputHandler {
public:
    /**
     * The values of m_ChannelLayout with a meaning of their own, for a movie of six channels; play passes 0.
     */
    enum ChannelLayout {
        CHANNEL_LAYOUT_KEEP = 4,  // the samples are copied as they are
        CHANNEL_LAYOUT_MAP = 5,   // the channels are put in the order of m_ChannelMap
    };

    /** A handler that is not set up yet. */
    MovieAudioOutputHandler() { m_ChunkMemorySize = m_ChunkCount * m_ChunkCapacity; }
    /** Frees the buffer lists. */
    ~MovieAudioOutputHandler();
    /**
     * Sets the handler up for `clock`, signalling `endEvent` at the end of the stream, and creates its
     * thread.
     */
    MovieStatus initialize(MovieClock* clock, nn::os::EventType* endEvent);
    /** Stops and destroys the thread and frees the audio output. */
    MovieStatus finalize();
    /**
     * Takes the audio of `decoder` (`sampleRate`, `channelCount`; bit 0 of `flags` asks for 48 chunks) and
     * opens the audio output.
     */
    MovieStatus open(movie::Decoder* decoder, s32 sampleRate, s32 channelCount, u32 flags,
                     s32 channelLayout);
    /** Starts the audio output and the thread. */
    MovieStatus start();
    /** Stops the audio output and gives the waiting buffers back to the decoder. */
    void stop();
    /** Closes the audio output and frees the buffers. */
    void close();
    /** Copies the decoded audio into the free chunks and moves the full ones to the filled list. */
    void processOutput();
    /** The decoder has the output buffer `index` ready. */
    void onOutputBufferAvailable(s32 index, s64 presentationTime, u32 flags);

    /** The thread: feeds the audio output with the filled chunks. */
    static void ThreadFunc(void* arg);

    nn::os::EventType* m_EndEvent;          // 0x00
    movie::Decoder* m_Decoder = nullptr;    // 0x08
    MovieAudioOut* m_AudioOut = nullptr;    // 0x10
    bool m_ThreadStarted = false;           // 0x18
    bool m_Quit = false;                    // 0x19
    bool m_ThreadCreated = false;           // 0x1a
    bool m_Started = false;                 // 0x1b
    bool m_Opened = false;                  // 0x1c
    u8 pad_1d[0x20 - 0x1d];
    s32 m_OutputSampleRate = 48000;         // 0x20
    s32 m_ChannelCount = 2;                 // 0x24: what is played (2 for a mono movie)
    s32 m_SampleRate = -1;                  // 0x28: the movie's
    s32 m_InputChannelCount = -1;           // 0x2c: the movie's
    s32 m_FrameSize = 0;                    // 0x30: bytes per frame
    u8 pad_34[0x38 - 0x34];
    s64 m_PresentationTime = 0;             // 0x38
    size_t m_ThreadStackSize = 0x20000;     // 0x40
    void* m_ThreadStack = nullptr;          // 0x48
    nn::os::ThreadType m_Thread;            // 0x50
    s64 m_ThreadPriority = 0x10;            // 0x210
    void* m_ChunkMemory = nullptr;          // 0x218
    s32 m_ChunkMemorySize;                  // 0x220
    s32 m_ChunkCount = 0x10;                // 0x224
    s32 m_ChunkCapacity = 0x2000;           // 0x228
    s32 m_ChunkSize = 0x1000;               // 0x22c
    bool m_Accumulate = false;              // 0x230: fill each chunk to m_ChunkSize
    u8 pad_231[0x238 - 0x231];
    std::vector<MovieAudioOutputBuffer> m_OutputBuffers;  // 0x238: what the decoder has ready
    std::vector<movie::Buffer> m_FreeChunks;              // 0x250
    std::vector<movie::Buffer> m_FilledChunks;            // 0x268: chunks waiting to be played
    movie::Buffer* m_WorkBuffer = nullptr;  // 0x280: the decoder's buffer being copied into chunks
    s64 m_SleepTime = 0x1047;               // 0x288: how long the thread sleeps between its steps, in microseconds
    size_t m_AudioBufferSize = 0x8000;      // 0x290
    nn::os::MutexType m_Mutex;              // 0x298
    bool m_EndOfStream = false;             // 0x2b8: the last chunk was handed over
    u8 pad_2b9[0x2c0 - 0x2b9];
    MovieClock* m_Clock = nullptr;          // 0x2c0
    s64 m_StartPts = -1;                    // 0x2c8
    s64 m_StartTime = 0;                    // 0x2d0
    s64 m_PlayedSamples = 0;                // 0x2d8
    bool m_Paused = false;                  // 0x2e0
    bool m_Resample;                        // 0x2e1
    bool m_Upmix = false;                   // 0x2e2: a mono movie played as stereo
    u8 pad_2e3[0x2e8 - 0x2e3];
    void* m_UpmixBuffer = nullptr;          // 0x2e8
    size_t m_UpmixBufferSize;               // 0x2f0
    s64 m_LastPts = 0;                      // 0x2f8
    s64 m_ChunkCountPlayed = 0;             // 0x300
    s32 m_ChannelLayout = 0;                // 0x308: ChannelLayout
    u32 m_LastFlags = 0;                    // 0x30c
    s32 m_ChannelMap[6] = {0, 2, 1, 4, 5, 3};  // 0x310
};
static_assert(sizeof(MovieAudioOutputHandler) == 0x328, "MovieAudioOutputHandler layout");
static_assert(offsetof(MovieAudioOutputHandler, m_ChannelCount) == 0x24, "MovieAudioOutputHandler layout");
static_assert(offsetof(MovieAudioOutputHandler, m_ThreadPriority) == 0x210, "MovieAudioOutputHandler layout");
static_assert(offsetof(MovieAudioOutputHandler, m_WorkBuffer) == 0x280, "MovieAudioOutputHandler layout");
static_assert(offsetof(MovieAudioOutputHandler, m_Paused) == 0x2e0, "MovieAudioOutputHandler layout");
static_assert(offsetof(MovieAudioOutputHandler, m_ChannelMap) == 0x310, "MovieAudioOutputHandler layout");

}  // namespace mov
