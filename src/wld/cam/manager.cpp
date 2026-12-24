// wld::cam::Manager: the stack of camera states of the field and the changes between them.

#include "wld/cam/manager.h"

#include <new>
#include <string.h>

#include "math/angle.h"
#include "math/bezier.h"
#include "math/interp.h"
#include "math/math.h"
#include "snd/gogo_s.h"
#include "sys/system.h"
#include "wld/cam/listener.h"
#include "wld/manager.h"

namespace wld {
namespace cam {

Manager::~Manager() {
    if (m_States != nullptr) {
        for (s32 i = 0; i < m_StateCapacity; i++) {
            delete m_States[i];
        }
        delete[] m_States;
    }
    delete m_CharacterBlend;
}

void Manager::reset(s32 option) {
    if (m_States != nullptr) {
        current()->reset(option);
    }
}

void Manager::setChangeMove(f32 frames, f32 pow, u32 moveType) {
    if (frames <= 0.0f) {
        if (m_Move.m_Kind == ChangeMove::KIND_NONE) {
            return;
        }
        m_Move.clear();
        m_MoveRot.clear();
        m_UseMoveRot = false;
    } else if (m_Move.m_Kind == ChangeMove::KIND_MOVE_TYPE) {
        m_Move.m_MoveType = moveType;
        m_Move.m_Pow = pow;
    } else {
        m_Move.set(moveType, pow);
        m_MoveRot.clear();
        m_UseMoveRot = false;
    }
}

void Manager::setChangeMove(f32 frames, math::RoundedNonuniformSpline& rns) {
    if (frames <= 0.0f) {
        if (m_Move.m_Kind == ChangeMove::KIND_NONE) {
            return;
        }
        m_Move.clear();
        m_MoveRot.clear();
        m_UseMoveRot = false;
    } else {
        m_Move.set(rns);
        m_MoveRot.clear();
        m_UseMoveRot = false;
    }
}

void Manager::setChangeMove(f32 frames, CScriptArray& easing) {
    if (frames <= 0.0f) {
        if (m_Move.m_Kind == ChangeMove::KIND_NONE) {
            return;
        }
        m_Move.clear();
        m_MoveRot.clear();
        m_UseMoveRot = false;
    } else {
        m_Move.set(easing);
        m_MoveRot.clear();
        m_UseMoveRot = false;
    }
}

void Manager::setChangeMove(f32 frames, math::bezier::EasingParam& easing) {
    if (frames <= 0.0f) {
        if (m_Move.m_Kind == ChangeMove::KIND_NONE) {
            return;
        }
        m_Move.clear();
        m_MoveRot.clear();
        m_UseMoveRot = false;
    } else {
        m_Move.set(easing);
        m_MoveRot.clear();
        m_UseMoveRot = false;
    }
}

void Manager::setChangeMove(f32 frames, f32 pow, u32 moveType, u32 moveTypeRot) {
    if (frames <= 0.0f) {
        if (m_Move.m_Kind == ChangeMove::KIND_NONE) {
            return;
        }
        m_Move.clear();
        m_MoveRot.clear();
        m_UseMoveRot = true;
    } else if (m_Move.m_Kind == ChangeMove::KIND_MOVE_TYPE) {
        m_Move.m_MoveType = moveType;
        m_Move.m_Pow = pow;
        m_MoveRot.m_MoveType = moveTypeRot;
        m_MoveRot.m_Pow = pow;
    } else {
        m_Move.set(moveType, pow);
        m_MoveRot.destroy();
        m_UseMoveRot = true;
        m_MoveRot.construct(moveTypeRot, pow);
    }
}

void Manager::setChangeMove(f32 frames, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    if (frames <= 0.0f) {
        if (m_Move.m_Kind == ChangeMove::KIND_NONE) {
            return;
        }
        m_Move.clear();
        m_MoveRot.clear();
        m_UseMoveRot = true;
    } else {
        m_Move.set(rns);
        m_MoveRot.destroy();
        m_UseMoveRot = true;
        m_MoveRot.construct(rnsRot);
    }
}

void Manager::setChangeMove(f32 frames, CScriptArray& easing, CScriptArray& easingRot) {
    if (frames <= 0.0f) {
        if (m_Move.m_Kind == ChangeMove::KIND_NONE) {
            return;
        }
        m_Move.clear();
        m_MoveRot.clear();
        m_UseMoveRot = true;
    } else {
        m_Move.set(easing);
        m_MoveRot.destroy();
        m_UseMoveRot = true;
        m_MoveRot.construct(easingRot);
    }
}

void Manager::setChangeMove(f32 frames, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot) {
    if (frames <= 0.0f) {
        if (m_Move.m_Kind == ChangeMove::KIND_NONE) {
            return;
        }
        m_Move.clear();
        m_MoveRot.clear();
        m_UseMoveRot = true;
    } else {
        m_Move.set(easing);
        m_MoveRot.destroy();
        m_UseMoveRot = true;
        m_MoveRot.construct(easingRot);
    }
}

void Manager::pushState(f32 frames, f32 pow, u32 moveType) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level++;
    m_ChangeFrames = frames;
    setChangeMove(frames, pow, moveType);
    m_ChangeCount = 0.0f;
    current()->copyState(*m_States[m_PrevLevel]);
    current()->m_Active = true;
    endChange(wasChanging, frames);
}

void Manager::pushState(f32 frames, f32 pow, u32 moveType, u32 moveTypeRot) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level++;
    m_ChangeFrames = frames;
    setChangeMove(frames, pow, moveType, moveTypeRot);
    m_ChangeCount = 0.0f;
    current()->copyState(*m_States[m_PrevLevel]);
    current()->m_Active = true;
    endChange(wasChanging, frames);
}

