#pragma once

// The steps of the Tattle window that opens in battle: the script functions btl::unit::mario::_dictionary and
// btl::unit::party::_dictionary keep them in a unit work of Mario (mario::MARIO_WORK_DICTIONARY) or of Goombella
// (party::CHRISTINE_WORK_DICTIONARY). The scripts set OPEN and CLOSE and wait for the others.

#include "types.h"

namespace wld {
namespace btl {
namespace unit {

const s32 DICTIONARY_STEP_OPEN = 1;     // open the window for the target's kind
const s32 DICTIONARY_STEP_OPENED = 2;
const s32 DICTIONARY_STEP_SHOWN = 3;    // a frame later
const s32 DICTIONARY_STEP_CLOSE = 4;    // slide the window out
const s32 DICTIONARY_STEP_CLOSING = 5;  // until it is gone
const s32 DICTIONARY_STEP_CLOSED = 6;

}  // namespace unit
}  // namespace btl
}  // namespace wld
