#pragma once

// A texture file (.bntx) of the world (RTTI wld::res::ResTexture): its fs::BntxFile is opened with the default file memory.

#include "fs/file.h"
#include "wld/res/res.h"

namespace wld {
namespace res {

class ResTexture : public Res {
public:
    ~ResTexture() override;

    const ResType* getType() const override;  // 0x71003fb108
    void load(const char* path) override;
    void loadNow(const char* path) override;
    void unload() override;
    bool isLoaded() const override;

    fs::File* m_File;  // 0x128
};

}  // namespace res
}  // namespace wld
