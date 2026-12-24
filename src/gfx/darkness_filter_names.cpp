// Only a table of the darkness filter's event parameter names: nothing reads it. The game has it between
// gfx::OceanClipComponent and gfx::DarknessFilter.

#include <string>

namespace gfx {

namespace {

const std::string s_DarknessEventParamNames[] = {
    "filterShadow0_Progress",
    "filterShadow1_Progress",
    "decalHShadowProgress",
    "decalVShadowProgress",
    "subRenderParamsChange",
};

}  // namespace

}  // namespace gfx
