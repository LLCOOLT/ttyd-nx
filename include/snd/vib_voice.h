#pragma once

// snd::VibVoice: a vibration played like a voice (class name from RTTI). It loads its vibration
// file ("<vibration directory><name>.bnvib.bin") through the manager's file list unless the
// vibration list already has it, and plays it on a vibration player of the game's (its volume,
// pan and pitch become the player's amplitudes and frequency).

#include "snd/target_file.h"
#include "snd/voice.h"
#include "types.h"

namespace snd {

namespace data {

/** A vibration voice's copy of its data, from snd::Manager::m_VibrationBuffers (0xc4 bytes). */
class VibrationBuffer {
public:
    char m_Name[0x40];
    // The vibration file's name (empty: the voice plays nothing).
    char m_FileName[0x40];
    u8 pad_80[0xc0 - 0x80];
    s32 m_Value;
};
static_assert(sizeof(VibrationBuffer) == 0xc4, "VibrationBuffer layout");

// data::VibrationInfo (which table a vibration entry came from and its index there) is in
// snd/data/data.h.

}  // namespace data

struct VibrationFile;

// The frequency ratios of -84 to 84 semitones, by semitone + 84.
extern const f32 g_SemitoneRatios[169];

/** A vibration file: one stream for both motors, or one for each. */
struct VibrationFile {
    enum Type {
        TYPE_MONO = 1,
        TYPE_STEREO = 2,
    };

    /** The file's data at `offset`. */
    const void* At(s32 offset) const { return reinterpret_cast<const u8*>(this) + offset; }

    s32 m_Type;
    // Where the data of the left motor (or of both) and of the right one is, from the start of the file.
    s32 m_LeftOffset;
    s32 m_LeftSize;
    s32 m_RightOffset;
    s32 m_RightSize;
};

class VibVoice : public Voice {
public:
    /**
     * Plays `vibration` through `slot` for `actor`, or at (x, y, z). The argument lists are read
     * from the code and not yet checked.
     */
    VibVoice(Manager* owner, Slot* slot, const char* name, const data::VibrationData* vibration,
             data::VibrationInfo* info, const data::VoiceData* data, const data::VoiceBuffer* sub, Actor* actor,
             const PlayParam& param, VoiceBase* parent = nullptr);
    VibVoice(Manager* owner, Slot* slot, const char* name, const data::VibrationData* vibration,
             data::VibrationInfo* info, const data::VoiceData* data, const data::VoiceBuffer* sub,
             f32 x, f32 y, f32 z, const PlayParam& param, VoiceBase* parent = nullptr);
    ~VibVoice() override;

    /** Takes its parameters from its data and joins its slot. */
    void Setup(f32 volume, f32 delay, const Fade& fade);

    SND_RUNTIME_TYPEINFO(Voice)

    void Release() override;
    void Update() override;
    void ReleaseIfStopped() override;
    void UpdateParam(f32 frames) override;
    f32 GetMaxDistance() const override;
    void StopFrom(Fade fade, Actor* actor, bool force) override;
    void Stop(Fade fade, bool force) override;
    void KillFrom(Actor* actor) override;
    void Kill() override;
    void MuteFrom(f32 fade, Actor* actor) override;
    void Mute(f32 fade, bool force) override;
    void ResumeMuteFrom(f32 fade, Actor* actor) override;
    void ResumeMute(f32 fade) override;
    void PauseFrom(f32 fade, Actor* actor) override;
    void Pause(f32 fade, bool force) override;
    void ResumePauseFrom(f32 fade, Actor* actor) override;
    void ResumePause(f32 fade) override;
    void Pause2From(f32 fade, Actor* actor) override;
    void Pause2(f32 fade, bool force) override;
    void ResumePause2From(f32 fade, Actor* actor) override;
    void ResumePause2(f32 fade) override;
    bool IsActiveFrom(Actor* actor) override;
    bool IsActive() override;
    bool IsMuted() const override;
    bool IsPaused() const override;
    f32 CalcVolume() const override;
    f32 CalcPan() const override;
    f32 CalcPitch() const override;
    bool IsSlotActive() override;
    s32 GetDataNumber() const override;
    s32 GetDataGroupIndex() const override;
    bool UpdateVoice(bool start) override;

    /** As Voice's, stopping the player. */
    void StopNow();
    void StopRelease(f32 time, bool force);
    void StopFade(const Fade& fade, bool force);
    bool AutoStopOutOfRange();
    /**
     * Finds the vibration file in the list or starts loading it, starts the player and counts its
     * delays down.
     */
    void LoadVibration();
    void StartVibration();
    void UpdateVibration();

    // Its place in its slot's list of vibration voices (Slot::m_VibVoices).
    fnd::LinkNode<VibVoice> m_SlotSubNode;  // 0xa50
    data::VibrationBuffer* m_Buffer;     // 0xa60
    data::VibrationInfo* m_VibInfo;  // 0xa68
    // The vibration file loading through the manager's file list.
    Handle m_File;
    const VibrationFile* m_FileData;
    s32 m_FileSize;
    TargetVibration* m_Player;
    // Frames until the player's start and stop actions.
    s32 m_LeftDelay;
    s32 m_RightDelay;
};
static_assert(sizeof(VibVoice) == 0xaa0, "VibVoice layout");
static_assert(offsetof(VibVoice, m_SlotSubNode) == 0xa50, "VibVoice layout");
static_assert(offsetof(VibVoice, m_Buffer) == 0xa60, "VibVoice layout");

}  // namespace snd
