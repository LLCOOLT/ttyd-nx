#pragma once

// What the links of the background door exits (背景ドアベロ) do (RTTI wld::fld::maplink::ctrl::LinkBeroDoor).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

class LinkBeroDoor : public CtrlBase {
public:
    ~LinkBeroDoor() override;
    void entry(LinkNode* link) override;  // 0x7100aa69d4
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
