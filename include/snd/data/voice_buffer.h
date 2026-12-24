#pragma once

// snd::data::VoiceBuffer: a voice's working copy of its voice data (0x520 bytes, from the
// manager's pool snd::Manager::m_VoiceBuffers), with the strings of the file's entry copied in, so
// the voice may change its copy. snd::data::SeqVoiceBuffer is a sequence voice's copy of its
// sequence voice data with one VoiceBuffer per element. A field below -10000 is unset; Merge copies
// the set fields of another buffer (the "sub" data a voice is played with).

#include "snd/data/data.h"
#include "types.h"

namespace snd {
namespace data {

// The unset value of the buffers' fields.
const f32 UNSET_VALUE = -10000.0f;

class VoiceBuffer {
public:
    /** The indices of m_Options: switches read as "on" when above 0. */
    enum Option {
        // The number of the effect send (Voice::m_Switches, from 1; 0: none) that is fixed or turned on.
        OPTION_FIXED_SEND = 0,
        OPTION_SEND_ON = 1,
        // Keeps the position it started at instead of following its actor.
        OPTION_FIXED_POSITION = 2,
        // Waits until the stream data is cached before it starts.
        OPTION_STREAM_CACHE = 3,
        // Is a stream that the console's Opus decoder decodes.
        OPTION_HARDWARE_OPUS = 4,
        // Is a stream that asks StartInfoNX_GetUserParamCallback for a number when it starts.
        OPTION_USER_CALLBACK = 5,
        // Stops once the listener is out of its range.
        OPTION_AUTO_STOP = 6,
        // Plays at half its volume; a voice whose parent has the option too is not halved twice.
        OPTION_HALF_PARENT_VOLUME = 7,
        // Starts without telling the manager's play list.
        OPTION_NO_PLAY_LIST = 8,
        // Keeps the front bypass of the effect sends.
        OPTION_FRONT_BYPASS = 9,
        // Ignores the manager's master send to effect A.
        OPTION_NO_MASTER_AUX_A = 10,
        // Other sounds follow it, as the sound signal named like the voice says (SoundSignal::SetVoiceAnime).
        OPTION_SOUND_SIGNAL = 11,
        // Gets quieter while someone talks, in cutscenes and in houses.
        OPTION_LOWERED_IN_TALK = 12,
        // Plays on when the field is left.
        OPTION_KEEP_ON_EXIT = 14,
        // Plays on while the field's sounds are paused.
        OPTION_NO_FIELD_PAUSE = 15,
        // Sounds muffled while Mario shows as a silhouette behind something.
        OPTION_SILHOUETTE_LPF = 17,
        // Is tested for walls between it and the camera (RayVoice).
        OPTION_WALL_CHECK = 18,
        OPTION_COUNT = 20,
    };

    /** The kind of filter that is the high-pass filter of a slot too (m_BiquadType). */
    static const s32 BIQUAD_TYPE_HPF = 2;

    /** How a voice changes its event flag (m_EventFlagMode). */
    enum EventFlagMode {
        EVENT_FLAG_SET,
        // The voice undoes these two when it ends.
        EVENT_FLAG_ADD,
        EVENT_FLAG_SUBTRACT,
    };

    /**
     * Copies the names and values of `data`, and takes every value left unset (below -9999) from
     * it.
     */
    void SetLabels(const VoiceData* data);
    void SetDefaults(const VoiceData* data);
    /** Copies the set fields of `sub`. */
    void Merge(const VoiceBuffer* sub);

    bool IsOption(u32 index) const { return m_Options[index] > 0; }

