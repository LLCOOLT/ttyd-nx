#pragma once

// snd::Env, snd::EnvBGM and snd::Wind: environment sounds placed in groups of elements with
// positions, each kind kept in its own pools. The library has one instance of each, reached
// through the snd::env, snd::envbgm and snd::wind functions (include/snd/snd.h).

#include <string.h>

#include <vector>

#include "snd/fnd/fast_alloc.h"
#include "snd/fnd/vec3.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

namespace data {

// The entries of "snd::data::s_envDataList", "snd::data::s_envBgmDataList" and
// "snd::data::s_windDataList", and their lookups by flag name. Each entry is 0x18 bytes and starts
// with its flag name. EnvData and EnvBGMData are defined below with their elements.
struct EnvData;
struct EnvBGMData;
/**
 * A point of a wind element's path: where it starts and where it heads (0x1c bytes). An unused
 * entry has type 0; type 5 makes the trigger set a circle through both points.
 */
struct WindPosData {
    s32 type;
    f32 start[3];
    f32 end[3];
};
static_assert(sizeof(WindPosData) == 0x1c, "WindPosData layout");
/**
 * One wind element (0x3b0 bytes): the voice `name` played through the mixer slot `slotName`,
 * moving along `positions` at `speed`, its speed rate swinging between `rateMin` and `rateMax`
 * percent over `ratePeriod` milliseconds. Type 13 places a sound trigger and an action set of
 * that name instead of a voice; `tag` is passed to both.
 */
struct WindElementData {
    const char* name;
    const char* slotName;
    s32 type;
    f32 speed;
    u8 pad_18[0x20 - 0x18];
    f32 tag;
    s32 rateMin;
    s32 rateMax;
    s32 ratePeriod;
    WindPosData positions[32];
};
static_assert(sizeof(WindElementData) == 0x3b0, "WindElementData layout");
struct WindData {
    const char* name;
    const WindElementData* elements;
    s32 count;
    u8 pad_14[0x18 - 0x14];
};
const EnvData* GetEnvData(const char* name);
const EnvBGMData* GetEnvBGMData(const char* name);
const WindData* GetWindData(const char* name);

}  // namespace data

namespace data {

/** One placement of an element (snd::Env::Pos): its kind (Env::POS_*) and two corners. */
struct EnvPosData {
    s32 m_Type;
    f32 m_X1, m_Y1, m_Z1;
    f32 m_X2, m_Y2, m_Z2;
};

/**
 * One element of an environment sound: the voice (flag name) it plays, the mixer slot it plays
 * through, its kind (Env::ELEMENT_*) and up to 32 placements. Entries without a name are skipped.
 */
struct EnvElementData {
    const char* m_Name;
    const char* m_SlotName;
    s32 m_Type;
    u8 pad_14[0x18 - 0x14];
    // The voice's actor is moved with WarpPos instead of MovePos; the voice of a music element stays in place.
    bool m_FixedPos;
    u8 pad_19;
    // Not started with the group; PlayElement starts it.
    bool m_Manual;
    u8 pad_1b;
    // The fade of the music an ELEMENT_BGM_* element plays or stops.
    f32 m_BGMFade;
    // The level an effect element sets.
    f32 m_Value;
    // Plays the element's flag through the music (snd::BGM) instead of a voice.
    s32 m_UseBGM;
    s32 m_Param;
    // Elements with the same id hand their voice on when one sound follows another.
    s32 m_KeepId;
    EnvPosData m_Pos[32];
};

/** An environment sound (0x18 bytes): its flag name and its elements. */
struct EnvData {
    const char* name;
    const EnvElementData* m_Elements;
    s32 m_ElementCount;
};
static_assert(sizeof(EnvData) == 0x18, "EnvData layout");

}  // namespace data

class Env {
public:
    /** The placements of an element. */
    enum PosType {
        // Everywhere: the voice plays unplaced.
        POS_GLOBAL = 1,
        // A height band.
        POS_HEIGHT = 2,
        // A line between the corners.
        POS_LINE = 3,
        // A box between the corners.
        POS_BOX = 4,
        // A circle around the first corner, through the second.
        POS_CIRCLE = 5,
    };

