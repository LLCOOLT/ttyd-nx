#pragma once

// What the links of the walk-through exits (ベロ, 背景ベロ) do (RTTI wld::fld::maplink::ctrl::LinkBero).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

/** A way out at the map's edge. */
class LinkBero : public CtrlBase {
public:
    ~LinkBero() override;
    void entry(LinkNode* link) override;
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
