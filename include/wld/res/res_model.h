#pragma once

// A model file (.bfres) of the world (RTTI wld::res::ResModel): its fs::ResFile is opened with the default file memory.

#include "fs/file.h"
#include "wld/res/res.h"

namespace wld {
namespace res {

class ResModel : public Res {
public:
    ~ResModel() override;

    const ResType* getType() const override;  // 0x71003fb070
    void load(const char* path) override;
    void loadNow(const char* path) override;
    void unload() override;
    bool isLoaded() const override;

    fs::File* m_File;  // 0x128
};

}  // namespace res
}  // namespace wld
