#pragma once

// scene::Manager (RTTI name; derived from sys::proc::Proc, destructors 0x7100313d00,
// 0x7100313da4): runs the top-level scenes. Only the parameters the scenes read are mapped; the
// names are invented (NAME_PROVENANCE.md).

#include "sys/proc/proc.h"
#include "types.h"

namespace scene {

// The parameters a scene is started with: named texts in records of 0xc0 bytes (the name first).
class Params {
public:
    // The text named `name`, or null (0x71003146dc), and setting it (0x7100314114). Not
    // decompiled yet.
    const char* get(const char* name);
    void set(const char* name, const char* value);
};

class Manager : public sys::proc::Proc {
public:
    u8 pad_58[0x60 - 0x58];
    // A scene asks to be replaced: the debug menu label (s_Menu) of the scene to go to, and
    // the request.
    bool m_ChangeRequest;  // 0x60
    u8 pad_61[0x88 - 0x61];
    const char* m_NextLabel;  // 0x88
    u8 pad_90[0xa0 - 0x90];
    Params* m_Params;  // 0xa0
};

}  // namespace scene
