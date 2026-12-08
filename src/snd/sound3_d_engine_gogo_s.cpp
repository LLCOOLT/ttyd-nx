// The game's toolkit 3D engine (snd::Sound3DEngineGogoS): the toolkit's calculation of a sound's
// volume, pan, pitch and filter over the listeners, with the actor's distance rate.

#include <math.h>

#include "nn/atk/atk_Sound3DEngine.h"
#include "snd/gogo_s.h"
#include "snd/proxy_mem_snd.h"

namespace snd {

using nn::atk::Sound3DCalculator;
using nn::atk::Sound3DListener;
using nn::atk::Sound3DManager;

// 0x7100868a78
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
    bool single;
    if (listenersList.empty()) {
        single = false;
    } else {
        // The pitch follows the listener only when there is one.
        s32 listeners = 0;
        for (Sound3DManager::ListenerList::const_iterator it = listenersList.begin();
             it != listenersList.end(); ++it) {
            listeners++;
        }
        if (listeners != 1) {
            updateFlags &= ~nn::atk::SOUND3D_UPDATE_PITCH;
        }
        // The pan follows the listener only when one listener counts.
        s32 counted = 0;
        for (Sound3DManager::ListenerList::const_iterator it = listenersList.begin();
             it != listenersList.end(); ++it) {
            counted += it->m_OutputTypeFlags & 1;
        }
        single = counted == 1;
    }

    for (Sound3DManager::ListenerList::const_iterator it = listenersList.begin();
         it != listenersList.end(); ++it) {
        const Sound3DListener& listener = *it;
        bool counts = listener.m_OutputTypeFlags & 1;

        float actorToListener[4];
        float distance;
        if (updateFlags & (nn::atk::SOUND3D_UPDATE_VOLUME | nn::atk::SOUND3D_UPDATE_PRIORITY |
                           nn::atk::SOUND3D_UPDATE_FILTER | nn::atk::SOUND3D_UPDATE_PITCH)) {
            float sum = 0.0f;
            for (s32 i = 0; i < 4; i++) {
                actorToListener[i] = actor->position[i] - listener.m_Position[i];
                sum += actorToListener[i] * actorToListener[i];
            }
            distance = sqrtf(sum);
        } else {
            distance = 0.0f;
        }

        if (updateFlags & (nn::atk::SOUND3D_UPDATE_VOLUME | nn::atk::SOUND3D_UPDATE_PRIORITY)) {
            float scaled = distance;
            if (g_GogoS->m_Flag524) {
                u8 rate = (actor->soundUserParam >> 8) & 0xff;
                if (rate != 100) {
                    scaled = distance * (rate / 100.0f * g_GogoS->m_Value528);
                }
            }
            float volume;
            s32 priority;
            Sound3DCalculator::CalcVolumeAndPriority(&volume, &priority, *manager, listener, *actor,
                                                     scaled);
            if ((updateFlags & nn::atk::SOUND3D_UPDATE_VOLUME) && counts) {
                out->volume = volume < out->volume ? out->volume : volume;
            }
            if (updateFlags & nn::atk::SOUND3D_UPDATE_PRIORITY) {
                out->priority = priority < out->priority ? out->priority : priority;
            }
        }

        if ((updateFlags & (nn::atk::SOUND3D_UPDATE_PAN | nn::atk::SOUND3D_UPDATE_SPAN)) &&
            counts && single) {
            float pan;
            float span;
            Sound3DCalculator::CalcPan(&pan, &span, *manager, listener, *actor, m_CalcPanParam);
            if (updateFlags & nn::atk::SOUND3D_UPDATE_PAN) {
                out->pan = pan;
            }
            if (updateFlags & nn::atk::SOUND3D_UPDATE_SPAN) {
                out->span = span;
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
            out->biquadFilterValue =
                value < out->biquadFilterValue ? out->biquadFilterValue : value;
        }
    }
}

}  // namespace snd
