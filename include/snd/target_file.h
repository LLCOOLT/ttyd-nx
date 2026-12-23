#pragma once

// The game's back-end classes for the sound library: snd::TargetFile and snd::TargetElfFile
// (file access through the game's file system, derived from snd::target::File and ElfFile),
// snd::Memory (the memory the file system loads their data into) and snd::TargetVibration
// (controller vibration). Class names come from the RTTI; members are named after what the code
// does (NAME_PROVENANCE.md).

#include "hid/joy_vibration.h"
#include "nn/hid/hid_Vibration.h"
#include "nn/nn_MemoryResource.h"
#include "snd/handle_ptr.h"
#include "snd/target/file.h"
#include "types.h"

namespace fs {
class File;
}

namespace snd {

class Manager;

namespace fnd {
class ElfLoader;
}

/** Heap 1 of the game's memory manager as a memory resource. */
class Memory : public nn::MemoryResource {
public:
    ~Memory() override {}

protected:
    void* do_allocate(size_t bytes, size_t alignment) override;
    void do_deallocate(void* p, size_t bytes, size_t alignment) override;
    bool do_is_equal(const nn::MemoryResource& other) const override;
};

/** A file the back end reads from the sound directory (0xc0 bytes; ProxySnd's pool slots are 0xe0). */
class TargetFile : public target::File {
public:
    TargetFile(Manager* owner, const char* name, s32 type)
        : target::File(owner, name, type), m_File(nullptr) {}
    ~TargetFile() override;

    void Update() override;
    void Release() override;
    void Load() override;
    void LoadNow() override;
    bool IsLoaded() override;
    void* GetData() override;
    u32 GetSize() override;

    fs::File* m_File;  // 0xb0
    Memory m_Memory;   // 0xb8
};
static_assert(sizeof(TargetFile) == 0xc0, "TargetFile layout");
static_assert(offsetof(TargetFile, m_File) == 0xb0, "TargetFile layout");
static_assert(offsetof(TargetFile, m_Memory) == 0xb8, "TargetFile layout");

/** An ELF module of the sound data (data/data_snd*.elf), its symbols looked up once it is read. */
class TargetElfFile : public target::ElfFile {
public:
    TargetElfFile(Manager* owner, const char* name, s32 type)
        : target::ElfFile(owner, name, type), m_File(nullptr), m_Loader(nullptr) {}
    ~TargetElfFile() override;

    void Update() override;
    void Release() override;
    void Load() override;
    void LoadNow() override;
    bool IsLoaded() override;
    void* GetData() override;
    u32 GetSize() override;
    /**
     * The symbol `name`, and the qualified C++ name `name`, of the module; the module is relocated
     * on the first lookup.
     */
    void* FindSymbol(const char* name) override;
    void* FindFunction(const char* name) override;

    fs::File* m_File;         // 0xb0
    Memory m_Memory;          // 0xb8
    fnd::ElfLoader* m_Loader;  // 0xc0
};
static_assert(sizeof(TargetElfFile) == 0xc8, "TargetElfFile layout");
static_assert(offsetof(TargetElfFile, m_File) == 0xb0, "TargetElfFile layout");
static_assert(offsetof(TargetElfFile, m_Loader) == 0xc0, "TargetElfFile layout");

/** The vibration of one controller: a player per motor (left, right) fed from vibration files. */
// FAKE: the first fields are in a polymorphic base set by its constructor, so that they are stored
// before TargetVibration's vtable.
class TargetVibrationBase {
public:
    TargetVibrationBase(Manager* owner, s32 npad)
        : m_Owner(owner), m_LeftScale(1.0f), m_RightScale(1.0f), m_FrequencyRate(0.0f), m_Npad(npad) {}
    virtual ~TargetVibrationBase() {}

    Manager* m_Owner;      // 0x08
    f32 m_LeftScale;       // 0x10
    f32 m_RightScale;      // 0x14
    f32 m_FrequencyRate;   // 0x18
    s32 m_Npad;            // 0x1c
};
static_assert(sizeof(TargetVibrationBase) == 0x20, "TargetVibrationBase layout");
static_assert(offsetof(TargetVibrationBase, m_Npad) == 0x1c, "TargetVibrationBase layout");

class TargetVibration : public TargetVibrationBase {
public:
    /** Makes the two players on the motors of controller `npad`. */
    TargetVibration(Manager* owner, s32 npad);
    ~TargetVibration() override;

    virtual void Initialize();
    /** Hands the players the scaled modulation. */
    virtual void UpdateAmplitude();
    virtual void Finalize();
    virtual void SetLeftScale(f32 scale);
    virtual void SetRightScale(f32 scale);
    virtual void SetFrequencyRate(f32 rate);
    /** Loads the left and right vibration files. */
    virtual void Load(const void* left, s32 leftSize, const void* right, s32 rightSize);
    virtual void SetLoop(bool loop);
    /** From the start: both motors, the left one, the right one. */
    virtual void Play();
    virtual void PlayLeft();
    virtual void PlayRight();
    virtual bool IsPlaying();
    /** A paused or muted vibration sends no amplitude. */
    virtual void Mute();
    virtual void Unmute();
    virtual void Pause();
    virtual void Resume();
    /** Both stop both players. */
    virtual void Stop();
    virtual void Cancel();
    /** Moves both players to `position`, or each to its own. */
    virtual void SetCurrentPosition(s32 position);
    virtual void SetCurrentPositions(s32 left, s32 right);

    hid::JoyVibration::Player* m_LeftPlayer;   // 0x20
    hid::JoyVibration::Player* m_RightPlayer;  // 0x28
    nn::hid::VibrationModulation m_Modulation;  // 0x30
    bool m_IsMuted;  // 0x40
    bool m_IsPaused;   // 0x41
};
static_assert(sizeof(TargetVibration) == 0x48, "TargetVibration layout");
static_assert(offsetof(TargetVibration, m_LeftPlayer) == 0x20, "TargetVibration layout");
static_assert(offsetof(TargetVibration, m_IsPaused) == 0x41, "TargetVibration layout");

}  // namespace snd
