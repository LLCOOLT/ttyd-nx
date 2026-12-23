#pragma once

// snd::data: the sound library's tables, read from the sound data file by symbol name
// ("snd::data::s_slotDataList", ...), and the state the library keeps for their entries. A voice
// plays from its own copy of an entry (snd::data::VoiceBuffer, snd/data/voice_buffer.h).

#include "snd/fnd/runtime_type_info.h"
#include "snd/handle_ptr.h"
#include "snd/target/file.h"
#include "types.h"

namespace snd {
namespace data {

class VoiceBuffer;
struct EventData;
struct EventFlagData;

// An entry of "snd::data::s_voiceDataList" as the sound data file holds it (0x200 bytes): the
// strings are pointers, which VoiceBuffer::SetLabels copies into a voice's buffer. Flag ids become
// positions in the flag name table once the data is set up. The elements of a sequence voice's
// data have the same form.
class VoiceData {
public:
    u8 pad_00[0x08];
    const char* name;  // 0x08
    u32 hash;          // 0x10
    u8 pad_14[0x18 - 0x14];
    // The mixer slot it plays through and the two it takes parameters from, and the back end's
    // item (copied to VoiceBuffer 0x88-0x148).
    const char* slotName;      // 0x18
    const char* subSlotName;   // 0x20
    const char* subSlot2Name;  // 0x28
    const char* itemName;      // 0x30
    // FIXME: one pointer under two names: the label of its sound (copied to VoiceBuffer 0x188),
    // which the stream caches read as the file of its wave data.
    union {
        const char* m_SoundLabel;
        const char* m_File;
    };  // 0x38
    s32 m_PlayType;        // 0x40
    s32 m_SeqLoop;         // 0x44
    s32 m_NoSound;         // 0x48
    s32 m_Loop;            // 0x4c
    f32 m_Volume;          // 0x50
    f32 m_VolumeMode1;     // 0x54
    f32 m_VolumeMode2;     // 0x58
    f32 m_OutputVolume[3]; // 0x5c
    f32 m_PositionVolume;  // 0x68
    s32 m_SlotLimit;       // 0x6c
    const char* flagName;  // 0x70
    s32 flagId;            // 0x78
    s32 m_Priority;        // 0x7c
    s32 m_KeepOldest;      // 0x80
    s32 m_UseSwitch;       // 0x84
    f32 m_DecimationTime;  // 0x88
    f32 m_DecimationRange; // 0x8c
    f32 m_DecimationVolume;// 0x90
    f32 m_DecimationLpf;   // 0x94
    // Its stream type (0: in memory, the only kind the caches load).
    s32 m_StreamType;  // 0x98
    // In a sequence's elements: how the delay is chosen, and the delay in milliseconds (the upper
    // bound of a random delay).
    s32 delayType;  // 0x9c
    f32 delay;      // 0xa0
    f32 m_Pitch;             // 0xa4
    f32 m_Pan;               // 0xa8
    f32 m_Span;              // 0xac
    f32 m_Delay;             // 0xb0
    f32 m_StartOffset;       // 0xb4
    f32 m_RandomOffset;      // 0xb8
    f32 m_MaxTime;           // 0xbc
    f32 m_Envelope[5];       // 0xc0
    f32 m_RandomVolume[2];   // 0xd4
    f32 m_RandomPitch[2];    // 0xdc
    f32 m_RandomPan[2];      // 0xe4
    f32 m_RandomSpan[2];     // 0xec
    f32 m_RandomDelay[2];    // 0xf4
    f32 m_VolumeSwing[4];    // 0xfc
    f32 m_PitchSwing[4];     // 0x10c
    f32 m_SpanSwing[4];      // 0x11c
    f32 m_Lpf;               // 0x12c
    s32 m_BiquadType;        // 0x130
    f32 m_Biquad;            // 0x134
    f32 m_OutputScale;       // 0x138
    f32 m_SendAuxA;          // 0x13c
    f32 m_SendAuxB;          // 0x140
    f32 m_SendAuxC;          // 0x144
    f32 m_SubMixSendA;       // 0x148
    f32 m_SubMixSendB;       // 0x14c
    s32 m_3DVolume;          // 0x150
    s32 m_3DPan;             // 0x154
    s32 m_3DSpan;            // 0x158
    s32 m_3DBiquad;          // 0x15c
    s32 m_3DPriority;        // 0x160
    s32 m_DecayCurve;        // 0x164
    f32 m_DecayRatio[2];     // 0x168
    s32 m_DopplerFactor;     // 0x170
    s32 m_UserParam;         // 0x174
    f32 m_ActorParam[2];     // 0x178
    const char* m_EffectSignalName; // 0x180
    s32 m_EffectSignalId;           // 0x188
    const char* m_EventName;        // 0x190
    s32 m_EventId;                  // 0x198
    const char* m_SignalName;       // 0x1a0
    s32 m_SignalOffset;             // 0x1a8
    s32 m_SignalOffsetMode;         // 0x1ac
    s32 m_Options[20];              // 0x1b0
};
static_assert(sizeof(VoiceData) == 0x200, "VoiceData layout");
static_assert(offsetof(VoiceData, m_PositionVolume) == 0x68, "VoiceData layout");
static_assert(offsetof(VoiceData, m_Pitch) == 0xa4, "VoiceData layout");
static_assert(offsetof(VoiceData, m_PitchSwing) == 0x10c, "VoiceData layout");
static_assert(offsetof(VoiceData, m_3DBiquad) == 0x15c, "VoiceData layout");
static_assert(offsetof(VoiceData, m_Options) == 0x1b0, "VoiceData layout");

// An entry of "snd::data::s_seqVoiceDataList": the sequence's own voice data and its elements.
class SeqVoiceData {
public:
    enum Order {
        ORDER_SEQUENTIAL = 1,
        ORDER_RANDOM = 2,
    };
    enum DelayType {
        DELAY_RANDOM = 2,
    };

