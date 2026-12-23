#pragma once

// What the links of the pipes (土管, 背景土管) do (RTTI wld::fld::maplink::ctrl::LinkDokan).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

/** A pipe. */
class LinkDokan : public CtrlBase {
public:
    ~LinkDokan() override;
    void entry(LinkNode* link) override;
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