void Manager::pushState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level++;
    m_ChangeFrames = frames;
    setChangeMove(frames, rns);
    m_ChangeCount = 0.0f;
    current()->copyState(*m_States[m_PrevLevel]);
    current()->m_Active = true;
    endChange(wasChanging, frames);
}

void Manager::pushState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level++;
    m_ChangeFrames = frames;
    setChangeMove(frames, rns, rnsRot);
    m_ChangeCount = 0.0f;
    current()->copyState(*m_States[m_PrevLevel]);
    current()->m_Active = true;
    endChange(wasChanging, frames);
}

void Manager::pushState(f32 frames, f32 pow, CScriptArray& easing) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level++;
    m_ChangeFrames = frames;
    setChangeMove(frames, easing);
    m_ChangeCount = 0.0f;
    current()->copyState(*m_States[m_PrevLevel]);
    current()->m_Active = true;
    endChange(wasChanging, frames);
}

void Manager::pushState(f32 frames, f32 pow, CScriptArray& easing, CScriptArray& easingRot) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level++;
    m_ChangeFrames = frames;
    setChangeMove(frames, easing, easingRot);
    m_ChangeCount = 0.0f;
    current()->copyState(*m_States[m_PrevLevel]);
    current()->m_Active = true;
    endChange(wasChanging, frames);
}

void Manager::pushState(f32 frames, f32 pow, math::bezier::EasingParam& easing) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level++;
    m_ChangeFrames = frames;
    setChangeMove(frames, easing);
    m_ChangeCount = 0.0f;
    current()->copyState(*m_States[m_PrevLevel]);
    current()->m_Active = true;
    endChange(wasChanging, frames);
}

void Manager::pushState(f32 frames, f32 pow, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level++;
    m_ChangeFrames = frames;
    setChangeMove(frames, easing, easingRot);
    m_ChangeCount = 0.0f;
    current()->copyState(*m_States[m_PrevLevel]);
    current()->m_Active = true;
    endChange(wasChanging, frames);
}

/** Goes back to the camera state below over `frames` frames, eased by `moveType` with the strength `pow`. */
void Manager::popState(f32 frames, f32 pow, u32 moveType) {
    popTo(frames, pow, moveType);
}

/** Goes back to the camera state below; the turn is eased by a type of its own, `moveTypeRot`. */
void Manager::popState(f32 frames, f32 pow, u32 moveType, u32 moveTypeRot) {
    popTo(frames, pow, moveType, moveTypeRot);
}

/** Goes back to the camera state below, eased by the spline `rns`; `pow` is not used. */
void Manager::popState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns) {
    popTo(frames, rns);
}

/** Goes back to the camera state below, eased by one spline for the place and one for the turn; `pow` is not used. */
void Manager::popState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    popTo(frames, rns, rnsRot);
}

