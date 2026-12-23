#pragma once

// What the links of the goals (ゴール) do (RTTI wld::fld::maplink::ctrl::LinkGoalBlock).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

/** The goal block. */
class LinkGoalBlock : public CtrlBase {
public:
    ~LinkGoalBlock() override;
    void entry(LinkNode* link) override;
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
