#pragma once

// nn::os system tick functions from the NintendoSDK (imports).

#include <stdint.h>

namespace nn {

class TimeSpan {
public:
    static TimeSpan FromMilliSeconds(int64_t milliSeconds) {
        TimeSpan span = {milliSeconds * 1000000};
        return span;
    }
    static TimeSpan FromNanoSeconds(int64_t nanoSeconds) {
        TimeSpan span = {nanoSeconds};
        return span;
    }
    int64_t GetMilliSeconds() const { return m_NanoSeconds / 1000000; }
    int64_t GetNanoSeconds() const { return m_NanoSeconds; }

    int64_t m_NanoSeconds;
};

namespace os {

class Tick {
public:
    Tick() = default;
    /**
     * The time `value`. Not explicit, unlike the SDK's, so that `Tick t = {value}` can be written.
     */
    Tick(int64_t value) : m_Value(value) {}

    int64_t m_Value;
};

Tick GetSystemTick();
int64_t GetSystemTickFrequency();
TimeSpan ConvertToTimeSpan(Tick tick);
Tick ConvertToTick(TimeSpan timeSpan);

}  // namespace os
}  // namespace nn