/** Goes back to the camera state below, eased by the points of a script array; `pow` is not used. */
void Manager::popState(f32 frames, f32 pow, CScriptArray& easing) {
    popTo(frames, easing);
}

/** Goes back to the camera state below, eased by one script array for the place and one for the turn. */
void Manager::popState(f32 frames, f32 pow, CScriptArray& easing, CScriptArray& easingRot) {
    popTo(frames, easing, easingRot);
}

/** Goes back to the camera state below, eased by a Bezier curve; `pow` is not used. */
void Manager::popState(f32 frames, f32 pow, math::bezier::EasingParam& easing) {
    popTo(frames, easing);
}

/** Goes back to the camera state below, eased by one Bezier curve for the place and one for the turn. */
void Manager::popState(f32 frames, f32 pow, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot) {
    popTo(frames, easing, easingRot);
}

void Manager::revertState(s32 level, f32 frames, f32 pow, u32 moveType) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level = level;
    m_ChangeFrames = frames;
    setChangeMove(frames, pow, moveType);
    m_ChangeCount = 0.0f;
    current()->m_Active = true;
    endChange(wasChanging, frames);
    if (frames == 0.0f) {
        m_Controller->update(0.0f);
        current()->update(0.0f);
    }
}

void Manager::revertState(s32 level, f32 frames, f32 pow, u32 moveType, u32 moveTypeRot) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level = level;
    m_ChangeFrames = frames;
    setChangeMove(frames, pow, moveType, moveTypeRot);
    m_ChangeCount = 0.0f;
    current()->m_Active = true;
    endChange(wasChanging, frames);
}

void Manager::revertState(s32 level, f32 frames, f32 pow, math::RoundedNonuniformSpline& rns) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level = level;
    m_ChangeFrames = frames;
    setChangeMove(frames, rns);
    m_ChangeCount = 0.0f;
    current()->m_Active = true;
    endChange(wasChanging, frames);
    if (frames == 0.0f) {
        m_Controller->update(0.0f);
        current()->update(0.0f);
    }
}

void Manager::revertState(s32 level, f32 frames, f32 pow, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level = level;
    m_ChangeFrames = frames;
    setChangeMove(frames, rns, rnsRot);
    m_ChangeCount = 0.0f;
    current()->m_Active = true;
    endChange(wasChanging, frames);
}

void Manager::revertState(s32 level, f32 frames, f32 pow, CScriptArray& easing) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level = level;
    m_ChangeFrames = frames;
    setChangeMove(frames, easing);
    m_ChangeCount = 0.0f;
    current()->m_Active = true;
    endChange(wasChanging, frames);
    if (frames == 0.0f) {
        m_Controller->update(0.0f);
        current()->update(0.0f);
    }
}

void Manager::revertState(s32 level, f32 frames, f32 pow, CScriptArray& easing, CScriptArray& easingRot) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level = level;
    m_ChangeFrames = frames;
    setChangeMove(frames, easing, easingRot);
    m_ChangeCount = 0.0f;
    current()->m_Active = true;
    endChange(wasChanging, frames);
}

void Manager::revertState(s32 level, f32 frames, f32 pow, math::bezier::EasingParam& easing) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level = level;
    m_ChangeFrames = frames;
    setChangeMove(frames, easing);
    m_ChangeCount = 0.0f;
    current()->m_Active = true;
    endChange(wasChanging, frames);
    if (frames == 0.0f) {
        m_Controller->update(0.0f);
        current()->update(0.0f);
    }
}

void Manager::revertState(s32 level, f32 frames, f32 pow, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot) {
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level = level;
    m_ChangeFrames = frames;
    setChangeMove(frames, easing, easingRot);
    m_ChangeCount = 0.0f;
    current()->m_Active = true;
    endChange(wasChanging, frames);
}

void Manager::periodState(f32 frames, f32 pow, u32 moveType) {
    pushState(0.0f, 1.0f, math::MOVE_TYPE_LINEAR);
    popTo(frames, pow, moveType);
}

void Manager::periodState(f32 frames, f32 pow, u32 moveType, u32 moveTypeRot) {
    pushState(0.0f, 1.0f, math::MOVE_TYPE_LINEAR, math::MOVE_TYPE_LINEAR);
    popTo(frames, pow, moveType, moveTypeRot);
}

