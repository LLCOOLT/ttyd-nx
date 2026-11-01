#pragma once

// gfx::SceneObjOffscreen (RTTI: `gfx::SceneObjOffscreen : gfx::SceneObj, private gfx::UtilMixin`):
// a scene drawn off screen. Only the parameters are decompiled so far; their names come from the
// property set ("offscreen_scene"), the rest of the members are not mapped yet.

#include "gfx/scene_obj.h"
#include "gfx/util_mixin.h"
#include "nn/util/util_Vector.h"

namespace gfx {

class SceneObjOffscreen : public SceneObj, private UtilMixin {
public:
    // The "offscreen_scene" parameters.
    struct Params {
        // FAKE: a user-provided constructor makes Params non-POD, so its assignment copies only
        // the data size; the original's probably had default member initialisers.
        Params() {}

        nn::util::Vector3fType m_EdgeColor;      // 0x00
        nn::util::Vector3fType m_DirLightColor;  // 0x10
        f32 m_Reflectance;                       // 0x20
        f32 m_Glossiness;                        // 0x24: "glosiness"
        bool m_UsesDetailParam;                  // 0x28
        bool m_EnablesCustomParam;               // 0x29
        f32 m_CustomParamNear;                   // 0x2c
        f32 m_CustomParamFar;                    // 0x30
        u8 pad_34[0x38 - 0x34];
    };

    // The "offscreen_scene" parameters, then applies them (0x7100337664).
    void exchangeParams(ParamArchive& archive) override;

    u8 pad_700[0x8a0 - 0x700];
    Params m_Params;         // 0x8a0
    Params m_AppliedParams;  // 0x8e0: the parameters the scene draws with
};

}  // namespace gfx
