#pragma once

// A light setting archive of the world (wld::res::ResLight): its fs::LightResFile is opened with the default
// file memory.

#include <stddef.h>

#include "fs/gfx_file.h"
#include "wld/res/res.h"

namespace wld {
namespace res {

/** The light settings of a map or map object. */
class ResLight : public Res {
public:
    ResLight() : m_File(nullptr) {}
    ~ResLight() override;

    const ResType* getType() const override;
    // FAKE: noinline: the game calls the two, where the compiler would copy them into the callers.
    __attribute__((noinline)) void load(const char* path) override;
    __attribute__((noinline)) void loadNow(const char* path) override;
    void unload() override;
    bool isLoaded() const override;

    fs::LightResFile* m_File;  // 0x128
};
static_assert(sizeof(ResLight) == 0x130, "ResLight layout");
static_assert(offsetof(ResLight, m_File) == 0x128, "ResLight layout");

// Kept (possibly original): instantiated in src/wld/res/manager.cpp only (see res.h).
extern template const ResType* GetResType<ResLight>();

}  // namespace res
}  // namespace wld
