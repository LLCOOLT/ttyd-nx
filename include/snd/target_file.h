#pragma once

// The game's back-end classes for the sound library: snd::TargetFile and snd::TargetElfFile
// (file access, derived from snd::target::File and ElfFile) and snd::TargetVibration (controller
// vibration). Only the parts decompiled so far are declared.

#include "types.h"

namespace snd {

class TargetFile;
class TargetVibration;

}  // namespace snd
