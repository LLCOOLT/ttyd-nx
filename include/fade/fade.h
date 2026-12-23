#pragma once

// Screen fades. A fade::Fade runs on one channel (fade::CH_Field, CH_System, ...) and drives a
// fade::FadeSub, the process that draws the fade: a colour (FadeSubColor) or a model
// (FadeSubModel). Class names come from the RTTI; method and member names are invented
// (NAME_PROVENANCE.md).

#include <arm_neon.h>

#include <string>

#include <stdio.h>
#include <string.h>

#include "fade/sound_signal_target.h"
#include "fs/elf_file.h"
#include "fs/file.h"
#include "fs/gfx_file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/fill_obj.h"
#include "gfx/scene_obj.h"
#include "math/vector.h"
#include "snd/handle_ptr.h"
#include "sys/time/manager.h"
#include "sys/proc/proc.h"
#include "types.h"

namespace gfx {
class Camera;
class PlanarShadowReceiver;
class SceneObjOrthoClipZ;
}  // namespace gfx

namespace fade {

class Fade;
class NowLoading;

// The objects a FadeSub shows (graphics objects whose classes have no header yet).
class FadeObj {
public:
    virtual ~FadeObj();
    virtual void onHandleRelease();
    virtual void destroy();  // slot 3

    u8 pad_008[0x68 - 0x8];
    u32 m_Flags;  // 0x68: bit 0 asks the object to end
};
static_assert(sizeof(FadeObj) == 0x70, "FadeObj layout");
static_assert(offsetof(FadeObj, m_Flags) == 0x68, "FadeObj layout");

// A fade's entry in the fade data file's table `fade::s_data` (0x58 bytes, ended by the name
// "END"). Field names are invented (NAME_PROVENANCE.md).
struct FadeData {
    u8 pad_00[0x8];
    const char* m_Name;   // 0x08
    const char* m_Type;   // 0x10: "FADE_IN", "FADE_LOOP", anything else fades out
    const char* m_Kind;   // 0x18: "Color" or "Model"
    const char* m_Scene;  // 0x20: the render object (a gfx::SceneObj) it is drawn in
    u8 pad_28[0x30 - 0x28];
    const char* m_File;   // 0x30: a model fade's resource (contents:/<m_File>.bfres)
    const char* m_Anim;   // 0x38: a model fade's animation; a colour fade's colour
    const char* m_Param;  // 0x40: handed to a model fade
    const char* m_Se;     // 0x48: sound effect played when an OFF_dokan fade starts
    bool m_Flag;          // 0x50: handed to a model fade
    bool m_LoadsAsync;    // 0x51: the model's file loads in the background (else at once)
    u8 pad_52[0x58 - 0x52];
};
static_assert(sizeof(FadeData) == 0x58, "FadeData layout");
static_assert(offsetof(FadeData, m_Anim) == 0x38, "FadeData layout");
static_assert(offsetof(FadeData, m_LoadsAsync) == 0x51, "FadeData layout");

// How a fade runs, from FadeData::m_Type.
enum FadeType {
    FADE_TYPE_IN = 0,
    FADE_TYPE_OUT = 1,
    FADE_TYPE_LOOP = 2,
};

inline u32 GetFadeType(const char* name) {
    u32 type = FADE_TYPE_IN;
    if (strcmp(name, "FADE_IN") != 0) {
        type = FADE_TYPE_OUT;
    }
    if (strcmp(name, "FADE_LOOP") == 0) {
        type = FADE_TYPE_LOOP;
    }
    return type;
}

// The fade::Manager: the fade running on each channel.
class Manager {
public:
    // The channels (the script's fade::CH_Field ... CH_Event).
    static const u32 CHANNEL_COUNT = 6;

