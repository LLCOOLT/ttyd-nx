#pragma once

// A file of the world kept whole, without parsing (RTTI wld::res::ResFile): its plain fs::File is opened with the default file memory.

#include "fs/file.h"
#include "wld/res/res.h"

namespace wld {
namespace res {

class ResFile : public Res {
public:
    ~ResFile() override;

    const ResType* getType() const override;  // 0x71003fafd8
    void load(const char* path) override;
    void loadNow(const char* path) override;
    void unload() override;
    bool isLoaded() const override;

    fs::File* m_File;  // 0x128
};

}  // namespace res
}  // namespace wld
