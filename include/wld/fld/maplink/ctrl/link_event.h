#pragma once

// What the links of the event links (イベント) do (RTTI wld::fld::maplink::ctrl::LinkEvent).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

/** A link that only events use. */
class LinkEvent : public CtrlBase {
public:
    ~LinkEvent() override;
    void entry(LinkNode* link) override;
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
