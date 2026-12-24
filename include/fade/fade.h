#pragma once

// Screen fades. A fade::Fade runs on one channel (fade::CH_Field, CH_System, ...) and drives a
// fade::FadeSub, the process that draws the fade: a colour (FadeSubColor) or a model
// (FadeSubModel). Class names come from the RTTI; method and member names are invented.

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

/**
 * A fade's entry in the fade data file's table `fade::s_data` (0x58 bytes, ended by the name "END"). Field
 * names are invented.
 */
struct FadeData {
    u8 pad_00[0x8];
    const char* m_Name;   // 0x08
    const char* m_Type;   // 0x10: "FADE_IN", "FADE_LOOP", anything else fades out
    const char* m_Kind;   // 0x18: "Color" or "Model"
    const char* m_Scene;  // 0x20: the render object (a gfx::SceneObj) it is drawn in
    u8 pad_28[0x30 - 0x28];
    const char* m_File;   // 0x30: a model fade's resource (contents:/<m_File>.bfres)
    const char* m_Anim;   // 0x38: a model fade's animation; a colour fade's colour
    const char* m_SecondAnim;  // 0x40: the animation a model fade out goes on with once m_Anim has ended
    const char* m_Se;     // 0x48: sound effect played when an OFF_dokan fade starts
    bool m_FollowsMario;  // 0x50: a model fade is centred on Mario
    bool m_LoadsAsync;    // 0x51: the model's file loads in the background (else at once)
    u8 pad_52[0x58 - 0x52];
};
static_assert(sizeof(FadeData) == 0x58, "FadeData layout");
static_assert(offsetof(FadeData, m_Anim) == 0x38, "FadeData layout");
static_assert(offsetof(FadeData, m_LoadsAsync) == 0x51, "FadeData layout");

/** The way a fade runs, from FadeData::m_Type (GetFadeType). */
enum FadeType {
    FADE_TYPE_IN = 0,    // uncovers the screen and ends
    FADE_TYPE_OUT = 1,   // covers the screen until the next fade of the channel
    FADE_TYPE_LOOP = 2,  // runs until the next fade of the channel
};

/** The FadeType that FadeData::m_Type names. */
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

/** Holds the fade that runs on each channel, and the camera and the scenes the fades are drawn with. */
class Manager {
public:
    // The channels (the script's fade::CH_Field to CH_Event, below).
    static const u32 CHANNEL_COUNT = 6;

    /** The fade running on channel `ch`, or null. */
    Fade* getFade(u32 ch) const { return m_Fades[ch]; }
    /** Whether channel `ch` leaves the screen uncovered: it runs no fade, or a fade in that has ended. */
    bool isBright(u32 ch) const;
    /** Whether every channel leaves the screen uncovered (the script's isBright without a channel). */
    bool isBright() const;
    /** Ends the fade of channel `ch` and its sub-process at once. */
    void clear(u32 ch);
    /**
     * Queues the fade `name` of `msec` to run next on channel `ch`; the field channel's is also kept in the
     * pouch (the script's NextRun).
     */
    void setNextRun(s32 ch, const char* name, s32 msec);
    /**
     * Runs the fade `name` (a FadeData entry) of `msec` on channel `ch` around `center`; a fade already
     * running there is restarted with it when it shows the same thing (the script's Run, Fadein and Fadeout).
     */
    // FAKE: noescape tells the compiler that the function does not keep the address of `center`.
    void run(u32 ch, const char* name, s32 msec, __attribute__((noescape)) const math::Vec3& center);

    /** The entry called `name` in the fade data, or null. */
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

    /**
     * Runs the fade queued for channel `ch` by setNextRun if there is one, `name` otherwise (the script's
     * Fadeout, Fadein and Run).
     */
    void runOrNext(s32 ch, const char* name, s32 msec, math::Vec3 center);

    /**
     * Opens the fade data and creates the fade camera and scenes, then starts the field channel's first fade.
     */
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

