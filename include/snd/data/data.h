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

/**
 * An entry of "snd::data::s_voiceDataList" as the sound data file holds it (0x200 bytes): the
 * strings are pointers, which VoiceBuffer::SetLabels copies into a voice's buffer. Flag ids become
 * positions in the flag name table once the data is set up. The elements of a sequence voice's
 * data have the same form.
 */
class VoiceData {
public:
    /** Which one of a round of playInterval plays is heard. */
    enum IntervalType {
        // Each play draws whether it is heard.
        INTERVAL_CHANCE = 1,
        // One picked at random for each round.
        INTERVAL_RANDOM = 2,
        // The first.
        INTERVAL_FIRST = 3,
    };

    u8 pad_00[0x08];
    const char* name;  // 0x08
    u32 hash;          // 0x10
    u8 pad_14[0x18 - 0x14];
    // The mixer slot it plays through and the two it takes parameters from, and the
    // sound archive's player that plays it (copied to VoiceBuffer 0x88-0x148).
    const char* slotName;      // 0x18
    const char* subSlotName;   // 0x20
    const char* subSlot2Name;  // 0x28
    const char* playerName;      // 0x30
    // The label of its sound and that name's hash.
    const char* soundLabel;  // 0x38
    u32 soundHash;       // 0x40
    s32 seqLoop;         // 0x44
    s32 noSound;         // 0x48
    s32 loop;            // 0x4c
    f32 volume;          // 0x50
    f32 modeVolume[2];     // 0x54
    f32 outputVolume[3]; // 0x5c
    f32 positionVolume;  // 0x68
    s32 slotLimit;       // 0x6c
    const char* flagName;  // 0x70
    s32 flagId;            // 0x78
    s32 priority;        // 0x7c
    s32 keepOldest;      // 0x80
    s32 useSwitch;       // 0x84
    f32 decimationTime;  // 0x88
    f32 decimationRange; // 0x8c
    f32 decimationVolume;// 0x90
    f32 decimationLpf;   // 0x94
    // Set for an entry that plays another one, which soundLabel names, with its own values over it.
    s32 isAlias;  // 0x98
    // The voice is heard once every playInterval plays, and intervalType (IntervalType) says at which.
    s32 intervalType;  // 0x9c
    f32 playInterval;  // 0xa0
    f32 pitch;             // 0xa4
    f32 pan;               // 0xa8
    f32 span;              // 0xac
    f32 delay;             // 0xb0
    f32 startOffset;       // 0xb4
    f32 randomOffset;      // 0xb8
    f32 maxTime;           // 0xbc
    f32 envelope[5];       // 0xc0
    f32 randomVolume[2];   // 0xd4
    f32 randomPitch[2];    // 0xdc
    f32 randomPan[2];      // 0xe4
    f32 randomSpan[2];     // 0xec
    f32 randomDelay[2];    // 0xf4
    f32 volumeSwing[4];    // 0xfc
    f32 pitchSwing[4];     // 0x10c
    f32 spanSwing[4];      // 0x11c
    f32 lpf;               // 0x12c
    s32 biquadType;       // 0x130
    f32 biquad;            // 0x134
    f32 outputScale;       // 0x138
    f32 sendAuxA;          // 0x13c
    f32 sendAuxB;          // 0x140
    f32 sendAuxC;          // 0x144
    f32 subMixSendA;       // 0x148
    f32 subMixSendB;       // 0x14c
    s32 volume3D;          // 0x150
    s32 pan3D;             // 0x154
    s32 span3D;            // 0x158
    s32 biquad3D;          // 0x15c
    s32 priority3D;        // 0x160
    s32 decayCurve;        // 0x164
    f32 decayRatio[2];     // 0x168
    s32 dopplerFactor;     // 0x170
    s32 flags3D;         // 0x174
    f32 actorScale[2];     // 0x178
    const char* triggerSetName; // 0x180
    s32 triggerSetId;           // 0x188
    const char* actionSetName;        // 0x190
    s32 actionSetId;                  // 0x198
    const char* eventFlagName;       // 0x1a0
    s32 eventFlagValue;             // 0x1a8
    s32 eventFlagMode;         // 0x1ac
    s32 options[20];              // 0x1b0
};
static_assert(sizeof(VoiceData) == 0x200, "VoiceData layout");
static_assert(offsetof(VoiceData, positionVolume) == 0x68, "VoiceData layout");
static_assert(offsetof(VoiceData, pitch) == 0xa4, "VoiceData layout");
static_assert(offsetof(VoiceData, pitchSwing) == 0x10c, "VoiceData layout");
static_assert(offsetof(VoiceData, biquad3D) == 0x15c, "VoiceData layout");
static_assert(offsetof(VoiceData, options) == 0x1b0, "VoiceData layout");