    // One voice of the sequence (0x200 bytes).
    typedef VoiceData Element;

    u8 pad_00[0x08];
    // FIXME: one field under two names.
    union {
        const char* name;
        const char* m_Name;
    };  // 0x08
    s32 m_Kind;  // 0x10
    // How the elements play: the play order (Order), read by the buffers as SeqVoiceBuffer::Type.
    union {
        s32 order;
        s32 m_Type;
    };  // 0x14
    union {
        VoiceData m_Voice;
        struct {
            u8 pad_voice[0x78];
            // m_Voice.flagId.
            s32 flagId;  // 0x90
        };
    };  // 0x18
    union {
        const Element* elements;
        const VoiceData* m_Elements;
    };  // 0x218
    // FIXME: where the number of elements is read from is not pinned down yet.
    union {
        s32 elementNum;
        s32 m_ElementCount;
    };  // 0x220
};
static_assert(sizeof(SeqVoiceData) == 0x228, "SeqVoiceData layout");
static_assert(offsetof(SeqVoiceData, flagId) == 0x90, "SeqVoiceData layout");

// The state the library keeps for each voice data entry (0x20 bytes): the decimated volume, the
// table the entry came from and its index there, the entry whose group this one shares (its own
// index until LinkVoiceInfo) and the entry.
class VoiceInfo {
public:
    // How often the entry has played and the play its random selection picked (Voice::Initialize,
    // for data whose base volume is a count; provisional names).
    s32 m_PlayCount;   // 0x00
    s32 m_PlayTarget;  // 0x04
    u8 pad_08[0xc - 0x8];
    f32 m_DecimationVolume;  // 0x0c
    // FIXME: the names below share their offsets; which reading is right is not settled.
    union {
        s32 index;
        s32 m_Type;
    };  // 0x10
    union {
        s32 linkIndex;
        s32 m_DataIndex;
        s32 m_Index;
    };  // 0x14
    VoiceData* data;  // 0x18
};
static_assert(sizeof(VoiceInfo) == 0x20, "VoiceInfo layout");
static_assert(offsetof(VoiceInfo, data) == 0x18, "VoiceInfo layout");

// The play state of one sequence voice (0x860 bytes): its play order and its elements.
class SeqVoiceInfo {
public:
    static const s32 ELEMENT_MAX = 64;

