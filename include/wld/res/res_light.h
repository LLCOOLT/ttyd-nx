#pragma once

// A light setting archive of the world (RTTI wld::res::ResLight): its fs::LightResFile is opened
// with the default file memory.

#include "fs/gfx_file.h"
#include "wld/res/res.h"

namespace wld {
namespace res {

class ResLight : public Res {
public:
    ~ResLight() override;

    const ResType* getType() const override;  // 0x71003fb2d0
    void load(const char* path) override;
    void loadNow(const char* path) override;
    void unload() override;
    bool isLoaded() const override;

    fs::LightResFile* m_File;  // 0x128
};

}  // namespace res
}  // namespace wld