    /**
     * Starts the "now loading" process, shown after `delay`, unless the next wait was marked to show none.
     */
    void startNowLoading(f32 delay);
    /** The step of the system that runs once per frame; the fades run as processes, so it does nothing. */
    bool main();
};
static_assert(sizeof(Manager) == 0x98, "Manager layout");
static_assert(offsetof(Manager, m_NextRunMsec) == 0x70, "Manager layout");
static_assert(offsetof(Manager, m_NoNowLoading) == 0x90, "Manager layout");

/** The manager in use. */
extern Manager* g_Manager;

/** The channels as the script names them (`const as_s32 fade::CH_Field`, ...). */
const s32 CH_Field = 0;
const s32 CH_System = 1;
const s32 CH_Cinema = 2;
const s32 CH_Skip = 3;
// Channel 4 has no name in the scripts; the event filters use it (wld::GfxObj::endFilter).
const s32 CH_Event = 5;
const s32 CH_Max = 6;

/** The fade lengths the scripts use, in milliseconds. */
extern s32 FADE_TIME_SLOW;
extern s32 FADE_TIME_NORMAL;
extern s32 FADE_TIME_FAST;
extern s32 FADE_TIME_VERY_FAST;
extern s32 FADE_TIME_IMMEDIATE;

/**
 * The "now loading" process: shows the loading-screen model (contents:/ui/cmn/Info_Load.bfres) while a
 * channel waits.
 */
class NowLoading : public sys::proc::Proc {
public:
    /** Removes the model and releases its file. */
    ~NowLoading() override;
    /** Creates the model once its file is loaded, and shows it when the delay has run out. */
    bool exec() override;

    /** Starts loading the model's file. */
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

/** The process that draws a fade: FadeSubColor or FadeSubModel. */
class FadeSub : public sys::proc::Proc {
public:
    /** Whether the fade has ended. */
    virtual bool isEnd() = 0;
    /** The fade's name (FadeData::m_Name). */
    virtual const char* getFadeName() = 0;
    /** A model fade's file name; null for a colour fade. */
    virtual const char* getFileName() = 0;
    /** The name of the render object it is drawn in. */
    virtual const char* getSceneName() = 0;
    /** How long the fade takes, in frames. */
    virtual f32 getTime() = 0;
    /** Runs again as the fade `data` of `msec` around `center`. */
    virtual void start(const FadeData* data, s32 msec, math::Vec3 center) = 0;
    /** Marks the fade as ended. */
    virtual void finish() = 0;
    /**
     * Whether a model fade still runs its first animation (always for a loop); never for a colour or a fade
     * in.
     */
    virtual bool isLoop() = 0;
    /** Sets the point the fade runs around; no fade reads it. */
    virtual void setCenter(const f32* center) = 0;
    /** Hides the fade's picture. */
    virtual void kill() = 0;
};

/** The depths of the channels' fill objects: the field's behind the others. */
extern const f32 c_FillDepthField;
extern const f32 c_FillDepthSystem;
extern const f32 c_FillDepthCinema;
extern const f32 c_FillDepthSkip;

/** The depth of the colour of a fade on channel `ch`. */
inline const f32* GetFillDepth(u32 ch) {
    switch (ch) {
    case CH_System:
        return &c_FillDepthSystem;
    case CH_Cinema:
        return &c_FillDepthCinema;
    case CH_Skip:
        return &c_FillDepthSkip;
    default:
        return &c_FillDepthField;
    }
}

/** A fade that covers the screen with one colour, which fades in or out. */
class FadeSubColor : public FadeSub {
public:
    /** Creates the colour's object in `scene`, at the depth of channel `ch`, and starts the fade. */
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
        m_StartTicks = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_TotalTicks;
        exec();
    }
    /** Takes the colour called `color`: "black", "white" or "gray"; for another name the colour stays. */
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
    /** `x` limited to 0 to 1. */
    static f32 Clamp01(f32 x) {
        f32 res = x;
        if (x < 0.0f) {
            res = 0.0f;
        } else if (x > 1.0f) {
            res = 1.0f;
        }
        return res;
    }
    /** Sets the colour's alpha to `alpha`; all four components are limited to 0 to 1. */
    void setAlpha(f32 alpha) {
        m_Color.v[0] = Clamp01(m_Color.v[0]);
        m_Color.v[1] = Clamp01(m_Color.v[1]);
        m_Color.v[2] = Clamp01(m_Color.v[2]);
        m_Color.v[3] = Clamp01(alpha);
    }
    /** Removes the colour's object. */
    ~FadeSubColor() override;
    bool exec() override;
    bool isEnd() override;
    const char* getFadeName() override;
    const char* getFileName() override;
    const char* getSceneName() override;
    f32 getTime() override;
    void start(const FadeData* data, s32 msec, math::Vec3 center) override;
    void finish() override;
    bool isLoop() override;
    void setCenter(const f32* center) override;
    void kill() override;

