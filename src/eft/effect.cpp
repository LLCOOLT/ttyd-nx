#include "eft/data.h"

#include <new>

#include "eft/effect.h"
#include "eft/sound_signal.h"

#include "fs/elf_file.h"

namespace eft {

bool DataTable::load() {
    if (m_Data != nullptr || !m_File->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    m_Data = static_cast<const EffectData*>(m_File->getSymbol("eft::data::s_data"));
    const u32* dataCount = static_cast<const u32*>(m_File->getSymbol("eft::data::s_dataCount"));
    m_DataCount = dataCount != nullptr ? *dataCount : 0;
    m_Categories = m_File->getSymbol("eft::data::s_category");
    const u32* categoryCount =
        static_cast<const u32*>(m_File->getSymbol("eft::data::s_categoryCount"));
    m_CategoryCount = categoryCount != nullptr ? *categoryCount : 0;
    m_Cache.clear();
    return true;
}

void Effect::initialize(void* drawObj) {
    new (this) Effect;
    m_SoundSignalTarget = new SoundSignalTarget(this);
    m_GroupId = "";
    createEmitter(drawObj);
    createSubEmitter(drawObj);
    snd::Handle signal = m_SoundSignalTarget->m_Signal;
    snd::SoundSignal* soundSignal = GetSoundSignal(signal);
    snd::SoundSignal::Start(soundSignal);
    snd::SoundSignal::SetTarget(soundSignal, m_SoundSignalTarget, m_Data->m_Name);
    m_SoundSignalTarget->m_IsActive = true;
}

}  // namespace eft
