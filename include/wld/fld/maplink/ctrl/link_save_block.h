#pragma once

// What the links of the the save link (セーブ) do (RTTI wld::fld::maplink::ctrl::LinkSaveBlock).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

/** The place a loaded game starts at. */
class LinkSaveBlock : public CtrlBase {
public:
    ~LinkSaveBlock() override;
    void entry(LinkNode* link) override;
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
