#pragma once

// eft::Srt, the transform under every emitter, and eft::SrtBind, the order that binds it to a
// model bone. Class names come from the RTTI; member names are invented (NAME_PROVENANCE.md).

#include <arm_neon.h>

#include "eft/detail/gfx.h"
#include "types.h"

namespace eft {

class SrtBind : public gfx::SrtOrderModelObjBind {
public:
    ~SrtBind() override;  // 0x710093261c
    void apply() override;  // 0x7100931da8
    virtual void finalize() {}  // 0x7100932618

};

class Srt : public gfx::Srt {
public:
    ~Srt() override;  // 0x7100931304
    virtual void updateBind() {}  // 0x7100931588

    void* m_BindWork;  // 0x78: memory the bind order is built in
    SrtBind* m_Bind;   // 0x80
    gfx::SrtOrderVec3* m_Translate;  // 0x88
    u8 pad_90[0xa8 - 0x90];
};

}  // namespace eft