    gfx::SceneObj* m_Scene;       // 0x58: the scene the colour is drawn in
    nn::util::Color4f m_Color;    // 0x60
    s32 m_TimeMs;                 // 0x70: the fade's length in milliseconds
    gfx::models::FillObj* m_Obj;  // 0x78: what fills the screen with the colour
    s64 m_StartTicks;             // 0x80: the time manager's m_Timers[sys::time::TIMER_BASE] ticks at the start
    const char* m_Name;           // 0x88
    u32 m_Type;                   // 0x90: FadeType
    bool m_IsEnd;                 // 0x94
    bool m_IsKilled;              // 0x95: hide the colour as soon as it is made
    s32 m_Frame;                  // 0x98: frames since the colour was fully blended
};
static_assert(sizeof(FadeSubColor) == 0xa0, "FadeSubColor layout");
static_assert(offsetof(FadeSubColor, m_Scene) == 0x58, "FadeSubColor layout");
static_assert(offsetof(FadeSubColor, m_TimeMs) == 0x70, "FadeSubColor layout");
static_assert(offsetof(FadeSubColor, m_Frame) == 0x98, "FadeSubColor layout");

/** A fade drawn with an animated model, such as a curtain or a hole that closes around Mario. */
class FadeSubModel : public FadeSub {
public:
    /** Starts loading the model `file`, or loads it at once unless `loadsAsync`. */
    FadeSubModel(gfx::SceneObj* scene, const char* name, const char* file, const char* anim,
                 const char* secondAnim, u32 type, u32 ch, s32 msec, bool followsMario, bool loadsAsync,
                 const math::Vec3& center)
        : m_Name(name), m_FileName(file), m_Anim(anim), m_SecondAnim(secondAnim), m_Type(type),
          m_Channel(ch), m_TimeMs(msec), m_FollowsMario(followsMario), reserved_85(false),
          m_Center(center),
          m_Scene(scene), m_Model(nullptr), m_ModelFile(nullptr), m_IsEnd(false), reserved_bc(0),
          m_IsModelCreated(false), m_IsKilled(false), m_IsFirstAnimEnded(false), m_HasGfxFilter(false),
          m_SoundTarget(nullptr), m_Sound(), m_Sound2(),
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
    /** Removes the model, its sounds and its file, and undoes what the fade changed in the renderer. */
    ~FadeSubModel() override;
    bool exec() override;
    bool isEnd() override;
    const char* getFadeName() override;
    const char* getFileName() override;
    const char* getSceneName() override;
    f32 getTime() override;
    void start(const FadeData* data, s32 msec, math::Vec3 center) override;
    void finish() override;
    bool isLoop() override;
    void setCenter(const f32* center) override;
    void kill() override;

    /**
     * Creates the model in its scene and starts its animation; prepareModel calls it once the file is loaded.
     */
    void initModel();
    /** Places the model at its depth, or over Mario for a fade that follows him. */
    void updateModel();
    /** Whether the model exists, creating it if its file has loaded. */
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

