#pragma once

// The letters' data (wld::fld::data::s_UIMailData in data_ui.elf): a table that ends with a null
// name. Only what the pause menu's sorts read is mapped.

#include "types.h"

namespace wld {
namespace fld {
namespace data {

struct UIMailData {
    const char* name;
    u32 flags;          // 0x8: UI_MAIL_*
    u8 pad_c[0x18 - 0xc];
    const char* title;  // 0x18: the message of its title
    u8 pad_20[0x38 - 0x20];
};
static_assert(sizeof(UIMailData) == 0x38, "UIMailData layout");

// The kinds of letter the mail list sorts first, in this order; the others come last.
const u32 UI_MAIL_KIND_MASK = 0xf00;
const u32 UI_MAIL_SECOND = 0x4;
const u32 UI_MAIL_THIRD = 0x8;

}  // namespace data
}  // namespace fld
}  // namespace wld
