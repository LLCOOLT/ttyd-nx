#pragma once

// What the links of the background door exits (背景ドアベロ) do (RTTI wld::fld::maplink::ctrl::LinkBeroDoor).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

/** A way out at the map's edge that is opened like a door. */
class LinkBeroDoor : public CtrlBase {
public:
    ~LinkBeroDoor() override;
    void entry(LinkNode* link) override;
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