    // The fade running on channel `ch`, or null.
    Fade* getFade(u32 ch) const { return m_Fades[ch]; }
    // True when channel `ch` runs no fade, or one that ended and is not waiting.
    bool isBright(u32 ch) const;
    // isBright for every channel (0x710022fecc; the script's isBright()).
    bool isBright() const;
    // Ends the fade of channel `ch` and its sub-process at once (0x710022f75c).
    void clear(u32 ch);
    // Queues the fade `name` of `msec` to run next on channel `ch`; the field channel's is also
    // kept in the pouch (0x710022f564; the script's NextRun).
    void setNextRun(s32 ch, const char* name, s32 msec);
    // Runs the fade `name` (a FadeData entry) of `msec` on channel `ch` around `center`; a fade
    // already running there is restarted with it when it shows the same thing (0x710022e814; the
    // script's Run, Fadein and Fadeout).
    // FAKE: noescape stands for what LTO infers from main's definition (the script natives'
    // closing calls after it are tail calls).
    void run(u32 ch, const char* name, s32 msec, __attribute__((noescape)) const math::Vec3& center);

    // The entry called `name` in the fade data, or null.
    const FadeData* findData(const char* name) {
        const FadeData* data = static_cast<const FadeData*>(m_DataFile->getSymbol("fade::s_data"));
        if (data != nullptr) {
            for (; strcmp(data->m_Name, "END") != 0; data++) {
                if (strcmp(data->m_Name, name) == 0) {
                    return data;
                }
            }
            data = nullptr;
        }
        return data;
    }

    // Runs the fade queued for channel `ch` by setNextRun if there is one, `name` otherwise (the
    // script's Fadeout, Fadein and Run; 0x710022e794).
    void runOrNext(s32 ch, const char* name, s32 msec, math::Vec3 center);

    // Opens the fade data and creates the fade camera and scenes, then starts the field
    // channel's first fade (0x710022df28).
    Manager();

    Fade* m_Fades[CHANNEL_COUNT];  // 0x00
    gfx::SceneObjOrthoClipZ* m_Scene;            // 0x30: "fade_scene"
    gfx::SceneObjOrthoClipZ* m_SceneNear;        // 0x38: "fade_scene_near"
    gfx::PlanarShadowReceiver* m_ShadowReceiver;  // 0x40: "PlanarShadowReceiver_Fade"
    gfx::Camera* m_Camera;                       // 0x48: "fade_camera"

    bool m_HasNextRun;          // 0x50
    s32 m_NextRunChannel;       // 0x54
    std::string m_NextRunName;  // 0x58
    s32 m_NextRunMsec;          // 0x70
    u8 pad_74[0x80 - 0x74];
    fs::ElfFile* m_DataFile;    // 0x80: the fade data (fade::s_data)
    NowLoading* m_NowLoading;      // 0x88: the "now loading" process of the last wait
    bool m_NoNowLoading;        // 0x90: the next wait shows no "now loading" model

    // Starts the "now loading" process, shown after `delay` (0x710022f7e0), unless the next
    // wait was marked to show none.
    void startNowLoading(f32 delay);
    // The process start-up binds as "g_Fade->main": nothing to do (0x710022e78c).
    bool main();
};
static_assert(sizeof(Manager) == 0x98, "Manager layout");
static_assert(offsetof(Manager, m_NextRunMsec) == 0x70, "Manager layout");
static_assert(offsetof(Manager, m_NoNowLoading) == 0x90, "Manager layout");

// The manager in use (0x7102525060).
extern Manager* g_Manager;

// The channels as the script names them (`const as_s32 fade::CH_Field`, ...).
const s32 CH_Field = 0;
const s32 CH_System = 1;
const s32 CH_Cinema = 2;
const s32 CH_Skip = 3;
const s32 CH_Event = 5;
const s32 CH_Max = 6;

// Fade lengths in msec the scripts use (`int fade::FADE_TIME_SLOW`, ...; 0x7100eb9d20...,
// FADE_TIME_IMMEDIATE 0x7102504d90).
extern s32 FADE_TIME_SLOW;
extern s32 FADE_TIME_NORMAL;
extern s32 FADE_TIME_FAST;
extern s32 FADE_TIME_VERY_FAST;
extern s32 FADE_TIME_IMMEDIATE;

// The "now loading" process: shows the loading-screen model (contents:/ui/cmn/Info_Load.bfres)
// while a channel waits (created by 0x710022f7e0).
class NowLoading : public sys::proc::Proc {
public:
    ~NowLoading() override;   // 0x710022fb88
    bool exec() override;     // 0x710022fc7c