    struct Element {
        union {
            struct {
                s32 time;
                s32 delay;
                s32 first;
                f32 rate;
                s32 index;
                // The entry whose group this element shares.
                s32 linkIndex;
                const SeqVoiceData::Element* voice;
            };
            u8 m_State[0x20];
        };
    };

    // FIXME: the pairs of names below share their offsets.
    union {
        u8 order[ELEMENT_MAX];
        u8 m_Order[ELEMENT_MAX];
    };  // 0x00
    union {
        s32 elementNum;
        s32 m_Count;
    };  // 0x40
    union {
        s32 orderPos;
        s32 m_Index;
    };  // 0x44
    s32 first;  // 0x48
    union {
        f32 orderRate;
        f32 m_DecimationVolume;
    };  // 0x4c
    union {
        s32 base;
        s32 m_DataType;
    };  // 0x50
    union {
        s32 linkIndex;
        s32 m_DataIndex;
    };  // 0x54
    union {
        Element elements[ELEMENT_MAX];
        Element m_Elements[ELEMENT_MAX];
    };  // 0x58
    const SeqVoiceData* data;  // 0x858
};
static_assert(sizeof(SeqVoiceInfo) == 0x860, "SeqVoiceInfo layout");
static_assert(offsetof(SeqVoiceInfo, data) == 0x858, "SeqVoiceInfo layout");

// One sound of a signal's data: played when its anime reaches it, from a bone or at an offset.
struct SoundSignalEntryData {
    // 0 for a sound the anime's frames start.
    s32 kind;
    bool isRecordOnly;  // 0x04
    bool isDisabled;    // 0x05
    // Stopped when the signal's anime is destroyed.
    bool fromActor;     // 0x06: or once/looped
    bool stopWithAnime; // 0x07
    bool keepsPlaying;  // 0x08
    bool keepData;      // 0x09
    bool keepOnHide;    // 0x0a
    u8 pad_0b;
    s32 console;        // 0x0c
    const char* voiceName;
    s32 frame;          // 0x18
    s32 endFrame;       // 0x1c
    bool fromBone;
    u8 pad_21[0x28 - 0x21];
    const char* boneName;
    bool atOffset;
    u8 pad_31[0x34 - 0x31];
    f32 offsetX;
    f32 offsetY;
    f32 offsetZ;
    u8 pad_40[0x48 - 0x40];
    const char* triggerSetName;  // 0x48
    const char* actionSetName;   // 0x50
    u32 voiceHash;
    // The control name (hashed) that keeps it from playing while on.
    u32 ctrlHash;
    const char* eventFlagName;  // 0x60
    s32 eventFlagValue;         // 0x68
    u32 pad_6c;
};
static_assert(sizeof(SoundSignalEntryData) == 0x70, "SoundSignalEntryData layout");
static_assert(offsetof(SoundSignalEntryData, console) == 0xc, "SoundSignalEntryData layout");
static_assert(offsetof(SoundSignalEntryData, eventFlagValue) == 0x68, "SoundSignalEntryData layout");

// The sounds of one anime (an entry of "snd::data::s_soundSignalDataList", 0x18 bytes).
class SoundSignalData {
public:
    const char* name;
    const SoundSignalEntryData* m_Entries;  // 0x08
    s32 m_EntryCount;                       // 0x10
};
static_assert(sizeof(SoundSignalData) == 0x18, "SoundSignalData layout");
static_assert(offsetof(SoundSignalData, m_EntryCount) == 0x10, "SoundSignalData layout");

// One effect of an effect signal (0x70 bytes): started when the target's animation passes
// `frame`, at a bone or at an offset from the target.
struct EffectSignalEntry {
    enum Kind {
        KIND_EFFECT = 1,
    };
    enum Console {
        CONSOLE_HANDHELD = 1,
        CONSOLE_DOCKED = 2,
    };

