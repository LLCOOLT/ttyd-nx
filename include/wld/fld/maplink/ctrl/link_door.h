#pragma once

// What the links of the doors (ドア) do (RTTI wld::fld::maplink::ctrl::LinkDoor).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

/** A door. */
class LinkDoor : public CtrlBase {
public:
    ~LinkDoor() override;
    void entry(LinkNode* link) override;
    void setupEnter(as::ContextHandle context, LinkNode* link) override;
    void setupExit(as::ContextHandle context, LinkNode* link) override;
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