    NowLoading() : m_Obj(nullptr), m_File(nullptr), m_Delay(0.0f), m_IsShown(false) {
        m_File = fs::g_Manager->open<fs::ResFile>("contents:/ui/cmn/Info_Load.bfres", &fs::g_Memory);
    }

    gfx::models::DefaultObj* m_Obj;  // 0x58: the model shown
    fs::File* m_File;         // 0x60: its resource file
    f32 m_Delay;              // 0x68: frames before the model shows
    bool m_IsShown;           // 0x6c: the model was created
    u8 pad_6d[0x70 - 0x6d];
};
static_assert(sizeof(NowLoading) == 0x70, "NowLoading layout");
static_assert(offsetof(NowLoading, m_Obj) == 0x58, "NowLoading layout");
static_assert(offsetof(NowLoading, m_IsShown) == 0x6c, "NowLoading layout");

class FadeSub : public sys::proc::Proc {
public:
    virtual bool isEnd() = 0;
    // The fade's name (FadeData::m_Name).
    virtual const char* getParam() = 0;
    // A model fade's file name; null for a colour fade.
    virtual const char* getParam2() = 0;
    // The name of the render object it is drawn in.
    virtual const char* getName() = 0;
    virtual f32 getTime() = 0;
    // Runs again as the fade `data` of `msec` around `center`.
    virtual void start(const FadeData* data, s32 msec, math::Vec3 center) = 0;
    virtual void finish() = 0;
    virtual bool skip() = 0;
    virtual void setCenter(const f32* center) = 0;
    virtual void kill() = 0;
};

// The depths of the channels' fill objects: the field's behind the others.
extern const f32 c_FillDepthField;
extern const f32 c_FillDepthSystem;
extern const f32 c_FillDepthCinema;
extern const f32 c_FillDepthSkip;

inline const f32* GetFillDepth(u32 ch) {
    switch (ch) {
    case 1:
        return &c_FillDepthSystem;
    case 2:
        return &c_FillDepthCinema;
    case 3:
        return &c_FillDepthSkip;
    default:
        return &c_FillDepthField;
    }
}

class FadeSubColor : public FadeSub {
public:
    FadeSubColor(gfx::SceneObj* scene, const char* name, u32 type, s32 msec, const char* color,
                 u32 ch)
        : m_Scene(scene), m_Color(nn::util::Color4f::ConstantBlack), m_TimeMs(msec),
          m_Obj(nullptr), m_StartTicks(0), m_Name(name), m_Type(type), m_IsEnd(false),
          m_IsKilled(false), m_Frame(0) {
        setColor(color);
        const char* objName = nullptr;
        gfx::models::FillObj* obj = new gfx::models::FillObj(scene->m_Manager, scene, objName);
        scene->addModel(obj);
        m_Obj = obj;
        obj->m_ElementDepth = *GetFillDepth(ch);
        m_StartTicks = sys::time::g_TimeManager->m_Timers[1].m_TotalTicks;
        exec();
    }
    // The colour called `color` ("black", "white" or "gray"); others leave it.
    void setColor(const char* color) {
        if (strcmp(color, "black") == 0) {
            m_Color = nn::util::Color4f::ConstantBlack;
        } else if (strcmp(color, "white") == 0) {
            m_Color = nn::util::Color4f::ConstantWhite;
        } else if (strcmp(color, "gray") == 0) {
            float32x4_t gray = {0.8f, 0.8f, 0.8f, 1.0f};
            m_Color.v = gray;
        }
    }
    // `x` limited to 0 to 1.
    static f32 Clamp01(f32 x) {
        f32 res = x;
        if (x < 0.0f) {
            res = 0.0f;
        } else if (x > 1.0f) {
            res = 1.0f;
        }
        return res;
    }
    // The colour's red, green and blue limited to 0 to 1, with alpha `alpha` (limited too).
    void setAlpha(f32 alpha) {
        m_Color.v[0] = Clamp01(m_Color.v[0]);
        m_Color.v[1] = Clamp01(m_Color.v[1]);
        m_Color.v[2] = Clamp01(m_Color.v[2]);
        m_Color.v[3] = Clamp01(alpha);
    }
    ~FadeSubColor() override;               // 0x7100230618
    bool exec() override;                   // 0x71002306e4
    bool isEnd() override;                  // 0x71002308b0
    const char* getParam() override;        // 0x71002308b8
    const char* getParam2() override;       // 0x71002308c0
    const char* getName() override;         // 0x71002308c8
    f32 getTime() override;                 // 0x71002308d4
    void start(const FadeData* data, s32 msec, math::Vec3 center) override;  // 0x71002308f0
    void finish() override;                 // 0x7100230a00
    bool skip() override;                   // 0x7100230a0c
    void setCenter(const f32* center) override;  // 0x7100230a14
    void kill() override;                   // 0x7100230a18

