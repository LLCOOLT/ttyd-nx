#pragma once

// nn::os::MultiWaitType and MultiWaitHolderType from the NintendoSDK (0x30 and 0x40 bytes, read
// off mov::Movie::eventThread's stack) and the imports the game uses.

#include <utility>

#include "nn/os/os_Event.h"

namespace nn {
namespace os {

struct MultiWaitType {
    unsigned char storage[0x30];
} __attribute__((aligned(8)));

struct MultiWaitHolderType {
    unsigned char storage[0x40];
} __attribute__((aligned(8)));

void InitializeMultiWait(MultiWaitType* multiWait);
void FinalizeMultiWait(MultiWaitType* multiWait);
MultiWaitHolderType* WaitAny(MultiWaitType* multiWait);
void InitializeMultiWaitHolder(MultiWaitHolderType* holder, EventType* event);
void FinalizeMultiWaitHolder(MultiWaitHolderType* holder);
void LinkMultiWaitHolder(MultiWaitType* multiWait, MultiWaitHolderType* holder);
void UnlinkMultiWaitHolder(MultiWaitHolderType* holder);

// An inline WaitAny(event, event, ...): waits for any of the events with a holder each and
// returns the index of the signalled one (read off mov::Movie::eventThread, which inlines it).
namespace detail {

class AutoMultiWaitHolder {
public:
    explicit AutoMultiWaitHolder(EventType* event) { InitializeMultiWaitHolder(&m_Holder, event); }
    ~AutoMultiWaitHolder() { FinalizeMultiWaitHolder(&m_Holder); }

    /** `result`, or `index` and no holder when it is this one's. */
    std::pair<MultiWaitHolderType*, int> ConvertResult(const std::pair<MultiWaitHolderType*, int> result,
                                                       int index) {
        if (result.first == &m_Holder) {
            return std::make_pair(static_cast<MultiWaitHolderType*>(nullptr), index);
        }
        return result;
    }

    MultiWaitHolderType m_Holder;
};

/** The holder is in `multiWait` while this lives. */
class AutoMultiWaitLink {
public:
    AutoMultiWaitLink(MultiWaitType* multiWait, MultiWaitHolderType* holder) : m_Holder(holder) {
        LinkMultiWaitHolder(multiWait, holder);
    }
    ~AutoMultiWaitLink() { UnlinkMultiWaitHolder(m_Holder); }

private:
    MultiWaitHolderType* m_Holder;
};

inline std::pair<MultiWaitHolderType*, int> WaitAnyImpl(MultiWaitType* multiWait, int index) {
    return std::make_pair(WaitAny(multiWait), -1);
}

template <typename... Args>
inline std::pair<MultiWaitHolderType*, int> WaitAnyImpl(MultiWaitType* multiWait, int index, EventType* event,
                                                        Args... args) {
    AutoMultiWaitHolder holder(event);
    AutoMultiWaitLink link(multiWait, &holder.m_Holder);
    return holder.ConvertResult(WaitAnyImpl(multiWait, index + 1, args...), index);
}

}  // namespace detail

template <typename... Args>
inline int WaitAny(EventType* event, Args... args) {
    struct AutoMultiWait {
        AutoMultiWait() { InitializeMultiWait(&m_MultiWait); }
        ~AutoMultiWait() { FinalizeMultiWait(&m_MultiWait); }
        MultiWaitType m_MultiWait;
    } multiWait;
    return detail::WaitAnyImpl(&multiWait.m_MultiWait, 0, event, args...).second;
}

}  // namespace os
}  // namespace nn
