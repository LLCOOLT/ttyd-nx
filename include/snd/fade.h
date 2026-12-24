#pragma once

// snd::Fade: a value that moves towards a target over time. The movement is one of three
// controllers built in the fade's own storage: over a fixed time (CtrlTypeTime), an
// attack-hold-decay-sustain-release envelope (CtrlTypeAHDSR) or a list of points
// (CtrlTypePoint). Times are in milliseconds and are turned into frames with
// snd::IProxy::GetFrameMilliSeconds. The class names are from RTTI.

#include "snd/data/data.h"
#include "snd/proxy.h"
#include "types.h"

namespace snd {

/** The curves of Interpolate: the same as math::MOVE_TYPE_*, whose names they have. */
enum Curve : u32 {
    CURVE_LINEAR,
    // Starting slowly: the second, third and fourth power of the time.
    CURVE_ACCEL,
    CURVE_DOUBLE_ACCEL,
    CURVE_TRIPLE_ACCEL,
    // Ending slowly, likewise.
    CURVE_DECEL,
    CURVE_DOUBLE_DECEL,
    CURVE_TRIPLE_DECEL,
    // Swinging round the end value: less and less, faster and faster, and more and more.
    CURVE_GEMINI,
    CURVE_BURURUN,
    CURVE_BURURUN_DECEL,
    // Bouncing back from the end value, less and less.
    CURVE_BOUND,
    // Half a cosine wave, applied once, twice and three times.
    CURVE_SIN,
    CURVE_DOUBLE_SIN,
    CURVE_TRIPLE_SIN,
    // A quarter of a wave: fast at the start, or fast at the end.
    CURVE_SIN_ACCEL,
    CURVE_SIN_DECEL,
    CURVE_EASE_IN_OUT,
};

/** The value between `from` and `to` at `time` of `duration` along the curve `curve` (a Curve). */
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
        explicit CtrlBase(f32 value) : m_Value(value) {}
        virtual ~CtrlBase() {}

        /** Advances by `frames`; returns whether the value is still moving. */
        virtual bool Update(f32 frames) = 0;
        virtual f32 GetValue() const { return m_Value; }
        /** Jumps to `value`. */
        virtual void SetValue(f32 value) = 0;
        /** Starts moving towards `target`. */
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
        /** Takes the time and curve of the fade data, if any. */
        explicit CtrlTypeTime(const data::FadeData::Time* data);
        /** Starts at `start` and moves to `target` over `time`. */
        CtrlTypeTime(f32 start, f32 target, f32 time);

        bool Update(f32 frames) override;
        void SetValue(f32 value) override {
            m_Value = value;
            m_Start = value;
        }
        void Start(f32 target) override;

        /** Moves to `target` over `time`. */
        void Set(f32 target, f32 time);
        /** Restarts from `start` to `target` over `frames`. */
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

    /**
     * An attack-hold-decay-sustain-release envelope. The data part (times in milliseconds) is
     * what the fade data gives; Start turns it into frames.
     */
    class CtrlTypeAHDSR : public CtrlBase {
    public:
        enum State {
            STATE_START,
            STATE_ATTACK,
            STATE_HOLD,
            STATE_DECAY,
            STATE_SUSTAIN,
            STATE_RELEASE,
            // Set by the voices: stopped without a release, and finished.
            STATE_STOPPED,
            STATE_DONE,
        };

        CtrlTypeAHDSR();
        /** Takes the envelope of the fade data. */
        explicit CtrlTypeAHDSR(const data::FadeData::AHDSR* data);

        bool Update(f32 frames) override;
        void SetValue(f32 value) override {}
        void Start(f32 target) override;

        /** Sets the envelope in milliseconds and the release time alone. */
        void Set(f32 attack, f32 hold, f32 decay, f32 sustain, f32 release);
        void SetRelease(f32 release);
        /**
         * Takes the release time and curve of `fade`'s time controller: always if `force`, else
         * when it is longer than the envelope's.
         */
        void SetRelease(Fade fade, bool force);