    gfx::SceneObj* m_Scene;       // 0x58
    nn::util::Color4f m_Color;    // 0x60
    s32 m_TimeMs;                 // 0x70
    gfx::models::FillObj* m_Obj;  // 0x78
    s64 m_StartTicks;             // 0x80: the time manager's m_Timers[1] ticks at the start
    const char* m_Name;           // 0x88
    u32 m_Type;                   // 0x90: FadeType
    bool m_IsEnd;                 // 0x94
    bool m_IsKilled;              // 0x95
    s32 m_Frame;                  // 0x98
};
static_assert(sizeof(FadeSubColor) == 0xa0, "FadeSubColor layout");
static_assert(offsetof(FadeSubColor, m_Scene) == 0x58, "FadeSubColor layout");
static_assert(offsetof(FadeSubColor, m_TimeMs) == 0x70, "FadeSubColor layout");
static_assert(offsetof(FadeSubColor, m_Frame) == 0x98, "FadeSubColor layout");

class FadeSubModel : public FadeSub {
public:
    FadeSubModel(gfx::SceneObj* scene, const char* name, const char* file, const char* anim,
                 const char* param, u32 type, u32 ch, s32 msec, bool flag, bool loadsAsync,
                 const math::Vec3& center)
        : m_Name(name), m_FileName(file), m_Anim(anim), m_Param(param), m_Type(type),
          m_Channel(ch), m_TimeMs(msec), m_Flag(flag), m_IsCenterSet(false),
          m_Center(center),
          m_Scene(scene), m_Model(nullptr), m_ModelFile(nullptr), m_IsEnd(false), m_State(0),
          m_IsModelCreated(false), m_IsKilled(false), m_IsSkipped(false), m_HasGfxFilter(false),
          m_SoundSignal(nullptr), m_Sound(), m_Sound2(),
          m_IsFileReady(false), m_Work() {
        std::string nameString(name);
        if (nameString.find("GfxFilter") != std::string::npos) {
            m_HasGfxFilter = true;
        }
        char path[0x100];
        snprintf(path, sizeof(path), "contents:/%s.bfres", m_FileName);
        m_ModelFile = loadsAsync ? fs::g_Manager->open<fs::ResFile>(path, &fs::g_Memory)
                                 : fs::g_Manager->openNow<fs::ResFile>(path, &fs::g_Memory);
        m_IsFileReady = false;
        prepareModel();
    }
    ~FadeSubModel() override;               // 0x7100230cb0
    bool exec() override;                   // 0x7100230ed4
    bool isEnd() override;                  // 0x71002310ec
    const char* getParam() override;        // 0x71002310f4
    const char* getParam2() override;       // 0x71002310fc
    const char* getName() override;         // 0x7100231104
    f32 getTime() override;                 // 0x7100231110
    void start(const FadeData* data, s32 msec, math::Vec3 center) override;  // 0x7100231164
    void finish() override;                 // 0x710023165c
    bool skip() override;                   // 0x7100231668
    void setCenter(const f32* center) override;  // 0x7100231690
    void kill() override;                   // 0x7100231704

