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
    u8 pad_c[0x10 - 0xc];
    const char* subject;  // 0x10: the message the mail list and the open letter show as its title
    // 0x18: the message of its title, the sorts' key; the mail list and the open letter show it
    // as the sender's name.
    const char* title;
    const char* body;   // 0x20: the message of the letter, and its second part or null
    const char* body2;  // 0x28
    s32 image;          // 0x30: the frame of the letter's picture, -1 for none
    s32 imageHeight;    // 0x34: the height the picture adds to the letter

};
static_assert(sizeof(UIMailData) == 0x38, "UIMailData layout");

// The kinds of letter the mail list sorts first, in this order; the others come last.
const u32 UI_MAIL_KIND_MASK = 0xf00;
const u32 UI_MAIL_SECOND = 0x4;
const u32 UI_MAIL_THIRD = 0x8;
// The letter is from Peach, from the mystery sender (stage 3), and the completion letters
// (all, the tattle log's, the badges', the recipes').
const u32 UI_MAIL_PEACH = 0x1;
const u32 UI_MAIL_NAZO = 0x8;
const u32 UI_MAIL_COMP_ENEMY = 0x100;
const u32 UI_MAIL_COMP_BADGE = 0x200;
const u32 UI_MAIL_COMP_COOK = 0x400;
const u32 UI_MAIL_COMP_ALL = 0x800;

}  // namespace data
}  // namespace fld
}  // namespace wld
