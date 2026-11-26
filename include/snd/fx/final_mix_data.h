#pragma once

// snd::data: the built-in filter settings of the final mix and the mid/side effects, listed by name
// in snd::data::s_finalMixDataList (name from its string).

#include "snd/coef/bi_quad_coef.h"
#include "types.h"

namespace snd {
namespace data {

// One filter: which of the effect's filters, its type and the values of that type's filter object.
struct FilterBand {
    u32 pad_00;
    s32 index;
    coef::FilterType type;
    s32 frequency;
    // 0 selects the bandwidth (or the slope of a shelf) instead.
    f32 q;
    f32 bandwidth;
    // In decibels.
    f32 gain;
    f32 slope;
    bool constantSkirtGain;
    // The equaliser's: the hold before a band fades out and the fade-out, in milliseconds, and
    // values passed on to the band's BiQuadCoef::m_UserParams.
    s32 holdTime;
    s32 fadeOutTime;
    f32 userParams[2][8];
};

struct FinalMixData {
    const char* name;
    const FilterBand* bands;
    s32 bandCount;
};

// The entry named `name`, or null (0x710001bfa0).
const FinalMixData* FindFinalMixData(const char* name);

}  // namespace data
}  // namespace snd
