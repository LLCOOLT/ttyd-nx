#pragma once

// A texture file (.bntx) of the world (wld::res::ResTexture): its fs::BntxFile is opened with the default
// file memory.

#include <stddef.h>

#include "fs/file.h"
#include "wld/res/res.h"

namespace wld {
namespace res {

/** An archive of textures. */
class ResTexture : public Res {
public:
    ResTexture() : m_File(nullptr) {}
    ~ResTexture() override;

    const ResType* getType() const override;
    // FAKE: noinline: the game calls the two, where the compiler would copy them into the callers.
    __attribute__((noinline)) void load(const char* path) override;
    __attribute__((noinline)) void loadNow(const char* path) override;
    void unload() override;
    bool isLoaded() const override;

    fs::File* m_File;  // 0x128
};
static_assert(sizeof(ResTexture) == 0x130, "ResTexture layout");
static_assert(offsetof(ResTexture, m_File) == 0x128, "ResTexture layout");

// Kept (possibly original): instantiated in src/wld/res/manager.cpp only (see res.h).
extern template const ResType* GetResType<ResTexture>();

}  // namespace res
}  // namespace wld