    s32 kind;
    // Only reports the effect's name (to the debug display) instead of starting it.
    bool isDebug;
    bool isDisabled;
    bool keepsPlaying;
    bool killsOnStop;
    bool isLooped;
    s32 console;
    const char* name;
    u8 pad_18[0x18 - 0x18];
    s32 frame;
    s32 endFrame;
    bool atBone;
    const char* bone;
    bool isAbsolute;
    f32 offset[3];
    u8 pad_40[0x70 - 0x40];
};
static_assert(sizeof(EffectSignalEntry) == 0x70, "EffectSignalEntry layout");

class EffectSignalData {
public:
    const char* name;
    const EffectSignalEntry* entries;
    s32 entryNum;
};

class VibrationData {
public:
    u8 pad_00[0x10];
    const char* name;
    const char* fileName;
    s32 value;
    u8 pad_24[0x28 - 0x24];
};

// The per-entry state of the vibration data: both start as 200000 plus the entry's position;
// also read as which table the entry came from and its index there.
class VibrationInfo {
public:
    // FIXME: the names below share their offsets.
    union {
        s32 id;
        s32 m_Type;
    };
    union {
        s32 linkId;
        s32 m_DataIndex;
        s32 m_Index;
    };
    const VibrationData* data;
};

// An entry of "snd::data::s_replaceFlagDataList": the replacements of a name under the badge
// (table 0) or moon (table 1) mode, the names and their hashes for each mode.
class ReplaceFlagData {
public:
    const char* name;
    // FIXME: the first replacement under its older name.
    union {
        const char* replaceName;
        const char* names[5];
    };
    u32 hashes[5];
};
// FIXME: the older name of ReplaceFlagData.
typedef ReplaceFlagData ReplaceData;

// The signal data with id `id`, from the sorted index or the unsorted one (0x710001ba80).
SoundSignalData* GetSoundSignalData(u32 id, bool unsorted);

struct SettingData;
struct ReplaceFlagData;
class CategoryData;
class SlotData;

// What FindDataList hands out when the game has no slot, setting or category data of its own
// (0x7100f20150, 0x7100e925c8, 0x7100f20160).
extern const SlotData s_DefaultSlotData;
extern const SettingData s_DefaultSettingData;
extern const CategoryData s_DefaultCategoryData;
extern const ReplaceFlagData s_DefaultReplaceFlagData;

// An entry of "snd::data::s_defineDataList": a named number.
struct DefineData {
    const char* name;
    union {
        f32 f;
        s32 i;
    } value;
};
// The define data called `name`, or a default entry (0x710001ccd0).
const DefineData* GetDefineData(const char* name);

// An entry of "snd::data::s_fadeDataList": a name, the Fade::Type and that type's parameters.
struct FadeData {
    // The settings of a TYPE_TIME fade.
    struct Time {
        f32 time;
        u32 curve;
    };
    // The settings of a TYPE_AHDSR fade (times in milliseconds).
    struct AHDSR {
        f32 attack;
        u32 attackCurve;
        f32 hold;
        f32 decay;
        u32 decayCurve;
        f32 sustain;
        f32 release;
        u32 releaseCurve;
    };
    // A point of a TYPE_POINT fade; there are eight.
    struct Point {
        f32 value;
        f32 time;
        u32 curve;
    };

