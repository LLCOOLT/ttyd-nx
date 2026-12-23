#pragma once

// fs::GfxFile: a file whose data the GPU reads (textures, models, shaders). It is ready only after
// _setupTask has registered it with the graphics code on the main thread, and releasing it waits
// until the GPU is done with the frame. Subclasses: fs::BntxFile, fs::ResFile, fs::LightResFile.

#include <stddef.h>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "fs/file.h"
#include "gfx/light_base.h"

namespace gfx {
struct AnimTable;
}  // namespace gfx

namespace fs {

// Every virtual is inline, so the class has no key function and its vtable is linkonce: main emits
// it with gfx::ShaderLibrary (0x7100ebb3a0, after the shared_ptr<gfx::Shader> vtable), the first
// module that keeps it, and fs::Manager::openNow<GfxFile> there stores it with adrp/add.
class GfxFile : public File {
public:
    GfxFile(Manager* manager, const char* name, nn::MemoryResource* memory) : File(manager, name, memory) {}
    ~GfxFile() override {}  // 0x7100234040 (deleting); the complete destructor is File's

    bool _isGpuResource() override { return true; }  // 0x7100234030
    bool _needsSetup() override { return true; }     // 0x7100234038
};

// A texture archive (.bntx).
class BntxFile : public GfxFile {
public:
    // Out of line (bntx_file.cpp): an inline constructor gives every constructing unit an
    // available_externally copy of the vtable, and the destructor then reaches its own vtable
    // through the GOT. Link-time inlining still puts it in fs::Manager::open.
    BntxFile(Manager* manager, const char* name, nn::MemoryResource* memory);
    ~BntxFile() override;  // 0x7100233e94
    // Registers the textures with the graphics code (0x7100233fc0).
    void _setupTask() override;
};

// A model archive (.bfres). Its setup (0x7100237a34) loads the ELF modules embedded in the
// archive's external files. The members are not mapped yet; only the constructor is seen here.
class ResFile : public GfxFile {
public:
    // Out of line for the vtable (see BntxFile).
    ResFile(Manager* manager, const char* name, nn::MemoryResource* memory);
    ~ResFile() override;  // 0x710023779c
    void _setupTask() override;  // 0x7100237a34

    struct BlockTable;

    // A count at 0x8 and an array of blocks at 0x10, all freed with it.
    BlockTable* m_Blocks;  // 0x3d8
    gfx::AnimTable* m_AnimTable;  // 0x3e0: the archive's animations by name
    // The ELF modules among the external files (fs::Elf, by name); a node's value is freed at 0x38.
    std::map<std::string, void*> m_EmbeddedFiles;  // 0x3e8
};
static_assert(offsetof(ResFile, m_Blocks) == 0x3d8, "ResFile layout");
static_assert(offsetof(ResFile, m_EmbeddedFiles) == 0x3e8, "ResFile layout");

// One slot per model of the archive, filled when the models are created (gfx::GobjFile's
// constructor reads the archive from it).
struct ResFile::BlockTable {
    ResFile* m_File;  // 0x00
    s32 m_Count;      // 0x08
    void** m_Blocks;  // 0x10
};
static_assert(sizeof(ResFile::BlockTable) == 0x18, "ResFile::BlockTable layout");
static_assert(offsetof(ResFile::BlockTable, m_Blocks) == 0x10, "ResFile::BlockTable layout");

// A light setting archive (.bfres of scene animations): the default lights, read from the
// "LightParams" user data of its first scene animation's light animations, the scene animations
// found by the CRC-32 of their names, and each scene animation's "Enable" flags, all built by its
// setup (0x7100394aa4).
class LightResFile : public GfxFile {
public:
    // One light: the CRC-32 of its name and its settings.
    struct Light {
        // Not trivial: m_Lights moves its elements one at a time when it grows (0x7100395470).
        ~Light() {}

        u32 m_NameHash;  // 0x00
        u8 pad_04[0x10 - 0x04];
        gfx::LightInfo m_Info;  // 0x10
    };

    // Out of line for the vtable (see BntxFile).
    LightResFile(Manager* manager, const char* name, nn::MemoryResource* memory);
    ~LightResFile() override;  // 0x71003947b8
    // Registers the archive, then builds the lights and the tables (0x7100394aa4).
    void _setupTask() override;

    // The index of the scene animation whose name has the CRC-32 `hash`, or -1 (0x7100394994).
    s32 findAnimIndex(u32 hash) const;

    std::vector<Light> m_Lights;  // 0x3d8
    // The index of each scene animation, by the CRC-32 of its name.
    std::unordered_map<u32, s32> m_LightIndices;  // 0x3f0
    // The "Enable" user data of each light animation (1 without one), per scene animation.
    std::vector<std::vector<s32> > m_IndexTables;  // 0x418
    // The archive's first external file and its data (null when the file is empty).
    void* m_ExternalFile;  // 0x430
    void* m_ExternalData;  // 0x438
};
static_assert(sizeof(LightResFile) == 0x440, "LightResFile layout");
static_assert(offsetof(LightResFile, m_Lights) == 0x3d8, "LightResFile layout");
static_assert(offsetof(LightResFile, m_ExternalData) == 0x438, "LightResFile layout");
static_assert(sizeof(LightResFile::Light) == 0x130, "LightResFile::Light layout");
static_assert(offsetof(LightResFile::Light, m_Info) == 0x10, "LightResFile::Light layout");

}  // namespace fs
