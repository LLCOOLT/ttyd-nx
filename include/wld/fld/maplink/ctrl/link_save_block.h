#pragma once

// What the links of the the save link (セーブ) do (RTTI wld::fld::maplink::ctrl::LinkSaveBlock).

#include "script/game.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

class LinkSaveBlock : public CtrlBase {
public:
    ~LinkSaveBlock() override;
    void entry(LinkNode* link) override;  // 0x710057acd4
};

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
