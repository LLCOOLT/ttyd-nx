#pragma once

// hid::JoyVibration: the vibration of the Joy-Con pair (or controller) of one npad, built from
// the SDK's vibration nodes. hid::JoyPad creates it (constructor 0x71003116d0) and points it at
// the npad it reads (0x71003117dc). Each motor mixes the players and writers connected to it
// into its target, the device handle of the left or right motor. A thread ("HID_VibrationNode")
// updates the SDK's node graph at the sample interval. The class and member names are invented
// (NAME_PROVENANCE.md).

#include <list>
#include <memory>

#include "nn/hid/hid_Vibration.h"
#include "nn/os/os_Mutex.h"
#include "nn/os/os_Thread.h"
#include "nn/os/os_TimerEvent.h"
#include "types.h"

namespace hid {

class JoyVibration {
public:
    struct Motor;

    // A vibration file played into a motor.
    struct Player {
        // Disconnects the player, takes it off its motor and deletes it (0x710027681c).
        void destroy();

        Motor* m_Owner;                                  // 0x00
        nn::hid::VibrationPlayer m_Player;               // 0x08
        nn::hid::VibrationNodeConnection m_Connection;   // 0xd8
    };

    // A stream of vibration values written into a motor.
    struct Writer {
        Motor* m_Owner;                                  // 0x00
        nn::hid::VibrationWriter m_Writer;               // 0x08
        nn::hid::VibrationNodeConnection m_Connection;   // 0x48
    };

    // One motor: the mixer of its sources, connected to the device's target.
    struct Motor {
        Motor() : m_Handle() { m_Connection.Connect(&m_Mixer, &m_Target); }
        // Destroys the players and writers still connected (0x71002768b4).
        ~Motor();

        nn::hid::VibrationDeviceHandle m_Handle;      // 0x00
        nn::hid::VibrationMixer m_Mixer;              // 0x08
        nn::hid::VibrationTarget m_Target;            // 0x50
        nn::hid::VibrationNodeConnection m_Connection;  // 0xa0: mixer to target
        std::list<Player*> m_Players;                 // 0xd8
        std::list<Writer*> m_Writers;                 // 0xf0
    };

    // Starts on npad 0 with the style 2 (0x7100276ea4).
    JoyVibration();

    // Starts the thread that updates the vibration nodes (0x7100277178).
    static void initialize();
    // The thread: updates the nodes at each tick of the timer until s_Stop is set (0x710027725c).
    static void updateThread(void* argument);

    // Reads the device handles of the npad and connects each motor to its device
    // (0x7100276f88); nothing when the npad and style are the ones already set.
    void setNpad(s32 npadId, nn::hid::NpadStyleSet style);
    // Sets both gains of the modulation from STRENGTH_GAINS[level + 2] (level -2 to 1; other
    // levels keep the gains) and applies it to both motors (0x71002770dc).
    void setStrength(s32 level);
    // setStrength(index - 2) of the vibration `vibration` refers to.
    // FAKE: always_inline, so that it is inlined at every use, as in main.
    static __attribute__((always_inline)) void setStrengthIndex(JoyVibration* const& vibration, s32 index);

    nn::hid::NpadIdType m_NpadId;                  // 0x000: -1 until setNpad
    s32 m_Style;                                   // 0x004
    nn::hid::VibrationDeviceHandle m_Handles[2];   // 0x008
    s32 m_HandleCount;                             // 0x010
    Motor m_Left;                                  // 0x018
    Motor m_Right;                                 // 0x120
    nn::hid::VibrationModulation m_Modulation;     // 0x228

    // The update thread and what it uses (0x7102504f00 ... 0x7102505110).
    static nn::os::TimerEventType s_Timer;
    static nn::os::ThreadType s_Thread;
    static std::unique_ptr<u8[]> s_ThreadStack;
    static bool s_Stop;
    static nn::os::Mutex s_Mutex;
};
static_assert(sizeof(JoyVibration) == 0x238, "JoyVibration layout");
static_assert(offsetof(JoyVibration, m_Modulation) == 0x228, "JoyVibration layout");
static_assert(sizeof(JoyVibration::Player) == 0x110, "JoyVibration::Player layout");
static_assert(offsetof(JoyVibration::Player, m_Connection) == 0xd8, "JoyVibration::Player layout");
static_assert(sizeof(JoyVibration::Writer) == 0x80, "JoyVibration::Writer layout");
static_assert(offsetof(JoyVibration::Writer, m_Connection) == 0x48, "JoyVibration::Writer layout");
static_assert(sizeof(JoyVibration::Motor) == 0x108, "JoyVibration::Motor layout");
static_assert(offsetof(JoyVibration::Motor, m_Writers) == 0xf0, "JoyVibration::Motor layout");

}  // namespace hid
