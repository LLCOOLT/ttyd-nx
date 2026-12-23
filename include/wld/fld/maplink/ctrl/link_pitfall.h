#pragma once

// What the links of the pitfalls (落とし穴, 背景落とし穴) do (RTTI wld::fld::maplink::ctrl::LinkPitfall).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

/** A pit to the map below. */
class LinkPitfall : public CtrlBase {
public:
    ~LinkPitfall() override;
    void entry(LinkNode* link) override;
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