    const char* name;
    // A Fade::Type.
    s32 type;
    // A Time, an AHDSR or the eight Points, as `type` says; null for the defaults.
    // FIXME: an older reading had `f32 params[3]` inline here.
    const void* params;
};
// The fade data called `name`, or null (0x710001b610).
const FadeData* GetFadeData(const char* name);

// "snd::data::s_settingData": the sound data's global settings, which the manager copies when an
// archive is added. Their meaning is not known yet.
struct SettingData {
    u32 values[11];
};
// (0x710001c040)
const SettingData* GetSettingData();

// An entry of "snd::data::s_slotDataList" (0x68 bytes): a mixer slot's name, the slot it adds to
// (null for none), its index (-1 for none) and its volume, and the names of the signals it
// starts. FIXME: was also declared in snd/slot.h with the m_ names; both are kept.
class SlotData {
public:
    union {
        const char* name;
        const char* m_Name;
    };
    union {
        const char* parent;
        const char* m_ParentName;
    };
    // The five numbers of the slot data, in its order; the first two are the index and volume.
    union {
        u32 m_Values[5];
        struct {
            s32 index;
            f32 volume;
            f32 lpf;
            f32 hpf;
            s32 filterCount;
        };
    };  // 0x10
    // The sound signals (the first four) and the effect signals the slot starts.
    const char* m_SignalNames[8];  // 0x28
};
static_assert(sizeof(SlotData) == 0x68, "SlotData size");

// EventData and EventFlagData are with the action data below.

// An entry of "snd::data::s_surroundDataList" (0x28 bytes): how a listener hears, set on its
// back-end listener (snd::Listener::SetSurround). The times are in milliseconds; the scales squeeze
// the distances along the listener's depth and height before they are measured.
struct SurroundData {
    const char* name;
    f32 interiorSize;
    f32 maxVolumeDistance;
    f32 unitDistance;
    f32 fadeTime;
    f32 unused;
    f32 depthScale;
    f32 heightScale;
    f32 maxBiquadFilterValue;
};
static_assert(sizeof(SurroundData) == 0x28, "SurroundData layout");
// One effect of an effect set-up: the bus and channel it sits on, the share of the return volume it
// gets, which Fx it is (Effect::FxType) and the parameters it is set up with.
struct EffectEntry {
    s32 bus;
    s32 channel;
    f32 gain;
    f32 rate;
    u32 pad_10;
    s32 option;
    s32 type;
    u32 pad_1c;
    const void* param;
};
// An entry of "snd::data::s_effectDataList": the effects of the buses.
struct EffectData {
    const char* name;
    const EffectEntry* entries;
    s32 entryNum;
};
// An entry of "snd::data::s_auxBusDataList" (snd::Bus::Change takes it as data::BusData): for
// each line, the effects (by effect data name) of one bus. FIXME: was also declared as
// AuxBusData, with only its name.
struct BusData {
    struct Line {
        s32 type;
        u32 bus;
        const char* effects[5];
    };