    /** The kinds of element; the others play voices. */
    enum ElementType {
        // A voice heard from above the listener, as far as its nearest placement.
        ELEMENT_OVERHEAD = 1,
        // Plays the music when the listener comes near.
        ELEMENT_BGM_PLAY = 7,
        // Stops the ELEMENT_BGM_PLAY elements of the same id when the listener comes near.
        ELEMENT_BGM_STOP = 8,
        // The nearest one sets the effect's return gain, the env level, or nothing.
        ELEMENT_RETURN_GAIN = 9,
        ELEMENT_ENV_LEVEL = 10,
        ELEMENT_EFFECT = 11,
        // A sound trigger set and action set at the element.
        ELEMENT_TRIGGER = 13,
    };

    /** A placement: one of PosType, two corners. */
    class Pos {
    public:
        Pos() = default;
        Pos(s32 type, const fnd::Vec3& pos1, const fnd::Vec3& pos2)
            : m_Type(type), m_Pos1(pos1), m_Pos2(pos2) {}

        s32 m_Type;
        fnd::Vec3 m_Pos1;
        fnd::Vec3 m_Pos2;
    };

    /** One sound of a group. */
    class Element {
    public:
        s32 m_Type = 0;
        Handle m_Voice;
        std::vector<Pos*> m_Positions;
        /** The voice's flag name. */
        char m_Name[0x40] = {};
        Handle m_Slot;
        // The point nearest the listener, as last computed. Value-initialised: its own memset is
        // kept inside the element's (FastAlloc<Element>::Alloc stores m_Pos.z and its padding again).
        fnd::Vec3 m_Pos = fnd::Vec3();
        // The voice's audible range: beyond it the voice stops.
        f32 m_Range = 0.0f;
        f32 m_Fade = 0.0f;
        // For a voice: stopped for being out of range. For an effect element: not applied yet.
        bool m_Stopped = false;
        // Stopped by StopElement.
        bool m_UserStopped = false;
        bool m_UseBGM = false;
        // An ELEMENT_BGM_PLAY element that has played.
        bool m_Triggered = false;
        bool m_FixedPos = false;
        bool m_Manual = false;
        // Prepared, waiting to start.
        bool m_Preparing = false;
        s32 m_KeepId = 0;
        s32 m_Param = 0;
        f32 m_BGMFade = 0.0f;
        f32 m_Value = 1.0f;
        Handle m_TriggerSet;
        Handle m_ActionSet;
    };

    /** The elements playing under one name ("field", "fieldSub"). */
    class Group {
    public:
        char m_Name[0x40];
        std::vector<Element*> m_Elements;
        // Keeps the effect elements from applying; no code seen sets it.
        bool m_NoEffect;
        // Set when the group is played: starts it once the listener is placed.
        bool m_Starting;
        u8 pad_5a[0x60 - 0x5a];
    };

    /** A voice an element left playing for the next element of the same id. */
    struct KeepVoice {
        void Clear() {
            m_Voice.clear();
            m_Id = 0;
        }

        Handle m_Voice;
        s32 m_Id = 0;
    };

    static const s32 KEEP_VOICE_COUNT = 4;

    Env();
    virtual ~Env();

    /** Stops every group or kills its voices, and forgets the current sounds. */
    void Stop(f32 fade, bool force);
    void Kill(bool force);
    /** The per-frame update. */
    void Update();
    /** Starts a played group once the listener is placed, and updates the elements of a group. */
    void StartGroup(Group* group);
    void UpdateGroup(Group* group);
    /** Adds the group `name`, removes it, removes them all. */
    void AddGroup(const char* name);
    void RemoveGroup(const char* name);
    void RemoveAllGroups();
    /** Stops or kills the elements of a group and frees them. */
    void StopGroup(Group* group, f32 fade, bool force);
    void KillGroup(Group* group, bool force);
    /** Frees the elements of a group. */
    void ClearGroup(Group* group);
    /** Plays `data` in a group, or in the group `name`. */
    void PlayGroup(Group* group, const data::EnvData* data, f32 fade);
    void Play(const char* name, const data::EnvData* data, f32 fade);
    /** Starts an element and adds it to a group. */
    void AddElement(Group* group, const char* name, Element* element, const Handle& slot, f32 fade);
    /** The point of an element nearest `listener`, on a line or in a circle. */
    void CalcElementPos(Element* element, fnd::Vec3& out, const fnd::Vec3& listener);
    void CalcLinePos(const Pos* pos, const fnd::Vec3& listener, fnd::Vec3& out);
    void CalcCirclePos(const Pos* pos, const fnd::Vec3& listener, fnd::Vec3& out);
    /** Plays the last sounds again. */
    void Resume();
    /** The element `name` of every group. */
    void StopElement(const char* name, f32 fade);
    void PlayElement(const char* name);
    /**
     * The listener's position, the manager's override if it has one; y is -100000 without a
     * listener.
     */
    static fnd::Vec3 GetListenerPos();

