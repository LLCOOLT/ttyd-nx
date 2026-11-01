#pragma once

// snd::Env, snd::EnvBGM and snd::Wind: environment sounds placed in groups of elements with
// positions, each kind kept in its own pools. The library has one instance of each, reached
// through the snd::env, snd::envbgm and snd::wind functions (include/snd/snd.h). Only the parts
// decompiled so far are declared.

#include <vector>

#include "types.h"

namespace snd {

namespace data {

// The entries of "snd::data::s_envDataList", "snd::data::s_envBgmDataList" and
// "snd::data::s_windDataList", and their lookups by flag name (0x7100089b40, 0x7100089be0,
// 0x7100089c80).
struct EnvData;
struct EnvBGMData;
struct WindData;
const EnvData* GetEnvData(const char* name);
const EnvBGMData* GetEnvBGMData(const char* name);
const WindData* GetWindData(const char* name);

}  // namespace data

class Env {
public:
    class Group;
    class Element;
    class Pos;

    virtual ~Env();
};

class EnvBGM {
public:
    class Group;
    class Element;
    class Pos;

    // (0x710007b244)
    EnvBGM();
    virtual ~EnvBGM();

    // Plays the environment music of `data` (0x710007f040); Change switches to it from the
    // playing one (0x710007fa04).
    void Play(const data::EnvBGMData* data);
    void Change(const data::EnvBGMData* data);
    void Pause(f32 fade);
    void ResumePause(f32 fade);
    void Mute(f32 fade);
    void ResumeMute(f32 fade);
    // Silences every playing group to `rate` (0x7100080368).
    void Silent(f32 rate, f32 fade);
    void SetVolume(f32 vol, f32 fade);
    // The element `name` of the playing music (0x7100081134, 0x7100080fb8, 0x71000814f4,
    // 0x7100081640).
    void PlayElement(const char* name, f32 fade);
    void StopElement(const char* name, f32 fade);
    void SetVolumeElement(const char* name, f32 vol, f32 fade);
    void SetLPFElement(const char* name, f32 lpf, f32 fade);

    u8 pad_08[0x118 - 0x08];
    // The music that played last, which Resume plays again.
    const data::EnvBGMData* m_Last;
};

class Wind {
public:
    class Group;
    class Element;
    class Pos;

    // (0x71000825c4)
    Wind();
    virtual ~Wind();

    // Plays the wind of `data` (0x7100083754).
    void Play(const data::WindData* data);
    // Stops one playing group (0x710008360c).
    void Stop(Group* group, f32 fade);

    // The playing groups.
    std::vector<Group*> m_Groups;
    u8 pad_20[0x110 - 0x20];
    const data::WindData* m_Current;
    // The wind that played last, which Resume plays again.
    const data::WindData* m_Last;
    u8 pad_120[0x128 - 0x120];
};

namespace envbgm {

// The library's EnvBGM: created (0x710007bec4), destroyed (0x710007bef8), read (0x710007bf2c).
EnvBGM* Create();
void Destroy();
EnvBGM* GetInstance();

}  // namespace envbgm

namespace wind {

// The library's Wind: created (0x710008324c), destroyed (0x7100083280).
Wind* Create();
void Destroy();

}  // namespace wind

}  // namespace snd
