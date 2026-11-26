#include "wld/cam/manager.h"

#include <new>

#include "math/interp.h"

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

void Manager::popState(f32 frames, f32 pow, u32 moveType) {
    popTo(frames, pow, moveType);
}

void Manager::popState(f32 frames, f32 pow, u32 moveType, u32 moveTypeRot) {
    popTo(frames, pow, moveType, moveTypeRot);
}

void Manager::popState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns) {
    popTo(frames, rns);
}

void Manager::popState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    popTo(frames, rns, rnsRot);
}

void Manager::popState(f32 frames, f32 pow, CScriptArray& easing) {
    popTo(frames, easing);
}

void Manager::popState(f32 frames, f32 pow, CScriptArray& easing, CScriptArray& easingRot) {
    popTo(frames, easing, easingRot);
}

void Manager::popState(f32 frames, f32 pow, math::bezier::EasingParam& easing) {
    popTo(frames, easing);
}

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

}  // namespace cam
}  // namespace wld
