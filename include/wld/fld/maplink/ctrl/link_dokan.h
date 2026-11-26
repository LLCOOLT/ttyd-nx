#pragma once

// What the links of the pipes (土管, 背景土管) do (RTTI wld::fld::maplink::ctrl::LinkDokan).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

class LinkDokan : public CtrlBase {
public:
    ~LinkDokan() override;
    void entry(LinkNode* link) override;  // 0x7100579c20
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