/** An entry of "snd::data::s_seqVoiceDataList": the sequence's own voice data and its elements. */
class SeqVoiceData {
public:
    // One voice of the sequence.
    typedef VoiceData Element;

    u8 pad_00[0x08];
    const char* name;  // 0x08
    u32 hash;          // 0x10
    // How the elements play (SeqVoiceBuffer::Type).
    s32 type;  // 0x14
    // The values the elements take over where they are set.
    VoiceData voice;          // 0x18
    const Element* elements;  // 0x218
    s32 elementNum;           // 0x220
};
static_assert(sizeof(SeqVoiceData) == 0x228, "SeqVoiceData layout");
static_assert(offsetof(SeqVoiceData, elements) == 0x218, "SeqVoiceData layout");

/** The state the library keeps for each voice data entry and each element of a sequence voice. */
class VoiceInfo {
public:
    // Which play of the round is next, and which one INTERVAL_RANDOM picked (VoiceData::playInterval).
    s32 m_PlayCount;   // 0x00
    s32 m_PlayTarget;  // 0x04
    // Its category (GetCategoryData).
    s32 m_Category;  // 0x08
    // The volume decimation leaves the next voice of the entry.
    f32 m_DecimationVolume;  // 0x0c
    // Its number among all entries, and the number of the entry whose limits and decimation it
    // shares (its own until LinkVoiceInfo).
    s32 m_Index;            // 0x10
    s32 m_GroupIndex;       // 0x14
    const VoiceData* m_Data;  // 0x18
};
static_assert(sizeof(VoiceInfo) == 0x20, "VoiceInfo layout");
static_assert(offsetof(VoiceInfo, m_Data) == 0x18, "VoiceInfo layout");

/** The play state of one sequence voice (0x860 bytes): its play order and its elements. */
class SeqVoiceInfo {
public:
    static const s32 ELEMENT_MAX = 64;

    typedef VoiceInfo Element;

    // The elements in the order they play, how many there are, and the place in that order.
    u8 m_Order[ELEMENT_MAX];  // 0x00
    s32 m_Count;              // 0x40
    s32 m_OrderPos;           // 0x44
    // As in VoiceInfo.
    s32 m_Category;                 // 0x48
    f32 m_DecimationVolume;         // 0x4c
    s32 m_Index;                    // 0x50
    s32 m_GroupIndex;               // 0x54
    Element m_Elements[ELEMENT_MAX];  // 0x58
    const SeqVoiceData* m_Data;     // 0x858
};
static_assert(sizeof(SeqVoiceInfo) == 0x860, "SeqVoiceInfo layout");
static_assert(offsetof(SeqVoiceInfo, m_Data) == 0x858, "SeqVoiceInfo layout");

/** One sound of a signal's data: played when its anime reaches it, from a bone or at an offset. */
struct SoundSignalEntryData {
    // 0 for a sound the anime's frames start.
    s32 kind;
    // Only notes the voice's name in m_LastLabel and m_LastName instead of playing it.
    bool isRecordOnly;  // 0x04
    // Plays without the actor and without a place in the world.
    bool hasNoPosition;  // 0x05
    // Plays once, not again each time the anime comes back to `frame`; it starts again when the listener has left the
    // sound's range and returns (a sound that loops).
    bool playsOnce;  // 0x06
    // Stops when the signal stops following the anime.
    bool stopWithAnime;  // 0x07
    // Is not cut off when the anime comes back to `frame` and the entry plays again.
    bool keepsPlaying;  // 0x08
    // The channel remembers the entry after its sound has ended.
    bool keepData;  // 0x09
    // Goes on while the target is hidden.
    bool keepOnHide;  // 0x0a
    u8 pad_0b;
    // Heard in the field or in battles alone (PlayMode), in both for another value.
    s32 playMode;       // 0x0c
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
static_assert(offsetof(SoundSignalEntryData, playMode) == 0xc, "SoundSignalEntryData layout");
static_assert(offsetof(SoundSignalEntryData, eventFlagValue) == 0x68, "SoundSignalEntryData layout");

/** The sounds of one anime (an entry of "snd::data::s_soundSignalDataList", 0x18 bytes). */
class SoundSignalData {
public:
    const char* name;
    const SoundSignalEntryData* m_Entries;  // 0x08
    s32 m_EntryCount;                       // 0x10
};
static_assert(sizeof(SoundSignalData) == 0x18, "SoundSignalData layout");
static_assert(offsetof(SoundSignalData, m_EntryCount) == 0x10, "SoundSignalData layout");

/**
 * One effect of an effect signal (0x70 bytes): started when the target's animation passes
 * `frame`, at a bone or at an offset from the target.
 */
struct EffectSignalEntry {
    enum Kind {
        KIND_EFFECT = 1,
    };

