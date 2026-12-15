// The occlusion of voices by the map (unit snd/ray_voice): segments from the camera to points
// around a voice's actor are tested against the collision each frame, and the share of them
// blocked lowers the voice and closes its low-pass filter.

#include "snd/gogo_s.h"

#include <math.h>

#include "math/angle.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/actor.h"
#include "snd/fade.h"
#include "snd/fnd/vec3.h"
#include "snd/voice.h"
#include "wld/cam/manager.h"
#include "wld/manager.h"

namespace snd {

// The collision the segments are tested against (everything that blocks sound).
static const u64 RAY_VOICE_COLLISION_MASK = 0x210b6e080110b1dULL;

// 0x710083a8b0
RayVoice::RayVoice() {
    for (Entry& entry : m_Entries) {
        for (Point& point : entry.m_Points) {
            point.m_Enabled = 0;
        }
        entry.m_Height = 0.0f;
        entry.m_Width = 0.0f;
        entry.m_PointCount = 0;
        entry.m_Strength = 0.0f;
        entry.m_State = 0;
    }
    m_Enabled = true;
    m_Count = 0;
    m_Max = 5;
    m_LengthMax = 1000.0f;
}

// 0x710083b028
RayVoice::~RayVoice() {}

// 0x710083b054
void RayVoice::Update() {
    m_Length = 0.0f;
    for (Entry& entry : m_Entries) {
        if (entry.m_State == 1) {
            Trace(entry, false);
        }
    }
    m_LastLength = m_Count > 0 ? m_Length : 0.0f;
}

// 0x710083bc40
void RayVoice::Trace(Entry& entry, bool immediate) {
    if (m_Length >= m_LengthMax) {
        return;
    }
    Actor* actor = entry.m_Actor.Get<Actor>();
    Voice* voice = entry.m_Voice.Get<Voice>();
    if (actor == nullptr || voice == nullptr) {
        // The voice or its actor is gone: the entry is free again.
        m_Count--;
        entry.m_State = 0;
        return;
    }
    // FIXME: slot 40 of the voice, GetStopTime (the f32 at 0x9a4), taken as its volume.
    if (voice->GetStopTime() < 0.01f) {
        return;
    }
    // The eye and the look-at point of the current camera.
    gfx::cam::View* view = g_Wld->m_CamManager->current()->m_View;
    math::Vec3 eye = view->m_Eye;
    math::Vec3 target = view->m_At;
    f32 angle = math::AngleABf(eye, target);
    fnd::Vec3 center = actor->GetPos();
    math::Vec3 base(center.x, center.y, center.z);

    s32 blocked = 0;
    for (s32 i = 0; i < entry.m_PointCount; i++) {
        Point& point = entry.m_Points[i];
        if (point.m_Enabled != 1) {
            continue;
        }
        // The point turned with the camera, around the actor.
        f32 x = point.m_Offset.get_x();
        f32 y = point.m_Offset.get_y();
        f32 z = point.m_Offset.get_z();
        f32 rad = angle * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        f32 s = sinf(rad);
        f32 c = cosf(rad);
        math::Vec3 pos = base + math::Vec3(x * c - z * s, y, x * s + z * c);
        CollisionSegment segment;
        segment.m_Start = eye;
        segment.m_End = pos;
        f32 length = (segment.m_Start - segment.m_End).Length();
        if (isnan(length)) {
            length = 0.0f;
        }
        m_Length += length;
        if (m_Length >= m_LengthMax) {
            return;
        }
        CollisionResult result;
        if (g_CollisionScene->checkSegment(&result, segment, nullptr, RAY_VOICE_COLLISION_MASK)) {
            blocked++;
        }
    }
    f32 occlusion = static_cast<f32>(blocked) / static_cast<f32>(entry.m_PointCount) * 0.8f * entry.m_Strength;
    f32 volume = 1.0f - occlusion;
    f32 time = immediate ? 0.0f : 300.0f;
    Param* param = voice;
    param->SetVolume(volume, Fade(time));
    param->SetLpf(occlusion, time);
}

// 0x710083b58c
void RayVoice::Add(f32 width, f32 height, f32 strength, Handle& voiceHandle, Handle& actorHandle, s32 count) {
    if (!m_Enabled) {
        return;
    }
    if (actorHandle.GetPtr() == nullptr) {
        return;
    }
    Voice* voice = voiceHandle.Get<Voice>();
    if (voice == nullptr) {
        return;
    }
    if (!voice->IsOption(0x12) || pouch::g_PouchData->gameoverNoCheck || voice->IsOption(0x11)) {
        return;
    }
    if (m_Count >= m_Max) {
        // Full: the entry whose voice is gone, else the one of the oldest voice, makes room.
        u64 oldestCount = ~0ULL;
        Entry* oldest = nullptr;
        for (Entry& entry : m_Entries) {
            if (entry.m_State == 0) {
                continue;
            }
            Voice* other = entry.m_Voice.Get<Voice>();
            if (other == nullptr) {
                oldest = &entry;
                break;
            }
            if (oldestCount > other->m_PlayCount) {
                oldest = &entry;
                oldestCount = other->m_PlayCount;
            }
        }
        if (oldest == nullptr) {
            return;
        }
        oldest->m_State = 0;
    }
    s32 idx = -1;
    for (s32 i = 0; i < 16; i++) {
        if (m_Entries[i].m_State == 0) {
            m_Entries[i].m_State = 1;
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        return;
    }
    Entry* entry = &m_Entries[idx];
    entry->m_Voice = voiceHandle;
    entry->m_Actor = actorHandle;
    entry->m_Height = height;
    entry->m_Strength = strength;
    entry->m_PointCount = count;
    entry->m_Width = width;
    // Three points up the front of the actor and one to each side.
    f32 front = width * 0.8f + 0.0f;
    entry->m_Points[0].m_Offset = math::Vec3(0.0f, (height * 0.0f) / 3.0f + 0.2f, front);
    entry->m_Points[1].m_Offset = math::Vec3(0.0f, height / 3.0f + 0.2f, front);
    entry->m_Points[2].m_Offset = math::Vec3(0.0f, (height + height) / 3.0f + 0.2f, front);
    f32 side = width * 0.4f + 0.0f;
    f32 middle = height * 0.5f + 0.2f;
    entry->m_Points[3].m_Offset = math::Vec3(-width, middle, side);
    entry->m_Points[4].m_Offset = math::Vec3(width, middle, side);
    for (s32 i = 0; i < 5; i++) {
        entry->m_Points[i].m_Enabled = 1;
    }
    m_Count++;
    Trace(*entry, true);
}

}  // namespace snd
