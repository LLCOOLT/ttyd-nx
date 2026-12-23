#pragma once

// nn::time from the NintendoSDK: the user clock and calendar conversion (imports).

#include <stdint.h>

#include "nn/nn_Result.h"

namespace nn {
namespace time {

/** Seconds since 1970-01-01 00:00 UTC. */
struct PosixTime {
    int64_t value;
};

struct CalendarTime {
    int16_t year;
    int8_t month;
    int8_t day;
    int8_t hour;
    int8_t minute;
    int8_t second;
};

enum DayOfWeek {
    DayOfWeek_Sunday,
    DayOfWeek_Monday,
    DayOfWeek_Tuesday,
    DayOfWeek_Wednesday,
    DayOfWeek_Thursday,
    DayOfWeek_Friday,
    DayOfWeek_Saturday,
};

struct TimeZone {
    char standardTimeName[8];
    bool isDaylightSavingTime;
    int32_t utcOffsetSeconds;
};

struct CalendarAdditionalInfo {
    DayOfWeek dayOfWeek;
    int32_t yearDay;
    TimeZone timeZone;
};

class StandardUserSystemClock {
public:
    static Result GetCurrentTime(PosixTime* outPosixTime);
};

Result ToCalendarTime(CalendarTime* outCalendar, CalendarAdditionalInfo* outAdditionalInfo,
                      const PosixTime& posixTime);
/** Days since 0001-01-01, and back. */
int32_t DateToDays(int year, int month, int day);
void DaysToDate(int* outYear, int* outMonth, int* outDay, int32_t days);

}  // namespace time
}  // namespace nn
