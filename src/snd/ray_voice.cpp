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

/** No voices to test yet. */
RayVoice::RayVoice() {}

/** Has nothing to free. */
RayVoice::~RayVoice() {}

/** Tests every entry in use, within this frame's budget of segment length. */
void RayVoice::Update() {
    m_Length = 0.0f;
    for (Entry& entry : m_Entries) {
        if (entry.m_State == 1) {
            Trace(entry, false);
        }
    }
    m_LastLength = m_Count > 0 ? m_Length : 0.0f;
}

/**
 * Tests the points of `entry`, and sets its voice's volume and filter (`immediate`: at once,
 * else over 300 ms).
 */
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
    // A voice that cannot be heard anyway.
    if (voice->GetCurrentVolume() < 0.01f) {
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
        math::RotateDir(x, z, angle);
        math::Vec3 pos = base + math::Vec3(x, y, z);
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

/**
 * Adds `voice` played by `actor` (`width` and `height` place the points, `strength` scales the
 * occlusion, `count` points are tested), replacing the oldest entry when all are in use.
 */
void RayVoice::Add(Handle& voiceHandle, Handle& actorHandle, f32 width, f32 height, f32 strength, s32 count) {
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
    if (!voice->IsOption(data::VoiceBuffer::OPTION_WALL_CHECK) || pouch::g_PouchData->inBattle ||
        voice->IsOption(data::VoiceBuffer::OPTION_SILHOUETTE_LPF)) {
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
    for (s32 i = 0; i < ENTRY_MAX; i++) {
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
    // FAKE: the voice's handle is copied member by member, with the height of the first point worked out in between,
    // which only fixes the order.
    u64 serial = voiceHandle.m_Serial;
    f32 bottom = (height * 0.0f) / 3.0f + 0.2f;
    entry->m_Voice.m_Serial = serial;
    entry->m_Voice.m_Index = voiceHandle.m_Index;
    entry->m_Actor = actorHandle;
    entry->m_Height = height;
    entry->m_Width = width;
    entry->m_PointCount = count;
    entry->m_Strength = strength;
    for (s32 i = 0; i < 5; i++) {
        entry->m_Points[i].m_Enabled = 1;
    }
    // Three points up the front of the actor and one to each side.
    f32 front = width * 0.8f + 0.0f;
    entry->m_Points[0].m_Offset = math::Vec3(0.0f, bottom, front);
    entry->m_Points[1].m_Offset = math::Vec3(0.0f, height / 3.0f + 0.2f, front);
    entry->m_Points[2].m_Offset = math::Vec3(0.0f, (height + height) / 3.0f + 0.2f, front);
    entry->m_Points[3].m_Offset = math::Vec3(-width, height * 0.5f + 0.2f, width * 0.4f + 0.0f);
    entry->m_Points[4].m_Offset = math::Vec3(width, height * 0.5f + 0.2f, width * 0.4f + 0.0f);
    m_Count++;
    Trace(*entry, true);
}

}  // namespace snd