        /** Back to the start of the envelope: the data's envelope if there is one, else none. */
        void Init() {
            if (m_UseData) {
                Start(0.0f);
            } else {
                m_Value = 1.0f;
                m_AttackElapsed = 0.0f;
                m_HoldElapsed = 0.0f;
                m_DecayElapsed = 0.0f;
                m_ReleaseElapsed = 0.0f;
                m_Attack = 0.0f;
                m_Hold = 0.0f;
                m_Decay = 0.0f;
                m_Release = 0.0f;
                m_AttackCurve = 0;
                m_DecayCurve = 0;
                m_ReleaseCurve = 0;
                m_Sustain = 1.0f;
                m_State = STATE_START;
            }
        }

        f32 m_DataAttack;
        u32 m_DataAttackCurve;
        f32 m_DataHold;
        f32 m_DataDecay;
        u32 m_DataDecayCurve;
        f32 m_DataSustain;
        f32 m_DataRelease;
        u32 m_DataReleaseCurve;
        bool m_UseData;
        State m_State;
        f32 m_AttackElapsed;
        f32 m_HoldElapsed;
        f32 m_DecayElapsed;
        f32 m_Sustain;
        f32 m_ReleaseElapsed;
        f32 m_Attack;
        f32 m_Hold;
        f32 m_Decay;
        f32 m_Release;
        f32 m_From;
        u32 m_AttackCurve;
        u32 m_DecayCurve;
        u32 m_ReleaseCurve;
    };

    /** Up to eight points, each reached from the one before over its time. */
    class CtrlTypePoint : public CtrlBase {
    public:
        static const s32 POINT_COUNT = 8;

        struct Point {
            Point() : value(0.0f), time(0.0f), curve(0) {}

            f32 value;
            f32 time;
            u32 curve;
        };

        CtrlTypePoint() : m_From(0.0f), m_To(0.0f), m_Elapsed(0.0f), m_Duration(0.0f), m_Curve(0), m_Index(-1) {
            m_Value = 0.0f;
            for (s32 i = 0; i < POINT_COUNT; i++) {
                m_Points[i].value = 0.0f;
                m_Points[i].time = 0.0f;
                m_Points[i].curve = 0;
            }
            m_UseData = false;
        }
        /** Takes the points of the fade data, if any, and heads for the first one. */
        explicit CtrlTypePoint(const data::FadeData::Point* data);

        bool Update(f32 frames) override;
        void SetValue(f32 value) override {
            m_Value = value;
            m_From = value;
        }
        void Start(f32 target) override;

        Point m_Points[POINT_COUNT];
        bool m_UseData;
        f32 m_From;
        f32 m_To;
        f32 m_Elapsed;
        f32 m_Duration;
        u32 m_Curve;
        // The point being moved to, -1 when done.
        s32 m_Index;
    };

    explicit Fade(f32 time);
    explicit Fade(s32 time);
    Fade(f32 value, f32 time);
    /** The fade of the fade data called `name` (snd::data::GetFadeData). */
    explicit Fade(const char* name);
    Fade(const Fade& fade);
    virtual ~Fade();

    /**
     * Takes `fade`'s kind of controller and its settings. The plain assignment copies the members
     * as they are.
     */
    void Assign(const Fade& fade);

    virtual void Update(f32 frames);

    /** The current value, 0 without a controller. */
    f32 GetValue() const;
    /** Moves from the current value to `target` the way `fade` does. */
    void Set(f32 target, const Fade& fade);

private:
    union Storage {
        u8 bytes[0x88];
        u64 align;
    };

    /** Builds the controller of the fade data called `name`. */
    void Load(const char* name);

    /** The controller as a `T`, if it is of kind `type`. */
    template <typename T>
    T* GetCtrl(Type type) const {
        return m_Type == type ? static_cast<T*>(m_Ctrl) : nullptr;
    }

    Storage m_Storage;
    CtrlBase* m_Ctrl;
    Type m_Type;
    bool m_Active;

    friend class CtrlTypeAHDSR;
};

}  // namespace snd
