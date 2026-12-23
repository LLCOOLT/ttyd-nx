#pragma once

// snd::data::VoiceBuffer: a voice's working copy of its voice data (0x520 bytes, from the
// manager's pool snd::Manager::m_VoiceBuffers), with the strings of the file's entry copied in, so
// the voice may change its copy. snd::data::SeqVoiceBuffer is a sequence voice's copy of its
// sequence voice data with one VoiceBuffer per element. A field below -10000 is unset; Merge copies
// the set fields of another buffer (the "sub" data a voice is played with). Only the fields
// decompiled code reads are named; several offsets were read differently by different code and
// carry both names in a union (FIXME: settle them against the disassembly).

#include "snd/data/data.h"
#include "types.h"

namespace snd {
namespace data {

// The unset value of the buffers' fields.
const f32 UNSET_VALUE = -10000.0f;

class VoiceBuffer {
public:
    // The indices of m_Options: switches read as "on" when above 0.
    enum Option {
        // Keeps the position it started at instead of following its actor.
        OPTION_FIXED_POSITION = 2,
        // Waits until the stream data is cached before it starts.
        OPTION_STREAM_CACHE = 3,
        // Plays on the listener's output line.
        OPTION_OUTPUT_LINE = 4,
        // Sends its frames to the back end's user callback.
        OPTION_USER_CALLBACK = 5,
        // Stops once the listener is out of its range.
        OPTION_AUTO_STOP = 6,
        // Takes half of its parent's volume.
        OPTION_HALF_PARENT_VOLUME = 7,
        // Starts without telling the manager's play list.
        OPTION_NO_PLAY_LIST = 8,
        // Keeps the front bypass of the effect sends.
        OPTION_FRONT_BYPASS = 9,
        // Ignores the manager's master send to effect A.
        OPTION_NO_MASTER_AUX_A = 10,
        // Moves its pitch by the listener's velocity.
        OPTION_DOPPLER = 11,
        OPTION_COUNT = 20,
    };

    // Copies the names and values of `data` (0x71000340e8), and takes every value left unset
    // (below -9999) from it (0x71000345b8).
    void SetLabels(const VoiceData* data);
    void SetDefaults(const VoiceData* data);
    // Copies the set fields of `sub` (0x710004a690).
    void Merge(const VoiceBuffer* sub);

    bool IsOption(u32 index) const { return m_Options[index] > 0; }

