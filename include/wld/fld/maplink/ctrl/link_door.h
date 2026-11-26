#pragma once

// What the links of the doors (ドア) do (RTTI wld::fld::maplink::ctrl::LinkDoor).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

class LinkDoor : public CtrlBase {
public:
    ~LinkDoor() override;
    void entry(LinkNode* link) override;  // 0x710057a0a0
    void setupEnter(as::ContextHandle context, LinkNode* link) override;  // 0x710057a358
    void setupExit(as::ContextHandle context, LinkNode* link) override;   // 0x710057a400
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