    // The name and the label (each followed by the entry's hash).
    char m_Name[0x40];        // 0x000
    u32 m_Hash;               // 0x040
    char m_LabelName[0x40];   // 0x044
    u32 m_LabelHash;          // 0x084
    // The mixer slot it plays through (empty: its sequence's slot) and the two it takes
    // parameters from (found by name the same way, Manager::FindSlot).
    char m_SlotName[0x40];     // 0x088
    char m_SubSlotName[0x40];  // 0x0c8
    char m_SubSlot2Name[0x40];  // 0x108
    // The back end's item the start info names, and the label of its sound.
    char m_PlayerName[0x40];    // 0x148
    char m_SoundLabel[0x40];  // 0x188
    u32 m_SoundHash;          // 0x1c8
    // Whether a parallel sequence plays the element again when it ends.
    s32 m_SeqLoop;            // 0x1cc
    // Set for a voice with no sound of its own (it only drives its children), and for a voice
    // that loops. A voice with both plays until it is stopped.
    s32 m_NoSound;  // 0x1d0
    s32 m_Loop;  // 0x1d4
    f32 m_Volume = 1.0f;  // 0x1d8
    // The volume in the field and in battles (PlayMode), and that on the television, in handheld mode and through
    // headphones.
    f32 m_ModeVolume[2] = {1.0f, 1.0f};  // 0x1dc
    f32 m_OutputVolume[3] = {1.0f, 1.0f, 1.0f};  // 0x1e4
    // The volume the position falls to (1: no falling off).
    f32 m_PositionVolume = 1.0f;  // 0x1f0
    // How many voices of the same data may play in a slot (negative: any).
    s32 m_SlotLimit = -1;  // 0x1f4
    /** The flag name of the entry and its id (VoiceData::flagName, flagId). */
    char m_FlagName[0x40] = {};  // 0x1f8
    s32 m_FlagId = 0;       // 0x238
    s32 m_Priority = 0;     // 0x23c
    // Whether the oldest voices are kept when over m_SlotLimit, rather than stopped.
    s32 m_KeepOldest = 0;  // 0x240
    // Whether the voice reads the back end's switches.
    s32 m_UseSwitch = 0;  // 0x244
    // The decimation: within m_DecimationTime milliseconds of the last start the voice is refused,
    // within m_DecimationRange it plays at m_DecimationVolume and m_DecimationLpf.
    f32 m_DecimationTime = 0.0f;    // 0x248
    f32 m_DecimationRange = 0.0f;   // 0x24c
    f32 m_DecimationVolume = 0.0f;  // 0x250
    f32 m_DecimationLpf = 0.0f;     // 0x254
    s32 m_IsAlias = 0;           // 0x258
    // The voice is heard once every m_PlayInterval plays (VoiceData::IntervalType).
    s32 m_IntervalType = 0;      // 0x25c
    f32 m_PlayInterval = 1.0f;   // 0x260
    f32 m_Pitch = 0.0f;       // 0x264
    f32 m_Pan = 0.0f;         // 0x268
    f32 m_Span = 0.0f;        // 0x26c
    f32 m_Delay = 0.0f;       // 0x270
    // Where playing starts (ms) and the range of a random start.
    f32 m_StartOffset = 0.0f;   // 0x274
    f32 m_RandomOffset = 0.0f;  // 0x278
    // The longest the voice plays (ms, below 0 for no limit).
    f32 m_MaxTime = -1.0f;  // 0x27c
    /**
     * The envelope (attack, hold, decay, sustain, release; ms; Param::SetEnvelope's arguments);
     * the release, unset for none, is also the shortest release a stop may take.
     */
    struct Envelope {
        f32 m_Attack = 0.0f;
        f32 m_Hold = 0.0f;
        f32 m_Decay = 0.0f;
        f32 m_Sustain = 1.0f;
        f32 m_ReleaseTime = 0.0f;
        f32& operator[](s32 i) { return (&m_Attack)[i]; }
        const f32& operator[](s32 i) const { return (&m_Attack)[i]; }
    } m_Envelope;  // 0x280
    /**
     * The random ranges (min, max) of the volume, the pitch, the pan, the span and the delay, and
     * the swings (min, max, time min, time max; Param::Swing) of the volume, the pitch and the span.
     */
    f32 m_RandomVolume[2] = {};  // 0x294
    f32 m_RandomPitch[2] = {};   // 0x29c
    f32 m_RandomPan[2] = {};     // 0x2a4
    f32 m_RandomSpan[2] = {};    // 0x2ac
    f32 m_RandomDelay[2] = {};   // 0x2b4
    f32 m_VolumeSwing[4] = {};   // 0x2bc
    f32 m_PitchSwing[4] = {};    // 0x2cc
    f32 m_SpanSwing[4] = {};     // 0x2dc
    f32 m_Lpf = 0.0f;         // 0x2ec
    // The kind of its filter (0: none); the back end hands it on to the toolkit (GetBiquadFilterType).
    s32 m_BiquadType = 0;     // 0x2f0
    f32 m_Biquad = 0.0f;      // 0x2f4
    f32 m_OutputScale = 1.0f; // 0x2f8
    f32 m_SendAuxA = 0.0f;    // 0x2fc
    f32 m_SendAuxB = 0.0f;    // 0x300
    f32 m_SendAuxC = 0.0f;    // 0x304
    f32 m_SubMixSendA = 0.0f; // 0x308
    f32 m_SubMixSendB = 0.0f; // 0x30c
    // The 3D parameters Sound3DActorNX::StartSound hands the toolkit: which of volume, pan, span,
    // filter and priority the distance controls, the decay curve (1: logarithmic, else linear),
    // the decay ratios in the field and in battles, the doppler factor and extra control flags
    // (from bit 8 up; negative: none).
    s32 m_3DVolume = 1;  // 0x310
    s32 m_3DPan = 1;     // 0x314
    s32 m_3DSpan = 1;    // 0x318
    s32 m_3DBiquad = 1;  // 0x31c
    s32 m_3DPriority = 0;  // 0x320
    s32 m_DecayCurve = 1;  // 0x324
    f32 m_DecayRatio[2] = {0.9f, 0.9f};  // 0x328
    s32 m_DopplerFactor = 0;  // 0x330
    s32 m_3DFlags = 100;  // 0x334
    // How much the actor's distance from the listener counts, on the ground and in height.
    f32 m_ActorScale[2] = {1.0f, 1.0f};  // 0x338
    // The trigger set and the action set it plays with, and their numbers in the flag name table.
    char m_TriggerSetName[0x80] = {};  // 0x340
    s32 m_TriggerSetId = 0;    // 0x3c0
    char m_ActionSetName[0x80] = {}; // 0x3c4
    s32 m_ActionSetId = 0;           // 0x444
    // The event flag of the voice (an event-driven sequence's element waits for its value), the
    // value it changes the flag by when it plays, and how.
    char m_EventFlagName[0x80] = {};  // 0x448
    s32 m_EventFlagValue = 0;  // 0x4c8
    s32 m_EventFlagMode = 0;  // 0x4cc
    s32 m_Options[OPTION_COUNT];  // 0x4d0
};
static_assert(sizeof(VoiceBuffer) == 0x520, "VoiceBuffer layout");
static_assert(offsetof(VoiceBuffer, m_PositionVolume) == 0x1f0, "VoiceBuffer layout");
static_assert(offsetof(VoiceBuffer, m_IsAlias) == 0x258, "VoiceBuffer layout");
static_assert(offsetof(VoiceBuffer, m_RandomPan) == 0x2a4, "VoiceBuffer layout");
static_assert(offsetof(VoiceBuffer, m_SendAuxB) == 0x300, "VoiceBuffer layout");
static_assert(offsetof(VoiceBuffer, m_Options) == 0x4d0, "VoiceBuffer layout");

struct SeqVoiceBuffer {
    /** How a sequence voice plays its elements (m_Type). */
    enum Type {
        TYPE_RANDOM = 1,
        TYPE_SHUFFLE,
        TYPE_CYCLE,
        TYPE_PARALLEL,
        TYPE_SELECT,
        TYPE_SEQUENCE,
        TYPE_DISTANCE,
        TYPE_BLEND,
        TYPE_LAYER,
        TYPE_EVENT,
    };

    /**
     * Copies `data` and its elements, merging `sub` into the sequence's own buffer and the
     * sequence's set fields into each element.
     */
    void Set(const SeqVoiceData* data, const VoiceBuffer* sub);

    char m_Name[0x40];
    u32 m_Hash;
    s32 m_Type;
    VoiceBuffer m_Voice{};
    VoiceBuffer* m_Elements = nullptr;
    s32 m_ElementCount = 0;
};

}  // namespace data
}  // namespace snd
