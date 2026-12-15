#pragma once

// The shadow render object wld::GfxObj keeps at 0x218. Nothing in main creates one: the pointer
// stays null, but GfxObj::_refreshScene and loadSettings (through _refreshShadowVolume) still
// hand it the scene camera and the box its casters are gathered in. The class and member names
// are invented (NAME_PROVENANCE.md); only what those callers touch is mapped.

#include <functional>
#include <vector>

#include "gfx/render_obj.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

class Camera;

class CastBoxShadowObj : public RenderObj {
public:
    // One cascade of the shadow (0x220 bytes).
    struct Cascade {
        u8 pad_000[0x1c8];
        // The cascade's casters are gathered (_refreshShadowVolume clears it so the new box is
        // used).
        bool m_IsValid;  // 0x1c8
        u8 pad_1c9[0x220 - 0x1c9];
    };

    // Sets the cast box getter (only inlined copies exist; provisional name).
    void setGetCastBox(const std::function<bool(nn::util::Vector3f&, nn::util::Vector3f&)>& getCastBox) {
        m_GetCastBox = getCastBox;
    }

    std::vector<Cascade> m_Cascades;  // 0x598
    Camera* m_Camera;                 // 0x5b0: the scene's (GfxObj::_refreshScene)
    u8 pad_5b8[0x980 - 0x5b8];
    // The box the casters are gathered in, false when there is none.
    std::function<bool(nn::util::Vector3f&, nn::util::Vector3f&)> m_GetCastBox;  // 0x980
};
static_assert(sizeof(CastBoxShadowObj::Cascade) == 0x220, "CastBoxShadowObj::Cascade layout");
static_assert(offsetof(CastBoxShadowObj, m_Cascades) == 0x598, "CastBoxShadowObj layout");
static_assert(offsetof(CastBoxShadowObj, m_Camera) == 0x5b0, "CastBoxShadowObj layout");
static_assert(offsetof(CastBoxShadowObj, m_GetCastBox) == 0x980, "CastBoxShadowObj layout");

}  // namespace gfx