    s32 kind;
    // Only reports the effect's name (to the debug display) instead of starting it.
    bool isDebug;
    bool isDisabled;
    bool keepsPlaying;
    bool killsOnStop;
    bool isLooped;
    // Shown in the field or in battles alone (PlayMode), in both for another value.
    s32 playMode;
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

/** The state the library keeps for each vibration data entry. */
class VibrationInfo {
public:
    // As in VoiceInfo; the numbers start at 200000.
    s32 m_Index;
    s32 m_GroupIndex;
    const VibrationData* m_Data;
};

/**
 * An entry of "snd::data::s_replaceFlagDataList": the replacements of a name under the badge
 * (table 0) or moon (table 1) mode, the names and their hashes for each mode.
 */
class ReplaceFlagData {
public:
    const char* name;
    const char* names[5];
    u32 hashes[5];
};

/** The signal data with id `id`, from the sorted index or the unsorted one. */
SoundSignalData* GetSoundSignalData(u32 id, bool unsorted);

struct SettingData;
struct ReplaceFlagData;
class CategoryData;
class SlotData;

// What FindDataList hands out when the game has no slot, setting or category data of its own.
extern const SlotData s_DefaultSlotData;
extern const SettingData s_DefaultSettingData;
extern const CategoryData s_DefaultCategoryData;
extern const ReplaceFlagData s_DefaultReplaceFlagData;

/** An entry of "snd::data::s_defineDataList": a named number. */
struct DefineData {
    const char* name;
    union {
        f32 f;
        s32 i;
    } value;
};
/** The define data called `name`, or a default entry. */
const DefineData* GetDefineData(const char* name);

/** An entry of "snd::data::s_fadeDataList": a name, the Fade::Type and that type's parameters. */
struct FadeData {
    /** The settings of a TYPE_TIME fade. */
    struct Time {
        f32 time;
        u32 curve;
    };
    /** The settings of a TYPE_AHDSR fade (times in milliseconds). */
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
    /** A point of a TYPE_POINT fade; there are eight. */
    struct Point {
        f32 value;
        f32 time;
        u32 curve;
    };