    /** The group called `name`, or null. */
    Group* FindGroup(const char* name) {
        for (Group* group : m_Groups) {
            if (strcmp(group->m_Name, name) == 0) {
                return group;
            }
        }
        return nullptr;
    }

    // The groups, "field" and "fieldSub".
    std::vector<Group*> m_Groups;
    // Freed with the object; no code seen uses it.
    std::vector<Group*> m_Spare;
    fnd::FastAlloc<Pos, 0> m_PosAlloc;
    fnd::FastAlloc<Element, 0> m_ElementAlloc;
    fnd::FastAlloc<Group, 0> m_GroupAlloc;
    // The sounds playing in "field" and "fieldSub", and the last ones, which Resume plays.
    const data::EnvData* m_Current;
    const data::EnvData* m_CurrentSub;
    const data::EnvData* m_Last;
    const data::EnvData* m_LastSub;
    KeepVoice m_KeepVoices[KEEP_VOICE_COUNT];
    // Set by ForceStopRequest: the next stop keeps no voice.
    bool m_ForceStop;
};

namespace data {

/**
 * One element of an environment music: the voice it plays (or the two channel voices
 * "<name>_0ch" and "<name>_1ch"), the mixer slot, its kind (EnvBGM::ELEMENT_*) and up to 32
 * placements, as data::EnvElementData; the words after the placement flags mean other things.
 */
struct EnvBGMElementData {
    const char* m_Name;
    const char* m_SlotName;
    s32 m_Type;
    u8 pad_14[0x19 - 0x14];
    bool m_FixedPos;
    u8 pad_1a[0x1c - 0x1a];
    // An ELEMENT_MARK_2 circle's inner radius, where its level is full; for the zones (box,
    // mix, mark) the fade time in milliseconds of what they set.
    f32 m_InnerRadius;
    // The level a mix or mark element sets.
    f32 m_Value;
    // The music channels (bits) that take the level and the ones that take 1 - level.
    u32 m_ChannelMask;
    u32 m_InverseMask;
    // EnvBGM::MixMode.
    s32 m_MixMode;
    EnvPosData m_Pos[32];
};

/** An environment music (0x18 bytes): its flag name and its elements. */
struct EnvBGMData {
    const char* name;
    const EnvBGMElementData* m_Elements;
    s32 m_ElementCount;
};
static_assert(sizeof(EnvBGMData) == 0x18, "EnvBGMData layout");

}  // namespace data

class EnvBGM {
public:
    /**
     * The kinds of element: 0 and 1 play one voice (1 placed above the listener), 2 and 3 two
     * channel voices; the others play nothing.
     */
    enum ElementType {
        ELEMENT_VOICE = 0,
        ELEMENT_VOICE_2 = 1,
        ELEMENT_CHANNELS = 2,
        ELEMENT_CHANNELS_2 = 3,
        // A zone in which the music and the environment music are muted as for a fanfare.
        ELEMENT_BOX = 4,
        // A zone that sets the music's channel volumes (BGM::SetVolume) when the listener
        // enters it (see MixMode).
        ELEMENT_MIX = 5,
        // A zone that sets the music's track volumes (BGM::SetTrackVolume) when entered.
        ELEMENT_MARK = 6,
        // Circles that blend their channels' track volumes by CalcMixRate.
        ELEMENT_MARK_2 = 12,
        // A sound trigger set and action set at the element.
        ELEMENT_TRIGGER = 13,
    };

    /**
     * Element::m_MixMode: how an ELEMENT_MIX zone sets the music's channel volumes. Crossfade:
     * the mask's channels to m_Value and the inverse mask's to 1 - m_Value. Layers: see
     * UpdateGroup. An ELEMENT_MARK of mode MIX_LAYERS also sets the voices' volume.
     */
    enum MixMode {
        MIX_CROSSFADE = 0,
        MIX_LAYERS = 1,
    };

    static const s32 VOICE_COUNT = 3;

    /** A placement, as Env::Pos. */
    class Pos {
    public:
        /** Leaves the type and the corners to the caller (no zeroing when a pool makes one). */
        Pos() {}
        Pos(s32 type, const fnd::Vec3& pos1, const fnd::Vec3& pos2)
            : m_Type(type), m_Pos1(pos1), m_Pos2(pos2) {}

