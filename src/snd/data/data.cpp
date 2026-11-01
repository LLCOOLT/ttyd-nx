#include "snd/data/data.h"

#include "snd/fnd/string_find.h"

namespace snd {
namespace fnd {

// The name indexes of the sound data lists.
template class StringFind<data::SlotData>;
template class StringFindSearchData<data::SlotData>;
template class StringFind<data::VoiceData, data::VoiceInfo>;
template class StringFindSearchData<data::VoiceData, data::VoiceInfo>;
template class StringFind<data::SeqVoiceData, data::SeqVoiceInfo>;
template class StringFindSearchData<data::SeqVoiceData, data::SeqVoiceInfo>;
template class StringFind<data::SoundSignalData>;
template class StringFindSearchData<data::SoundSignalData>;
template class StringFind<data::EffectSignalData>;
template class StringFindSearchData<data::EffectSignalData>;
template class StringFind<data::VibrationData, data::VibrationInfo>;
template class StringFindSearchData<data::VibrationData, data::VibrationInfo>;
template class StringFind<data::ReplaceFlagData>;
template class StringFindSearchData<data::ReplaceFlagData>;

}  // namespace fnd
}  // namespace snd
