#pragma once

// Screen fades. A fade::Fade runs on one channel (fade::CH_Field, CH_System, ...) and drives a
// fade::FadeSub, the process that draws the fade: a colour (FadeSubColor) or a model
// (FadeSubModel). Class names come from the RTTI; method and member names are invented
// (NAME_PROVENANCE.md).

#include <arm_neon.h>

#include <string>

#include "sys/proc/proc.h"
#include "types.h"

namespace fade {

class Fade;

// The objects a FadeSub shows (graphics objects whose classes have no header yet).
class FadeObj {
public:
    virtual ~FadeObj();
    virtual void onHandleRelease();
    virtual void destroy();  // slot 3

    u8 pad_008[0x68 - 0x8];
    u32 m_Flags;  // 0x68: bit 0 asks the object to end
};

struct FadeParam {
    u8 pad_00[0x10];
    char name[1];  // 0x10
};

// The fade::Manager: the fade running on each channel.
class Manager {
public:
    Fade* m_Fades[1];  // indexed by channel
};

// The manager in use (0x7102525060).
extern Manager* g_Manager;

class FadeSub : public sys::proc::Proc {
public:
    virtual bool isEnd() = 0;
    virtual void* getParam() = 0;
    virtual void* getParam2() = 0;
    virtual const char* getName() = 0;
    virtual f32 getTime() = 0;
    virtual void start() = 0;
    virtual void finish() = 0;
    virtual bool skip() = 0;
    virtual void setCenter(const f32* center) = 0;
    virtual void kill() = 0;
};

class FadeSubColor : public FadeSub {
public:
    bool exec() override;                   // 0x71002306e4
    bool isEnd() override;                  // 0x71002308b0
    void* getParam() override;              // 0x71002308b8
    void* getParam2() override;             // 0x71002308c0
    const char* getName() override;         // 0x71002308c8
    f32 getTime() override;                 // 0x71002308d4
    void start() override;                  // 0x71002308f0
    void finish() override;                 // 0x7100230a00
    bool skip() override;                   // 0x7100230a0c
    void setCenter(const f32* center) override;  // 0x7100230a14
    void kill() override;                   // 0x7100230a18

    FadeParam* m_Param;     // 0x58
    u8 pad_60[0x70 - 0x60];
    s32 m_TimeMs;           // 0x70
    u8 pad_74[0x78 - 0x74];
    FadeObj* m_Obj;         // 0x78
    u8 pad_80[0x88 - 0x80];
    void* m_Color;          // 0x88
    u8 pad_90[0x94 - 0x90];
    bool m_IsEnd;           // 0x94
    bool m_IsKilled;        // 0x95
};

class FadeSubModel : public FadeSub {
public:
    bool isEnd() override;                  // 0x71002310ec
    void* getParam() override;              // 0x71002310f4
    void* getParam2() override;             // 0x71002310fc
    const char* getName() override;         // 0x7100231104
    f32 getTime() override;                 // 0x7100231110
    void finish() override;                 // 0x710023165c
    bool skip() override;                   // 0x7100231668
    void setCenter(const f32* center) override;  // 0x7100231690
    void kill() override;                   // 0x7100231704

    void* m_Param;          // 0x58
    void* m_Param2;         // 0x60
    u8 pad_68[0x78 - 0x68];
    s32 m_State;            // 0x78
    u8 pad_7c[0x85 - 0x7c];
    bool m_IsCenterSet;     // 0x85
    u8 pad_86[0x90 - 0x86];
    float32x4_t m_Center;   // 0x90
    FadeParam* m_Name;      // 0xa0
    FadeObj* m_Model;       // 0xa8
    u8* m_ModelRes;         // 0xb0
    bool m_IsEnd;           // 0xb8
    u8 pad_b9[0xc0 - 0xb9];
    bool m_IsStarted;       // 0xc0
    bool m_IsKilled;        // 0xc1
    bool m_IsSkipped;       // 0xc2
};

class Fade : public sys::proc::Proc {
public:
    virtual bool isEnd() = 0;
    virtual FadeSub* getSub() = 0;
    virtual f32 getTime() = 0;
    virtual void skip() = 0;
    virtual bool isSkipping() = 0;
    virtual void setCenter(const f32* center) {}  // 0x7100230614

    u32 m_Channel;           // 0x58
    s32 m_IsWaiting;         // 0x5c
    std::string m_Name;      // 0x60
};

class FadeStandard : public Fade {
public:
    bool exec() override;                   // 0x710023025c
    bool isEnd() override;                  // 0x71002302c0
    FadeSub* getSub() override;             // 0x71002303b0
    f32 getTime() override;                 // 0x7100230484
    void skip() override;                   // 0x71002304cc
    bool isSkipping() override;             // 0x7100230538
    void setCenter(const f32* center) override;  // 0x7100230580

    FadeSub* m_Sub;          // 0x78
    std::string m_SubName;   // 0x80
};

}  // namespace fade