        s32 m_Type;
        fnd::Vec3 m_Pos1;
        fnd::Vec3 m_Pos2;
    };

    /** One sound of a group. */
    class Element {
    public:
        s32 m_Type = 1;
        // The voice, or the voices of the channels.
        Handle m_Voices[VOICE_COUNT];
        std::vector<Pos*> m_Positions;
        char m_Name[0x40] = {};
        Handle m_Slot;
        // The point nearest the listener, as last computed. Value-initialised, as in Env::Element.
        fnd::Vec3 m_Pos = fnd::Vec3();
        // The voice's audible range and its low-pass filter as prepared; SetLPFElement adds to it.
        f32 m_Range = 0.0f;
        f32 m_Lpf = 0.0f;
        f32 m_InnerRadius = 0.0f;
        f32 m_Value = 1.0f;
        u32 m_ChannelMask = 0;
        u32 m_InverseMask = 0;
        s32 m_MixMode = 0;
        // Not playing: out of range, or not a voice.
        bool m_Stopped = false;
        // Stopped by StopElement.
        bool m_UserStopped = false;
        bool m_FixedPos = false;
        // Prepared, waiting to start.
        bool m_Preparing = false;
        Handle m_TriggerSet;
        Handle m_ActionSet;
    };

    /** The elements of the music. */
    class Group {
    public:
        char m_Name[0x40];
        std::vector<Element*> m_Elements;
        // Set by Pause, Mute and MuteForFF, cleared by the Resume functions.
        bool m_Paused;
        bool m_Muted;
        bool m_MutedForFF;
        // Stopped with the elements kept until they have faded.
        bool m_Stopping;
        // Set when the music is played: starts it once the listener is placed.
        bool m_Starting;
        u8 pad_5d[0x60 - 0x5d];
    };

    EnvBGM();
    virtual ~EnvBGM();

    /** Stops every group; without `keep` the music is forgotten. */
    void Stop(f32 fade, bool keep);
    /** The per-frame update. */
    void Update();
    /** Starts the played music once the listener is placed, and updates the elements of a group. */
    void StartGroup(Group* group);
    void UpdateGroup(Group* group);
    /** Adds the group `name`, removes it, removes them all. */
    void AddGroup(const char* name);
    void RemoveGroup(const char* name);
    void RemoveAllGroups();
    /** Stops the elements of a group; with `keep` the group stays until they have faded. */
    void StopGroup(Group* group, f32 fade, bool keep);
    /** Plays the environment music of `data`; Change switches to it from the playing one. */
    void Play(const data::EnvBGMData* data);
    void Change(const data::EnvBGMData* data);
    /** Prepares an element and adds it to the last group. */
    void AddElement(const char* name, Element* element, const Handle& slot);
    /** The listener's position, as Env::GetListenerPos. */
    static fnd::Vec3 GetListenerPos();
    /** The point of an element nearest `listener`, on a line or in a circle. */
    void CalcElementPos(Element* element, fnd::Vec3& out, const fnd::Vec3& listener);
    void CalcLinePos(const Pos* pos, const fnd::Vec3& listener, fnd::Vec3& out);
    void CalcCirclePos(const Pos* pos, const fnd::Vec3& listener, fnd::Vec3& out);
    /**
     * The level of an ELEMENT_MIX element at `pos`: 1 within the inner radius, falling to 0 at the
     * edge of its nearest circle.
     */
    f32 CalcMixRate(Element* element, const fnd::Vec3& pos, const fnd::Vec3& listener);
    /** Whether `pos` is inside a box or circle of the element. */
    bool IsInside(Element* element, const fnd::Vec3& pos);
    /** Frees the elements of a group. */
    void ClearGroup(Group* group);
    /** Kills every voice, those of a group. */
    void Kill();
    void KillGroup(Group* group);
    /** Silences every playing group to `rate`, one group. */
    void Silent(f32 rate, f32 fade);
    void SilentGroup(Group* group, f32 rate, f32 fade);
    /** The mute volume of a group's voices. */
    void SetMuteVolumeGroup(Group* group, f32 vol, f32 fade);
    void Pause(f32 fade);
    void ResumePause(f32 fade);
    void Mute(f32 fade);
    void ResumeMute(f32 fade);
    /** The mute a fanfare puts on the music while it plays. */
    void MuteForFF(f32 fade);
    void ResumeMuteForFF(f32 fade);
    /** The volume of every voice; the fade is not used. */
    void SetVolume(f32 vol, f32 fade);
    /** The loudest voice that is heard. */
    f32 GetActiveVolume();
    /** The element `name` of the playing music. */
    void PlayElement(const char* name, f32 fade);
    void StopElement(const char* name, f32 fade);
    void SetVolumeElement(const char* name, f32 vol, f32 fade);
    void SetLPFElement(const char* name, f32 lpf, f32 fade);

