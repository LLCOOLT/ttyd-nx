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

// Heap 1 of the game's memory manager as a memory resource (vtable 0x7100ecade8).
class Memory : public nn::MemoryResource {
public:
    ~Memory() override {}  // deleting destructor 0x71003c10e4

protected:
    void* do_allocate(size_t bytes, size_t alignment) override;              // 0x71003c0b80
    void do_deallocate(void* p, size_t bytes, size_t alignment) override;    // 0x71003c0b94
    bool do_is_equal(const nn::MemoryResource& other) const override;       // 0x71003c0bc0
};

// A file the back end reads from the sound directory (0xc0 bytes; ProxySnd's pool slots are 0xe0).
class TargetFile : public target::File {
public:
    TargetFile(Manager* owner, const char* name, s32 type)
        : target::File(owner, name, type), m_File(nullptr) {}
    ~TargetFile() override;  // 0x71003c0bcc

    void Update() override;     // 0x71003c1160
    void Release() override;    // 0x71003c1164
    void Load() override;       // 0x71003c0c74
    void LoadNow() override;  // 0x71003c0ce4
    bool IsLoaded() override;   // 0x71003c0d54
    void* GetData() override;   // 0x71003c0d64
    u32 GetSize() override;  // 0x71003c0d7c

    fs::File* m_File;  // 0xb0
    Memory m_Memory;   // 0xb8
};
static_assert(sizeof(TargetFile) == 0xc0, "TargetFile layout");
static_assert(offsetof(TargetFile, m_File) == 0xb0, "TargetFile layout");
static_assert(offsetof(TargetFile, m_Memory) == 0xb8, "TargetFile layout");

// An ELF module of the sound data (data/data_snd*.elf), its symbols looked up once it is read.
class TargetElfFile : public target::ElfFile {
public:
    TargetElfFile(Manager* owner, const char* name, s32 type)
        : target::ElfFile(owner, name, type), m_File(nullptr), m_Loader(nullptr) {}
    ~TargetElfFile() override;  // 0x71003c0d94

    void Update() override;     // 0x71003c1200
    void Release() override;    // 0x71003c1204
    void Load() override;       // 0x71003c0e94
    void LoadNow() override;  // 0x71003c0f04
    bool IsLoaded() override;   // 0x71003c0f74
    void* GetData() override;   // 0x71003c0f84
    u32 GetSize() override;  // 0x71003c0f9c
    // The symbol `name`, and the qualified C++ name `name`, of the module; the module is
    // relocated on the first lookup (0x71003c0fb4, 0x71003c104c).
    void* FindSymbol(const char* name) override;
    void* FindFunction(const char* name) override;

    fs::File* m_File;         // 0xb0
    Memory m_Memory;          // 0xb8
    fnd::ElfLoader* m_Loader;  // 0xc0
};
static_assert(sizeof(TargetElfFile) == 0xc8, "TargetElfFile layout");
static_assert(offsetof(TargetElfFile, m_File) == 0xb0, "TargetElfFile layout");
static_assert(offsetof(TargetElfFile, m_Loader) == 0xc0, "TargetElfFile layout");

// The vibration of one controller: a player per motor (left, right) fed from vibration files.
// FAKE: the first fields in a polymorphic base set by its constructor: main stores
// TargetVibration's vtable after them (the base's own vtable store is dead).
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
    // Makes the two players on the motors of controller `npad` (0x71003c128c).
    TargetVibration(Manager* owner, s32 npad);
    ~TargetVibration() override;  // 0x71003c1480

    virtual void Initialize();       // 0x71003c18a0
    // Hands the players the scaled modulation (0x71003c1530).
    virtual void UpdateAmplitude();
    virtual void Finalize();         // 0x71003c18a4
    virtual void SetLeftScale(f32 scale);     // 0x71003c18a8
    virtual void SetRightScale(f32 scale);    // 0x71003c18b0
    virtual void SetFrequencyRate(f32 rate);  // 0x71003c18b8
    // Loads the left and right vibration files (0x71003c160c).
    virtual void Load(const void* left, s32 leftSize, const void* right, s32 rightSize);
    virtual void SetLoop(bool loop);  // 0x71003c1678
    // From the start: both motors, the left one, the right one (0x71003c16b4, 0x71003c1704,
    // 0x71003c1734).
    virtual void Play();
    virtual void PlayLeft();
    virtual void PlayRight();
    virtual bool IsPlaying();  // 0x71003c1764
    // A paused or muted vibration sends no amplitude (0x71003c17a8, 0x71003c17b4, 0x71003c17bc,
    // 0x71003c17c8).
    virtual void Pause();
    virtual void Resume();
    virtual void Mute();
    virtual void Unmute();
    // Both stop both players (0x71003c17d0, 0x71003c1800).
    virtual void Stop();
    virtual void Cancel();
    // Moves both players to `position`, or each to its own (0x71003c1830, 0x71003c1868).
    virtual void SetCurrentPosition(s32 position);
    virtual void SetCurrentPositions(s32 left, s32 right);

    hid::JoyVibration::Player* m_LeftPlayer;   // 0x20
    hid::JoyVibration::Player* m_RightPlayer;  // 0x28
    nn::hid::VibrationModulation m_Modulation;  // 0x30
    bool m_IsPaused;  // 0x40
    bool m_IsMuted;   // 0x41
};
static_assert(sizeof(TargetVibration) == 0x48, "TargetVibration layout");
static_assert(offsetof(TargetVibration, m_LeftPlayer) == 0x20, "TargetVibration layout");
static_assert(offsetof(TargetVibration, m_IsMuted) == 0x41, "TargetVibration layout");

// FIXME: a stand-in TargetFileList (Add 0x710002b328, Remove 0x710002b4b8) was declared here;
// those are FileManager::OpenFile and FileManager::CloseFile (snd/file_manager.h).

}  // namespace snd