    // Creates the model once its file is loaded (0x7100231728).
    void initModel();
    // Places the model: at its depth, or over Mario for a fade that follows him (0x7100231e7c).
    void updateModel();
    // Whether the model exists, creating it if its file has loaded.
    bool prepareModel() {
        if (!m_IsModelCreated) {
            if (!m_ModelFile->isFlag(fs::File::FLAG_READY)) {
                return false;
            }
            initModel();
            m_IsModelCreated = true;
        }
        return true;
    }

    const char* m_Name;      // 0x58
    const char* m_FileName;  // 0x60
    const char* m_Anim;      // 0x68
    const char* m_Param;     // 0x70
    u32 m_Type;              // 0x78: FadeType
    u32 m_Channel;           // 0x7c
    s32 m_TimeMs;            // 0x80
    bool m_Flag;             // 0x84
    bool m_IsCenterSet;      // 0x85
    u8 pad_86[0x90 - 0x86];
    math::Vec3 m_Center;     // 0x90
    gfx::SceneObj* m_Scene;  // 0xa0
    gfx::models::DefaultObj* m_Model;  // 0xa8
    fs::ResFile* m_ModelFile;  // 0xb0
    bool m_IsEnd;            // 0xb8
    u32 m_State;             // 0xbc
    bool m_IsModelCreated;   // 0xc0
    bool m_IsKilled;         // 0xc1
    bool m_IsSkipped;        // 0xc2
    bool m_HasGfxFilter;     // 0xc3: the name has "GfxFilter" in it
    SoundSignalTarget* m_SoundSignal;  // 0xc8
    snd::Handle m_Sound;     // 0xd0
    snd::Handle m_Sound2;    // 0xe0
    union {
        // FIXME: the destructor copies the sound signal's last label to 0xf0, where the
        // constructor clears a flag and work bytes; which view is right is not traced.
        struct {
            bool m_IsFileReady;       // 0xf0
            u8 m_Work[0x130 - 0xf1];  // 0xf1
        };
        char m_SoundSignalName[0x40];  // 0xf0
    };
};
static_assert(sizeof(FadeSubModel) == 0x130, "FadeSubModel layout");
static_assert(offsetof(FadeSubModel, m_Name) == 0x58, "FadeSubModel layout");
static_assert(offsetof(FadeSubModel, m_Scene) == 0xa0, "FadeSubModel layout");
static_assert(offsetof(FadeSubModel, m_IsKilled) == 0xc1, "FadeSubModel layout");
static_assert(offsetof(FadeSubModel, m_Work) == 0xf1, "FadeSubModel layout");

class Fade : public sys::proc::Proc {
public:
    Fade(u32 ch, const char* name) : m_Channel(ch), m_IsWaiting(-1), m_Name(name) {}
    ~Fade() override;                       // 0x7100230590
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
static_assert(sizeof(Fade) == 0x78, "Fade layout");
static_assert(offsetof(Fade, m_Channel) == 0x58, "Fade layout");
static_assert(offsetof(Fade, m_Name) == 0x60, "Fade layout");

class FadeStandard : public Fade {
public:
    // Starts the fade `data` as a sub-process (inlined into Manager::run).
    FadeStandard(u32 ch, const char* name, const FadeData* data, s32 msec, math::Vec3 center);
    ~FadeStandard() override;               // 0x71002300d8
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
static_assert(sizeof(FadeStandard) == 0x98, "FadeStandard layout");
static_assert(offsetof(FadeStandard, m_Sub) == 0x78, "FadeStandard layout");
static_assert(offsetof(FadeStandard, m_SubName) == 0x80, "FadeStandard layout");

inline bool Manager::isBright(u32 ch) const {
    Fade* fade = m_Fades[ch];
    return fade == nullptr || (fade->m_IsWaiting == 0 && fade->isEnd());
}

}  // namespace fade
