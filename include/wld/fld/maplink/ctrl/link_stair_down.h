#pragma once

// What the links of the stairs down (階段：下り) do (RTTI wld::fld::maplink::ctrl::LinkStairDown).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

/** Stairs down. */
class LinkStairDown : public CtrlBase {
public:
    ~LinkStairDown() override;
    void entry(LinkNode* link) override;
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