void Manager::periodState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns) {
    pushState(0.0f, pow, rns);
    popTo(frames, rns);
}

void Manager::periodState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    pushState(0.0f, pow, rns, rnsRot);
    popTo(frames, rns, rnsRot);
}

void Manager::periodState(f32 frames, f32 pow, CScriptArray& easing) {
    pushState(0.0f, pow, easing);
    popTo(frames, easing);
}

void Manager::periodState(f32 frames, f32 pow, CScriptArray& easing, CScriptArray& easingRot) {
    pushState(0.0f, pow, easing, easingRot);
    popTo(frames, easing, easingRot);
}

void Manager::periodState(f32 frames, f32 pow, math::bezier::EasingParam& easing) {
    pushState(0.0f, pow, easing);
    popTo(frames, easing);
}

void Manager::periodState(f32 frames, f32 pow, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot) {
    pushState(0.0f, pow, easing, easingRot);
    popTo(frames, easing, easingRot);
}

Manager::Manager(gfx::CameraController* controller)
    : m_Controller(controller), m_Camera(controller->m_Camera), m_CharacterBlend(nullptr),
      m_RoadData(nullptr), m_StateCapacity(16), m_ChangeFrames(0.0f), m_UseMoveRot(false),
      m_ChangeCount(0.0f), m_PrevLevel(0), m_Level(0), m_ListenerPos(), m_ChangeAtOnce(false),
      m_ForceUpdatePera(false) {
    m_States = new MainCamera*[m_StateCapacity];
    for (s32 i = 0; i < m_StateCapacity; i++) {
        m_States[i] = new MainCamera(controller);
    }
    m_CharacterBlend = new CharacterBlend;
    // The listener starts far below the field.
    m_ListenerPos._v = nn::util::neon::VectorSet(0.0f, -100000.0f, 0.0f);
}

// The move type of a change that swings past its end a few times as it settles.
const u32 MOVE_TYPE_SWING = 0x1011;

static f32 CalcSwingRate(f32 count, f32 frames);

/**
 * Starts `road` on `data` from nothing: the bottom layer off, the default tuning, no search, every play model
 * shown (the GameCube game's camRoadInit).
 */
static inline void StartRoad(RoadCamera* road, RoadData* data) {
    road->m_Data = data;
    RoadPlay* play = road->m_Play;
    play->m_Current.m_On = false;
    play->m_Target.m_On = false;
    play->m_Blending = false;
    play->m_BlendPos = false;
    play->m_LastTarget = math::Vec3(0.0f, 0.0f, 0.0f);
    play->m_Flags = 0;
    play->m_FinishBlend = false;
    play->m_BlendT = 0.0f;
    play->m_BlendSpeed = 0.0f;
    play->m_MoveFactor = 0.0f;
    play->m_MoveFactorLast = 0.0f;
    play->m_EndLimitRate = 1.0f;
    play->m_SideLimitRate = 1.0f;
    play->reserved_120 = 0;
    play->m_From = nullptr;
    road->m_Top = 0;
    road->m_Snap = true;
    road->m_SearchFromPlayModel = false;
    road->m_RecoverPlaySearch = false;
    road->m_StepLimits[0] = 0.5f;
    road->m_StepLimits[1] = 0.0f;
    road->m_StepLimits[2] = 0.39999998f;
    road->m_StepLimits[3] = 0.79999995f;
    road->m_BlendWeights[0] = 2.0f;
    road->m_BlendWeights[1] = 10.0f;
    road->m_BlendWeights[2] = 10.0f;
    road->m_BlendWeights[3] = 3.0f;
    road->m_BlendWeights[4] = 7.0f;
    road->m_SearchIndex = -1;
    road->m_SearchState = 0;
    u32* hidden = road->m_HiddenPlayModels;
    hidden[0] = 0;
    hidden[1] = 0;
    hidden[2] = 0;
    hidden[3] = 0;
}

