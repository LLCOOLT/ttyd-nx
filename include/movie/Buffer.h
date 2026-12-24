#pragma once

// movie::Buffer from the NintendoSDK's movie library (imports, 0x40 bytes): a block of memory with
// a valid range and the data the decoder attaches to it (the presentation time and the flags).
// The storage is 8-byte words: the object starts with the data pointer, so a cast of a `Buffer*` to
// `void*` (a vector's deallocation) is a plain pointer cast, as in the original.

#include <stddef.h>
#include <stdint.h>

#include "nn/os/os_Event.h"

namespace movie {

class Buffer {
public:
    Buffer();
    explicit Buffer(size_t capacity);
    Buffer(void* base, size_t capacity);
    Buffer(const Buffer& other);
    ~Buffer();
    Buffer& operator=(const Buffer& other);

    void* Base() const;
    size_t Capacity() const;
    int32_t Offset() const;
    int32_t Size() const;
    void SetRange(int32_t offset, int32_t size);
    void SetDataAndCapacity(void* base, size_t capacity);

    int64_t GetInt64Data() const;
    uint32_t GetUint32Data() const;
    void SetInt64Data(int64_t value);
    void SetInt32Data(int32_t value);
    void SetUint32Data(uint32_t value);

private:
    uint64_t m_Storage[8];
};

// The flag of the buffer that ends the stream.
const uint32_t BufferFlag_EndOfStream = 4;

// The description of a track (imports): its "mime", "width", "sample-rate" and so on.
class MediaData {
public:
    MediaData();
    ~MediaData();
    bool FindString(const char* name, const char** value) const;
    bool FindInt32(const char* name, int32_t* value) const;

private:
    // The size is at most 0xc: play keeps one at x29-0x30 with a live int at x29-0x24. Taken
    // as one pointer (UNKNOWN: the SDK's real layout).
    void* m_Impl;
};

// The events a decoder signals (the movie player keeps one set per decoder).
struct DecoderEvents {
    nn::os::EventType* m_InputAvailableEvent;   // 0x00
    nn::os::EventType* m_OutputAvailableEvent;  // 0x08
    nn::os::EventType* m_FormatChangedEvent;    // 0x10
    nn::os::EventType* m_ErrorEvent;            // 0x18
};
static_assert(sizeof(DecoderEvents) == 0x20, "DecoderEvents layout");
static_assert(offsetof(DecoderEvents, m_ErrorEvent) == 0x18, "DecoderEvents layout");

enum ContainerType : int32_t {
    // The values mov::Movie::play passes for .mp4 and .webm files.
    ContainerType_Mpeg4 = 1,
    ContainerType_WebM = 3,
};
enum CacheSize : int32_t {
    CacheSize_Default = 0,
};
enum DecoderType : int32_t {
    // Guess: the values are the ones mov::Movie::play passes for each kind of track.
    DecoderType_VideoAvc = 1,
    DecoderType_VideoVp9 = 3,
    DecoderType_AudioVorbis = 5,
};
enum DecoderOutputFormat : int32_t {
    DecoderOutputFormat_AudioPcm16 = 1,
    DecoderOutputFormat_VideoColorNv12 = 4,
};
enum DecoderMode : int32_t {
    DecoderMode_Cpu = 1,
};

// The thread priority the library asks its users' threads to run at.
int32_t GetThreadPriority();

// What splits a movie file into its tracks' samples. Only the slots the movie player calls are
// named; the others are placeholders.
class Extractor {
public:
    Extractor(ContainerType container, CacheSize cacheSize);
    virtual ~Extractor();
    virtual void slot2();
    virtual void SetDataSource(const void* data, int32_t size);   // slot 3
    virtual int32_t GetTrackCount(int32_t* count);                // slot 4
    virtual int32_t GetTrackConfiguration(int32_t index, MediaData* data);  // slot 5
    virtual int32_t SelectTrack(int32_t index);                   // slot 6
    virtual void slot7();
    virtual int32_t SeekTo(int64_t time);                         // slot 8
    virtual int32_t GetTrackIndexForAvailableData(int64_t* index);  // slot 9
    virtual int32_t Read(Buffer* buffer);                         // slot 10
    virtual int32_t Advance();                                    // slot 11
    virtual int32_t GetSampleTime(int64_t* time);                 // slot 12

    // The library's own state (main allocates the object as 0x10 bytes; not traced).
    void* m_Impl;
};

// What decodes a movie's track. Only the slots the movie player calls are named; the others
// are placeholders.
class Decoder {
public:
    Decoder(DecoderType type, DecoderOutputFormat format, DecoderMode mode, int32_t priority);
    virtual ~Decoder();
    virtual int32_t Configure(MediaData* data);                   // slot 2
    virtual int32_t RegisterClientEvents(DecoderEvents* events);  // slot 3
    virtual int32_t GetOutputFormat(MediaData* data);             // slot 4
    virtual int32_t Start();                                      // slot 5
    virtual int32_t Stop();                                       // slot 6
    virtual void slot7();
    virtual int32_t Flush();                                      // slot 8
    // Slot 9: the index of a free input buffer and how many more are free; nonzero for none.
    virtual int32_t DequeueInputBuffer(int32_t* index, int32_t* remaining);
    // Slot 10: the input buffer `index` to fill.
    virtual int32_t GetInputBuffer(int32_t index, Buffer* buffer);
    // Slot 11: hands the filled input buffer `index` to the decoder.
    virtual int32_t SendInputBufferForDecode(int32_t index, int32_t offset, int32_t size, int64_t time,
                                             uint32_t flags);
    // Slot 12: the index, time and flags of a decoded output buffer and how many more are ready;
    // nonzero for none.
    virtual int32_t DequeueOutputBuffer(int32_t* index, int64_t* time, uint32_t* flags, int32_t* remaining);
    // Slot 13: copies the output buffer `index` into `buffer`; nonzero on an error.
    virtual int32_t GetOutputBuffer(int32_t index, Buffer* buffer);
    virtual void slot14();
    // Slot 15: hands the output buffer `index` back to the decoder.
    virtual int32_t ReleaseOutputBufferIndex(int32_t index);
    // Slot 16: nonzero once the decoder has failed (the movie player's name; the SDK's is not
    // known).
    virtual int32_t GetErrorStatus();

    // The library's own state (main allocates the object as 0x10 bytes; not traced).
    void* m_Impl;
};

}  // namespace movie
