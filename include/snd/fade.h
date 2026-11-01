#pragma once

// snd::Fade: a value that moves towards a target over time. The movement is one of three
// controllers built in the fade's own storage: over a fixed time (CtrlTypeTime), an
// attack-hold-decay-sustain-release envelope (CtrlTypeAHDSR) or a list of points
// (CtrlTypePoint). Times are in milliseconds and are turned into frames with
// snd::IProxy::GetFrameMilliSeconds. The class names are from RTTI.

#include "snd/proxy.h"
#include "types.h"

namespace snd {

// The interpolation between two values (0x7100096460): `curve` picks linear, the polynomial
// eases and the sine eases; `time` runs from 0 to `duration`.
f32 Interpolate(u32 curve, f32 from, f32 to, f32 time, f32 duration);

class Fade {
public:
    enum Type {
        TYPE_TIME,
        TYPE_AHDSR,
        TYPE_POINT,
    };

    class CtrlBase {
    public:
        CtrlBase() {}
        virtual ~CtrlBase() {}

        // Advances by `frames`; returns whether the value is still moving.
        virtual bool Update(f32 frames) = 0;
        virtual f32 GetValue() const { return m_Value; }
        // Jumps to `value`.
        virtual void SetValue(f32 value) = 0;
        // Starts moving towards `target`.
        virtual void Start(f32 target) = 0;

        f32 m_Value;
    };

    class CtrlTypeTime : public CtrlBase {
    public:
        CtrlTypeTime()
            : m_Time(0.0f), m_Curve(0), m_UseTime(false), m_Start(0.0f), m_Target(0.0f), m_Elapsed(0.0f),
              m_Duration(0.0f), m_CurrentCurve(0) {
            m_Value = 0.0f;
        }
        // Starts at `start` and moves to `target` over `time` (0x7100098af8).
        CtrlTypeTime(f32 start, f32 target, f32 time);

        bool Update(f32 frames) override;
        void SetValue(f32 value) override {
            m_Value = value;
            m_Start = value;
        }
        void Start(f32 target) override;

        // Moves to `target` over `time` (0x710009815c).
        void Set(f32 target, f32 time);
        // Restarts from `start` to `target` over `frames` (0x7100098cb8).
        void Reset(f32 start, f32 target, f32 frames);

        // The time and curve that Start uses when m_UseTime is set (from the fade data).
        f32 m_Time;
        u32 m_Curve;
        bool m_UseTime;
        f32 m_Start;
        f32 m_Target;
        f32 m_Elapsed;
        f32 m_Duration;
        u32 m_CurrentCurve;
    };

    explicit Fade(f32 time);
    explicit Fade(s32 time);
    Fade(f32 value, f32 time);
    // The fade of the fade data called `name` (snd::data::GetFadeData) (0x7100098450).
    explicit Fade(const char* name);
    virtual ~Fade();

    virtual void Update(f32 frames);

    // The current value, 0 without a controller (0x7100098a50).
    f32 GetValue() const;

private:
    union Storage {
        u8 bytes[0x88];
        u64 align;
    };

    Storage m_Storage;
    CtrlBase* m_Ctrl;
    Type m_Type;
    bool m_Active;
};

}  // namespace snd