void Manager::update(f32 step) {
    // The camera stands still while the menu is open.
    if (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) {
        step = 0.0f;
    }
    if (step > 0.0f) {
        m_ChangeAtOnce = false;
        m_ForceUpdatePera = false;
    }
    MainCamera* state = current();
    MainCamera* prev = m_States[m_PrevLevel];
    // A new road (another room) restarts the current state's road camera, and with no road at
    // all every state's.
    if (state->m_Road->m_Data != m_RoadData) {
        StartRoad(state->m_Road, m_RoadData);
        if (m_RoadData == nullptr) {
            StartRoad(prev->m_Road, nullptr);
            for (s32 i = 0; i < m_Level; i++) {
                StartRoad(m_States[i]->m_Road, m_RoadData);
            }
        }
    }
    state->update(step);
    // The character zoom of the bottom state.
    if (m_CharacterBlend != nullptr) {
        m_CharacterBlend->update(step, m_States[0]);
        CharacterBlend* blend = m_CharacterBlend;
        m_States[0]->m_Projection->setZoom(blend->m_ZoomCenterX, blend->m_ZoomCenterY, blend->m_ZoomScale,
                                           blend->m_ZoomAlpha, true);
    }

    f32 rate = 0.0f;
    bool blended = false;
    m_ChangeCount += step;
    if (!isChanging()) {
        // The change is over: the camera is the current state.
        m_ChangeCount = m_ChangeFrames;
        m_Camera->copyTo(state);
    } else {
        // Both states move, and the camera is blended between them by the share of the change
        // left (the rotation by its own move when m_UseMoveRot).
        prev->update(step);
        // A move type with a power blends its curve with a straight line (by the main move's power,
        // for the rotation too); MOVE_TYPE_SWING decays with a swing.
        switch (m_Move.m_Kind) {
        case ChangeMove::KIND_MOVE_TYPE:
            if (m_Move.m_MoveType == MOVE_TYPE_SWING) {
                f32 count = m_ChangeCount;
                f32 frames = m_ChangeFrames;
                f32 pow = m_Move.m_Pow;
                if (pow <= 0.0f) {
                    rate = intplGetValue(math::MOVE_TYPE_LINEAR, 1.0f, 0.0f, count, frames);
                } else {
                    rate = CalcSwingRate(count, frames);
                    if (!(pow >= 1.0f)) {
                        rate = rate * pow +
                              intplGetValue(math::MOVE_TYPE_LINEAR, 1.0f, 0.0f, count, frames) * (1.0f - pow);
                    }
                }
            } else {
                rate = math::intplGetValue(m_Move.m_MoveType, 1.0f, 0.0f, m_ChangeCount, m_ChangeFrames, m_Move.m_Pow);
            }
            break;
        case ChangeMove::KIND_EASING:
            rate = 1.0f - math::bezier::Evaluate<f32>(m_ChangeCount, m_ChangeFrames, m_Move.m_Easing);
            break;
        case ChangeMove::KIND_EASING_ARRAY:
            rate = 1.0f - math::bezier::Evaluate<f32>(m_ChangeCount, m_ChangeFrames, *m_Move.m_EasingArray);
            break;
        case ChangeMove::KIND_SPLINE: {
            // How far from the spline's start the point at this share of it is, against the distance
            // between its ends.
            math::RoundedNonuniformSpline& spline = m_Move.m_Spline;
            math::Vec3 start = spline.getPosition(0.0f);
            f32 length = (spline.getPosition(1.0f) - start).Length();
            f32 moved = m_ChangeCount / m_ChangeFrames;
            if (length != 0.0f) {
                moved = ((spline.getPosition(moved) - start) / length).Length();
            }
            rate = 1.0f - moved;
            break;
        }
        default:
            rate = intplGetValue(math::MOVE_TYPE_SIN, 1.0f, 0.0f, m_ChangeCount, m_ChangeFrames);
            break;
        }
        f32 rateRot = 0.0f;
        if (m_UseMoveRot) {
            switch (m_MoveRot.m_Kind) {
            case ChangeMove::KIND_MOVE_TYPE:
                if (m_MoveRot.m_MoveType == MOVE_TYPE_SWING) {
                    f32 count = m_ChangeCount;
                    f32 frames = m_ChangeFrames;
                    f32 pow = m_MoveRot.m_Pow;
                    if (pow <= 0.0f) {
                        rateRot = intplGetValue(math::MOVE_TYPE_LINEAR, 1.0f, 0.0f, count, frames);
                    } else {
                        rateRot = CalcSwingRate(count, frames);
                        if (!(pow >= 1.0f)) {
                            rateRot = rateRot * pow +
                                      intplGetValue(math::MOVE_TYPE_LINEAR, 1.0f, 0.0f, count, frames) * (1.0f - pow);
                        }
                    }
                } else {
                    rateRot = math::intplGetValue(m_MoveRot.m_MoveType, 1.0f, 0.0f, m_ChangeCount, m_ChangeFrames, m_Move.m_Pow);
                }
                break;
            case ChangeMove::KIND_EASING:
                rateRot = 1.0f - math::bezier::Evaluate<f32>(m_ChangeCount, m_ChangeFrames, m_MoveRot.m_Easing);
                break;
            case ChangeMove::KIND_EASING_ARRAY:
                rateRot = 1.0f - math::bezier::Evaluate<f32>(m_ChangeCount, m_ChangeFrames, *m_MoveRot.m_EasingArray);
                break;
            case ChangeMove::KIND_SPLINE: {
                // How far from the spline's start the point at this share of it is, against the distance
                // between its ends.
                math::RoundedNonuniformSpline& spline = m_MoveRot.m_Spline;
                math::Vec3 start = spline.getPosition(0.0f);
                f32 length = (spline.getPosition(1.0f) - start).Length();
                f32 moved = m_ChangeCount / m_ChangeFrames;
                if (length != 0.0f) {
                    moved = ((spline.getPosition(moved) - start) / length).Length();
                }
                rateRot = 1.0f - moved;
                break;
            }
            default:
                rateRot = intplGetValue(math::MOVE_TYPE_SIN, 1.0f, 0.0f, m_ChangeCount, m_ChangeFrames);
                break;
            }
        }
        m_Camera->lerp(state, prev, rate, rateRot, m_UseMoveRot);
        blended = state->m_Listener.m_Mode != LISTENER_MODE_FIX_XYZ;
    }
    nn::util::Vector3f listener;
    if (blended) {
        f32 keep = 1.0f - rate;
        listener = math::Vec3(state->m_Listener.m_Pos) * keep + math::Vec3(prev->m_Listener.m_Pos) * rate;
    } else {
        listener = state->m_Listener.m_Pos;
    }
    // The sound listener, facing away from the eye.
    snd::g_GogoS->SetFieldListener(listener.GetX(), listener.GetY(), listener.GetZ(),
                                   math::AngleABf(m_Camera->m_View->m_Eye, listener));
    m_ListenerPos = listener;
}

