#pragma once

// snd::data: the sound library's tables, read from the sound data file by symbol name
// ("snd::data::s_slotDataList", ...). Only the parts decompiled so far are declared.

#include "types.h"

namespace snd {
namespace data {

class EffectSignalData;
class ReplaceFlagData;
class SeqVoiceData;
class SeqVoiceInfo;
class SlotData;
class SoundSignalData;
class VibrationData;
class VibrationInfo;
class VoiceData;
class VoiceInfo;

// An entry of "snd::data::s_fadeDataList": a name, the Fade::Type and that type's parameters.
struct FadeData;
// The fade data called `name`, or null (0x710001b610).
const FadeData* GetFadeData(const char* name);

}  // namespace data
}  // namespace snd
