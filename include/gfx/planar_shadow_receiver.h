#pragma once

// gfx::PlanarShadowReceiver (RTTI names). Only the delayed deletion and the parameters are
// decompiled so far; the members are not mapped yet.

#include "gfx/screen_space_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class PlanarShadowReceiver : public ScreenSpaceObj, private UtilMixin {
public:
    // Hands the object to the manager's delayed deletion (0x71009f8118).
    bool destroy() override;
    // The parameters, under the object's name (0x71009f81e0).
    void exchangeParams(ParamArchive& archive) override;
    // Draws the receivers (0x71009f7c14; name from its lambda).
    void drawEx(CommandBuffer& buffer);

    u8 pad_630[0x760 - 0x630];
    bool m_ReceivesShadowOnBackground;  // 0x760: "useReceiveShadowToBackGround"
};

}  // namespace gfx
