#pragma once

// The scene animation resources of NintendoWare g3d (statically linked into main): the light
// animations a light archive (fs::LightResFile) holds. Only what the game reads is laid out; the
// names follow the runtime's API.

#include "nn/g3d/g3d_ResUserData.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "types.h"

namespace nn {
namespace g3d {

// What a light animation evaluates to (0x44 bytes). The game keeps the light's intensity in
// pos[0].
struct LightAnimResult {
    s32 enable;           // 0x00
    f32 pos[3];           // 0x04
    f32 aim[3];           // 0x10
    f32 distAttn[2];      // 0x1c
    f32 angleAttn[2];     // 0x24
    f32 color[2][3];      // 0x2c
};

// One light animation of a scene animation (0x58 bytes).
class ResLightAnim {
public:
    const char* GetName() const { return m_pName->chars; }
    // The light type: "point" or "spot".
    const char* GetLightType() const { return m_pLightType->chars; }
    // The user data called `name`, or null (inlined: the dictionary search).
    const ResUserData* FindUserData(const char* name) const {
        if (m_pUserDataDic == nullptr) {
            return nullptr;
        }
        int index = m_pUserDataDic->FindIndex(name);
        return index != -1 && m_pUserDataArray != nullptr ? &m_pUserDataArray[index] : nullptr;
    }
    // The values of the animation at its first frame (0x71001effc8).
    void Initialize(LightAnimResult* pResult) const;

    u8 pad_00[0x4];
    u8 m_Flag;  // 0x04: bit 0 clear means the animation loops (it gives the builder's flags)
    u8 pad_05[0x8 - 0x5];
    const nn::util::BinString* m_pName;  // 0x08
    u8 pad_10[0x20 - 0x10];
    const ResUserData* m_pUserDataArray;  // 0x20
    const ResDic* m_pUserDataDic;         // 0x28
    const nn::util::BinString* m_pLightType;  // 0x30
    u8 pad_38[0x52 - 0x38];
    u8 m_CurveCount;  // 0x52
    u8 pad_53[0x58 - 0x53];
};

// A scene animation (0x60 bytes): the light animations of one light setting.
class ResSceneAnim {
public:
    const char* GetName() const { return m_pName->chars; }
    int GetLightAnimCount() const { return m_LightAnimCount; }
    const ResLightAnim* GetLightAnim(int index) const { return &m_pLightAnimArray[index]; }
    // The names of the light animations.
    const char* GetLightAnimName(int index) const {
        return m_pLightAnimDic != nullptr ? m_pLightAnimDic->GetKeyString(index) : nullptr;
    }
    // The light animation of `pScene` called `name`, or null (inlined: the dictionary search). Static:
    // as a method, `this` is known readable and the array is loaded before the index test, which
    // drops main's second compare of the key's length (the SDK's accessor classes are empty types).
    static const ResLightAnim* FindLightAnim(const ResSceneAnim* pScene, const char* name) {
        if (pScene->m_pLightAnimDic == nullptr) {
            return nullptr;
        }
        int index = pScene->m_pLightAnimDic->FindIndex(name);
        return index != -1 ? &pScene->m_pLightAnimArray[index] : nullptr;
    }

    u8 pad_00[0x8];
    const nn::util::BinString* m_pName;  // 0x08
    u8 pad_10[0x28 - 0x10];
    const ResLightAnim* m_pLightAnimArray;  // 0x28
    const ResDic* m_pLightAnimDic;          // 0x30
    u8 pad_38[0x5c - 0x38];
    u16 m_LightAnimCount;  // 0x5c
    u8 pad_5e[0x60 - 0x5e];
};

}  // namespace g3d
}  // namespace nn