void Manager::updateAnim() {}

void Manager::playAnim(util::HandlePtr* target, u32 frame, const char* name, f32 frames) {
    // Back to the bottom state at once, then a copy of it on top, also at once.
    if (m_Level != 0) {
        revertState(0, 0.0f, 1.0f, 0);
    }
    bool wasChanging = isChanging();
    m_PrevLevel = m_Level;
    m_Level++;
    m_ChangeFrames = 0.0f;
    setChangeMove(0.0f, 1.0f, math::MOVE_TYPE_SIN);
    m_ChangeCount = 0.0f;
    current()->copyState(*m_States[m_PrevLevel]);
    current()->m_Active = true;
    if (wasChanging) {
        m_States[m_PrevLevel]->m_Active = false;
        m_States[m_PrevLevel]->copyTo(m_Camera);
        m_States[m_PrevLevel]->m_Listener.m_Pos = m_ListenerPos;
    }
    m_ChangeAtOnce = true;
    // `frames` is in milliseconds: 60 frames a second.
    frames *= 0.060000002f;
    // Another copy on top, and a sine-eased change from it back down to the state that plays
    // the animation: the camera blends from the field camera into the animation's.
    wasChanging = isChanging();
    periodState(frames, 1.0f, math::MOVE_TYPE_SIN);
    endChange(wasChanging, frames);
    // MainCamera::update samples the animation `name` (or the first) of the animation slot
    // `frame` of the model of `target` (cam::SetAnim passes a character).
    current()->m_UseAnim = true;
    MainCamera* state = current();
    // The handle to `target`, worked out before it is stored.
    u64 serial = 0;
    u32 type = util::HANDLE_TYPE_NONE;
    u32 index = util::HANDLE_INDEX_NONE;
    if (target != nullptr && (index = target->m_Index) != util::HANDLE_INDEX_NONE &&
        util::g_HandleSlots[type = target->m_Type][index].object == target) {
        serial = util::g_HandleSlots[type][index].serial;
    } else {
        target = nullptr;
        index = util::HANDLE_INDEX_NONE;
        type = util::HANDLE_TYPE_NONE;
    }
    state->m_AnimTarget.m_Serial = serial;
    state->m_AnimTarget.m_Index = index;
    state->m_AnimTarget.m_Type = type;
    state->m_AnimTarget.m_Object = target;
    state->m_AnimFrame = frame;
    if (name != nullptr) {
        strcpy(state->m_AnimName, name);
    } else {
        state->m_AnimName[0] = '\0';
    }
}