    const char* name;
    // A Fade::Type.
    s32 type;
    // A Time, an AHDSR or the eight Points, as `type` says; null for the defaults.
    const void* params;
};
/** The fade data called `name`, or null. */
const FadeData* GetFadeData(const char* name);

/**
 * "snd::data::s_settingData": the sound data's global settings, which the manager copies when an
 * archive is added.
 */
struct SettingData {
    // The volumes of the audio outputs.
    f32 tvVolume;
    f32 speakerVolume;
    f32 headphoneVolume;
    f32 usbVolume;
    // The voices' volumes for the TV, the speaker and the headphones (BaseNX::UpdateVoice).
    f32 outputVolumes[3];
    // The vibration voices' volume, and its factors for the TV and the handheld mode.
    f32 vibrationVolume;
    f32 vibrationModeVolume[2];
    // Added to every vibration's start delay.
    f32 vibrationDelay;
};
static_assert(sizeof(SettingData) == 0x2c, "SettingData size");
const SettingData* GetSettingData();

/**
 * An entry of "snd::data::s_slotDataList" (0x68 bytes): a mixer slot's name, the slot it adds to
 * (null for none), its values and the names of the trigger and action sets it follows.
 */
class SlotData {
public:
    const char* name;
    const char* parentName;
    // How many voices may play in it at once (negative: any).
    s32 voiceLimit;  // 0x10
    f32 volume;
    // Added to the filters of its voices.
    f32 lpf;
    f32 hpf;
    // Above 0 to put its voices through the biquad filter.
    s32 useFilter;
    // The trigger sets (the first four) and the action sets the slot follows.
    const char* eventSetNames[8];  // 0x28
};
static_assert(sizeof(SlotData) == 0x68, "SlotData size");

// EventData and EventFlagData are with the action data below.

/**
 * An entry of "snd::data::s_surroundDataList" (0x28 bytes): how a listener hears, set on its
 * back-end listener (snd::Listener::SetSurround). The scales squeeze the distances along the
 * listener's depth and height before they are measured.
 */
struct SurroundData {
    const char* name;
    f32 interiorSize;
    f32 maxVolumeDistance;
    f32 unitDistance;
    // The speed of sound for the Doppler effect, in world units a second.
    f32 sonicVelocity;
    // The larger, the less a sound at the side goes to one channel; at 90 the pan is the sine of its direction.
    f32 panAngle;
    f32 depthScale;
    f32 heightScale;
    f32 maxBiquadFilterValue;
};
static_assert(sizeof(SurroundData) == 0x28, "SurroundData layout");
/**
 * One effect of an effect set-up: the bus and channel it sits on, the share of the return volume it
 * gets, which Fx it is (Effect::FxType) and the parameters it is set up with.
 */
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
/** An entry of "snd::data::s_effectDataList": the effects of the buses. */
struct EffectData {
    const char* name;
    const EffectEntry* entries;
    s32 entryNum;
};
/**
 * An entry of "snd::data::s_auxBusDataList" (snd::Bus::Change takes it as data::BusData): for
 * each line, the effects (by effect data name) of one bus.
 */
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
/** The entries above by name, or null. */
const SurroundData* GetSurroundData(const char* name);
const EffectData* GetEffectData(const char* name);
const BusData* GetAuxBusData(const char* name);

/**
 * A list in the sound data: its entries and their number, as target::Base::FindDataList returns
 * it.
 */
template <typename T>
struct DataList {
    T* data;
    s32 num;
};

/**
 * A data module that snd::FileManager loaded: a target::ElfFile, whose FindFunction finds an
 * exported object by its qualified name.
 */
class DataFile : public target::ElfFile {};

/**
 * The file loaders of the two signal data modules ("data/data_sndSignal.elf",
 * "data/data_eftSignal.elf").
 */
void LoadSoundSignalFile(const char* path);
void LoadEffectSignalFile(const char* path);

/**
 * The categories of the voice data ("snd::data::s_categoryData", a null-ended list of names): built
 * once, forgotten, by index and their number.
 */
void InitializeCategoryData();
void FinalizeCategoryData();
const char* GetCategoryData(s32 index);
s32 GetCategoryDataNum();

/**
 * The name index of the slot data: built once, freed, the entry number `index` in the order of the
 * data, and the number of entries.
 */
void InitializeSlotData();
void FinalizeSlotData();
SlotData* GetSlotData(s32 index);
s32 GetSlotDataNum();

// The voice data ("snd::data::s_voiceDataList" of every category, archive and language) and the
// state the library keeps for each entry (VoiceInfo). The ids of the lookups are positions in the
// sorted index, or in the unsorted one when `unsorted`. The sizes of the per-entry state tables.
const s32 VOICE_INFO_MAX = 0x30000 / 0x20;
const s32 SEQ_VOICE_INFO_MAX = 0x200;
const s32 VIBRATION_INFO_MAX = 0x200;

void InitializeVoiceData();
void FinalizeVoiceData();
VoiceData* FindVoiceData(const char* name, VoiceInfo** info);
VoiceData* FindVoiceData(const char* name, u32 hash, VoiceInfo** info);
s32 GetVoiceDataIndex(const char* name, u32 hash);
VoiceData* GetVoiceData(u32 id, VoiceInfo** info, bool unsorted);
/** Makes all entries with the same flag count as one sound, after both indexes are built. */
void LinkVoiceInfo();

/**
 * The sequence voice data ("snd::data::s_seqVoiceDataList"): the same lookups, the set-up of one
 * entry's state with its play order, and the reset of that order.
 */
void InitializeSeqVoiceData();
void FinalizeSeqVoiceData();
s32 GetSeqVoiceDataIndex(const char* name, u32 hash);
SeqVoiceData* GetSeqVoiceData(u32 id, SeqVoiceInfo** info, bool unsorted);
void SetupSeqVoiceInfo(const SeqVoiceData* data, SeqVoiceInfo* info, s32 category);
void ResetSeqVoiceInfo(const SeqVoiceData* data, SeqVoiceInfo* info);

/**
 * The signal data of the two signal modules ("snd::data::s_soundSignalData",
 * "snd::data::s_effectSignalData": null-ended lists of null-ended lists), indexed by name.
 */
void InitializeSoundSignalData();
void FinalizeSoundSignalData();
s32 GetSoundSignalDataIndex(const char* name, u32 hash);
void InitializeEffectSignalData();
void FinalizeEffectSignalData();
s32 GetEffectSignalDataIndex(const char* name, u32 hash);
EffectSignalData* GetEffectSignalData(u32 id, bool unsorted);

/** The vibration data ("snd::data::s_vibrationDataList") and its per-entry state. */
void InitializeVibrationData();
void FinalizeVibrationData();
VibrationData* FindVibrationData(const char* name, VibrationInfo** info);
s32 GetVibrationDataIndex(const char* name, u32 hash);
VibrationData* GetVibrationData(u32 id, VibrationInfo** info, bool unsorted);

/** The replace flags ("snd::data::s_replaceFlagDataList"), in two indexes picked by `table`. */
void InitializeReplaceFlagData();
void FinalizeReplaceFlagData();
ReplaceFlagData* FindReplaceFlagData(const char* name, s32 table);
ReplaceFlagData* FindReplaceFlagData(const char* name, u32 hash, s32 table);

/**
 * The event flags and events ("snd::data::s_eventFlagDataList", "s_eventDataList") by index or
 * name, and their numbers.
 */
const EventFlagData* GetEventFlagData(s32 index);
s32 GetEventFlagDataNum();
const EventData* GetEventData(const char* name);
const EventData* GetEventData(s32 index);
s32 GetEventDataNum();

/**
 * The triggers, trigger sets, actions and action sets: their names are resolved to ids once, then
 * looked up by name. An entry of "snd::data::s_eventDataList".
 */
struct EventData {
    /** What starts the event. */
    enum Type {
        // At once (IEventAlways).
        TYPE_ALWAYS = 0,
        // When the flag gets the value `flagValue` (IEventFlagSet).
        TYPE_FLAG_SET = 1,
        // When the flag gets any other value (IEventFlagChange).
        TYPE_FLAG_CHANGE = 2,
    };

