#pragma once

// The vibration classes and functions of the NintendoSDK's nn::hid that the game imports. The
// class sizes are the gaps the game's objects leave for them (hid::JoyVibration); the storage is
// opaque.

#include <stdint.h>

#include "nn/hid/hid_Npad.h"
#include "nn/os/os_Tick.h"

namespace nn {
namespace hid {

struct VibrationDeviceHandle {
    uint32_t _storage;
};

struct VibrationDeviceInfo {
    uint32_t deviceType;
    uint32_t position;  // 1: left, 2: right
};

enum VibrationDevicePosition {
    VibrationDevicePosition_Left = 1,
    VibrationDevicePosition_Right = 2,
};

struct VibrationModulation {
    float gainLow;
    float frequencyLow;
    float gainHigh;
    float frequencyHigh;
};

int GetVibrationDeviceHandles(VibrationDeviceHandle* handles, int count, const NpadIdType& npadId, NpadStyleSet style);
void InitializeVibrationDevice(const VibrationDeviceHandle& handle);
void GetVibrationDeviceInfo(VibrationDeviceInfo* info, const VibrationDeviceHandle& handle);

class VibrationNode {
public:
    // The interval VibrationNode::Update expects (nn::hid::VibrationNode::DefaultVibrationSampleInterval).
    static const TimeSpan DefaultVibrationSampleInterval;

    /** Updates every node (call once per sample interval). */
    static void Update();
    /** The modulation of the connection from this node to `destination`. */
    void SetModulationTo(const VibrationNode* destination, const VibrationModulation& modulation);

protected:
    unsigned char _storage[0x48];
} __attribute__((aligned(8)));

class VibrationMixer : public VibrationNode {
public:
    VibrationMixer();
    ~VibrationMixer();
};

class VibrationTarget : public VibrationNode {
public:
    VibrationTarget();
    ~VibrationTarget();
    void SetVibrationDeviceHandle(const VibrationDeviceHandle& handle);

private:
    unsigned char _target[0x50 - 0x48];
};

class VibrationPlayer : public VibrationNode {
public:
    VibrationPlayer();
    ~VibrationPlayer();
    void Load(const void* data, size_t size);
    void Play();
    void Stop();
    bool IsPlaying() const;
    void SetLoop(bool loop);
    void SetCurrentPosition(int position);

private:
    unsigned char _player[0xd0 - 0x48];
};

/**
 * 0x40 bytes in the game's objects, less than the other nodes: the real class layout is not
 * known, so the node base is left out here.
 */
class VibrationWriter {
public:
    ~VibrationWriter();

private:
    unsigned char _storage[0x40];
} __attribute__((aligned(8)));
static_assert(sizeof(VibrationWriter) == 0x40, "VibrationWriter layout");

class VibrationNodeConnection {
public:
    VibrationNodeConnection();
    ~VibrationNodeConnection();
    void Connect(VibrationNode* source, VibrationNode* destination);
    void Disconnect();
    void SetModulation(const VibrationModulation& modulation);

private:
    unsigned char _storage[0x38];
} __attribute__((aligned(8)));

}  // namespace hid
}  // namespace nn