    /** The group called `name`, or null. */
    Group* FindGroup(const char* name) {
        for (Group* group : m_Groups) {
            if (strcmp(group->m_Name, name) == 0) {
                return group;
            }
        }
        return nullptr;
    }

    std::vector<Group*> m_Groups;
    fnd::FastAlloc<Pos, 0> m_PosAlloc;
    fnd::FastAlloc<Element, 0> m_ElementAlloc;
    fnd::FastAlloc<Group, 0> m_GroupAlloc;
    // The music playing.
    const data::EnvBGMData* m_Current;
    // The music that played last, which Resume plays again.
    const data::EnvBGMData* m_Last;
};

class Wind {
public:
    class Group;
    class Element;
    class Pos;

    /** A point of an element's path (0x38 bytes, pool of 128). */
    class Pos {
    public:
        Pos() = default;
        Pos(s32 type, const fnd::Vec3& start, const fnd::Vec3& end)
            : m_Type(type), m_Start(start), m_End(end) {}

        /**
         * Whether the path ignores the height: its points span from -100 to 100 or more, so the
         * sound follows the listener's height.
         */
        bool IsFlat() const { return m_Start.y <= -100.0f && 100.0f <= m_End.y; }
        /** `y` kept between the heights of the two points. */
        f32 ClampHeight(f32 y) const {
            if (y < m_Start.y) {
                return m_Start.y;
            }
            return y <= m_End.y ? y : m_End.y;
        }

        s32 m_Type;
        fnd::Vec3 m_Start;
        fnd::Vec3 m_End;
    };

    /** A sound moving along a path of points (0xe8 bytes, pool of 64). */
    class Element {
    public:
        // The kind with a sound trigger and an action set in place of a voice.
        static const s32 TYPE_TRIGGER = 13;
        // m_State: waiting to start, playing.
        static const s32 STATE_START = 1;
        static const s32 STATE_PLAY = 2;

        s32 m_Type = 1;
        // The voice, played as "wind" with the element's name.
        Handle m_Voice;
        std::vector<Pos*> m_Positions;
        char m_Name[0x40] = {};
        SlotHandle m_Slot;
        // The voice's reach; out of it the voice stops until the listener comes back.
        f32 m_Range = 0.0f;
        bool m_OutOfRange = false;
        s32 m_State = 0;
        // The point it heads for.
        s32 m_PosIndex = 0;
        fnd::Vec3 m_Pos;
        f32 m_Speed = 0.5f;
        // The speed rate: swinging between the bounds by m_RateStep per frame over m_RatePeriod
        // frames.
        f32 m_RateMin = 1.0f;
        f32 m_RateMax = 1.0f;
        f32 m_RatePeriod = 0.0f;
        f32 m_Rate = 1.0f;
        f32 m_RateStep = 0.0f;
        // The sound trigger and the action set of a TYPE_TRIGGER element, and their tag.
        Handle m_TriggerSet;
        Handle m_ActionSet;
        s32 m_Tag = 0;
    };

    /** A named list of elements (0x58 bytes, pool of 4). */
    class Group {
    public:
        char m_Name[0x40];
        std::vector<Element*> m_Elements;
    };

    Wind();
    virtual ~Wind();

    /** Updates every element unless paused. */
    void Update();
    /**
     * Adds an empty group `name` unless there is one; removes it, stopping it; removes every group
     * and forgets the last wind.
     */
    void AddGroup(const char* name);
    void RemoveGroup(const char* name);
    void RemoveAllGroups();
    /** Stops every group. */
    void Stop(f32 fade);
    /** Stops one playing group. */
    void Stop(Group* group, f32 fade);
    /** Plays the wind of `data`. */
    void Play(const data::WindData* data);
    /** Names `element` and adds it to the last group. */
    void AddElement(const char* name, Element* element, SlotHandle slot);
    /** Gives the elements of `group` and their points back to the pools. */
    void ClearGroup(Group* group);
    /** Pauses every element's voice and resumes them. */
    void Pause(f32 fade);
    void ResumePause(f32 fade);
    /** Moves an element along its path and its voice or trigger with it. */
    void UpdateElement(Element* element);

