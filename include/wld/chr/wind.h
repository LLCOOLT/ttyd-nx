#pragma once

// How the wind sways a character (the object at Chr + 0xc88, 0x50 bytes, created the first time
// a `chr` wind native runs; the class name is not known). The sway follows a table of offsets
// that the rotation type selects; the wind fades in and out over a time in milliseconds.

#include "math/vector.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace wld {
namespace chr {

// The offsets of one rotation type (the values of the unit's table map).
struct WindTable {
    WindTable() : table(nullptr), size(0) {}
    WindTable(const math::Vec3* table_, s32 size_) : table(table_), size(size_) {}
    WindTable(const WindTable& other) : table(other.table), size(other.size) {}

    const math::Vec3* table;
    s32 size;
};

class Wind {
public:
    enum State {
        STATE_ON = 0,
        STATE_FADE_IN = 1,
        STATE_FADE_OUT = 2,
    };

    explicit Wind(const char* rotType)
        : m_Enabled(false), m_State(STATE_ON), m_Paused(false), m_Phase(0.0f) {
        clearOffset();
        m_RotScale = 1.0f;
        m_RotSpeed = 1.0f;
        m_FadeTime = 0.0f;
        m_FadeMsec = 0.0f;
        setRotType(rotType);
    }

    // Selects the offset table by name ("Chara", ...; 0x71004219b0).
    void setRotType(const char* rotType);
    // Once a frame (Chr::updateBefore): advances the fade and the phase, then the offset
    // (0x7100421b38).
    void update();

    // Zeroes the offset as a plain 16-byte value (two zero stores; Vec3's assignment would go
    // lane by lane).
    void clearOffset() { static_cast<nn::util::Vector3fType&>(m_Offset) = nn::util::Vector3fType(); }

    // The offset of the current phase, scaled by the fade.
    void updateOffset() {
        bool enabled = m_Enabled;
        u32 size = m_Table.size;
        if (enabled && size != 0) {
            f32 fade = m_State != STATE_ON ? m_FadeTime / m_FadeMsec : 1.0f;
            s32 index = static_cast<s32>(m_Phase);
            m_Offset = m_Table.table[index] * (fade * m_RotScale);
        }
    }

    bool m_Enabled;   // 0x0
    s32 m_State;      // 0x4
    bool m_Paused;    // 0x8
    WindTable m_Table;  // 0x10: the offsets of the rotation type
    math::Vec3 m_Offset;  // 0x20
    f32 m_Phase;      // 0x30: index into the table
    f32 m_RotScale;   // 0x34
    f32 m_RotSpeed;   // 0x38
    f32 m_FadeTime;   // 0x3c
    f32 m_FadeMsec;   // 0x40
    u8 pad_44[0x50 - 0x44];
};
static_assert(sizeof(Wind) == 0x50, "Wind layout");
static_assert(offsetof(Wind, m_Phase) == 0x30, "Wind layout");
static_assert(offsetof(Wind, m_FadeMsec) == 0x40, "Wind layout");

}  // namespace chr
}  // namespace wld
