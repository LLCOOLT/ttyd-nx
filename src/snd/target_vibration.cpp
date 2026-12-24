#include "snd/target_file.h"

#include "hid/joy_vibration.h"
#include "mem/manager.h"
#include "script/game.h"

namespace snd {

/**
 * A player on `motor`, added to the motor's list and connected to its mixer, under the
 * vibration thread's mutex.
 */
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

TargetVibration::TargetVibration(Manager* owner, s32 npad) : TargetVibrationBase(owner, npad) {
    m_LeftPlayer = nullptr;
    m_RightPlayer = nullptr;
    m_IsMuted = false;
    m_IsPaused = false;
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

/** Hands the players the scaled modulation. */
void TargetVibration::UpdateAmplitude() {
    nn::hid::VibrationModulation modulation;
    f32 gain = (m_IsMuted | m_IsPaused) ? 0.0f : m_LeftScale;
    modulation = m_Modulation;
    modulation.gainLow *= gain;
    modulation.gainHigh *= gain;
    modulation.frequencyLow *= m_FrequencyRate;
    modulation.frequencyHigh *= m_FrequencyRate;
    m_LeftPlayer->m_Player.SetModulationTo(&m_LeftPlayer->m_Owner->m_Mixer, modulation);

    gain = (m_IsMuted | m_IsPaused) ? 0.0f : m_RightScale;
    modulation = m_Modulation;
    modulation.gainLow *= gain;
    modulation.gainHigh *= gain;
    modulation.frequencyLow *= m_FrequencyRate;
    modulation.frequencyHigh *= m_FrequencyRate;
    m_RightPlayer->m_Player.SetModulationTo(&m_RightPlayer->m_Owner->m_Mixer, modulation);
}

/** Loads the left and right vibration files. */
void TargetVibration::Load(const void* left, s32 leftSize, const void* right, s32 rightSize) {
    if (left != nullptr && leftSize != 0) {
        m_LeftPlayer->m_Player.Load(left, leftSize);
    }
    if (right != nullptr && rightSize != 0) {
        m_RightPlayer->m_Player.Load(right, rightSize);
    }
}

/** Sets whether both vibrations repeat. */
void TargetVibration::SetLoop(bool loop) {
    m_LeftPlayer->m_Player.SetLoop(loop);
    m_RightPlayer->m_Player.SetLoop(loop);
}

/** From the start: both motors, the left one, the right one. */
void TargetVibration::Play() {
    auto& left = m_LeftPlayer->m_Player;
    left.SetCurrentPosition(0);
    left.Play();
    auto& right = m_RightPlayer->m_Player;
    right.SetCurrentPosition(0);
    right.Play();
}

/** Plays the left vibration from its start. */
void TargetVibration::PlayLeft() {
    auto& left = m_LeftPlayer->m_Player;
    left.SetCurrentPosition(0);
    left.Play();
}

/** Plays the right vibration from its start. */
void TargetVibration::PlayRight() {
    auto& right = m_RightPlayer->m_Player;
    right.SetCurrentPosition(0);
    right.Play();
}

/** Whether the left or the right vibration still plays. */
bool TargetVibration::IsPlaying() {
    if (m_LeftPlayer->m_Player.IsPlaying()) {
        return true;
    }
    return m_RightPlayer->m_Player.IsPlaying();
}

/** A paused or muted vibration sends no amplitude. */
void TargetVibration::Mute() { m_IsMuted = true; }

void TargetVibration::Unmute() { m_IsMuted = false; }

void TargetVibration::Pause() { m_IsPaused = true; }

void TargetVibration::Resume() { m_IsPaused = false; }

/** Both stop both players. */
void TargetVibration::Stop() {
    m_LeftPlayer->m_Player.Stop();
    m_RightPlayer->m_Player.Stop();
}

/** Stops both vibrations, as Stop does. */
void TargetVibration::Cancel() {
    m_LeftPlayer->m_Player.Stop();
    m_RightPlayer->m_Player.Stop();
}

/** Moves both players to `position`, or each to its own. */
void TargetVibration::SetCurrentPosition(s32 position) {
    m_LeftPlayer->m_Player.SetCurrentPosition(position);
    m_RightPlayer->m_Player.SetCurrentPosition(position);
}

/** Moves the left and the right vibration to places of their own. */
void TargetVibration::SetCurrentPositions(s32 left, s32 right) {
    m_LeftPlayer->m_Player.SetCurrentPosition(left);
    m_RightPlayer->m_Player.SetCurrentPosition(right);
}

/** Has nothing to set up. */
void TargetVibration::Initialize() {}

/** Has nothing to take down. */
void TargetVibration::Finalize() {}

/** Sets the strength of the left motor. */
void TargetVibration::SetLeftScale(f32 scale) { m_LeftScale = scale; }

/** Sets the strength of the right motor. */
void TargetVibration::SetRightScale(f32 scale) { m_RightScale = scale; }

/** Sets the factor of the vibration's frequencies. */
void TargetVibration::SetFrequencyRate(f32 rate) { m_FrequencyRate = rate; }

}  // namespace snd
