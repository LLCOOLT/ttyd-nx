// The audio output of the movie player (mov::MovieAudioOutputHandler and mov::MovieAudioOut):
// the decoded audio of a movie goes through chunks into an nn::audio audio output that a thread
// of its own feeds. The file's name is not known.

#include <cmath>
#include <string.h>

#include <utility>

#include "mem/manager.h"
#include "mov/manager.h"
#include "mov/movie_audio_output_handler.h"
#include "nn/oe/oe_PerformanceApi.h"
#include "snd/target/audio_system.h"

namespace mov {

// The output rate of the audio output.
static const s32 OUTPUT_SAMPLE_RATE = 48000;

// The volume of the movies' sound: the master volume times the first movie's volume.
static inline f32 GetMovieVolume() {
    f32 master = snd::target::AudioSystem::GetInstance()->GetMasterVolume();
    std::vector<std::unique_ptr<Movie>>& movies = g_Manager->m_Movies;
    f32 volume = movies.empty() ? 0.0f : movies.front()->m_Volume;
    return master * volume;
}

// A block of `size` bytes, 0x1000-aligned, cleared.
static inline void* AllocCleared(size_t size) {
    void* p = mem::g_Manager->Alloc(size, 0x1000, 0);
    if (p != nullptr) {
        memset(p, 0, size);
    }
    return p;
}

static inline void FreeAndClear(void*& p) {
    if (p != nullptr) {
        mem::g_Manager->Free(p);
        p = nullptr;
    }
}

// 0x7100845320
MovieStatus MovieAudioOut::open(s32 sampleRate, s32 channelCount, bool* resample, s32 chunkSize) {
    if (resample == nullptr) {
        return MOVIE_STATUS_NULL_POINTER;
    }
    m_SampleRate = sampleRate;
    m_InputChannelCount = channelCount;
    m_InputSampleRate = sampleRate;
    m_InputChannels = channelCount;
    m_FrameSize = m_ChannelCount << 1;
    if (m_ChannelCount < channelCount) {
        m_ChannelCount = channelCount;
    }

    nn::audio::AudioOutParameter parameter = {};
    nn::audio::InitializeAudioOutParameter(&parameter);
    parameter.sampleRate = OUTPUT_SAMPLE_RATE;
    parameter.channelCount = m_ChannelCount;
    if (nn::audio::OpenDefaultAudioOut(&m_AudioOut, parameter).IsSuccess()) {
        m_ChannelCount = nn::audio::GetAudioOutChannelCount(&m_AudioOut);
    }
    m_SampleFormat = nn::audio::GetAudioOutSampleFormat(&m_AudioOut);
    m_SampleByteSize = nn::audio::GetSampleByteSize(m_SampleFormat);

    size_t resampledSize = 0;
    s32 outputRate = nn::audio::GetAudioOutSampleRate(&m_AudioOut);
    if (m_SampleRate != outputRate) {
        size_t workSize = nn::audio::GetRequiredBufferSizeForResampler(m_InputChannels);
        void* work = mem::g_Manager->Alloc(workSize, 0x1000, 0);
        m_ResamplerWork = work;
        if (work == nullptr) {
            return MOVIE_STATUS_OUT_OF_MEMORY;
        }
        memset(work, 0, workSize);
        nn::audio::InitializeResampler(&m_Resampler, work, workSize, m_SampleRate, OUTPUT_SAMPLE_RATE,
                                       m_InputChannels);
        m_Resample = true;
    }
    if (m_Resample) {
        s32 samples = (size_t)(s64)chunkSize / m_SampleByteSize;
        samples = nn::audio::GetResamplerOutputSampleCount(&m_Resampler, samples);
        resampledSize = ((s64)samples * m_ChannelCount * 2 + 0xfff) & ~(size_t)0xfff;
        m_ResampledSize = resampledSize;
    }

    // Each buffer starts silent; with the resampler its data goes through it first.
    s32 inputChannels = m_InputChannels;
    s32 sampleByteSize = (s32)m_SampleByteSize;
    s32 frameBytes = inputChannels * sampleByteSize * 16;
    s32 dataSize = (size_t)(s64)frameBytes <= m_BufferSize ? frameBytes : (s32)m_BufferSize;
    s32 outCount = 0;
    for (s32 i = 0; i < MOVIE_AUDIO_OUT_BUFFER_COUNT; i++) {
        size_t bufferSize = m_BufferSize;
        void* data = mem::g_Manager->Alloc(bufferSize, 0x1000, 0);
        m_Data[i] = data;
        if (data == nullptr) {
            return MOVIE_STATUS_OUT_OF_MEMORY;
        }
        memset(data, 0, bufferSize);
        if (m_Resample) {
            void* resampled = mem::g_Manager->Alloc(resampledSize, 0x1000, 0);
            m_ResampledData[i] = resampled;
            if (resampled == nullptr) {
                return MOVIE_STATUS_OUT_OF_MEMORY;
            }
            memset(resampled, 0, resampledSize);
            // FAKE: the first buffer divides by the byte size read for frameBytes, the others
            // reread m_SampleByteSize (main reuses the first read only on the peeled first pass).
            s32 inCount = dataSize / (i == 0 ? sampleByteSize : (s32)m_SampleByteSize);
            nn::audio::ProcessResamplerBuffer(&m_Resampler, &outCount, (int16_t*)resampled, resampledSize,
                                              (const int16_t*)data, inCount);
            s32 size = outCount * channelCount * (s32)nn::audio::GetSampleByteSize(m_SampleFormat);
            nn::audio::SetAudioOutBufferInfo(&m_Buffers[i], m_ResampledData[i], resampledSize, size);
        } else {
            nn::audio::SetAudioOutBufferInfo(&m_Buffers[i], data, bufferSize, dataSize);
        }
        nn::audio::AppendAudioOutBuffer(&m_AudioOut, &m_Buffers[i]);
    }
    // TODO: the tail after the last buffer (m_Opened is set and *resample reports m_Resample).
    *resample = m_Resample;
    m_Opened = true;
    return MOVIE_STATUS_OK;
}

// 0x710084584c
MovieStatus MovieAudioOut::appendBuffer(nn::audio::AudioOutBuffer* buffer, void* data,
                                        size_t bufferSize, size_t dataSize) {
    if (buffer != nullptr && data != nullptr && bufferSize != 0) {
        nn::audio::SetAudioOutBufferInfo(buffer, data, bufferSize, dataSize);
        nn::audio::AppendAudioOutBuffer(&m_AudioOut, buffer);
        nn::audio::SetAudioOutVolume(&m_AudioOut, GetMovieVolume());
    }
    return MOVIE_STATUS_OK;
}

// 0x7100845908
MovieStatus MovieAudioOut::close() {
    if (m_Opened) {
        nn::audio::CloseAudioOut(&m_AudioOut);
        m_Opened = false;
    }
    FreeAndClear(m_ResamplerWork);
    for (s32 i = 0; i < MOVIE_AUDIO_OUT_BUFFER_COUNT; i++) {
        FreeAndClear(m_Data[i]);
        FreeAndClear(m_ResampledData[i]);
    }
    return MOVIE_STATUS_OK;
}

// 0x7100845aac
MovieAudioOutputHandler::~MovieAudioOutputHandler() {
    // The members' destructors: m_FilledChunks, m_FreeChunks, m_OutputBuffers.
}

// 0x7100845bcc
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

// 0x7100845fc0
void MovieAudioOutputHandler::ThreadFunc(void* arg) {
    MovieAudioOutputHandler* self = static_cast<MovieAudioOutputHandler*>(arg);
    if (self == nullptr || self->m_Quit) {
        return;
    }
    do {
        if (self->m_Started && !self->m_Paused && self->m_Opened) {
            self->processOutput();
            nn::os::LockMutex(&self->m_Mutex);
            MovieAudioOut* out = self->m_AudioOut;
            if (out != nullptr && out->m_Started && !self->m_FilledChunks.empty()) {
                movie::Buffer& chunk = self->m_FilledChunks.front();
                void* src = chunk.Base();
                s32 size = chunk.Size();
                u32 flags = chunk.GetUint32Data();
                s64 pts = chunk.GetInt64Data();
                if (src == nullptr || size == 0) {
                    if (flags == movie::BufferFlag_EndOfStream) {
                        self->m_EndOfStream = true;
                        if (self->m_EndEvent != nullptr) {
                            nn::os::SignalEvent(self->m_EndEvent);
                        }
                    }
                } else if (nn::audio::AudioOutBuffer* buffer =
                               nn::audio::GetReleasedAudioOutBuffer(&out->m_AudioOut)) {
                    void* dst = nn::audio::GetAudioOutBufferDataPointer(buffer);
                    if (dst != nullptr && nn::audio::GetAudioOutBufferDataSize(buffer) != 0) {
                        // Keep the clock on the audio.
                        self->m_PresentationTime = pts;
                        if (self->m_StartPts == -1) {
                            MovieClock* clock = self->m_Clock;
                            nn::os::LockMutex(&clock->m_Mutex);
                            clock->m_StartPts = pts;
                            nn::os::UnlockMutex(&clock->m_Mutex);
                            self->m_StartPts = self->m_PresentationTime;
                        }
                        if (self->m_StartPts >= 0 && self->m_Clock != nullptr) {
                            s64 nowNs = nn::oe::GetProgramTotalActiveTime().GetNanoSeconds();
                            s64 now = nowNs / 1000;
                            if (self->m_StartTime == -1) {
                                self->m_StartTime = now;
                            }
                            s64 played = self->m_OutputSampleRate != 0
                                             ? self->m_PlayedSamples * 1000000 / self->m_OutputSampleRate
                                             : 0;
                            if (now - self->m_StartTime <= played) {
                                played = now - self->m_StartTime;
                            }
                            s64 startPts = self->m_StartPts;
                            if (played + startPts >= 0 && nowNs > -1000) {
                                MovieClock* clock = self->m_Clock;
                                s64 last = self->m_PresentationTime;
                                nn::os::LockMutex(&clock->m_Mutex);
                                s64 now2 = nn::oe::GetProgramTotalActiveTime().GetNanoSeconds() / 1000;
                                s64 media = now2 - now + played + startPts;
                                if (media >= 0) {
                                    clock->m_MediaTime = media;
                                    clock->m_SystemTime = now2;
                                    clock->m_LastPts = last;
                                }
                                nn::os::UnlockMutex(&clock->m_Mutex);
                            }
                            if (self->m_StartTime == -1) {
                                MovieClock* clock = self->m_Clock;
                                self->m_StartTime =
                                    nn::oe::GetProgramTotalActiveTime().GetNanoSeconds() / 1000;
                                nn::os::LockMutex(&clock->m_Mutex);
                                clock->m_StartPts = self->m_StartPts;
                                nn::os::UnlockMutex(&clock->m_Mutex);
                            }
                        }

                        size_t dataSize = size;
                        size_t bufferSize = self->m_AudioBufferSize;
                        if (self->m_Upmix) {
                            s32 samples = size / 2;
                            if (samples > 0 && self->m_ChannelCount > 0) {
                                int16_t* out16 = static_cast<int16_t*>(
                                    self->m_Resample ? self->m_UpmixBuffer : dst);
                                const int16_t* in16 = static_cast<const int16_t*>(src);
                                for (s32 i = 0; i < samples; i++) {
                                    for (s32 ch = 0; ch < self->m_ChannelCount; ch++) {
                                        *out16++ = in16[i];
                                    }
                                }
                            }
                            dataSize = static_cast<size_t>(self->m_ChannelCount) *
                                       static_cast<size_t>(size);
                        }

                        s32 chCount = self->m_ChannelCount;
                        if (!self->m_Resample) {
                            if (chCount >= 1 && chCount <= 6 && (chCount < 3 || chCount > 5)) {
                                if (chCount < 3 || (self->m_ChannelLayout == 4 && chCount == 6)) {
                                    if (src != dst) {
                                        s32 frames = static_cast<s32>(dataSize) >> 1;
                                        memcpy(dst, src, static_cast<size_t>(frames) * 2);
                                    }
                                } else if (static_cast<s32>(dataSize) >= 2) {
                                    s32 sampleCount = static_cast<s32>(dataSize) >> 1;
                                    if (src != dst) {
                                        int16_t* dst16 = static_cast<int16_t*>(dst);
                                        const int16_t* src16 = static_cast<const int16_t*>(src);
                                        if (self->m_ChannelLayout == 5) {
                                            for (s32 i = 0; i < sampleCount; i += chCount) {
                                                for (s32 c = 0; c < chCount; c++) {
                                                    dst16[i + self->m_ChannelMap[c]] = src16[i + c];
                                                }
                                            }
                                        } else {
                                            for (s32 i = 0; i < sampleCount; i += chCount) {
                                                for (s32 c = 0; c < chCount; c++) {
                                                    dst16[i + c] = src16[i + c];
                                                }
                                            }
                                        }
                                    } else {
                                        int16_t* buf16 = static_cast<int16_t*>(dst);
                                        if (self->m_ChannelLayout == 5) {
                                            for (s32 i = 0; i < sampleCount; i += chCount) {
                                                int16_t tmp[6];
                                                memcpy(tmp, &buf16[i], sizeof(tmp));
                                                for (s32 c = 0; c < chCount; c++) {
                                                    buf16[i + self->m_ChannelMap[c]] = tmp[c];
                                                }
                                            }
                                        } else {
                                            for (s32 i = 0; i < sampleCount; i += chCount) {
                                                int16_t tmp[6];
                                                memcpy(tmp, &buf16[i], sizeof(tmp));
                                                memcpy(&buf16[i], tmp, static_cast<size_t>(chCount) * 2);
                                            }
                                        }
                                    }
                                }
                            }
                        } else {
                            void* upmixBuf = self->m_UpmixBuffer;
                            if (chCount >= 1 && chCount <= 6 && upmixBuf != nullptr &&
                                (chCount < 3 || chCount > 5) &&
                                (chCount < 3 || self->m_ChannelLayout != 4 || chCount != 6)) {
                                s32 sampleCount = static_cast<s32>(dataSize) >> 1;
                                if (sampleCount > 0) {
                                    int16_t* buf16 = static_cast<int16_t*>(upmixBuf);
                                    if (self->m_ChannelLayout == 5) {
                                        for (s32 i = 0; i < sampleCount; i += chCount) {
                                            int16_t tmp[6];
                                            memcpy(tmp, &buf16[i], sizeof(tmp));
                                            for (s32 c = 0; c < chCount; c++) {
                                                buf16[i + self->m_ChannelMap[c]] = tmp[c];
                                            }
                                        }
                                    } else {
                                        for (s32 i = 0; i < sampleCount; i += chCount) {
                                            int16_t tmp[6];
                                            memcpy(tmp, &buf16[i], sizeof(tmp));
                                            memcpy(&buf16[i], tmp, static_cast<size_t>(chCount) * 2);
                                        }
                                    }
                                }
                            }
                            if (upmixBuf != nullptr && out->m_Resample) {
                                s32 outCount = 0;
                                s32 inCount = static_cast<s32>(
                                    dataSize / (static_cast<size_t>(out->m_InputChannels) * 2));
                                nn::audio::ProcessResamplerBuffer(
                                    &out->m_Resampler, &outCount, static_cast<int16_t*>(dst),
                                    out->m_ResampledSize, static_cast<const int16_t*>(upmixBuf),
                                    inCount);
                                dataSize = outCount * out->m_InputChannels *
                                           nn::audio::GetSampleByteSize(out->m_SampleFormat);
                            } else {
                                dataSize = 0;
                            }
                        }
                        if (out->m_Resample) {
                            bufferSize = out->m_ResampledSize;
                        }

                        // The time the chunk lasts sets how long the thread sleeps.
                        u64 rate = self->m_FrameSize;
                        u64 ms = rate != 0 ? dataSize * 1000 / rate : 0;
                        u64 frames = rate != 0 ? dataSize / rate : 0;
                        s32 duration = self->m_OutputSampleRate != 0
                                           ? (s32)(ms / (u64)(s64)self->m_OutputSampleRate)
                                           : 0;
                        s32 steps = (s32)std::ceil(duration / 8.3333);
                        if (steps == 0) {
                            steps = 1;
                        }
                        s32 step = steps != 0 ? duration * 1000 / steps : 0;
                        self->m_PlayedSamples += frames;
                        self->m_SleepTime = step / 2;
                        self->m_LastPts = self->m_PresentationTime;
                        out->appendBuffer(buffer, dst, bufferSize, dataSize);
                        if (flags == movie::BufferFlag_EndOfStream) {
                            self->m_EndOfStream = true;
                            if (self->m_EndEvent != nullptr) {
                                nn::os::SignalEvent(self->m_EndEvent);
                            }
                        }
                        movie::Buffer freeChunk(chunk.Base(), chunk.Capacity());
                        freeChunk.SetInt64Data(-1);
                        freeChunk.SetInt32Data(-1);
                        freeChunk.SetUint32Data(0);
                        freeChunk.SetRange(0, 0);
                        self->m_FreeChunks.push_back(freeChunk);
                        self->m_FilledChunks.erase(self->m_FilledChunks.begin());
                    }
                }
            }
            nn::os::UnlockMutex(&self->m_Mutex);
        }
        s64 sleep = self->m_SleepTime >= 1 ? self->m_SleepTime * 1000 : 16000000;
        nn::os::SleepThread(nn::TimeSpan::FromNanoSeconds(sleep));
    } while (!self->m_Quit);
}

// 0x7100846a6c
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

// 0x7100846b7c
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
    // FAKE: weak branch weights (docs/FAKES.md) lay the surround-sound arm out first, as main.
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
    // FAKE: weak branch weights (docs/FAKES.md): main falls into the fixed-count arm.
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

// 0x7100846f78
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

// Empties the work buffer and gives its decoder output buffer back (inlined into processOutput).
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

// 0x7100847098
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

// 0x7100847674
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

// 0x7100847758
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

// 0x71008478ac
void MovieAudioOutputHandler::onOutputBufferAvailable(s32 index, s64 presentationTime, u32 flags) {
    nn::os::LockMutex(&m_Mutex);
    MovieAudioOutputBuffer output = {index, presentationTime, flags};
    m_OutputBuffers.push_back(output);
    nn::os::UnlockMutex(&m_Mutex);
    processOutput();
}

}  // namespace mov
