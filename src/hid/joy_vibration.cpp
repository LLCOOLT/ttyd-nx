// hid::JoyVibration (in main between gfx::shapes::TextPane and the math library; the unit's
// static initialiser 0x71002772d0 ends it).

#include "hid/joy_vibration.h"

#include <mutex>

#include "mem/manager.h"

namespace hid {

namespace {

// The gain of both motor bands for setStrength's levels -2 to 1.
const f32 STRENGTH_GAINS[4] = {0.0f, 0.5f, 1.0f, 5.0f};

const s32 THREAD_STACK_SIZE = 0x2000;
const s32 THREAD_PRIORITY = 1;

}  // namespace

// 0x71002772d0 (_GLOBAL__sub_I_joy_vibration.cpp): registers the stack's destructor and
// initialises the mutex. The timer and the thread need no construction.
nn::os::TimerEventType JoyVibration::s_Timer;
nn::os::ThreadType JoyVibration::s_Thread;
std::unique_ptr<u8[]> JoyVibration::s_ThreadStack;
bool JoyVibration::s_Stop;
nn::os::Mutex JoyVibration::s_Mutex(false);

// 0x710027681c
void JoyVibration::Player::destroy() {
    Motor* owner = m_Owner;
    Player* self = this;
    std::lock_guard<nn::os::Mutex> lock(s_Mutex);
    m_Connection.Disconnect();
    owner->m_Players.remove(self);
    delete self;
}

// 0x71002768b4
JoyVibration::Motor::~Motor() {
    while (!m_Players.empty()) {
        Player* player = m_Players.back();
        Player* removed = player;
        std::lock_guard<nn::os::Mutex> lock(s_Mutex);
        player->m_Connection.Disconnect();
        m_Players.remove(removed);
        delete removed;
    }
    while (!m_Writers.empty()) {
        Writer* writer = m_Writers.back();
        std::lock_guard<nn::os::Mutex> lock(s_Mutex);
        writer->m_Connection.Disconnect();
        m_Writers.remove(writer);
        delete writer;
    }
}

// 0x7100276ea4
JoyVibration::JoyVibration() : m_NpadId(-1) {
    m_Modulation.gainLow = 1.0f;
    m_Modulation.frequencyLow = 1.0f;
    m_Modulation.gainHigh = 1.0f;
    m_Modulation.frequencyHigh = 1.0f;
    setNpad(0, 2);
}

// 0x7100276f88
void JoyVibration::setNpad(s32 npadId, nn::hid::NpadStyleSet style) {
    if (m_NpadId == npadId && m_Style == static_cast<s32>(style._storage[0])) {
        return;
    }
    m_NpadId = npadId;
    m_Style = style._storage[0];
    m_HandleCount = nn::hid::GetVibrationDeviceHandles(m_Handles, 2, m_NpadId, style);
    for (s32 i = 0; i < m_HandleCount; i++) {
        nn::hid::InitializeVibrationDevice(m_Handles[i]);
        nn::hid::VibrationDeviceInfo info;
        nn::hid::GetVibrationDeviceInfo(&info, m_Handles[i]);
        if (info.position == nn::hid::VibrationDevicePosition_Left) {
            m_Left.m_Handle = m_Handles[i];
            m_Left.m_Connection.Disconnect();
            m_Left.m_Target.SetVibrationDeviceHandle(m_Left.m_Handle);
            m_Left.m_Connection.Connect(&m_Left.m_Mixer, &m_Left.m_Target);
        } else if (info.position == nn::hid::VibrationDevicePosition_Right) {
            m_Right.m_Handle = m_Handles[i];
            m_Right.m_Connection.Disconnect();
            m_Right.m_Target.SetVibrationDeviceHandle(m_Right.m_Handle);
            m_Right.m_Connection.Connect(&m_Right.m_Mixer, &m_Right.m_Target);
        }
    }
}

// 0x71002770dc
void JoyVibration::setStrength(s32 level) {
    s32 index = level + 2;
    const f32* high = index >= 0 && index < 4 ? &STRENGTH_GAINS[index] : &m_Modulation.gainHigh;
    const f32* low = index >= 0 && index < 4 ? &STRENGTH_GAINS[index] : &m_Modulation.gainLow;
    f32 gainLow = *low;
    f32 gainHigh = *high;
    m_Modulation.gainLow = gainLow;
    m_Modulation.gainHigh = gainHigh;
    m_Left.m_Connection.SetModulation(m_Modulation);
    m_Right.m_Connection.SetModulation(m_Modulation);
}

// Not in main as a function of its own (inlined in ui::hud::winSettingVibeMain).
// FAKE: setStrength with the gain's address formed before the vibration is read (docs/FAKES.md).
void JoyVibration::setStrengthIndex(JoyVibration* const& vibration, s32 index) {
    const f32* gain = &STRENGTH_GAINS[index];
    JoyVibration* self = vibration;
    const f32* high = index >= 0 && index < 4 ? gain : &self->m_Modulation.gainHigh;
    const f32* low = index >= 0 && index < 4 ? gain : &self->m_Modulation.gainLow;
    f32 gainLow = *low;
    f32 gainHigh = *high;
    self->m_Modulation.gainLow = gainLow;
    self->m_Modulation.gainHigh = gainHigh;
    self->m_Left.m_Connection.SetModulation(self->m_Modulation);
    self->m_Right.m_Connection.SetModulation(self->m_Modulation);
}

// 0x7100277178
void JoyVibration::initialize() {
    s_ThreadStack.reset(static_cast<u8*>(mem::g_Manager->Alloc(THREAD_STACK_SIZE, 0x1000, 0)));
    s_Stop = false;
    nn::os::InitializeTimerEvent(&s_Timer, nn::os::EventClearMode_AutoClear);
    nn::os::CreateThread(&s_Thread, updateThread, nullptr, s_ThreadStack.get(), THREAD_STACK_SIZE, THREAD_PRIORITY);
    nn::os::SetThreadCoreMask(&s_Thread, -1, nn::os::GetThreadAvailableCoreMask());
    nn::os::SetThreadName(&s_Thread, "HID_VibrationNode");
    nn::os::StartThread(&s_Thread);
    nn::os::StartPeriodicTimerEvent(&s_Timer, nn::hid::VibrationNode::DefaultVibrationSampleInterval,
                                    nn::hid::VibrationNode::DefaultVibrationSampleInterval);
}

// 0x710027725c
void JoyVibration::updateThread(void* argument) {
    while (!s_Stop) {
        nn::os::WaitTimerEvent(&s_Timer);
        if (s_Mutex.TryLock()) {
            nn::hid::VibrationNode::Update();
            s_Mutex.Unlock();
        }
    }
}

}  // namespace hid
