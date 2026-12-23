#pragma once

// A file of the world kept whole, without parsing (RTTI wld::res::ResFile): its plain fs::File is opened with the default file memory.

#include <stddef.h>

#include "fs/file.h"
#include "wld/res/res.h"

namespace wld {
namespace res {

class ResFile : public Res {
public:
    ResFile() : m_File(nullptr) {}
    ~ResFile() override;

    const ResType* getType() const override;  // 0x71003fafd8
    // FAKE: noinline (main calls these from Manager::load/loadNow<ResFile>; see res_light.h).
    __attribute__((noinline)) void load(const char* path) override;
    __attribute__((noinline)) void loadNow(const char* path) override;
    void unload() override;
    bool isLoaded() const override;

    fs::File* m_File;  // 0x128
};
static_assert(sizeof(ResFile) == 0x130, "ResFile layout");
static_assert(offsetof(ResFile, m_File) == 0x128, "ResFile layout");

// Kept (possibly original): instantiated in src/wld/res/manager.cpp only (see res.h).
extern template const ResType* GetResType<ResFile>();

}  // namespace res
}  // namespace wld
