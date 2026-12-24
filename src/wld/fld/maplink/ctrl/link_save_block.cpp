// The links of the save blocks (セーブ), wld::fld::maplink::ctrl::LinkSaveBlock. They set nothing up: the block has a
// case of its own.

#include "wld/fld/maplink/ctrl/link_save_block.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

void LinkSaveBlock::entry(LinkNode* link) {}

LinkSaveBlock::~LinkSaveBlock() {}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
