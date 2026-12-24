#pragma once

// A model file (.bfres) of the world (wld::res::ResModel): its fs::ResFile is opened with the default file
// memory.

#include <stddef.h>

#include "fs/file.h"
#include "wld/res/res.h"

namespace wld {
namespace res {

/** A model with its animations. */
class ResModel : public Res {
public:
    ResModel() : m_File(nullptr) {}
    ~ResModel() override;

    const ResType* getType() const override;
    // FAKE: noinline: the game calls the two, where the compiler would copy them into the callers.
    __attribute__((noinline)) void load(const char* path) override;
    __attribute__((noinline)) void loadNow(const char* path) override;
    void unload() override;
    bool isLoaded() const override;

    fs::File* m_File;  // 0x128
};
static_assert(sizeof(ResModel) == 0x130, "ResModel layout");
static_assert(offsetof(ResModel, m_File) == 0x128, "ResModel layout");

// Kept (possibly original): instantiated in src/wld/res/manager.cpp only (see res.h).
extern template const ResType* GetResType<ResModel>();

}  // namespace res
}  // namespace wld
