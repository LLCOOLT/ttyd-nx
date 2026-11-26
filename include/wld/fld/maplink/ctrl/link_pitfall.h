#pragma once

// What the links of the pitfalls (落とし穴, 背景落とし穴) do (RTTI wld::fld::maplink::ctrl::LinkPitfall).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

class LinkPitfall : public CtrlBase {
public:
    ~LinkPitfall() override;
    void entry(LinkNode* link) override;  // 0x710057a984
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
