// The audio output of the movie player (mov::MovieAudioOutputHandler and mov::MovieAudioOut): the
// decoded audio of a movie goes through chunks into an nn::audio audio output that a thread of its own
// feeds.

#include <cmath>
#include <string.h>

#include <utility>

#include "mem/manager.h"
#include "mov/movie_audio_output_handler.h"
#include "mov/movie_audio_util.h"
#include "nn/oe/oe_PerformanceApi.h"

namespace mov {

// The output rate of the audio output.
static const s32 OUTPUT_SAMPLE_RATE = 48000;

MovieAudioOutputHandler::~MovieAudioOutputHandler() {
    // The members' destructors: m_FilledChunks, m_FreeChunks, m_OutputBuffers.
}

/** Sets the handler up for `clock`, signalling `endEvent` at the end of the stream, and creates its thread. */
MovieStatus MovieAudioOutputHandler::initialize(MovieClock* clock, nn::os::EventType* endEvent) {
    m_FrameSize = 2;
    m_SleepTime = 0x1047;
    m_EndEvent = endEvent;
    m_OutputSampleRate = 0;
    m_ChannelCount = 0;
    m_ThreadPriority = 0x10;
    m_ThreadStarted = false;
    m_Quit = false;
    m_ThreadCreated = false;
    m_Started = false;
    m_AudioBufferSize = 0x8000;
    m_PresentationTime = 0;
    m_Opened = false;
    m_ThreadStack = nullptr;
    m_Clock = clock;
    m_StartPts = -1;
    m_StartTime = -1;
    m_PlayedSamples = 0;
    m_Paused = false;
    m_Accumulate = false;
    m_Upmix = false;
    m_UpmixBufferSize = 0x8000;
    m_UpmixBuffer = nullptr;
    m_LastPts = 0;
    m_OutputBuffers.reserve(0x80);
    m_FreeChunks.reserve(0x80);
    m_FilledChunks.reserve(0x80);
    m_LastFlags = 0;
    nn::os::InitializeMutex(&m_Mutex, false, 0);

    m_AudioOut = new MovieAudioOut();

    size_t stackSize = m_ThreadStackSize;
    m_ThreadStack = mem::g_Manager->Alloc(stackSize, 0x1000, 0);
    if (m_ThreadStack == nullptr) {
        return MOVIE_STATUS_OUT_OF_MEMORY;
    }
    nn::Result result = nn::os::CreateThread(&m_Thread, ThreadFunc, this, m_ThreadStack,
                                             stackSize, 0x10);
    m_ThreadCreated = true;
    if (result.IsSuccess()) {
        nn::os::SetThreadName(&m_Thread, "MovieAudioOutputHandlerThread");
    }
    MovieAudioOut* audioOut = m_AudioOut;
    audioOut->m_FrameSize = 2;
    audioOut->m_ChannelCount = 0;
    audioOut->m_Position = 0;
    audioOut->m_SampleByteSize = 0x10;
    return MOVIE_STATUS_OK;
}

// The highest channel count the audio output plays.
static const s32 MOVIE_AUDIO_CHANNEL_MAX = 6;

/** The active time of the program in microseconds. */
static inline s64 GetActiveTimeUs() {
    return nn::oe::GetProgramTotalActiveTime().GetNanoSeconds() / 1000;
}

/** Tells the clock where the stream starts. */
static inline void SetStartPts(MovieClock* clock, s64 pts) {
    nn::os::LockMutex(&clock->m_Mutex);
    clock->m_StartPts = pts;
    nn::os::UnlockMutex(&clock->m_Mutex);
}

/** Sets the clock to `mediaTime` at `systemTime`, moved on by the time the lock took. */
static inline void UpdateClock(MovieClock* clock, s64 mediaTime, s64 systemTime, s64 pts) {
    if (mediaTime < 0 || systemTime < 0) {
        return;
    }
    nn::os::LockMutex(&clock->m_Mutex);
    s64 now = GetActiveTimeUs();
    s64 media = now - systemTime + mediaTime;
    if (media >= 0) {
        clock->m_MediaTime = media;
        clock->m_SystemTime = now;
        clock->m_LastPts = pts;
    }
    nn::os::UnlockMutex(&clock->m_Mutex);
}

/**
 * Copies the 16-bit samples of `src` to `dst` (the same block for a change in place), in the
 * order of the audio output when the layout asks for it.
 */
static inline void ReorderChannels(MovieAudioOutputHandler* self, void* dst, const void* src,
                                   s32 channelCount, s32 sampleCount) {
    if (channelCount < 1 || channelCount > MOVIE_AUDIO_CHANNEL_MAX || dst == nullptr || src == nullptr ||
        (channelCount >= 3 && channelCount <= 5)) {
        return;
    }
    s32 layout = self->m_ChannelLayout;
    if (channelCount < 3 || (layout == 4 && channelCount == 6)) {
        if (src != dst) {
            memcpy(dst, src, sampleCount * sizeof(s16));
        }
        return;
    }
    s16* out = static_cast<s16*>(dst);
    const s16* in = static_cast<const s16*>(src);
    s16 frame[MOVIE_AUDIO_CHANNEL_MAX];
    for (s32 i = 0; i < sampleCount; i += channelCount) {
        if (src != dst) {
            if (layout == 5) {
                for (s32 c = 0; c < channelCount; c++) {
                    s32 pos = i + self->m_ChannelMap[c];
                    out[pos] = in[i + c];
                }
            } else {
                for (s32 c = 0; c < channelCount; c++) {
                    out[i + c] = in[i + c];
                }
            }
        } else {
            memcpy(frame, &in[i], sizeof(frame));
            if (layout == 5) {
                for (s32 c = 0; c < channelCount; c++) {
                    s32 pos = i + self->m_ChannelMap[c];
                    out[pos] = frame[c];
                }
            } else {
                for (s32 c = 0; c < channelCount; c++) {
                    out[i + c] = frame[c];
                }
            }
        }
    }
}

/**
 * Plays the mono samples of `src` on every channel; into the resampler's input when the movie is
 * resampled, else into `dst`.
 */
static inline void Upmix(MovieAudioOutputHandler* self, void*& dst, const void* src, size_t dataSize) {
    s32 sampleCount = static_cast<s32>(dataSize) / 2;
    if (sampleCount > 0 && self->m_ChannelCount > 0) {
        s16* out = static_cast<s16*>(self->m_Resample ? self->m_UpmixBuffer : dst);
        const s16* in = static_cast<const s16*>(src);
        for (s32 i = 0; i < sampleCount; i++) {
            for (s32 c = 0; c < self->m_ChannelCount; c++) {
                out[c] = in[i];
            }
            out += self->m_ChannelCount;
        }
    }
}

/** Resamples `size` bytes of `src` into `dst`; the size of the result, 0 without a resampler. */
static inline size_t Resample(MovieAudioOut* out, void* dst, const s16* src, size_t size) {
    if (src == nullptr) {
        return 0;
    }
    s32 outCount = 0;
    if (!out->m_Resample) {
        return 0;
    }
    nn::audio::ProcessResamplerBuffer(&out->m_Resampler, &outCount, static_cast<s16*>(dst),
                                      out->m_ResampledSize, src,
                                      size / (out->m_InputChannels * sizeof(s16)));
    s32 sampleCount = outCount * out->m_InputChannels;
    return sampleCount * static_cast<s32>(nn::audio::GetSampleByteSize(out->m_SampleFormat));
}

/**
 * Writes `dataSize` bytes of samples from `src` to the output's buffer `dst` as the output plays them
 * (`src` becomes the upmixed samples of a mono movie). The size of what was written; `bufferSize` is
 * set to the size of the output's buffer.
 */
static inline size_t ConvertChunk(MovieAudioOutputHandler* self, void*& dst, void*& src,
                                  size_t dataSize, size_t& bufferSize) {
    bool upmix = self->m_Upmix;
    if (upmix) {
        Upmix(self, dst, src, dataSize);
        dataSize *= self->m_ChannelCount;
        src = self->m_UpmixBuffer;
    }

    bool resample = self->m_Resample;
    bufferSize = self->m_AudioBufferSize;
    if (resample) {
        ReorderChannels(self, src, src, self->m_ChannelCount, dataSize / sizeof(s16));
        dataSize = Resample(self->m_AudioOut, dst, static_cast<const s16*>(src), dataSize);
        if (self->m_AudioOut->m_Resample) {
            bufferSize = self->m_AudioOut->m_ResampledSize;
        }
    } else if (!upmix) {
        ReorderChannels(self, dst, src, self->m_ChannelCount, static_cast<s32>(dataSize) >> 1);
    }
    return dataSize;
}

/** The thread: feeds the audio output with the filled chunks. */
void MovieAudioOutputHandler::ThreadFunc(void* arg) {
    MovieAudioOutputHandler* self = static_cast<MovieAudioOutputHandler*>(arg);
    if (self == nullptr) {
        return;
    }
    while (!self->m_Quit) {
        if (self->m_Started && !self->m_Paused && self->m_Opened) {
            self->processOutput();
            nn::os::LockMutex(&self->m_Mutex);
            if (self->m_AudioOut != nullptr && self->m_AudioOut->m_Started &&
                self->m_FilledChunks.size() != 0) {
                movie::Buffer& chunk = self->m_FilledChunks.front();
                void* src = chunk.Base();
                size_t size = chunk.Size();
                u32 flags = chunk.GetUint32Data();
                s64 pts = chunk.GetInt64Data();
                void* base = chunk.Base();
                size_t capacity = chunk.Capacity();
                if (src != nullptr && size != 0) {
                    nn::audio::AudioOutBuffer* buffer =
                        nn::audio::GetReleasedAudioOutBuffer(&self->m_AudioOut->m_AudioOut);
                    void* dst;
                    if (buffer != nullptr) {
                        dst = nn::audio::GetAudioOutBufferDataPointer(buffer);
                        size_t dstSize = nn::audio::GetAudioOutBufferDataSize(buffer);
                        if (dst != nullptr && dstSize != 0) {
                            // Keep the clock on the audio.
                            self->m_PresentationTime = pts;
                            if (self->m_StartPts == -1) {
                                SetStartPts(self->m_Clock, pts);
                                self->m_StartPts = self->m_PresentationTime;
                            }
                            if (self->m_StartPts >= 0 && self->m_Clock != nullptr) {
                                s64 now = GetActiveTimeUs();
                                if (self->m_StartTime == -1) {
                                    self->m_StartTime = now;
                                }
                                s64 mediaTime = self->m_StartPts;
                                s64 elapsed = now - self->m_StartTime;
                                s64 played = self->m_PlayedSamples * 1000000 / self->m_OutputSampleRate;
                                mediaTime += elapsed > played ? played : elapsed;
                                UpdateClock(self->m_Clock, mediaTime, now, self->m_PresentationTime);
                                if (self->m_StartTime == -1) {
                                    self->m_StartTime = GetActiveTimeUs();
                                    SetStartPts(self->m_Clock, self->m_StartPts);
                                }
                            }

                            size_t bufferSize;
                            size = ConvertChunk(self, dst, src, size, bufferSize);

                            // The time the chunk lasts sets how long the thread sleeps.
                            s32 duration = size * 1000 / self->m_FrameSize / self->m_OutputSampleRate;
                            s32 steps = static_cast<s32>(std::ceil(duration / 8.3333));
                            if (steps == 0) {
                                steps = 1;
                            }
                            self->m_PlayedSamples += size / self->m_FrameSize;
                            self->m_SleepTime = duration * 1000 / steps / 2;
                            self->m_LastPts = self->m_PresentationTime;
                            self->m_AudioOut->appendBuffer(buffer, dst, bufferSize, size);
                            if (flags == movie::BufferFlag_EndOfStream) {
                                self->m_EndOfStream = true;
                                if (self->m_EndEvent != nullptr) {
                                    nn::os::SignalEvent(self->m_EndEvent);
                                }
                            }
                            movie::Buffer freeChunk(base, capacity);
                            freeChunk.SetInt64Data(-1);
                            freeChunk.SetInt32Data(-1);
                            freeChunk.SetUint32Data(0);
                            freeChunk.SetRange(0, 0);
                            self->m_FreeChunks.push_back(freeChunk);
                            self->m_FilledChunks.erase(self->m_FilledChunks.begin());
                        }
                    }
                } else if (flags == movie::BufferFlag_EndOfStream) {
                    self->m_EndOfStream = true;
                    if (self->m_EndEvent != nullptr) {
                        nn::os::SignalEvent(self->m_EndEvent);
                    }
                }
            }
            nn::os::UnlockMutex(&self->m_Mutex);
        }
        s64 sleep = self->m_SleepTime < 1 ? 16000000 : self->m_SleepTime * 1000;
        nn::os::SleepThread(nn::TimeSpan::FromNanoSeconds(sleep));
    }
}

/** Stops and destroys the thread and frees the audio output. */
MovieStatus MovieAudioOutputHandler::finalize() {
    m_Quit = true;
    if (m_ThreadCreated) {
        if (m_ThreadStarted) {
            nn::os::WaitThread(&m_Thread);
            m_ThreadStarted = false;
        }
        nn::os::DestroyThread(&m_Thread);
        m_ThreadCreated = false;
    }
    nn::os::FinalizeMutex(&m_Mutex);
    FreeAndClear(m_ThreadStack);
    m_OutputBuffers.clear();
    m_FreeChunks.clear();
    m_FilledChunks.clear();
    if (m_AudioOut != nullptr) {
        mem::g_Manager->Free(m_AudioOut);
        m_AudioOut = nullptr;
    }
    return MOVIE_STATUS_OK;
}

/**
 * Takes the audio of `decoder` (`sampleRate`, `channelCount`; bit 0 of `flags` asks for 48 chunks) and
 * opens the audio output.
 */
MovieStatus MovieAudioOutputHandler::open(movie::Decoder* decoder, s32 sampleRate,
                                          s32 channelCount, u32 flags, s32 channelLayout) {
    nn::os::LockMutex(&m_Mutex);
    m_SampleRate = sampleRate;
    m_InputChannelCount = channelCount;
    m_ChannelCount = channelCount;
    m_Decoder = decoder;
    m_Accumulate = true;

    s32 capacity;
    f64 ms;
    // FAKE: weak branch weights lay the surround-sound arm out first, as main.
    if (__builtin_expect_with_probability(channelCount <= 2, 0, 0.6)) {
        capacity = m_ChunkCapacity;
        ms = 10.0;
    } else {
        capacity = 0x8000;
        m_ChunkCapacity = 0x8000;
        ms = sampleRate < 32000 ? 40.0 : 20.0;
    }
    s32 chunkSize = (s32)((f32)sampleRate * 16.0 * 0.125 / 1000.0 * ms * (f32)channelCount) & ~0x3f;
    m_ChunkSize = capacity < chunkSize ? capacity : chunkSize;
    s32 count;
    // FAKE: weak branch weights: main falls into the fixed-count arm.
    if (__builtin_expect_with_probability((flags & 1) != 0, 1, 0.6)) {
        count = 0x30;
        m_ChunkCount = 0x30;
    } else {
        count = m_ChunkCount;
    }
    m_ChannelLayout = channelLayout;
    m_ChunkMemorySize = count * capacity;

    if (decoder == nullptr) {
        nn::os::UnlockMutex(&m_Mutex);
        return MOVIE_STATUS_ERROR;
    }
    m_ChunkSize = chunkSize;
    m_WorkBuffer = new movie::Buffer(capacity);
    m_WorkBuffer->SetRange(0, 0);
    m_ChunkMemory = operator new(m_ChunkMemorySize);
    s32 offset = 0;
    for (s32 i = 0; i < m_ChunkCount; i++) {
        movie::Buffer chunk(static_cast<u8*>(m_ChunkMemory) + offset, m_ChunkCapacity);
        s32 size = m_ChunkCapacity;
        chunk.SetRange(0, 0);
        m_FreeChunks.push_back(chunk);
        offset += size;
    }

    s32 channels;
    if (m_InputChannelCount == 1) {
        size_t size = m_UpmixBufferSize;
        m_Upmix = true;
        m_ChannelCount = 2;
        m_UpmixBuffer = mem::g_Manager->Alloc(size, 0x1000, 0);
        if (m_UpmixBuffer == nullptr) {
            nn::os::UnlockMutex(&m_Mutex);
            return MOVIE_STATUS_OUT_OF_MEMORY;
        }
        memset(m_UpmixBuffer, 0, size);
        channels = 2;
    } else {
        channels = m_ChannelCount;
    }
    m_OutputSampleRate = OUTPUT_SAMPLE_RATE;
    m_FrameSize = channels << 1;
    MovieStatus status = m_AudioOut->open(m_SampleRate, channels, &m_Resample, m_ChunkSize);
    if (status == MOVIE_STATUS_OK) {
        m_Opened = true;
    }
    nn::os::UnlockMutex(&m_Mutex);
    return status;
}

/** Starts the audio output and the thread, stops it and closes it. */
MovieStatus MovieAudioOutputHandler::start() {
    nn::os::LockMutex(&m_Mutex);
    MovieClock* clock = m_Clock;
    m_EndOfStream = false;
    m_StartTime = -1;
    if (clock != nullptr) {
        nn::os::LockMutex(&clock->m_Mutex);
        clock->m_StartPts = -1;
        nn::os::UnlockMutex(&clock->m_Mutex);
    }
    MovieStatus status = MOVIE_STATUS_ERROR;
    MovieAudioOut* out = m_AudioOut;
    if (out != nullptr) {
        f32 volume = GetMovieVolume();
        nn::audio::SetAudioOutVolume(&out->m_AudioOut, volume);
        if (nn::audio::StartAudioOut(&out->m_AudioOut).IsSuccess()) {
            out->m_Started = true;
            m_Started = true;
            if (!m_ThreadStarted) {
                nn::os::StartThread(&m_Thread);
                m_ThreadStarted = true;
            }
            status = MOVIE_STATUS_OK;
        }
    }
    nn::os::UnlockMutex(&m_Mutex);
    return status;
}

/** Empties the work buffer and gives its decoder output buffer back. */
static inline void ReleaseWorkBuffer(MovieAudioOutputHandler* self) {
    self->m_WorkBuffer->SetInt64Data(-1);
    self->m_WorkBuffer->SetInt32Data(-1);
    self->m_WorkBuffer->SetUint32Data(0);
    self->m_WorkBuffer->SetRange(0, 0);
    if (self->m_OutputBuffers.size() != 0) {
        self->m_Decoder->ReleaseOutputBufferIndex(self->m_OutputBuffers.front().m_Index);
        self->m_OutputBuffers.erase(self->m_OutputBuffers.begin());
    }
}

/** Moves the decoded audio into the chunks. */
void MovieAudioOutputHandler::processOutput() {
    nn::os::LockMutex(&m_Mutex);
    if (m_Decoder == nullptr || m_WorkBuffer == nullptr) {
        nn::os::UnlockMutex(&m_Mutex);
        return;
    }
    u32 lastFlags = m_LastFlags;
    // Take the next decoded buffer into the work buffer once it is empty.
    if (m_WorkBuffer->Size() == 0 && m_OutputBuffers.size() != 0) {
        MovieAudioOutputBuffer& output = m_OutputBuffers.front();
        lastFlags = output.m_Flags;
        if (m_Decoder->GetOutputBuffer(output.m_Index, m_WorkBuffer) != 0) {
            lastFlags = movie::BufferFlag_EndOfStream;
            m_LastFlags = movie::BufferFlag_EndOfStream;
        }
        if (m_WorkBuffer->Size() < 1) {
            m_Decoder->ReleaseOutputBufferIndex(m_OutputBuffers.front().m_Index);
            m_OutputBuffers.erase(m_OutputBuffers.begin());
            m_LastFlags = lastFlags;
        } else {
            m_WorkBuffer->SetInt64Data(m_OutputBuffers.front().m_PresentationTime);
            m_WorkBuffer->SetUint32Data(m_OutputBuffers.front().m_Flags);
        }
    }
    if (m_FreeChunks.size() == 0) {
        nn::os::UnlockMutex(&m_Mutex);
        return;
    }
    movie::Buffer* chunk = &m_FreeChunks.front();
    if (m_WorkBuffer->Size() < 1 && lastFlags != movie::BufferFlag_EndOfStream) {
        nn::os::UnlockMutex(&m_Mutex);
        return;
    }

    bool accumulate = m_Accumulate;
    bool ready = false;
    if (!accumulate) {
        // The whole work buffer becomes the chunk.
        u8* dst = static_cast<u8*>(chunk->Base());
        s32 dstOffset = chunk->Offset();
        u8* src = static_cast<u8*>(m_WorkBuffer->Base());
        s32 srcOffset = m_WorkBuffer->Offset();
        u8* to = dst + dstOffset;
        u8* from = src + srcOffset;
        if (dst != nullptr && src != nullptr) {
            memcpy(to, from, m_WorkBuffer->Size());
        }
        chunk->SetInt64Data(m_WorkBuffer->GetInt64Data());
        chunk->SetUint32Data(m_WorkBuffer->GetUint32Data());
        chunk->SetRange(0, chunk->Offset() + m_WorkBuffer->Size());
        m_ChunkCountPlayed++;
        ReleaseWorkBuffer(this);
        ready = true;
    } else {
        // Fill the chunk up to m_ChunkSize from the work buffer.
        if (chunk->Size() == 0) {
            chunk->SetInt64Data(m_WorkBuffer->GetInt64Data());
            chunk->SetUint32Data(m_WorkBuffer->GetUint32Data());
        }
        size_t chunkSize = m_ChunkSize;
        s64 have = chunk->Size();
        size_t capacity = chunk->Capacity();
        u32 left = m_WorkBuffer->Size();
        size_t limit = capacity < chunkSize ? capacity : chunkSize;
        s32 room = limit > (size_t)have ? (s32)limit - (s32)have : 0;
        s32 copy = (room > 0 && left != 0) ? (left < (u32)room ? left : room) : 0;
        if (copy > 0) {
            u8* dst = static_cast<u8*>(chunk->Base());
            u8* src = static_cast<u8*>(m_WorkBuffer->Base());
            s32 srcOffset = m_WorkBuffer->Offset();
            u8* to = dst + have;
            u8* from = src + srcOffset;
            if (dst != nullptr && src != nullptr) {
                memcpy(to, from, copy);
            }
            u64 copySize = copy;
            chunk->SetRange(0, copy + (s32)have);
            if (left <= (u32)copy) {
                ReleaseWorkBuffer(this);
            } else {
                m_WorkBuffer->SetRange(m_WorkBuffer->Offset() + copy, left - copy);
                // The rest starts later by the time the copied samples last.
                s64 pts = m_WorkBuffer->GetInt64Data();
                s64 delta = 0;
                if (m_FrameSize > 0 && m_SampleRate > 0) {
                    delta = copySize * 1000 / (u32)m_FrameSize / (u32)m_SampleRate * 1000;
                }
                m_WorkBuffer->SetInt64Data(delta + pts);
            }
        } else if (lastFlags == movie::BufferFlag_EndOfStream) {
            chunk->SetUint32Data(movie::BufferFlag_EndOfStream);
        }
    }
    // A full chunk (or the last one) moves to the filled list.
    if (m_Accumulate && (chunk->Size() == m_ChunkSize ||
                         chunk->GetUint32Data() == movie::BufferFlag_EndOfStream)) {
        ready = true;
    }
    if (ready) {
        m_FilledChunks.push_back(std::move(*chunk));
        m_FreeChunks.erase(m_FreeChunks.begin());
        m_ChunkCountPlayed++;
    }
    nn::os::UnlockMutex(&m_Mutex);
}

/** Stops the sound of the movie and gives the waiting buffers back to the decoder. */
void MovieAudioOutputHandler::stop() {
    nn::os::LockMutex(&m_Mutex);
    s32 n = (s32)m_OutputBuffers.size();
    for (s32 i = 0; i < n; i++) {
        if (m_Decoder != nullptr) {
            m_Decoder->ReleaseOutputBufferIndex(m_OutputBuffers.front().m_Index);
        }
        m_OutputBuffers.erase(m_OutputBuffers.begin());
    }
    MovieAudioOut* out = m_AudioOut;
    if (out != nullptr && m_Started) {
        if (out->m_Opened && out->m_Started) {
            nn::audio::StopAudioOut(&out->m_AudioOut);
            out->m_Started = false;
        }
        m_Started = false;
    }
    m_ChunkCountPlayed = 0;
    nn::os::UnlockMutex(&m_Mutex);
}

/** Closes the sound output and frees the buffers. */
void MovieAudioOutputHandler::close() {
    nn::os::LockMutex(&m_Mutex);
    if (m_Opened) {
        if (m_AudioOut != nullptr) {
            m_AudioOut->close();
        }
        m_Opened = false;
    }
    s32 n = (s32)m_OutputBuffers.size();
    for (s32 i = 0; i < n; i++) {
        if (m_Decoder != nullptr) {
            m_Decoder->ReleaseOutputBufferIndex(m_OutputBuffers.front().m_Index);
        }
        m_OutputBuffers.erase(m_OutputBuffers.begin());
    }
    FreeAndClear(m_UpmixBuffer);
    FreeAndClear(m_ChunkMemory);
    if (m_WorkBuffer != nullptr) {
        delete m_WorkBuffer;
        m_WorkBuffer = nullptr;
    }
    nn::os::UnlockMutex(&m_Mutex);
}

/** The decoder has the output buffer `index` ready. */
void MovieAudioOutputHandler::onOutputBufferAvailable(s32 index, s64 presentationTime, u32 flags) {
    nn::os::LockMutex(&m_Mutex);
    MovieAudioOutputBuffer output = {index, presentationTime, flags};
    m_OutputBuffers.push_back(output);
    nn::os::UnlockMutex(&m_Mutex);
    processOutput();
}

}  // namespace mov
