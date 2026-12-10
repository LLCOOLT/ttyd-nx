// The game's fanfare player (snd::CustomFF): a fanfare that starts sets its flag.

#include "pouch/switch.h"
#include "snd/gogo_s.h"

namespace snd {

CustomFF::CustomFF() {}

// 0x710086b864
CustomFF::~CustomFF() {}

// 0x710086b8ac
void CustomFF::OnPlay(Voice* voice, const char* flag_name) {
    pouch::g_Switch->setGswf(flag_name, true);
}

}  // namespace snd
