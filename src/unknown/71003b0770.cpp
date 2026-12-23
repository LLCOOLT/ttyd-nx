// A unit between gfx::OceanClipComponent and gfx::DarknessFilter of which only a table of the darkness
// filter's event parameter names remains: nothing reads it, so only its static initializer and
// destructor are left.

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
