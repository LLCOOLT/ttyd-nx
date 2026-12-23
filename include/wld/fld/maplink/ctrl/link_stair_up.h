#pragma once

// What the links of the stairs up (階段：上り) do (RTTI wld::fld::maplink::ctrl::LinkStairUp).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

/** Stairs up. */
class LinkStairUp : public CtrlBase {
public:
    ~LinkStairUp() override;
    void entry(LinkNode* link) override;
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
