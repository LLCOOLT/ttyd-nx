#pragma once

// The user data of NintendoWare g3d resources (linked into the game).

#include "nn/g3d/g3d_SkeletonObj.h"
#include "types.h"

namespace nn {
namespace g3d {

/** A user data entry of a resource (0x40 bytes): a named array of values. */
class ResUserData {
public:
    enum Type {
        Type_Int = 0,
        Type_Float = 1,
        Type_String = 2,
    };

    int GetCount() const { return m_Count; }
    Type GetType() const { return static_cast<Type>(m_Type); }
    const float* GetFloat() const { return static_cast<const float*>(m_pData); }
    const s32* GetInt() const { return static_cast<const s32*>(m_pData); }
    /** The strings of a string entry (type 2), each a length-prefixed name. */
    const nn::util::BinString* const* GetString() const {
        return static_cast<const nn::util::BinString* const*>(m_pData);
    }

private:
    u8 pad_0[0x8];
    const void* m_pData;  // 0x08
    s32 m_Count;          // 0x10
    u8 m_Type;            // 0x14
    u8 pad_15[0x40 - 0x15];
};
static_assert(sizeof(ResUserData) == 0x40, "ResUserData layout");

inline const ResUserData* ResBone::GetUserData(int index) const {
    return &m_pUserDataArray[index];
}

}  // namespace g3d
}  // namespace nn
