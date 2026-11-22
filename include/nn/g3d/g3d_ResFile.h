#pragma once

// nn::g3d::ResFile from NintendoWare g3d (statically linked into main): a model resource file.
// Only what the game reads is laid out; the names follow the runtime's API.

#include "nn/g3d/g3d_SkeletonObj.h"
#include "types.h"

namespace nn {
namespace g3d {

class ResFile {
public:
    // The file in `ptr`, relocated on first use (0x71001eda14).
    static ResFile* ResCast(void* ptr);

    // The file's name (its characters follow a 16-bit length).
    const char* GetName() const { return m_pName->chars; }
    // The names of the models, or null.
    const ResDic* GetModelDic() const { return m_pModelDic; }

private:
    u8 pad_00[0x20];
    const nn::util::BinString* m_pName;  // 0x20
    void* m_pModelArray;       // 0x28

public:
    // The models, or null.
    void* GetModelArray() const { return m_pModelArray; }

private:
    const ResDic* m_pModelDic;  // 0x30
};

}  // namespace g3d
}  // namespace nn
