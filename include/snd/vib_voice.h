#pragma once

// snd::VibVoice: a vibration played like a voice (class name from RTTI). It loads its vibration
// file ("<vibration directory><name>.bnvib.bin") through the manager's file list unless the
// vibration list already has it, and plays it on a vibration player of the game's (its volume,
// pan and pitch become the player's amplitudes and frequency). Only the parts decompiled so far
// are declared.

#include "snd/target_file.h"
#include "snd/voice.h"
#include "types.h"

namespace snd {

namespace data {

// A vibration voice's copy of its data, from snd::Manager::m_VibrationBuffers (0xc4 bytes).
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

// FIXME: a stand-in VibrationList (Find, 0x7100056680) was declared here; that function is
// VibrationGroup::FindVibration (snd/vibration_group.h), and the list is Manager::m_VibrationGroup.

// The frequency ratios of -84 to 84 semitones, by semitone + 84 (the table 0x7100f09730
// points at).
extern const f32 g_SemitoneRatios[169];

// The vibration file the list or the file list holds: a mono one (1) or one with a loop (2).
struct VibrationFile {
    enum Type {
        TYPE_ONE_SHOT = 1,
        TYPE_LOOP = 2,
    };

    // The file's data at `offset`.
    const void* At(s32 offset) const { return reinterpret_cast<const u8*>(this) + offset; }

    s32 m_Type;
    s32 m_DataOffset;
    s32 m_DataSize;
    s32 m_LoopOffset;
    s32 m_LoopSize;
};

// The game's vibration player (snd::IProxy::FreeVibration gives it back). Its slots, as the
// vibration voice calls them; the names of slots 2, 4, 9, 15 and 18, which it does not call, are
// guesses.
class VibrationPlayer {
public:
    virtual ~VibrationPlayer() {}
    virtual void Initialize() = 0;
    virtual void Update() = 0;
    virtual void Finalize() = 0;
    virtual void SetAmplitudeLow(f32 amplitude) = 0;
    virtual void SetAmplitudeHigh(f32 amplitude) = 0;
    virtual void SetPitch(f32 pitch) = 0;
    virtual void SetVibration(const void* data, s32 size, const void* loop, s32 loopSize) = 0;
    virtual void SetLoop(bool loop) = 0;
    virtual void Play() = 0;
    virtual void OnStartDelay() = 0;
    virtual void OnStopDelay() = 0;
    virtual bool IsPlaying() = 0;
    virtual void ToggleMute() = 0;
    virtual bool IsMuted() = 0;
    virtual void Pause() = 0;
    virtual void Resume() = 0;
    virtual bool IsPaused() = 0;
    virtual void Stop() = 0;
};

class VibVoice : public Voice {
public:
    // Plays `vibration` through `slot` for `actor` (0x7100056ba8), or at (x, y, z)
    // (0x7100056ed8). The argument lists are read from the code and not yet checked.
    VibVoice(Manager* owner, Slot* slot, const char* name, const data::VibrationData* vibration,
             data::VibrationInfo* info, const data::VoiceData* data, const char* subName, Actor* actor,
             const PlayParam& param, VoiceBase* parent = nullptr);
    VibVoice(Manager* owner, Slot* slot, const char* name, const data::VibrationData* vibration,
             data::VibrationInfo* info, const data::VoiceData* data, const char* subName,
             f32 x, f32 y, f32 z, const PlayParam& param, VoiceBase* parent = nullptr);
    // (0x710005725c)
    ~VibVoice() override;

    // Takes its parameters from its data and joins its slot (0x7100056718).
    void Setup(f32 volume, f32 delay, const Fade& fade);

    // (0x7100058d94)
    SND_RUNTIME_TYPEINFO(Voice)

    void Release() override;
    void Update() override;
    void ReleaseIfStopped() override;
    void UpdateParam(f32 frames) override;
    f32 GetDistance() const override;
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
    s32 GetDataType() const override;
    s32 GetDataIndex() const override;
    bool UpdateVoice(bool start) override;

    // As Voice's, stopping the player (0x71000573d0, 0x7100057664, 0x7100058234).
    void StopNow();
    void StopRelease(f32 time, bool force);
    void StopFade(const Fade& fade, bool force);
    bool AutoStopOutOfRange();
    // Finds the vibration file in the list or starts loading it (0x7100057fdc), starts the
    // player (0x71000580b8) and counts its delays down (0x7100058100).
    void LoadVibration();
    void StartVibration();
    void UpdateVibration();

    // Its place in its slot's list of vibration voices (Slot::m_VibVoices).
    fnd::LinkNode<VibVoice> m_SlotSubNode;  // 0xa50
    data::VibrationBuffer* m_Buffer;     // 0xa60
    // FIXME: one field under two names.
    union {
        data::VibrationInfo* m_VibInfo;
        const data::VibrationInfo* m_VibrationInfo;
    };  // 0xa68
    // The vibration file loading through the manager's file list.
    Handle m_File;
    const VibrationFile* m_FileData;
    s32 m_FileSize;
    VibrationPlayer* m_Player;
    // Frames until the player's start and stop actions.
    s32 m_StartDelay;
    s32 m_StopDelay;
};
static_assert(sizeof(VibVoice) == 0xaa0, "VibVoice layout");
static_assert(offsetof(VibVoice, m_SlotSubNode) == 0xa50, "VibVoice layout");
static_assert(offsetof(VibVoice, m_Buffer) == 0xa60, "VibVoice layout");

}  // namespace snd
