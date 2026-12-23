#pragma once

// A light setting archive of the world (RTTI wld::res::ResLight): its fs::LightResFile is opened
// with the default file memory.

#include <stddef.h>

#include "fs/gfx_file.h"
#include "wld/res/res.h"

namespace wld {
namespace res {

class ResLight : public Res {
public:
    ResLight() : m_File(nullptr) {}
    ~ResLight() override;

    const ResType* getType() const override;  // 0x71003fb2d0
    // FAKE: noinline (main calls it from Manager::load<ResLight>): otherwise ThinLTO imports the
    // small body into the units that load lights, fs::Manager::open<LightResFile> is exported with
    // it and stays a call here.
    __attribute__((noinline)) void load(const char* path) override;
    // FAKE: noinline (main calls it from Manager::loadNow<ResLight>; see load).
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
