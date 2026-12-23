#include "snd/target_file.h"

#include "hid/joy_vibration.h"
#include "mem/manager.h"
#include "script/game.h"

namespace snd {

// A player on `motor`, added to the motor's list and connected to its mixer, under the
// vibration thread's mutex.
static hid::JoyVibration::Player* CreatePlayer(hid::JoyVibration::Motor* motor) {
    hid::JoyVibration::s_Mutex.Lock();
    hid::JoyVibration::Player* player =
        new (mem::g_Manager->Alloc(sizeof(hid::JoyVibration::Player), 0x10, 0))
            hid::JoyVibration::Player{motor};
    motor->m_Players.push_back(player);
    player->m_Connection.Connect(&player->m_Player, &motor->m_Mixer);
    hid::JoyVibration::s_Mutex.Unlock();
    return player;
}

// 0x71003c128c
TargetVibration::TargetVibration(Manager* owner, s32 npad) : TargetVibrationBase(owner, npad) {
    m_LeftPlayer = nullptr;
    m_RightPlayer = nullptr;
    m_IsPaused = false;
    m_IsMuted = false;
    m_Modulation.gainLow = 0.0f;
    m_Modulation.frequencyLow = 0.0f;
    m_Modulation.gainHigh = 0.0f;
    m_Modulation.frequencyHigh = 0.0f;
    m_LeftPlayer = CreatePlayer(&hid::g_Manager->m_JoyVibration->m_Left);
    m_RightPlayer = CreatePlayer(&hid::g_Manager->m_JoyVibration->m_Right);
    m_Modulation.gainLow = 1.0f;
    m_Modulation.frequencyLow = 1.0f;
    m_Modulation.gainHigh = 1.0f;
    m_Modulation.frequencyHigh = 1.0f;
    m_LeftPlayer->m_Player.SetModulationTo(&m_LeftPlayer->m_Owner->m_Mixer, m_Modulation);
    m_RightPlayer->m_Player.SetModulationTo(&m_RightPlayer->m_Owner->m_Mixer, m_Modulation);
}

// 0x71003c1480
TargetVibration::~TargetVibration() {
    if (m_LeftPlayer != nullptr) {
        m_LeftPlayer->destroy();
        m_LeftPlayer = nullptr;
    }
    if (m_RightPlayer != nullptr) {
        m_RightPlayer->destroy();
        m_RightPlayer = nullptr;
    }
}

// 0x71003c1530
void TargetVibration::UpdateAmplitude() {
    nn::hid::VibrationModulation modulation;
    f32 gain = (m_IsPaused | m_IsMuted) ? 0.0f : m_LeftScale;
    modulation = m_Modulation;
    modulation.gainLow *= gain;
    modulation.gainHigh *= gain;
    modulation.frequencyLow *= m_FrequencyRate;
    modulation.frequencyHigh *= m_FrequencyRate;
    m_LeftPlayer->m_Player.SetModulationTo(&m_LeftPlayer->m_Owner->m_Mixer, modulation);

    gain = (m_IsPaused | m_IsMuted) ? 0.0f : m_RightScale;
    modulation = m_Modulation;
    modulation.gainLow *= gain;
    modulation.gainHigh *= gain;
    modulation.frequencyLow *= m_FrequencyRate;
    modulation.frequencyHigh *= m_FrequencyRate;
    m_RightPlayer->m_Player.SetModulationTo(&m_RightPlayer->m_Owner->m_Mixer, modulation);
}

// 0x71003c160c
void TargetVibration::Load(const void* left, s32 leftSize, const void* right, s32 rightSize) {
    if (left != nullptr && leftSize != 0) {
        m_LeftPlayer->m_Player.Load(left, leftSize);
    }
    if (right != nullptr && rightSize != 0) {
        m_RightPlayer->m_Player.Load(right, rightSize);
    }
}

// Sets whether both vibrations repeat.
// 0x71003c1678
void TargetVibration::SetLoop(bool loop) {
    m_LeftPlayer->m_Player.SetLoop(loop);
    m_RightPlayer->m_Player.SetLoop(loop);
}

// 0x71003c16b4
void TargetVibration::Play() {
    auto& left = m_LeftPlayer->m_Player;
    left.SetCurrentPosition(0);
    left.Play();
    auto& right = m_RightPlayer->m_Player;
    right.SetCurrentPosition(0);
    right.Play();
}

// 0x71003c1704
void TargetVibration::PlayLeft() {
    auto& left = m_LeftPlayer->m_Player;
    left.SetCurrentPosition(0);
    left.Play();
}

// 0x71003c1734
void TargetVibration::PlayRight() {
    auto& right = m_RightPlayer->m_Player;
    right.SetCurrentPosition(0);
    right.Play();
}

// Whether the left or the right vibration still plays.
// 0x71003c1764
bool TargetVibration::IsPlaying() {
    if (m_LeftPlayer->m_Player.IsPlaying()) {
        return true;
    }
    return m_RightPlayer->m_Player.IsPlaying();
}

// 0x71003c17a8
void TargetVibration::Pause() { m_IsPaused = true; }

// 0x71003c17b4
void TargetVibration::Resume() { m_IsPaused = false; }

// 0x71003c17bc
void TargetVibration::Mute() { m_IsMuted = true; }

// 0x71003c17c8
void TargetVibration::Unmute() { m_IsMuted = false; }

// 0x71003c17d0
void TargetVibration::Stop() {
    m_LeftPlayer->m_Player.Stop();
    m_RightPlayer->m_Player.Stop();
}

// 0x71003c1800
void TargetVibration::Cancel() {
    m_LeftPlayer->m_Player.Stop();
    m_RightPlayer->m_Player.Stop();
}

// 0x71003c1830
void TargetVibration::SetCurrentPosition(s32 position) {
    m_LeftPlayer->m_Player.SetCurrentPosition(position);
    m_RightPlayer->m_Player.SetCurrentPosition(position);
}

// 0x71003c1868
void TargetVibration::SetCurrentPositions(s32 left, s32 right) {
    m_LeftPlayer->m_Player.SetCurrentPosition(left);
    m_RightPlayer->m_Player.SetCurrentPosition(right);
}

// Has nothing to set up.
// 0x71003c18a0
void TargetVibration::Initialize() {}

// Has nothing to take down.
// 0x71003c18a4
void TargetVibration::Finalize() {}

// Sets the strength of the left motor.
// 0x71003c18a8
void TargetVibration::SetLeftScale(f32 scale) { m_LeftScale = scale; }

// Sets the strength of the right motor.
// 0x71003c18b0
void TargetVibration::SetRightScale(f32 scale) { m_RightScale = scale; }

// Sets the factor of the vibration's frequencies.
// 0x71003c18b8
void TargetVibration::SetFrequencyRate(f32 rate) { m_FrequencyRate = rate; }

}  // namespace snd
