#pragma once

// What the links of the walk-through exits (ベロ, 背景ベロ) do (RTTI wld::fld::maplink::ctrl::LinkBero).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

class LinkBero : public CtrlBase {
public:
    ~LinkBero() override;
    void entry(LinkNode* link) override;  // 0x71005798d0
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
