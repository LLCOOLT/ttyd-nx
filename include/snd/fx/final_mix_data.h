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
    u8 pad_21[0x6c - 0x21];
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
