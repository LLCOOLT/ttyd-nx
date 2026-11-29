#pragma once

// The stream data the manager keeps loaded ahead. A voice whose data asks for it
// (VoiceBuffer::OPTION_STREAM_CACHE) opens a stream on it and waits for its file.
// FIXME: StreamCache, StreamCacheEntry and StreamCacheData were declared here as classes of their
// own; their functions (0x710003fa84, 0x710004008c) are FileStreamManager::OpenStream and
// IsStreamReady, an entry is a FileStreamManager::Stream and its data a FileStreamManager::File.
// The names are kept as aliases.

#include "snd/file_stream_manager.h"

namespace snd {

typedef FileStreamManager StreamCache;
typedef FileStreamManager::Stream StreamCacheEntry;
typedef FileStreamManager::File StreamCacheData;

}  // namespace snd