    const char* name;
    const Line* lines;
    s32 lineCount;
};
// The entries above by name, or null (0x710001b430, 0x710001b4d0, 0x710001b570).
const SurroundData* GetSurroundData(const char* name);
const EffectData* GetEffectData(const char* name);
const BusData* GetAuxBusData(const char* name);

// A list in the sound data: its entries and their number, as target::Base::FindDataList returns
// it.
template <typename T>
struct DataList {
    T* data;
    s32 num;
};

// A data module that snd::FileManager loaded: a target::ElfFile, whose FindFunction finds an
// exported object by its qualified name.
class DataFile : public target::ElfFile {};

// The file loaders of the two signal data modules ("data/data_sndSignal.elf",
// "data/data_eftSignal.elf") (0x71000183e0, 0x7100018450).
void LoadSoundSignalFile(const char* path);
void LoadEffectSignalFile(const char* path);

// The categories of the voice data ("snd::data::s_categoryData", a null-ended list of names): built
// once, forgotten, by index and their number (0x7100018750-0x71000188c0).
void InitializeCategoryData();
void FinalizeCategoryData();
const char* GetCategoryData(s32 index);
s32 GetCategoryDataNum();

// The name index of the slot data: built once, freed, the entry at `index` of the sorted index and
// its size (0x7100018970-0x7100018cd0).
void InitializeSlotData();
void FinalizeSlotData();
SlotData* GetSlotData(s32 index);
s32 GetSlotDataNum();

// The voice data ("snd::data::s_voiceDataList" of every category, archive and language) and the
// state the library keeps for each entry (VoiceInfo). The ids of the lookups are positions in the
// sorted index, or in the unsorted one when `unsorted` (0x7100018d10-0x7100019f70).
// The sizes of the per-entry state tables.
const s32 VOICE_INFO_MAX = 0x30000 / 0x20;
const s32 SEQ_VOICE_INFO_MAX = 0x200;
const s32 VIBRATION_INFO_MAX = 0x200;

void InitializeVoiceData();
void FinalizeVoiceData();
VoiceData* FindVoiceData(const char* name, VoiceInfo** info);
VoiceData* FindVoiceData(const char* name, u32 hash, VoiceInfo** info);
s32 GetVoiceDataIndex(const char* name, u32 hash);
VoiceData* GetVoiceData(u32 id, VoiceInfo** info, bool unsorted);
// Points the sequence entries at the voices they name, after both indexes are built
// (0x71000184c0).
void LinkVoiceInfo();

// The sequence voice data ("snd::data::s_seqVoiceDataList"): the same lookups, the set-up of one
// entry's state with its play order, and the reset of that order (0x710001a040-0x710001b1b0).
void InitializeSeqVoiceData();
void FinalizeSeqVoiceData();
s32 GetSeqVoiceDataIndex(const char* name, u32 hash);
SeqVoiceData* GetSeqVoiceData(u32 id, SeqVoiceInfo** info, bool unsorted);
void SetupSeqVoiceInfo(const SeqVoiceData* data, SeqVoiceInfo* info, s32 first);
void ResetSeqVoiceInfo(const SeqVoiceData* data, SeqVoiceInfo* info);

// The signal data of the two signal modules ("snd::data::s_soundSignalData",
// "snd::data::s_effectSignalData": null-ended lists of null-ended lists), indexed by name
// (0x710001b6b0-0x710001bf00).
void InitializeSoundSignalData();
void FinalizeSoundSignalData();
s32 GetSoundSignalDataIndex(const char* name, u32 hash);
void InitializeEffectSignalData();
void FinalizeEffectSignalData();
s32 GetEffectSignalDataIndex(const char* name, u32 hash);
EffectSignalData* GetEffectSignalData(u32 id, bool unsorted);

// The vibration data ("snd::data::s_vibrationDataList") and its per-entry state
// (0x710001c070-0x710001c570).
void InitializeVibrationData();
void FinalizeVibrationData();
VibrationData* FindVibrationData(const char* name, VibrationInfo** info);
s32 GetVibrationDataIndex(const char* name, u32 hash);
VibrationData* GetVibrationData(u32 id, VibrationInfo** info, bool unsorted);

// The replace flags ("snd::data::s_replaceFlagDataList"), in two indexes picked by `table`
// (0x710001c650-0x710001cc30).
void InitializeReplaceFlagData();
void FinalizeReplaceFlagData();
ReplaceFlagData* FindReplaceFlagData(const char* name, s32 table);
ReplaceFlagData* FindReplaceFlagData(const char* name, u32 hash, s32 table);

// The event flags and events ("snd::data::s_eventFlagDataList", "s_eventDataList") by index or
// name, and their numbers (0x710001cd80-0x710001cf60).
const EventFlagData* GetEventFlagData(s32 index);
s32 GetEventFlagDataNum();
const EventData* GetEventData(const char* name);
const EventData* GetEventData(s32 index);
s32 GetEventDataNum();

// The triggers, trigger sets, actions and action sets: their names are resolved to ids once
// (0x710001cfb0), then looked up by name (0x710001e7c0-0x710001e9d0).
// An entry of "snd::data::s_eventDataList".
struct EventData {
    const char* name;
    // The IEvent kind: 0 always, 1 flag set (IEventFlagSet), 2 flag change (IEventFlagChange).
    s32 type;
    // The event starts its script again after it ends.
    bool repeat;
    const char* flagName;
    s32 flagValue;
    // The script's source text, parsed once per event name.
    const char* script;
};

// A flag of the event manager as the sound data lists it: its name and its first value.
struct EventFlagData {
    const char* name;
    s32 value;
};

// One parameter change of an action: whether it is made, the owner the ActionSet group takes,
// the value (scaled by the action's volume when ActionData::useVolume is set) and the time in
// milliseconds to reach it.
struct ActionRampData {
    s32 enable;
    s32 owner;
    f32 value;
    f32 time;
};

// An entry of "snd::data::s_actionDataList".
struct ActionData {
    const char* name;
    // What the triggers match the action by.
    s32 id;
    // Whether the parameter values are scaled by the volume Execute is given.
    s32 useVolume;
    // The ActionSet parameter group the action moves.
    s32 group;
    // Play `voice` (fading in over `fadeIn`): at the action's position unless `noPos` is set.
    s32 playVoice;
    const char* voice;
    f32 fadeIn;
    s32 noPos;
    // Stop the voices over `fadeOut`.
    s32 stopVoice;
    f32 fadeOut;
    ActionRampData volume;
    ActionRampData lpf;
    ActionRampData biquad;
    ActionRampData sendAuxA;
    // Run the event `event`.
    s32 runEvent;
    const char* event;
};

// An entry of "snd::data::s_actionSetDataList": a name and up to ten action names.
struct ActionSetData {
    static const s32 ACTION_COUNT = 10;

