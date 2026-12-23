// mov::MovieAudioOut, the audio output of the movie player: an nn::audio audio output, its buffers and an
// optional resampler. The game does not show the file's name.

#include <string.h>

#include "mov/movie_audio_output_handler.h"
#include "mov/movie_audio_util.h"

namespace mov {

/** The output rate of the audio output. */
static const s32 OUTPUT_SAMPLE_RATE = 48000;

/**
 * Opens the default audio output for `sampleRate` and `channelCount` (and a resampler when the output's rate
 * differs) and queues its silent buffers, each `chunkSize` bytes of input.
 */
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
            // reread m_SampleByteSize (the original reuses the first read only on the peeled first pass).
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
    *resample = m_Resample;
    m_Opened = true;
    return MOVIE_STATUS_OK;
}

/** Queues `buffer` with `data` and sets the volume from the master and movie volumes. */
MovieStatus MovieAudioOut::appendBuffer(nn::audio::AudioOutBuffer* buffer, void* data,
                                        size_t bufferSize, size_t dataSize) {
    if (buffer != nullptr && data != nullptr && bufferSize != 0) {
        nn::audio::SetAudioOutBufferInfo(buffer, data, bufferSize, dataSize);
        nn::audio::AppendAudioOutBuffer(&m_AudioOut, buffer);
        nn::audio::SetAudioOutVolume(&m_AudioOut, GetMovieVolume());
    }
    return MOVIE_STATUS_OK;
}

/** Closes the audio output and frees the buffers. */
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

}  // namespace mov
