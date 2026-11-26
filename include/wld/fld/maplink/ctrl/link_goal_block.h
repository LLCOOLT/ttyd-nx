#pragma once

// What the links of the goals (ゴール) do (RTTI wld::fld::maplink::ctrl::LinkGoalBlock).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

class LinkGoalBlock : public CtrlBase {
public:
    ~LinkGoalBlock() override;
    void entry(LinkNode* link) override;  // 0x710057a5dc
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