    // The playing groups.
    std::vector<Group*> m_Groups;
    // The pools: 128 positions, 64 elements, 4 groups (the constructor).
    fnd::FastAlloc<Pos, 0> m_PosAlloc;
    fnd::FastAlloc<Element, 0> m_ElementAlloc;
    fnd::FastAlloc<Group, 0> m_GroupAlloc;
    const data::WindData* m_Current;
    // The wind that played last, which Resume plays again.
    const data::WindData* m_Last;
    // Scales every element's speed; 1 at first.
    f32 m_SpeedScale;  // 0x120
    bool m_Paused;     // 0x124
    u8 pad_125[0x128 - 0x125];
};
static_assert(sizeof(Wind::Pos) == 0x38, "Wind::Pos layout");
static_assert(sizeof(Wind::Element) == 0xe8, "Wind::Element layout");
static_assert(sizeof(Wind::Group) == 0x58, "Wind::Group layout");

static_assert(offsetof(Wind, m_PosAlloc) == 0x20, "Wind::m_PosAlloc");
static_assert(offsetof(Wind, m_Current) == 0x110, "Wind::m_Current");
static_assert(offsetof(Wind, m_SpeedScale) == 0x120, "Wind::m_SpeedScale");
static_assert(offsetof(Wind, m_Paused) == 0x124, "Wind::m_Paused");
static_assert(sizeof(Wind) == 0x128, "Wind size");

static_assert(offsetof(EnvBGM::Element, m_Voices) == 0x8, "EnvBGM::Element::m_Voices");
static_assert(offsetof(EnvBGM::Element, m_Positions) == 0x38, "EnvBGM::Element::m_Positions");
static_assert(offsetof(EnvBGM::Element, m_Pos) == 0xa0, "EnvBGM::Element::m_Pos");
static_assert(offsetof(EnvBGM::Element, m_Range) == 0xb8, "EnvBGM::Element::m_Range");
static_assert(offsetof(EnvBGM::Element, m_InnerRadius) == 0xc0, "EnvBGM::Element::m_InnerRadius");
static_assert(offsetof(EnvBGM::Element, m_ChannelMask) == 0xc8, "EnvBGM::Element::m_ChannelMask");
static_assert(offsetof(EnvBGM::Element, m_MixMode) == 0xd0, "EnvBGM::Element::m_MixMode");
static_assert(offsetof(EnvBGM::Element, m_Stopped) == 0xd4, "EnvBGM::Element::m_Stopped");
static_assert(offsetof(EnvBGM::Element, m_Preparing) == 0xd7, "EnvBGM::Element::m_Preparing");
static_assert(offsetof(EnvBGM::Element, m_TriggerSet) == 0xd8, "EnvBGM::Element::m_TriggerSet");
static_assert(offsetof(EnvBGM::Element, m_ActionSet) == 0xe8, "EnvBGM::Element::m_ActionSet");
static_assert(offsetof(EnvBGM::Group, m_Paused) == 0x58, "EnvBGM::Group::m_Paused");
static_assert(offsetof(EnvBGM::Group, m_Starting) == 0x5c, "EnvBGM::Group::m_Starting");
static_assert(offsetof(data::EnvBGMElementData, m_FixedPos) == 0x19, "EnvBGMElementData::m_FixedPos");
static_assert(offsetof(data::EnvBGMElementData, m_MixMode) == 0x2c, "EnvBGMElementData::m_MixMode");
static_assert(offsetof(data::EnvBGMElementData, m_Pos) == 0x30, "EnvBGMElementData::m_Pos");

namespace env {

/** The library's Env: created, destroyed. */
Env* Create();
void Destroy();

}  // namespace env

namespace envbgm {

/** The library's EnvBGM: created, destroyed, read. */
EnvBGM* Create();
void Destroy();
EnvBGM* GetInstance();
/** The mute volume of every voice. */
void SetMuteVolume(f32 vol, f32 fade);

}  // namespace envbgm

namespace wind {

/** The library's Wind: created, destroyed. */
Wind* Create();
void Destroy();

}  // namespace wind

}  // namespace snd