    const char* name;
    s32 type;
    // The event starts its script again after it ends.
    bool repeat;
    const char* flagName;
    s32 flagValue;
    // The script's source text, parsed once per event name.
    const char* script;
};

/** A flag of the event manager as the sound data lists it: its name and its first value. */
struct EventFlagData {
    const char* name;
    s32 value;
};

/**
 * One parameter change of an action: whether it is made, the owner the ActionSet group takes,
 * the value (scaled by the action's volume when ActionData::useVolume is set) and the time in
 * milliseconds to reach it.
 */
struct ActionRampData {
    s32 enable;
    s32 owner;
    f32 value;
    f32 time;
};

/** An entry of "snd::data::s_actionDataList". */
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

/** An entry of "snd::data::s_actionSetDataList": a name and up to ten action names. */
struct ActionSetData {
    static const s32 ACTION_COUNT = 10;

    struct Entry {
        const char* action;
        s32 id;
    };

    const char* name;
    s32 id;
    Entry actions[ACTION_COUNT];
};

/** An entry of the trigger data list. The s32 switches are 0 or 1. */
struct TriggerData {
    const char* name;
    // What the actions of a trigger match it by.
    s32 id;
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
    u8 pad_94[0x98 - 0x94];
    // The actions the trigger takes, and their ids (Action::GetId).
    const char* actionNames[4];
    s32 actions[4];
};

/** An entry of the trigger set data list: the triggers of the set, by name. */
struct TriggerSetData {
    struct Entry {
        const char* trigger;
        s32 id;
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
