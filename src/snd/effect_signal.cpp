// snd::EffectSignal: the effects that a model's animation starts.

#include "snd/effect_signal.h"

#include <stdio.h>
#include <string.h>

#include "snd/data/data.h"
#include "snd/evt/evt.h"
#include "snd/evt/trigger.h"
#include "snd/fnd/vec3.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/sound_signal_target.h"
#include "snd/target/base.h"

namespace snd {

EffectSignal::EffectSignal(Manager* owner, IEffectSignal* factory, const char* name, s32 channelNum)
    : Obj(owner, name), m_Node(), m_Target(nullptr), m_Channels(nullptr), m_DebugState(0), m_DebugName(), m_Suffix(),
      m_IsTriggerDisabled(false), m_IgnoresConsole(false), m_IsReleasing(false), m_ActiveChannels(0),
      m_ChannelNum(channelNum), m_Factory(factory) {
    Channel* channels = static_cast<Channel*>(Alloc(sizeof(Channel) * channelNum, ALLOC_ALIGNMENT));
    Channel* previous = m_Channels;
    m_Channels = channels;
    if (previous != nullptr) {
        Free(previous);
    }
    size_t offset = 0;
    for (s64 i = 0; i < m_ChannelNum; i++) {
        // FAKE: the annotation keeps the loop's offset from the start of the channels.
        Channel& channel = *reinterpret_cast<Channel*>(
            reinterpret_cast<u8*>(m_Channels) + __builtin_annotation(offset, "fake"));
        channel.m_Frame = -1.0f;
        channel.m_ElementNum = 0;
        channel.m_IsLooped = false;
        channel.m_IsRestarted = false;
        // FAKE: the annotation hides `0` from the optimiser.
        channel.m_Label[0] = static_cast<char>(__builtin_annotation(0, "fake"));
        channel.m_Data = nullptr;
        channel.m_Elements = nullptr;
        channel.m_TriggerSet.Invalidate();
        channel.m_Action.Invalidate();
        offset += sizeof(Channel);
    }
    m_DebugName[0] = '\0';
    m_Suffix[0] = '\0';
}

EffectSignal::~EffectSignal() {
    for (s32 i = 0; i < m_ChannelNum; i++) {
        StopAnime(this, i, false);
    }
    m_Target = nullptr;
    Channel* channels = m_Channels;
    m_ActiveChannels = 0;
    m_Channels = nullptr;
    if (channels != nullptr) {
        Free(channels);
        channels = m_Channels;
        m_Channels = nullptr;
        if (channels != nullptr) {
            Free(channels);
        }
    }
}

/** Gives the stopped signal back to its manager. */
void EffectSignal::Release() {
    if (m_Owner != nullptr) {
        m_Owner->DestroyStoppedEffectSignal(this);
    }
}

/** The frame's work: runs the active channels, or stops the signal once its release was asked for. */
void EffectSignal::Update() {
    if (m_IsReleasing) {
        m_Owner->StopEffectSignal(this);
        return;
    }
    if (m_ActiveChannels != 0 && m_Target != nullptr) {
        UpdateChannels();
    }
}

namespace {

/** Destroys the effect of `element` through `factory`, fading it out first when `fade`. */
inline void DestroyEffect(IEffectSignal* factory, EffectSignal::Element& element, bool fade) {
    if (element.m_Effect != nullptr) {
        if (fade) {
            element.m_Effect->fade();
        }
        factory->destroy(element.m_Effect);
    }
    element.m_Entry = nullptr;
    element.m_Effect = nullptr;
}

}  // namespace

/** The frame's work on every active channel, and the start of one effect. */
void EffectSignal::UpdateChannels() {
    bool isDisp = m_Target->isDisp();
    for (s32 i = 0; i < m_ChannelNum; i++) {
        Channel& channel = m_Channels[i];
        if (channel.m_Data == nullptr) {
            continue;
        }
        if (!isDisp) {
            // The target is gone: forget the effects that ended.
            for (s32 j = 0; j < channel.m_ElementNum; j++) {
                Element& element = channel.m_Elements[j];
                if (element.m_Entry != nullptr) {
                    if (element.m_Effect != nullptr) {
                        element.m_Effect->fade();
                        m_Factory->destroy(element.m_Effect);
                    }
                    element.m_Entry = nullptr;
                    element.m_Effect = nullptr;
                }
            }
            continue;
        }
        // Forget the effects that ended by themselves.
        for (s32 j = 0; j < channel.m_ElementNum; j++) {
            Element& element = channel.m_Elements[j];
            if (element.m_Entry != nullptr) {
                if (element.m_Effect != nullptr) {
                    if (element.m_Effect->isAlive()) {
                        continue;
                    }
                    m_Factory->destroy(element.m_Effect);
                }
                element.m_Entry = nullptr;
                element.m_Effect = nullptr;
            }
        }
        // The frame span since the last update; a loop or a jump back starts over.
        f32 last = channel.m_Frame;
        f32 frame;
        if (!m_Target->isEffect()) {
            f32 current = m_Target->getAnimeFrame(i);
            f32 end = m_Target->getAnimeEndFrame(i);
            frame = current > end ? end : current;
            if (last > frame) {
                if (last >= end - 2.0f) {
                    last = -1.0f;
                } else {
                    last = frame;
                }
            }
        } else {
            frame = last + g_Target->GetFrameCount();
        }
        channel.m_Frame = frame;
        if (last > frame) {
            last = channel.m_IsLooped ? -1.0f : frame;
        }
        if (m_IsTriggerDisabled) {
            continue;
        }
        s32 from = static_cast<s32>(last);
        s32 to = static_cast<s32>(frame);
        if (from != to) {
            // Stop the effects whose end frame was passed.
            for (s32 j = 0; j < channel.m_ElementNum; j++) {
                Element& element = channel.m_Elements[j];
                const data::EffectSignalEntry* stopped = element.m_Entry;
                if (stopped == nullptr || stopped->endFrame == 0) {
                    continue;
                }
                if (from < stopped->endFrame && stopped->endFrame <= to) {
                    if (element.m_Effect != nullptr) {
                        element.m_Effect->fade();
                        m_Factory->destroy(element.m_Effect);
                    }
                    element.m_Entry = nullptr;
                    element.m_Effect = nullptr;
                    element.m_IsStarted = false;
                }
            }
            // Start the effects whose frame was passed.
            const data::EffectSignalData* data = channel.m_Data;
            s32 entryNum = data->entryNum;
            bool& isRestarted = channel.m_IsRestarted;
            if (entryNum > 0) {
                const data::EffectSignalEntry* entries = data->entries;
                for (s32 j = 0; j < entryNum; j++) {
                    Element& element = channel.m_Elements[j];
                    const data::EffectSignalEntry& entry = entries[j];
                    if (entry.kind != data::EffectSignalEntry::KIND_EFFECT) {
                        continue;
                    }
                    bool restart = false;
                    if (!element.m_IsStarted && entry.frame == 0) {
                        restart = isRestarted;
                    }
                    bool due = (from < entry.frame && entry.frame <= to) || restart;
                    if (!m_IgnoresConsole) {
                        if (entry.console == data::EffectSignalEntry::CONSOLE_HANDHELD) {
                            due = g_Proxy->GetOutputMode() != data::EffectSignalEntry::CONSOLE_DOCKED && due;
                        } else if (entry.console == data::EffectSignalEntry::CONSOLE_DOCKED) {
                            due = g_Proxy->GetOutputMode() != data::EffectSignalEntry::CONSOLE_HANDHELD && due;
                        }
                    }
                    if (!due) {
                        continue;
                    }
                    if (entry.isDebug) {
                        char buf[0x40];
                        Sprintf(buf, sizeof(buf), "%s%s", entry.name, m_Suffix);
                        m_DebugState = 1;
                        std::strcpy(m_DebugName, buf);
                        continue;
                    }
                    bool keepsPlaying = entry.keepsPlaying;
                    bool started = element.m_IsStarted;
                    if (keepsPlaying) {
                        if (started) {
                            continue;
                        }
                        element.m_Entry = &entry;
                    } else {
                        element.m_Entry = &entry;
                        if (started && !entry.isLooped && element.m_Effect != nullptr) {
                            element.m_Effect->fade();
                            m_Factory->destroy(element.m_Effect);
                            element.m_Effect = nullptr;
                        }
                    }
                    CreateEffect(&channel, &element, &entry);
                    element.m_IsStarted = true;
                }
            }
            isRestarted = false;
        }
        // Move the effects that follow the target.
        for (s32 j = 0; j < channel.m_ElementNum; j++) {
            Element& element = channel.m_Elements[j];
            const data::EffectSignalEntry* entry = element.m_Entry;
            if (entry == nullptr) {
                continue;
            }
            EffectTarget* effect = element.m_Effect;
            if (effect == nullptr || entry->isDisabled || entry->isDebug || entry->atBone || entry->isAbsolute) {
                continue;
            }
            fnd::Vec3 pos = m_Target->getPosition();
            if (entry->offset[0] != 0.0f || entry->offset[1] != 0.0f || entry->offset[2] != 0.0f) {
                f32 x = pos.x, y = pos.y, z = pos.z;
                effect->setPosition(x + entry->offset[0], y + entry->offset[1], z + entry->offset[2]);
            } else {
                effect->setPosition(pos.x, pos.y, pos.z);
            }
        }
    }
}

/** Gives channel `index` animation data `data` of `target`: its elements made anew, the channel marked active. */
inline void EffectSignal::SetAnimeData(SoundSignalTarget* target, const data::EffectSignalData* data, s32 index) {
    if (index >= m_ChannelNum) {
        return;
    }
    m_Target = target;
    Channel& channel = m_Channels[index];
    channel.m_Data = data;
    channel.m_IsLooped = m_Target->isAnimeLooped(index);
    if (channel.m_Data != nullptr) {
        s32 num = channel.m_Data->entryNum;
        if (num > 0) {
            channel.m_ElementNum = num;
            Element* elements = static_cast<Element*>(Alloc(sizeof(Element) * num, ALLOC_ALIGNMENT));
            Element* old = channel.m_Elements;
            channel.m_Elements = elements;
            if (old != nullptr) {
                Free(old);
            }
            memset(channel.m_Elements, 0, sizeof(Element) * num);
        }
    }
    m_ActiveChannels |= 1 << (index & 0x1f);
    m_Owner->PlayEffectSignal(this);
}

/**
 * Starts the effects of animation `name` of `target` on channel `index`, stops those of channel
 * `index`, killing them if `kill`, and tells a channel its animation's frame. Static like
 * SoundSignal's.
 */
void EffectSignal::StartAnime(EffectSignal* signal, SoundSignalTarget* target, const char* name, s32 index) {
    if (index >= signal->m_ChannelNum) {
        return;
    }
    Channel* channel = &signal->m_Channels[index];
    // FAKE: takes the channel's address before the call of StopAnime.
    FAKE_VALUE(channel);
    StopAnime(signal, index, false);
    signal->m_Target = target;
    strcpy(channel->m_Label, name);
    channel->m_Data = nullptr;
    const char* signalName = signal->m_Owner->MakeEffectSignalName(signal->m_Target->getAnimeName(), name, -1);
    s32 id = signal->m_Owner->FindEffectSignalData(signalName);
    if (id != -1) {
        const data::EffectSignalData* data = data::GetEffectSignalData(id, false);
        channel->m_Data = data;
        signal->SetAnimeData(signal->m_Target, data, index);
        channel->m_Frame = -1.0f;
        signal->m_DebugState = 0;
        signal->m_DebugName[0] = '\0';
    }
    if (channel->m_Data == nullptr) {
        StopAnime(signal, index, false);
        return;
    }
    bool looped = signal->m_Target->isAnimeLooped(index);
    channel->m_IsRestarted = true;
    channel->m_IsLooped = looped;
    signal->m_ActiveChannels |= 1 << (index & 0x1f);
    signal->m_Owner->PlayEffectSignal(signal);
}

void EffectSignal::StopAnime(EffectSignal* signal, s32 index, bool kill) {
    if (index >= signal->m_ChannelNum) {
        return;
    }
    Channel& channel = signal->m_Channels[index];
    Element*& channelElements = channel.m_Elements;
    // Only while a channel plays.
    if (signal->m_ActiveChannels != 0) {
        for (s32 i = 0; i < channel.m_ElementNum; i++) {
            Element& element = channelElements[i];
            EffectTarget* effect = element.m_Effect;
            if (effect == nullptr) {
                continue;
            }
            if (kill) {
                if (effect->isAlive()) {
                    effect->kill();
                }
            } else if (effect->isAlive() && element.m_Entry != nullptr && element.m_Entry->killsOnStop) {
                effect->fade();
            }
            signal->m_Factory->destroy(element.m_Effect);
            element.m_Effect = nullptr;
        }
        if (channel.m_Elements != nullptr) {
            Element* elements = channel.m_Elements;
            channel.m_Elements = nullptr;
            Free(elements);
        }
        channel.m_ElementNum = 0;
        channel.m_Data = nullptr;
        channel.m_Frame = -1.0f;
        channel.m_IsLooped = false;
        channel.m_Label[0] = '\0';
        signal->m_DebugState = 0;
        signal->m_DebugName[0] = '\0';
        if (channel.m_TriggerSet.isValid()) {
            signal->m_Owner->m_TriggerManager->DestroyTriggerSet(channel.m_TriggerSet);
            channel.m_TriggerSet.clear();
        }
        if (channel.m_Action.isValid()) {
            signal->m_Owner->m_ActionManager->DestroyActionSet(channel.m_Action);
            channel.m_Action.clear();
        }
        signal->m_ActiveChannels &= ~(1u << (index & 0x1f));
        if (signal->m_ActiveChannels == 0) {
            signal->m_Owner->IdleEffectSignal(signal);
        }
    }
    signal->m_IsTriggerDisabled = false;
}

void EffectSignal::SetAnimeFrame(EffectSignal* signal, f32 frame, s32 index) {
    if (index >= signal->m_ChannelNum) {
        return;
    }
    Channel& channel = signal->m_Channels[index];
    channel.m_Frame = frame;
    if (!(frame < 0.0f) || channel.m_Data == nullptr) {
        return;
    }
    // Going back before the start: the effects of the first frame play again.
    s32 num = channel.m_Data->entryNum;
    const data::EffectSignalEntry* entries = channel.m_Data->entries;
    for (s32 i = 0; i < num; i++) {
        // Every element is tested with the first entry's kind.
        if (entries->kind != data::EffectSignalEntry::KIND_EFFECT) {
            continue;
        }
        Element& element = channel.m_Elements[i];
        element.m_IsStarted = false;
        if (element.m_Effect != nullptr && element.m_Effect->isAlive()) {
            element.m_Effect->kill();
            signal->m_Factory->destroy(element.m_Effect);
            element.m_Effect = nullptr;
        }
    }
    channel.m_IsRestarted = true;
}

/** Lets the frames start effects again. */
void EffectSignal::EnableTrigger() { m_IsTriggerDisabled = false; }

/** Creates the effect of an entry, at its bone or at its own place. */
void EffectSignal::CreateEffect(Channel* channel, Element* element, const data::EffectSignalEntry* entry) {
    char label[0x40];
    Sprintf(label, sizeof(label), "%s%s", entry->name, m_Suffix);
    if (entry->isDisabled) {
        return;
    }
    if (entry->atBone) {
        element->m_Effect = m_Factory->create(channel->m_Label, label, entry->bone,
                                              m_Target);
        return;
    }
    if (entry->isAbsolute) {
        element->m_Effect = m_Factory->create(channel->m_Label, label,
                                              entry->offset[0], entry->offset[1], entry->offset[2]);
        return;
    }
    fnd::Vec3 pos = m_Target->getPosition();
    if (entry->offset[0] == 0.0f && entry->offset[1] == 0.0f && entry->offset[2] == 0.0f) {
        element->m_Effect =
            m_Factory->create(channel->m_Label, label, pos.x, pos.y, pos.z);
    } else {
        f32 x = pos.x, y = pos.y, z = pos.z;
        element->m_Effect = m_Factory->create(channel->m_Label, label,
                                              x + entry->offset[0], y + entry->offset[1],
                                              z + entry->offset[2]);
    }
}

}  // namespace snd
