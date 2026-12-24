// The game's toolkit 3D engine (snd::Sound3DEngineGogoS): the toolkit's calculation of a sound's
// volume, pan, pitch and filter over the listeners, with the actor's distance rate.

#include <arm_neon.h>
#include <math.h>

#include "fake.h"
#include "nn/atk/atk_Sound3DEngine.h"
#include "nn/util/util_Vector.h"
#include "snd/gogo_s.h"
#include "snd/proxy_mem_snd.h"

namespace snd {

using nn::atk::Sound3DCalculator;
using nn::atk::Sound3DListener;
using nn::atk::Sound3DManager;

/**
 * The toolkit's calculation, with the distance to the listener scaled by the actor's rate when
 * GogoS::m_ScalesDistance is set.
 */
void Sound3DEngineGogoS::UpdateAmbientParam(nn::atk::SoundAmbientParam* out,
                                            const nn::atk::Sound3DManager* manager,
                                            const nn::atk::Sound3DParam* actor, u32 soundId,
                                            u32 updateFlags) {
    if (updateFlags & nn::atk::SOUND3D_UPDATE_PRIORITY) {
        out->priority = -manager->m_MaxPriorityReduction;
    }
    if (updateFlags & nn::atk::SOUND3D_UPDATE_FILTER) {
        out->biquadFilterValue = 0.0f;
    }
    if (updateFlags & nn::atk::SOUND3D_UPDATE_VOLUME) {
        out->volume = 0.0f;
    }

    const Sound3DManager::ListenerList& listenersList = manager->m_ListenerList;
    bool single = false;
    if (!listenersList.empty()) {
        // The pitch follows the listener only when there is one.
        s32 listeners = 0;
        for (Sound3DManager::ListenerList::const_iterator it = listenersList.begin();
             it != listenersList.end(); ++it) {
            listeners++;
        }
        if (listeners != 1) {
            updateFlags &= ~nn::atk::SOUND3D_UPDATE_PITCH;
        }
        // FAKE: the annotation hides `updateFlags` from the optimiser.
        updateFlags = __builtin_annotation(updateFlags, "fake");
        // The pan follows the listener only when one listener counts.
        s32 counted = 0;
        for (Sound3DManager::ListenerList::const_iterator it = listenersList.begin();
             it != listenersList.end(); ++it) {
            counted += it->m_OutputTypeFlags & 1;
        }
        single = counted == 1;
    }
    // FAKE: the annotation hides `updateFlags` from the optimiser.
    updateFlags = __builtin_annotation(updateFlags, "fake");

    for (Sound3DManager::ListenerList::const_iterator it = listenersList.begin();
         it != listenersList.end(); ++it) {
        const Sound3DListener& listener = *it;
        u32 rawFlags = listener.m_OutputTypeFlags;

        float actorToListener[4];
        float distance;
        if (updateFlags & (nn::atk::SOUND3D_UPDATE_VOLUME | nn::atk::SOUND3D_UPDATE_PRIORITY |
                           nn::atk::SOUND3D_UPDATE_FILTER | nn::atk::SOUND3D_UPDATE_PITCH)) {
            float32x4_t diff = vsubq_f32(vld1q_f32(actor->position), vld1q_f32(listener.m_Position));
            vst1q_f32(actorToListener, diff);
            distance = nn::util::neon::VectorLength(diff);
        } else {
            distance = 0.0f;
        }

        if (updateFlags & (nn::atk::SOUND3D_UPDATE_VOLUME | nn::atk::SOUND3D_UPDATE_PRIORITY)) {
            float scaled = distance;
            if (g_GogoS->m_ScalesDistance) {
                u8 rate = (actor->soundUserParam >> 8) & 0xff;
                if (rate != 100) {
                    scaled = distance * (rate / 100.0f * g_GogoS->m_DistanceScale);
                }
            }
            float volume;
            s32 priority;
            Sound3DCalculator::CalcVolumeAndPriority(&volume, &priority, *manager, listener, *actor,
                                                     scaled);
            if ((updateFlags & nn::atk::SOUND3D_UPDATE_VOLUME) && (rawFlags & 1)) {
                float cur = out->volume;
                out->volume = volume < cur ? cur : volume;
            }
            if (updateFlags & nn::atk::SOUND3D_UPDATE_PRIORITY) {
                s32 cur = out->priority;
                out->priority = priority < cur ? cur : priority;
            }
        }

        if (updateFlags & (nn::atk::SOUND3D_UPDATE_PAN | nn::atk::SOUND3D_UPDATE_SPAN)) {
            // FAKE: the annotation hides `rawFlags` from the optimiser.
            u32 flags = __builtin_annotation(rawFlags, "fake1") & 1;
            FAKE_VALUE(flags);
            if ((flags & single) == 1) {
                u32 panCounts = rawFlags;
                FAKE_VALUE(panCounts);
                panCounts &= 1;
                // FAKE: an empty asm hides `panCounts` from the optimiser.
                FAKE_VALUE(panCounts);
                float pan;
                float span;
                Sound3DCalculator::CalcPan(&pan, &span, *manager, listener, *actor, m_CalcPanParam);
                if ((updateFlags & nn::atk::SOUND3D_UPDATE_PAN) && panCounts) {
                    out->pan = pan;
                }
                if ((updateFlags & nn::atk::SOUND3D_UPDATE_SPAN) && panCounts) {
                    out->span = span;
                }
            }
        }

        if (updateFlags & nn::atk::SOUND3D_UPDATE_PITCH) {
            float pitch;
            Sound3DCalculator::CalcPitch(&pitch, *manager, listener, *actor, actorToListener,
                                         distance);
            out->pitch = pitch;
        }

        if (updateFlags & nn::atk::SOUND3D_UPDATE_FILTER) {
            float value;
            Sound3DCalculator::CalcBiquadFilterValue(&value, *manager, listener, *actor, distance);
            out->biquadFilterType = manager->m_BiquadFilterType;
            float cur = out->biquadFilterValue;
            out->biquadFilterValue = value < cur ? cur : value;
        }
    }
}

}  // namespace snd
