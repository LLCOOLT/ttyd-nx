#pragma once

// What the links of the event links (イベント) do (RTTI wld::fld::maplink::ctrl::LinkEvent).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

class LinkEvent : public CtrlBase {
public:
    ~LinkEvent() override;
    void entry(LinkNode* link) override;  // 0x710057a59c
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
