#pragma once

// The scene animation resources of NintendoWare g3d (linked into the game): the light animations a light
// archive (fs::LightResFile) holds. Only what the game reads is laid out; the names follow the runtime's
// API.

#include "nn/g3d/g3d_ResUserData.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "types.h"

namespace nn {
namespace g3d {

/**
 * What a light animation evaluates to (0x44 bytes). The game keeps the light's intensity in
 * pos[0].
 */
struct LightAnimResult {
    s32 enable;           // 0x00
    f32 pos[3];           // 0x04
    f32 aim[3];           // 0x10
    f32 distAttn[2];      // 0x1c
    f32 angleAttn[2];     // 0x24
    f32 color[2][3];      // 0x2c
};
static_assert(sizeof(LightAnimResult) == 0x44, "LightAnimResult layout");
static_assert(offsetof(LightAnimResult, color) == 0x2c, "LightAnimResult layout");

/** One light animation of a scene animation (0x58 bytes). */
class ResLightAnim {
public:
    const char* GetName() const { return m_pName->chars; }
    /** The light type: "point" or "spot". */
    const char* GetLightType() const { return m_pLightType->chars; }
    /** The user data called `name`, or null (inlined: the dictionary search). */
    const ResUserData* FindUserData(const char* name) const {
        if (m_pUserDataDic == nullptr) {
            return nullptr;
        }
        int index = m_pUserDataDic->FindIndex(name);
        return index != -1 && m_pUserDataArray != nullptr ? &m_pUserDataArray[index] : nullptr;
    }
    /** The values of the animation at its first frame. */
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
static_assert(sizeof(ResLightAnim) == 0x58, "ResLightAnim layout");
static_assert(offsetof(ResLightAnim, m_CurveCount) == 0x52, "ResLightAnim layout");

/** A camera animation of a scene animation (0x40 bytes) and a fog animation (0x48 bytes). */
class ResCameraAnim {
public:
    u8 pad_00[0x4];
    u8 m_Flag;  // 0x04: as ResLightAnim's
    u8 pad_05[0x3a - 0x5];
    u8 m_CurveCount;  // 0x3a
    u8 pad_3b[0x40 - 0x3b];
};
static_assert(sizeof(ResCameraAnim) == 0x40, "ResCameraAnim layout");
static_assert(offsetof(ResCameraAnim, m_CurveCount) == 0x3a, "ResCameraAnim layout");
class ResFogAnim {
public:
    u8 pad_00[0x4];
    u8 m_Flag;  // 0x04: as ResLightAnim's
    u8 pad_05[0x42 - 0x5];
    u8 m_CurveCount;  // 0x42
    u8 pad_43[0x48 - 0x43];
};
static_assert(sizeof(ResFogAnim) == 0x48, "ResFogAnim layout");
static_assert(offsetof(ResFogAnim, m_CurveCount) == 0x42, "ResFogAnim layout");

/** A scene animation (0x60 bytes): the camera, light and fog animations of one light setting. */
class ResSceneAnim {
public:
    const char* GetName() const { return m_pName->chars; }
    int GetLightAnimCount() const { return m_LightAnimCount; }
    int GetCameraAnimCount() const { return m_CameraAnimCount; }
    const ResCameraAnim* GetCameraAnim(int index) const { return &m_pCameraAnimArray[index]; }
    int GetFogAnimCount() const { return m_FogAnimCount; }
    const ResFogAnim* GetFogAnim(int index) const { return &m_pFogAnimArray[index]; }
    const ResLightAnim* GetLightAnim(int index) const { return &m_pLightAnimArray[index]; }
    /** The names of the light animations. */
    const char* GetLightAnimName(int index) const {
        return m_pLightAnimDic != nullptr ? m_pLightAnimDic->GetKeyString(index) : nullptr;
    }
    /**
     * The light animation of `pScene` called `name`, or null (inlined: the dictionary search). Static:
     * as a method, `this` is known readable and the array is loaded before the index test, which
     * drops main's second compare of the key's length (the SDK's accessor classes are empty types).
     */
    static const ResLightAnim* FindLightAnim(const ResSceneAnim* pScene, const char* name) {
        if (pScene->m_pLightAnimDic == nullptr) {
            return nullptr;
        }
        int index = pScene->m_pLightAnimDic->FindIndex(name);
        return index != -1 ? &pScene->m_pLightAnimArray[index] : nullptr;
    }

    u8 pad_00[0x8];
    const nn::util::BinString* m_pName;  // 0x08
    u8 pad_10[0x18 - 0x10];
    const ResCameraAnim* m_pCameraAnimArray;  // 0x18
    const ResDic* m_pCameraAnimDic;           // 0x20
    const ResLightAnim* m_pLightAnimArray;  // 0x28
    const ResDic* m_pLightAnimDic;          // 0x30
    const ResFogAnim* m_pFogAnimArray;      // 0x38
    const ResDic* m_pFogAnimDic;            // 0x40
    u8 pad_48[0x5a - 0x48];
    u16 m_CameraAnimCount;  // 0x5a
    u16 m_LightAnimCount;   // 0x5c
    u16 m_FogAnimCount;     // 0x5e
};
static_assert(sizeof(ResSceneAnim) == 0x60, "ResSceneAnim layout");
static_assert(offsetof(ResSceneAnim, m_pFogAnimArray) == 0x38, "ResSceneAnim layout");
static_assert(offsetof(ResSceneAnim, m_FogAnimCount) == 0x5e, "ResSceneAnim layout");

}  // namespace g3d
}  // namespace nn
