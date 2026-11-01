#pragma once

// The emitters an eft::Effect is made of. eft::Emitter is the common base, a transform (eft::Srt)
// kept in the manager's list of emitters. eft::EffectEmitter plays a vfx emitter set; NormalEmitter
// is its only concrete form. eft::ModelEmitter shows a model instead. Class names come from the
// RTTI; method and member names are invented (NAME_PROVENANCE.md).

#include "gfx/models/effect_model_obj.h"
#include "eft/srt.h"
#include "nn/util/util_IntrusiveList.h"
#include "nn/vfx/vfx_Emitter.h"
#include "types.h"

namespace eft {

class Effect;

class Emitter : public Srt, public nn::util::IntrusiveListBaseNode<Emitter> {
public:
    ~Emitter() override;                          // 0x710092dec8
    void updateBind() override;                   // 0x710092eb60
    virtual bool calc() = 0;
    virtual void kill() = 0;
    virtual void pause() = 0;
    virtual void resume() = 0;
    virtual bool isLoop();                        // 0x7100930a3c
    virtual void setVisible(bool visible);        // 0x7100930a44
    virtual bool isVisible();                     // 0x7100930a48
    virtual void setStopCalc(bool stop);          // 0x7100930a50
    virtual void setEmissionRatioScale(f32 scale);     // 0x7100930a54
    virtual void setEmissionIntervalScale(f32 scale);  // 0x7100930a58
    virtual void setParticleLifeScale(f32 scale);      // 0x7100930a5c
    virtual void setColor0(const float32x4_t* color);  // 0x7100930a60
    virtual void setColor1(const float32x4_t* color);  // 0x7100930a64
    virtual void draw();                          // 0x710092eb5c
    virtual void finalize();                      // 0x710092eb64

    // 0xa8: the node in the manager's list of emitters
    Effect* m_Effect;  // 0xb8
    u8 pad_c0[0xc8 - 0xc0];
    u32 m_Category;  // 0xc8
    bool m_IsSuspended;  // 0xcc: its category is suspended (kept when it resumes)
    bool m_IsFinished;  // 0xcd
    bool m_IsSkip;  // 0xce
    u8 pad_cf[0xd0 - 0xcf];
    s16 m_Index;  // 0xd0: the slot in the effect's m_Emitters, -1 once detached
    u8 pad_d2[0x104 - 0xd2];
    f32 m_CalcSpeed;  // 0x104: 0 while paused
    u8 pad_108[0x160 - 0x108];
};

class EffectEmitter : public Emitter {
public:
    ~EffectEmitter() override;                    // 0x71009308a0
    void kill() override;                         // 0x710092f12c
    void draw() override;                         // 0x710092f184
    void updateBind() override;                   // 0x710092f188
    void finalize() override;                     // 0x710092f18c

    nn::vfx::Handle m_Handle;  // 0x160
};

class NormalEmitter : public EffectEmitter {
public:
    ~NormalEmitter() override;
    bool calc() override;                         // 0x710092f190
    void pause() override;                        // 0x710092f4b8
    void resume() override;                       // 0x710092f50c
    bool isLoop() override;                       // 0x710092f564
    void setVisible(bool visible) override;       // 0x7100930a1c
    bool isVisible() override;                    // 0x7100930a28
    void setStopCalc(bool stop) override;         // 0x7100930a30
    void setEmissionRatioScale(f32 scale) override;     // 0x710092f5c8
    void setEmissionIntervalScale(f32 scale) override;  // 0x710092f5f0
    void setParticleLifeScale(f32 scale) override;      // 0x710092f618
    void setColor0(const float32x4_t* color) override;  // 0x710092f640
    void setColor1(const float32x4_t* color) override;  // 0x710092f668
    void draw() override;                         // 0x710092f690
    void updateBind() override;                   // 0x710092f694

    u8 pad_170[0x171 - 0x170];
    bool m_IsVisible;   // 0x171
    bool m_IsStopCalc;  // 0x172
    u8 pad_173[0x180 - 0x173];
};

class ModelEmitter : public Emitter {
public:
    ~ModelEmitter() override;                     // 0x71009302dc
    bool calc() override;                         // 0x710093038c
    void kill() override;                         // 0x7100930a68
    void pause() override;                        // 0x7100930794
    void resume() override;                       // 0x71009307f4
    bool isLoop() override;                       // 0x7100930850
    void draw() override;                         // 0x7100930898
    void updateBind() override;                   // 0x710093089c

    bool m_IsKilled;  // 0x160
    gfx::models::EffectModelObj* m_Model;  // 0x168
};

}  // namespace eft