    struct Entry {
        const char* action;
        u8 pad_08[8];
    };

    const char* name;
    u8 pad_08[8];
    Entry actions[ACTION_COUNT];
};


// An entry of the trigger data list. The s32 switches are 0 or 1.
struct TriggerData {
    const char* name;
    u8 pad_08[4];
    // Only the target triggers sharing a bit with the mask count for the distances.
    u32 mask;
    // The trigger sets its volume from the distance, inverted if `invertVolume` is set.
    s32 useVolume;
    s32 invertVolume;
    // A condition fires the actions once until it stops holding (`fireOnce`), or every frame
    // it holds (`fireAlways`).
    s32 fireOnce;
    s32 fireAlways;
    // Fires after `interval` milliseconds.
    s32 useTimer;
    f32 interval;
    // Fires when the trigger is destroyed.
    s32 fireOnRelease;
    // Fires on coming within `range` of a target (or into the box).
    s32 useEnter;
    s32 enterUseHeight;
    f32 enterRange;
    // Inside it the volume is full.
    f32 enterInnerRange;
    f32 enterHeight;
    s32 enterUseBox;
    f32 enterBoxWidth;
    f32 enterBoxDepth;
    f32 enterBoxHeight;
    // Fires on leaving it.
    s32 useLeave;
    s32 leaveUseHeight;
    f32 leaveRange;
    f32 leaveHeight;
    s32 leaveUseBox;
    f32 leaveBoxWidth;
    f32 leaveBoxDepth;
    f32 leaveBoxHeight;
    // The trigger is a target of the others' distances.
    s32 isTarget;
    // Fires when the string passed to the trigger equals `string`.
    s32 useString;
    const char* string;
    // Fires when the event flag `flagName` compares with `flagValue` as `flagOp` says.
    s32 useFlag;
    s32 flagOp;
    const char* flagName;
    s32 flagValue;
    u8 pad_94[0xb8 - 0x94];
    // The ids of the actions the trigger takes (Action::GetId).
    s32 actions[4];
};

// An entry of the trigger set data list: the triggers of the set, by name.
struct TriggerSetData {
    struct Entry {
        const char* trigger;
        u8 pad_08[8];
    };
    static const s32 TRIGGER_COUNT = 10;

    const char* name;
    Entry triggers[TRIGGER_COUNT];
};


static_assert(sizeof(TriggerData) == 0xc8, "TriggerData layout");
static_assert(sizeof(TriggerSetData) == 0xa8, "TriggerSetData layout");
static_assert(sizeof(ActionData) == 0x80, "ActionData layout");
void InitializeTriggerData();
const TriggerData* GetTriggerData(const char* name);
const TriggerSetData* GetTriggerSetData(const char* name);
const ActionData* GetActionData(const char* name);
const ActionSetData* GetActionSetData(const char* name);

}  // namespace data
}  // namespace snd
