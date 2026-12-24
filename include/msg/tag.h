#pragma once

// The tags inside the message texts. A tag is LMS_CHAR_TAG, its group, its type, the size of its parameters in bytes
// and the parameters; LMS_CHAR_TAG_END, the group and the type end the stretch that some tags open (msg/lms.h). The
// names of the groups and types are not in the game: they say what the code does with each tag.

#include "types.h"

namespace msg {

/** The tag groups. */
const u16 TAG_GROUP_SYSTEM = 0;
const u16 TAG_GROUP_CONTROL = 1;
const u16 TAG_GROUP_ALIGN = 2;
const u16 TAG_GROUP_VALUE = 3;    // values put into the text, and the look of the letters
const u16 TAG_GROUP_LINE = 4;     // ExpandText writes TAG_LINE_START at the start of each line of an aligned text
const u16 TAG_GROUP_GRAMMAR = 6;  // the articles and the gender of names
const u16 TAG_GROUP_NUMBER = 7;   // the first number, and the words that agree with it

/** TAG_GROUP_SYSTEM. */
const u16 TAG_RUBY = 0;
const u16 TAG_FONT = 1;
const u16 TAG_SIZE = 2;  // in percent
const u16 TAG_COLOR = 3;
const u16 TAG_PAGE_BREAK = 4;

/** TAG_GROUP_CONTROL: carried out as the text is printed (Message::statePrint) or its choices are read. */
const u16 TAG_WAIT = 0;             // milliseconds
const u16 TAG_STOP = 1;             // the text stops until the script goes on with it
const u16 TAG_CALLBACK = 2;         // calls the message's callback with a number
const u16 TAG_SPEED = 3;            // milliseconds a letter, 0 for the whole text at once
const u16 TAG_SELECT = 4;           // opens a selection
const u16 TAG_KEY = 5;              // waits for the key
const u16 TAG_MOTION = 6;           // the speaker's motion and animations, from another text
const u16 TAG_CHOICE_EXPLAIN = 7;   // the text the explanation window shows for a choice
const u16 TAG_EVENT_ICON = 8;       // a picture next to the window
const u16 TAG_BUTTON_ICON = 9;      // a button's picture inside the text
const u16 TAG_KEY_X = 0xa;          // X moves the text on too
const u16 TAG_CURSOR_POS = 0xb;     // where the text goes on
const u16 TAG_CHOICE_CURSOR = 0xd;  // the row the cursor starts on and the choice that B picks
const u16 TAG_WINDOW_POS = 0xe;
const u16 TAG_NO_CLOSE_SE = 0xf;
const u16 TAG_NO_SKIP = 0x10;       // the text up to the end tag can't be skipped
const u16 TAG_NO_KEY_WAIT = 0x11;   // the page ends without waiting for the key
const u16 TAG_VOICE = 0x12;

/** TAG_GROUP_ALIGN: the first three hold up to their end tag. */
const u16 TAG_ALIGN_CENTER = 0;
const u16 TAG_ALIGN_LEFT = 1;
const u16 TAG_ALIGN_RIGHT = 2;
const u16 TAG_ALIGN_MIDDLE = 3;  // centres the page vertically

/** TAG_GROUP_VALUE. */
const u16 TAG_VALUE = 0;              // one of the message's values
const u16 TAG_TILT = 2;               // each letter tilted its own way
const u16 TAG_RAINBOW = 3;            // each letter in another colour
const u16 TAG_SHADOW = 4;             // a black shadow
const u16 TAG_KOREAN_PARTICLE = 5;    // the form of a particle that fits the value before it
const u16 TAG_GROW = 7;               // a factor; with any but 1 the letters appear large and shrink to their size
const u16 TAG_SHAKE = 9;
const u16 TAG_WAVE = 0xa;
const u16 TAG_YOSHI_NAME = 0xb;
const u16 TAG_JUMP_RECORD = 0xc;      // the most jumps in a row
const u16 TAG_GAME_VALUE = 0xd;       // wld::fld::data::GetMessageValue
const u16 TAG_VALUE2 = 0xe;           // as TAG_VALUE
const u16 TAG_TWENTY = 0xf;           // always prints 20
const u16 TAG_LOTTERY_NUMBER = 0x10;
const u16 TAG_LOWER_CASE = 0x11;      // the next letter is a small one
const u16 TAG_UPPER_CASE = 0x12;      // the next letter is a capital

/**
 * TAG_GROUP_GRAMMAR. The name is that of the first text among the message's values; its text says its gender with one
 * of the other types of this group (GenderOfTag in src/msg/message.cpp). The same number means the same in every
 * language that has it.
 */
const u16 TAG_ARTICLE = 0;            // English: "a " or "an "
const u16 TAG_ARTICLE_NAME = 1;       // and the name after it
const u16 TAG_NAME = 2;               // the name alone
const u16 TAG_UN = 3;                 // French and Spanish: "un", "une", ...
const u16 TAG_UN_NAME = 4;
const u16 TAG_UN_UPPER_NAME = 5;      // "Un", "Une", ... and the name
const u16 TAG_EINEN_UPPER = 17;       // German: "Einen", "Eine", ...
const u16 TAG_EIN_UPPER_NAME = 18;
const u16 TAG_EIN_NAME = 19;
const u16 TAG_EINEN_UPPER_NAME = 20;
const u16 TAG_EINEN_NAME = 21;
const u16 TAG_EINEM = 23;
const u16 TAG_EINEM_NAME = 24;
const u16 TAG_DE = 26;                // Dutch: "de" or "het"
const u16 TAG_EEN = 27;               // Dutch: "een"
const u16 TAG_EINEM_OF = 29;          // the last three take the number of the value they stand for
const u16 TAG_UN_OF = 30;
const u16 TAG_NAME_OF = 31;

/** TAG_GROUP_LINE: where the lines of an aligned text begin. */
const u16 TAG_LINE_START = 0;

/** TAG_GROUP_NUMBER. */
const u16 TAG_NUMBER = 0;
const u16 TAG_COINS = 1;     // "coin" or "coins"
const u16 TAG_POINTS = 2;    // "point" or "points"
const u16 TAG_PLURAL_S = 3;  // the plural's ending, for any number but 1
const u16 TAG_PLURAL_X = 4;

}  // namespace msg