    const char* m_Name;        // 0x58: FadeData::m_Name
    const char* m_FileName;    // 0x60
    const char* m_Anim;        // 0x68
    const char* m_SecondAnim;  // 0x70: what a fade out plays once m_Anim has ended, or null
    u32 m_Type;              // 0x78: FadeType
    u32 m_Channel;           // 0x7c
    s32 m_TimeMs;            // 0x80: the length the animation is stretched to, 0 for its own
    bool m_FollowsMario;     // 0x84
    bool reserved_85;        // 0x85: set by setCenter
    u8 pad_86[0x90 - 0x86];
    math::Vec3 m_Center;     // 0x90: kept, but nothing reads it
    gfx::SceneObj* m_Scene;  // 0xa0
    gfx::models::DefaultObj* m_Model;  // 0xa8
    fs::ResFile* m_ModelFile;  // 0xb0
    bool m_IsEnd;            // 0xb8
    u32 reserved_bc;         // 0xbc
    bool m_IsModelCreated;   // 0xc0
    bool m_IsKilled;         // 0xc1: hide the model as soon as it is made
    bool m_IsFirstAnimEnded;  // 0xc2: of a fade out
    bool m_HasGfxFilter;     // 0xc3: the name has "GfxFilter" in it: drawn as the event filters' mask
    SoundSignalTarget* m_SoundTarget;  // 0xc8: the model, as the sounds see it
    snd::Handle m_Sound;     // 0xd0: the sounds of the model's animations
    snd::Handle m_Sound2;    // 0xe0: an effect's sounds; nothing starts them
    union {
        /**
         * The constructor clears a followsMario and work bytes here; the destructor copies the sound signal's
         * last label over them. Unknown: which of the two views is right.
         */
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

/** The fade of one channel. */
class Fade : public sys::proc::Proc {
public:
    /** The fade `name` on channel `ch`. */
    Fade(u32 ch, const char* name) : m_Channel(ch), m_Type(-1), m_Name(name) {}
    ~Fade() override;
    /** Whether the fade has ended. */
    virtual bool isEnd() = 0;
    /** The process that draws the fade, or null once it is gone. */
    virtual FadeSub* getSub() = 0;
    /** How long the fade takes in frames, 0 once it has ended. */
    virtual f32 getTime() = 0;
    /** Ends the fade early (the script's cancel). */
    virtual void skip() = 0;
    /** Whether a model fade still runs its first animation (the script's isLoop). */
    virtual bool isLoop() = 0;
    /** Sets the point the fade runs around. */
    virtual void setCenter(const f32* center) {}

    u32 m_Channel;           // 0x58
    s32 m_Type;              // 0x5c: FadeType; -1 until the manager sets it
    std::string m_Name;      // 0x60
};
static_assert(sizeof(Fade) == 0x78, "Fade layout");
static_assert(offsetof(Fade, m_Channel) == 0x58, "Fade layout");
static_assert(offsetof(Fade, m_Name) == 0x60, "Fade layout");

/** The fade of a channel as the fade data describes it, drawn by a sub-process. */
class FadeStandard : public Fade {
public:
    /** Starts the fade `data` as a sub-process. */
    FadeStandard(u32 ch, const char* name, const FadeData* data, s32 msec, math::Vec3 center);
    ~FadeStandard() override;
    bool exec() override;
    bool isEnd() override;
    FadeSub* getSub() override;
    f32 getTime() override;
    void skip() override;
    bool isLoop() override;
    void setCenter(const f32* center) override;

    FadeSub* m_Sub;          // 0x78
    std::string m_SubName;   // 0x80
};
static_assert(sizeof(FadeStandard) == 0x98, "FadeStandard layout");
static_assert(offsetof(FadeStandard, m_Sub) == 0x78, "FadeStandard layout");
static_assert(offsetof(FadeStandard, m_SubName) == 0x80, "FadeStandard layout");

inline bool Manager::isBright(u32 ch) const {
    Fade* fade = m_Fades[ch];
    return fade == nullptr || (fade->m_Type == FADE_TYPE_IN && fade->isEnd());
}

}  // namespace fade
