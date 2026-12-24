// The audience members' screen check and status events.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>

#include "as/context.h"
#include "fake.h"
#include "gfx/cam/viewproj.h"
#include "math/angle.h"
#include "math/math.h"
#include "math/random.h"
#include "nn/mem/mem_StandardAllocator.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/actor.h"
#include "snd/game.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "ui/hud/monosiri.h"
#include "wld/btl/audience/constants.h"
#include "wld/system.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/target.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/btl/unit/constants.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/manager.h"
#include "wld/res/res.h"
#include "wld/gfx_obj.h"
#include "wld/btl/effect.h"
#include "wld/btl/item/item.h"
#include "wld/btl/item/manager.h"

namespace wld {
namespace btl {

// The one AUDIENCE_STATUS_* the game does not register for the scripts. Name invented.
static const s32 AUDIENCE_STATUS_SMALL_JUMP = 7;

void AudienceWork::checkMemberOutOfScreen(s32 no) {
    AudienceMember* member = &m_Members[no];
    if (member->m_Event.get() == nullptr) {
        return;
    }
    if (!member->m_OutOfScreenCtrl) {
        member->m_OutOfScreen = false;
        return;
    }
    math::Vec3 screen;
    math::Vec3 world = member->m_DispPosition * ui::g_DispScale;
    screen = math::Vec3(0.0f, 0.0f, 0.0f);
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        pos.set_x(screen.get_x() * 1920.0f * 0.5f);
        pos.set_y(screen.get_y() * 1080.0f * 0.5f);
    }
    // A margin keeps a member at the edge from blinking in and out.
    s32 outsideX = (pos.get_x() < -1010.0f) | (pos.get_x() > 1010.0f);
    // FAKE: an empty asm that keeps the two halves of the test in this order.
    FAKE_VALUE(outsideX);
    bool outside = outsideX | (pos.get_y() < -690.0f);
    bool inside = pos.get_x() >= -980.0f && pos.get_x() <= 980.0f && pos.get_y() >= -640.0f;
    if (member->m_OutOfScreen && outside) {
        goto done_check;
    }
    if (!member->m_OutOfScreen && inside) {
    done_check:
        if (member->m_OutOfScreen) {
            return;
        }
        goto check_parity;
    }
    if (outside) {
        member->m_OutOfScreen = true;
        goto step_true;
    }
    if (inside) {
        member->m_OutOfScreen = false;
        goto check_parity;
    }
    if (member->m_OutOfScreen) {
        goto step_true;
    }
    goto check_parity;

check_parity:
    if ((m_FrameCount & 1) != 0) {
        if ((no & 1) == 0) {
            goto step_true;
        }
    } else {
        if ((no & 1) != 0) {
            goto step_true;
        }
    }
    {
        as::Context* event = member->m_Event.operator->();
        if (event->m_State == as::Context::STATE_RUNNING) {
            event->m_Flags &= ~as::Context::FLAG_STEP;
        }
        return;
    }

step_true:
    {
        as::Context* event = member->m_Event.operator->();
        if (event->m_State == as::Context::STATE_RUNNING) {
            event->m_Flags |= as::Context::FLAG_STEP;
        }
    }
}

/**
 * The seat next to `no` whose member the Piranha Plant there could eat, -1 for none (which side goes by
 * chance).
 */
// FAKE: a copy of AudienceWork::detectPakkunEatTarget that is always inlined. checkReactionPerPhase uses this
// one to pick a Piranha Plant, and the function itself when the plant eats.
__attribute__((always_inline)) s32 DetectPakkunEatTargetInline(AudienceWork* self, s32 no) {
    s32 side = wld::Irand(2);
    s32 column = no % AUDIENCE_COLUMNS;
    s32 left;
    s32 right;
    if (side != 0) {
        right = (static_cast<u32>(column + 1) >= AUDIENCE_COLUMNS || static_cast<u32>(no + 1) >= AUDIENCE_MAX)
                    ? -1
                    : self->getFreeMember(no + 1);
        left = (static_cast<u32>(column - 1) >= AUDIENCE_COLUMNS || static_cast<u32>(no - 1) >= AUDIENCE_MAX)
                   ? -1
                   : self->getFreeMember(no - 1);
        return right != -1 ? right : left;
    } else {
        left = (static_cast<u32>(column - 1) >= AUDIENCE_COLUMNS || static_cast<u32>(no - 1) >= AUDIENCE_MAX)
                   ? -1
                   : self->getFreeMember(no - 1);
        right = (static_cast<u32>(column + 1) >= AUDIENCE_COLUMNS || static_cast<u32>(no + 1) >= AUDIENCE_MAX)
                    ? -1
                    : self->getFreeMember(no + 1);
        return left != -1 ? left : right;
    }
}

// FAKE: not in work.cpp, so that the compiler inlines it into mainEvent late.
AudienceMember* AudienceWork::getMember(s32 no) {
    return &m_Members[no];
}

// FAKE: not with playVoice in work.cpp, so that the compiler inlines it into mainEvent late.
snd::VoiceHandle AudienceWork::playSound(AudienceMember* member, const char* name, f32 wait) {
    return snd::se::Play("", name, member->m_SoundHandle, snd::Fade(0.0f), wait, 1.0f);
}

/** Plays a member's landing sound. */
static inline snd::VoiceHandle playMemberLandSe(const char* name, snd::Handle& handle) {
    return snd::se::Play("", name, handle, snd::Fade(0.0f), 0, 1.0f);
}

void AudienceWork::mainMemberStatus(s32 no) {
    AudienceMember* member = &m_Members[no];
    // The side of the camera the member faces decides the pose's direction.
    gfx::cam::View* view = g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View;
    math::Vec3 dir = math::Vec3(view->m_At) - math::Vec3(view->m_Eye);
    math::Vec3 prod(vmulq_f32(dir._v, member->m_Front._v));
    f32 facing = prod.get_x() + prod.get_y() + prod.get_z();
    switch (member->m_Status) {
    case audience::AUDIENCE_STATUS_WAIT:
        // Waiting: the member's wait event starts on its frame.
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_wait", "btl_audience_kinopio_wait");
            member->m_OutOfScreen = false;
            member->m_Seq++;
        } else if (member->m_Seq != 1) {
            break;
        }
        checkMemberOutOfScreen(no);
        break;
    case audience::AUDIENCE_STATUS_WAIT_HURIMUKI:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_wait", "btl_audience_kinopio_wait_hurimuki");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_WAIT_KUBI_KATAMUKE:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_wait", "btl_audience_kinopio_kubi_katamuke");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_WAIT_JUMP:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_wait", "btl_audience_kinopio_wait_jump");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_JOY_RAISE_ARM:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_joy", "btl_audience_kinopio_joy_raise_arm");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_JOY_JUMP:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_joy", "btl_audience_kinopio_joy_jump");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_JOY_JUMP2:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_joy", "btl_audience_kinopio_joy_jump2");
            member->m_Seq++;
        }
        break;
    case AUDIENCE_STATUS_SMALL_JUMP:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_small_jump", "btl_audience_kinopio_small_jump");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_ITEMON:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_wait", "btl_audience_kinopio_item_on");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_ITEMTHROW:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_wait", "btl_audience_kinopio_item_throw");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_BOOING:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_damage", "btl_audience_kinopio_booing");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_DAMAGE:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_damage", "btl_audience_kinopio_damage");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_ENTER:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_in_out", "btl_audience_kinopio_enter");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_ENTER_SIDE:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_in_out", "btl_audience_kinopio_enter_side");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_ESCAPE:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_in_out", "btl_audience_kinopio_escape");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_ESCAPE_SIDE:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_in_out", "btl_audience_kinopio_escape_side");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_DAMAGE_ESCAPE:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_in_out", "btl_audience_kinopio_escape");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_SLEEP:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_damage", "btl_audience_kinopio_sleep");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_TRANS_EVT:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_trans", "btl_audience_kinopio_trans");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_INTRUDE:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_wait", "btl_audience_kinopio_intrude");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_SING:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_sing", "btl_audience_kinopio_sing");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_SHELL:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_shell", "btl_audience_kinopio_shell");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_IGNITE:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_wait", "btl_audience_kinopio_ignite");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_FIRE:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_wait", "btl_audience_kinopio_fire");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_EAT:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_eat", "btl_audience_kinopio_eat");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_OUT_STAGE:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_wait", "btl_audience_kinopio_out_stage");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_NOZZLE_RETURN:
        if (member->m_Seq == 0) {
            runMemberEvent(no, !(facing >= 0.0f), "audience_wait", "btl_audience_kinopio_nozzle_return");
            member->m_Seq++;
        }
        break;
    case audience::AUDIENCE_STATUS_EVENT:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, !(facing >= 0.0f), "audience_event", "btl_audience_kinopio_event");
            member->m_Seq++;
        }
        break;
    default:
        break;
    }

    if (member->m_Status == audience::AUDIENCE_STATUS_IGNITE) {
        bool first = m_FuseBombNum++ == 0;
        math::Vec3 old = m_FuseBombPosition;
        math::Vec3 pos = member->m_Position * ui::g_DispScale;
        math::Vec3 avg = (old + pos) / 2.0f;
        m_FuseBombPosition = first ? pos : avg;
    }

    for (f32 rem = pouch::g_PouchData->fieldTimeStep; rem > 0.0f;) {
        f32 dt = std::fmin(rem, 1.0f);
        math::Vec3 move = member->m_Move;
        f32 stepX = move.get_x() * dt;
        f32 px = member->m_Position.get_x() + stepX;
        f32 mx = move.get_x() + member->m_SubMove.get_x() * dt;
        f32 stepY = move.get_y() * dt;
        f32 py = member->m_Position.get_y() + stepY;
        f32 my = move.get_y() + member->m_SubMove.get_y() * dt;
        f32 stepZ = move.get_z() * dt;
        f32 pz = member->m_Position.get_z() + stepZ;
        member->m_Position = math::Vec3(px, py, pz);
        f32 mz = move.get_z() + member->m_SubMove.get_z() * dt;
        member->m_Move = math::Vec3(mx, my, mz);
        if (member->m_Move.get_x() > 0.0f) {
            member->m_Dir = 90.0f;
        } else if (member->m_Move.get_x() < 0.0f) {
            member->m_Dir = 270.0f;
        }
        rem -= dt;
    }

    if (member->m_Kind == audience::AUDIENCE_KIND_PAKKUN) {
        member->m_OffsetPosition.set_y(0.0f);
        member->m_SubOffsetPosition.set_y(0.0f);
        member->m_Gravity = 0.0f;
    } else {
        for (f32 rem = pouch::g_PouchData->fieldTimeStep; rem > 0.0f;) {
            f32 dt = std::fmin(rem, 1.0f);
            f32 speed = member->m_SubOffsetPosition.get_y();
            f32 step = speed * dt;
            member->m_OffsetPosition.set_y(member->m_OffsetPosition.get_y() + step);
            member->m_SubOffsetPosition.set_y(speed + member->m_Gravity * dt);
            rem -= dt;
        }
    }
    if (member->m_OffsetPosition.get_y() < 0.0f) {
        member->m_OffsetPosition.set_y(0.0f);
        member->m_SubOffsetPosition.set_y(0.0f);
        member->m_Gravity = 0.0f;
    }

    f32 dispX, dispY;
    if (member->m_Kind == audience::AUDIENCE_KIND_TERESA) {
        f32 step = pouch::g_PouchData->fieldTimeStep * 0.05f;
        f32 phase = member->m_FloatPhase + step;
        if (phase >= 6.283184f) {
            phase -= 6.283184f;
        }
        member->m_FloatPhase = phase;
        f32 extraY = math::SinRad(phase) * 5.0f;
        member->m_FloatOffsetY = extraY;
        dispX = (member->m_Position + member->m_OffsetPosition).get_x();
        dispY = (member->m_Position + member->m_OffsetPosition).get_y() + extraY;
    } else {
        dispX = (member->m_Position + member->m_OffsetPosition).get_x();
        dispY = (member->m_Position + member->m_OffsetPosition).get_y();
    }
    // The bob is added to the height alone (no 0 added for the other kinds).
    member->m_DispPosition = math::Vec3(dispX, dispY, (member->m_OffsetPosition + member->m_Position).get_z());

    if (!member->m_OutOfScreenCtrl || !member->m_OutOfScreen) {
        if (snd::Actor* actor = member->m_SoundHandle.Get<snd::Actor>()) {
            actor->SetPos(member->m_DispPosition.get_x() * ui::g_DispScale,
                          member->m_DispPosition.get_y() * ui::g_DispScale,
                          ui::g_DispScale * member->m_DispPosition.get_z());
        }
        if (base::Model* model = member->m_Model.get()) {
            if (snd::SoundSignal* signal = snd::Handle(model->m_SoundSignal).Get<snd::SoundSignal>()) {
                if (signal->m_LastFrame == 1) {
                    if (member->m_SoundSignal) {
                        static const char* const s_AudienceLandSuffixLow[] = {
                            "_AudienceGymnasium",
                            "_AudienceSmallTheater",
                            "_AudienceLargeTheater",
                            "_AudienceOperaHouse",
                        };
                        static const char* const s_AudienceLandSuffixHigh[] = {
                            "_Gymnasium",
                            "_SmallTheater",
                            "_LargeTheater",
                            "_OperaHouse",
                        };
                        const char* suffix = member->m_DispPosition.get_y() < -25.0f
                                                 ? s_AudienceLandSuffixLow[pouch::g_PouchData->batStageSet]
                                                 : s_AudienceLandSuffixHigh[pouch::g_PouchData->batStageSet];
                        char name[0x100];
                        std::strcpy(name, signal->m_LastLabel);
                        std::strcat(name, suffix);
                        if (snd::g_Manager->FindData(name) == -1) {
                            std::strcpy(name, signal->m_LastLabel);
                            std::strcat(name, "_Plain");
                        }
                        playMemberLandSe(name, member->m_SoundHandle);
                    }
                    signal->m_LastFrame = 0;
                    signal->m_LastLabel[0] = '\0';
                    signal->m_LastName[0] = '\0';
                }
            }
        }
    }
}

}  // namespace btl
}  // namespace wld
