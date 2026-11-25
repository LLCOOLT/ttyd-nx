#pragma once

// fs::GfxFile: a file whose data the GPU reads (textures, models, shaders). It is ready only after
// _setupTask has registered it with the graphics code on the main thread, and releasing it waits
// until the GPU is done with the frame. Subclasses: fs::BntxFile, fs::ResFile, fs::LightResFile.

#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "fs/file.h"

namespace fs {

class GfxFile : public File {
public:
    GfxFile(Manager* manager, const char* name, nn::MemoryResource* memory) : File(manager, name, memory) {}
    ~GfxFile() override;  // 0x7100234040 (deleting); the complete destructor is File's

    bool _isGpuResource() override;  // 0x7100234030
    bool _needsSetup() override;     // 0x7100234038
};

// A texture archive (.bntx).
class BntxFile : public GfxFile {
public:
    BntxFile(Manager* manager, const char* name, nn::MemoryResource* memory) : GfxFile(manager, name, memory) {}
    ~BntxFile() override;  // 0x7100233e94
};

// A model archive (.bfres). Its setup (0x7100237a34) loads the ELF modules embedded in the
// archive's external files. The members are not mapped yet; only the constructor is seen here.
class ResFile : public GfxFile {
public:
    ResFile(Manager* manager, const char* name, nn::MemoryResource* memory)
        : GfxFile(manager, name, memory), m_Blocks(nullptr), m_Bindings(nullptr) {}
    ~ResFile() override;  // 0x710023779c

    // A count at 0x8 and an array of blocks at 0x10, all freed with it.
    void* m_Blocks;  // 0x3d8
    void* m_Bindings;  // 0x3e0
    // A node's value is freed at 0x38.
    std::map<std::string, void*> m_EmbeddedFiles;  // 0x3e8
};

// A light setting archive (.bfres of lights): its lights, found by the hash of their names, and
// per-group index tables built by its setup (0x7100394aa4). Only the constructor is seen here.
class LightResFile : public GfxFile {
public:
    // One light. Not mapped yet.
    struct Light {
        u8 pad_0[0x130];
    };

    LightResFile(Manager* manager, const char* name, nn::MemoryResource* memory)
        : GfxFile(manager, name, memory), m_ExternalFile(nullptr), m_ExternalData(nullptr) {}
    ~LightResFile() override;  // 0x71003947b8

    std::vector<Light> m_Lights;  // 0x3d8
    // The index in m_Lights of each light's name hash (0x7100394994).
    std::unordered_map<u32, s32> m_LightIndices;  // 0x3f0
    // One table of u32 values for each of the archive's groups.
    std::vector<std::vector<u32> > m_IndexTables;  // 0x418
    // The archive's first external file and its data (null when the file is empty).
    void* m_ExternalFile;  // 0x430
    void* m_ExternalData;  // 0x438
};

}  // namespace fs