void Manager::checkAnim() {
    // Ends a camera animation that is still playing: back to the bottom state at once.
    if (current()->m_AnimTarget.get() != nullptr && m_Level != 0) {
        revertState(0, 0.0f, 1.0f, 0);
    }
}

/** The cosine of `radian`, as nn::util::CosEst works it out. */
// FAKE: written out again so that the last product has the sign on the right.
static inline f32 CalcSwingCosRad(f32 radian) {
    f32 sign;
    f32 x = nn::util::detail::ReduceRadian(&sign, radian);
    f32 x2 = x * x;
    f32 y = nn::util::detail::CosCoefficients[0];
    y = nn::util::detail::CosCoefficients[1] - y * x2;
    y = x2 * y - nn::util::detail::CosCoefficients[2];
    y = nn::util::detail::CosCoefficients[3] + x2 * y;
    y = x2 * y - nn::util::detail::CosCoefficients[4];
    y = x2 * y + 1.0f;
    // FAKE: __builtin_constant_p is always false; it keeps the compiler from swapping the two factors.
    return y * (__builtin_constant_p(y) ? y : sign);
}

/** What is left of a swinging change after `count` of `frames` frames: a cosine that dies away. */
static f32 CalcSwingRate(f32 count, f32 frames) {
    f32 angle = ((((count * count) / frames) * 3.141592f * 4.0f) / ((frames * 15.0f) / 100.0f)) * 0.3f;
    f32 cosine = CalcSwingCosRad(angle);
    return (((frames - count) * ((frames - count) * cosine)) / (frames * frames)) * 0.5f + 0.0f;
}

/** Puts the ear of camera state `level`, and with it the point sounds are heard from, at a place at once. */
void SetListenerPos(wld::Manager* world, s32 level, f32 x, f32 y, f32 z) {
    MainCamera* state = world->m_CamManager->m_States[level];
    state->m_Listener.m_SmoothMove = false;
    state->m_Listener.m_Pos = math::Vec3(x, y, z);
    snd::SetListener(x, y, z, 0.0f);
}

}  // namespace cam
}  // namespace wld

namespace math {
namespace bezier {

EasingParam::EasingParam(const EasingParam& other) {
    m_Values = nullptr;
    m_CurveType = other.m_CurveType;
    m_EasingType = other.m_EasingType;
    m_Dimension = other.m_Dimension;
    m_Storage = other.m_Storage;
    m_Length = other.m_Length;
    m_TimeRateEnabled = other.m_TimeRateEnabled;
    m_TimeRate = other.m_TimeRate;
    const void* values = other.m_Values;
    if (values != nullptr) {
        if (m_Storage == STORAGE_SCRIPT_ARRAY) {
            m_Values = values;
            static_cast<const CScriptArray*>(values)->AddRef();
        } else if (m_Storage == STORAGE_VECTOR) {
            switch (m_Dimension) {
            case 1:
                m_Values = new std::vector<f32>(*static_cast<const std::vector<f32>*>(values));
                break;
            case 2:
                m_Values = new std::vector<math::Vec2>(*static_cast<const std::vector<math::Vec2>*>(values));
                break;
            case 3:
                m_Values = new std::vector<math::Vec3>(*static_cast<const std::vector<math::Vec3>*>(values));
                break;
            default:
                m_Values = nullptr;
                m_Dimension = 0;
                m_Storage = STORAGE_NONE;
                break;
            }
        } else {
            m_Values = nullptr;
            m_Dimension = 0;
            m_Storage = STORAGE_NONE;
        }
    } else {
        m_Values = nullptr;
        m_Dimension = 0;
        m_Storage = STORAGE_NONE;
    }
    m_ExtParam = other.m_ExtParam;
    m_HasExtParam = other.m_HasExtParam;
}

}  // namespace bezier
}  // namespace math