    // The name and the label (each followed by the entry's hash).
    char m_Name[0x40];        // 0x000
    s32 m_Kind;               // 0x040
    char m_LabelName[0x40];   // 0x044
    s32 m_LabelKind;          // 0x084
    // The mixer slot it plays through (empty: its sequence's slot) and the two it takes
    // parameters from (found by name the same way, Manager::FindSlot).
    char m_SlotName[0x40];     // 0x088
    char m_SubSlotName[0x40];  // 0x0c8
    union {
        char m_SubSlot2Name[0x40];
        char m_ThirdSlotName[0x40];
    };  // 0x108
    // The back end's item the start info names, and the label of its sound.
    char m_ItemName[0x40];    // 0x148
    char m_SoundLabel[0x40];  // 0x188
    s32 m_PlayType;           // 0x1c8
    // FIXME: SeqVoice reads 0x1cc as its loop flag (0x7100044324); Voice reads m_Loop at 0x1d4.
    s32 m_SeqLoop;            // 0x1cc
    // Set for a voice with no sound of its own (it only drives its children), and for a voice
    // that loops. FIXME: also read as the two conditions of its auto release.
    union {
        s32 m_NoSound;
        s32 m_AutoRelease;
    };  // 0x1d0
    union {
        s32 m_Loop;
        s32 m_AutoReleaseWait;
    };  // 0x1d4
    f32 m_Volume = 1.0f;  // 0x1d8
    // The volume for the output modes 1 and 2 (TV and handheld; IProxy::GetOutputMode) and the
    // three output scales the back end reads (0x710005e9dc-0x710005ea9c).
    union {
        f32 m_ModeVolume[2] = {1.0f, 1.0f};
        struct {
            f32 m_VolumeMode1;
            f32 m_VolumeMode2;
        };
    };  // 0x1dc
    f32 m_OutputVolume[3] = {1.0f, 1.0f, 1.0f};  // 0x1e4
    // The volume the position falls to (1: no falling off).
    f32 m_PositionVolume = 1.0f;  // 0x1f0
    // How many voices of the same data may play in a slot (negative: any).
    s32 m_SlotLimit = -1;  // 0x1f4
    // The flag name of the entry and its id (VoiceData::flagName, flagId).
    char m_FlagName[0x40] = {};  // 0x1f8
    s32 m_FlagId = 0;       // 0x238
    s32 m_Priority = 0;     // 0x23c
    // Whether the oldest voices are kept when over m_SlotLimit, rather than stopped.
    s32 m_KeepOldest = 0;  // 0x240
    // Whether the voice reads the back end's switches. FIXME: also read as "stops with a fade".
    union {
        s32 m_UseSwitch = 0;
        s32 m_StopWithFade;
    };  // 0x244
    // The decimation: within m_DecimationTime milliseconds of the last start the voice is refused,
    // within m_DecimationRange it plays at m_DecimationVolume and m_DecimationLpf.
    f32 m_DecimationTime = 0.0f;    // 0x248
    f32 m_DecimationRange = 0.0f;   // 0x24c
    f32 m_DecimationVolume = 0.0f;  // 0x250
    f32 m_DecimationLpf = 0.0f;     // 0x254
    s32 m_StreamType = 0;        // 0x258
    s32 m_DelayType = 0;         // 0x25c
    f32 m_BaseVolume = 1.0f;  // 0x260
    f32 m_Pitch = 0.0f;       // 0x264
    f32 m_Pan = 0.0f;         // 0x268
    f32 m_Span = 0.0f;        // 0x26c
    f32 m_Delay = 0.0f;       // 0x270
    // Where playing starts (ms) and the range of a random start.
    f32 m_StartOffset = 0.0f;   // 0x274
    f32 m_RandomOffset = 0.0f;  // 0x278
    // The longest the voice plays (ms, below 0 for no limit).
    union {
        f32 m_MaxTime = -1.0f;
        f32 m_AutoStop;
    };  // 0x27c
    // The envelope (attack, hold, decay, sustain, release; ms; Param::SetEnvelope's arguments);
    // the release, unset for none, is also the shortest release a stop may take.
    struct Envelope {
        f32 m_Attack = 0.0f;
        f32 m_Hold = 0.0f;
        f32 m_Decay = 0.0f;
        f32 m_Sustain = 1.0f;
        f32 m_ReleaseTime = 0.0f;
        f32& operator[](s32 i) { return (&m_Attack)[i]; }
        const f32& operator[](s32 i) const { return (&m_Attack)[i]; }
    } m_Envelope;  // 0x280
    // The random ranges (min, max) of the volume, the pitch, the pan, the span and the delay, and
    // the swings (min, max, time min, time max; Param::Swing) of the volume, the pitch and the span.
    f32 m_RandomVolume[2] = {};  // 0x294
    f32 m_RandomPitch[2] = {};   // 0x29c
    f32 m_RandomPan[2] = {};     // 0x2a4
    f32 m_RandomSpan[2] = {};    // 0x2ac
    f32 m_RandomDelay[2] = {};   // 0x2b4
    f32 m_VolumeSwing[4] = {};   // 0x2bc
    f32 m_PitchSwing[4] = {};    // 0x2cc
    f32 m_SpanSwing[4] = {};     // 0x2dc
    f32 m_Lpf = 0.0f;         // 0x2ec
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
    // the decay ratios of the two output modes, the doppler factor and the user parameter (the
    // extra flags, bits 8 up; negative: none).
    s32 m_3DVolume = 1;  // 0x310
    s32 m_3DPan = 1;     // 0x314
    s32 m_3DSpan = 1;    // 0x318
    // FIXME: another reading has m_3DPriority here and m_3DFilter at 0x320.
    union {
        s32 m_3DBiquad = 1;
        s32 m_3DFilter;
    };  // 0x31c
    s32 m_3DPriority = 0;  // 0x320
    union {
        s32 m_DecayCurve = 1;
        s32 m_3DDecayCurve;
    };  // 0x324
    // FIXME: also read as the distance at which it is out of range in the two output modes.
    union {
        f32 m_DecayRatio[2] = {0.9f, 0.9f};
        f32 m_3DDecayRatios[2];
        struct {
            f32 m_RangeMode1;
            f32 m_RangeMode2;
        };
    };  // 0x328
    union {
        s32 m_DopplerFactor = 0;
        s32 m_3DDopplerFactor;
    };  // 0x330
    union {
        s32 m_UserParam = 100;
        s32 m_3DFlags;
    };  // 0x334
    // Handed to the actor's 3D parameters.
    union {
        s32 m_ActorParam[2] = {0x3f800000, 0x3f800000};
        struct {
            f32 m_ActorParamA;
            f32 m_ActorParamB;
        };
    };  // 0x338
    // The names of the trigger and action sets it plays with. FIXME: read as the effect signal and
    // the event (Voice) and as the sound and effect signal (SeqVoice); the voice's destructor
    // gives back a trigger set and an action set.
    union {
        char m_EffectSignalName[0x80] = {};
        char m_SoundSignalName[0x80];
    };  // 0x340
    s32 m_EffectSignalId = 0;    // 0x3c0
    char m_EventName[0x80] = {}; // 0x3c4
    s32 m_EventId = 0;           // 0x444
    // The event flag of the voice (an event-driven sequence's element waits for its value), the
    // value it adds to the flag and how (1 subtracts, 2 adds; for a sequence, how it counts).
    union {
        char m_SignalName[0x80] = {};
        char m_EventFlagName[0x80];
    };  // 0x448
    union {
        s32 m_SignalOffset = 0;
        s32 m_EventValue;
    };  // 0x4c8
    union {
        s32 m_SignalOffsetMode = 0;
        s32 m_EventCountMode;
    };  // 0x4cc
    s32 m_Options[OPTION_COUNT];  // 0x4d0
};
static_assert(sizeof(VoiceBuffer) == 0x520, "VoiceBuffer layout");
static_assert(offsetof(VoiceBuffer, m_PositionVolume) == 0x1f0, "VoiceBuffer layout");
static_assert(offsetof(VoiceBuffer, m_StreamType) == 0x258, "VoiceBuffer layout");
static_assert(offsetof(VoiceBuffer, m_RandomPan) == 0x2a4, "VoiceBuffer layout");
static_assert(offsetof(VoiceBuffer, m_SendAuxB) == 0x300, "VoiceBuffer layout");
static_assert(offsetof(VoiceBuffer, m_Options) == 0x4d0, "VoiceBuffer layout");

struct SeqVoiceBuffer {
    // How a sequence voice plays its elements (m_Type).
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

    // Copies `data` and its elements, merging `sub` into the sequence's own buffer and the
    // sequence's set fields into each element (0x7100042278).
    void Set(const SeqVoiceData* data, const VoiceBuffer* sub);

    char m_Name[0x40];
    s32 m_Kind;
    s32 m_Type;
    VoiceBuffer m_Voice{};
    VoiceBuffer* m_Elements = nullptr;
    s32 m_ElementCount = 0;
};

}  // namespace data
}  // namespace snd
