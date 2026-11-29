// The maze search mode of the punis (PUNI_MODE_SEARCH): a puni lost in a maze walks from cell to
// cell towards the exit, and joins the line again near it.

#include "snd/snd.h"
#include "wld/fld/map/mri.h"

namespace mri {

// Whether `next` is the cell after `cell` on the way out: one step nearer, on the same layer or
// the one next to it.
static inline bool IsNextCell(u32 next, u32 cell) {
    if ((next & 0xff) != (cell & 0xff) - 1) {
        return false;
    }
    s32 layer = static_cast<s32>(next & 0xf000) - static_cast<s32>(cell & 0xf000);
    return static_cast<u32>(layer < 0 ? -layer : layer) <= 0x1000;
}

// 0x7100856c90
void puniModeSearch(Puni* puni) {
    if (puni->m_Wind > 10.0f) {
        puni->m_PrevMode = puni->m_Mode;
        ResetPuni(puni);
        puni->m_Floor = g_PuniSystem->m_KururinFloor;
        puni->m_Mode = PUNI_MODE_WIND;
        if (!(puni->m_Flags & PUNI_FLAG_ChibiToge)) {
            puni->m_WindSe = snd::se::PlayPos("SE_EVT_mri_Bubble_Voice1", "", puni->m_Pos.get_x(),
                                              puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                                              0.0f, 1.0f);
        }
        puni->m_SubMode = 0;
        return;
    }
    if (puni->m_AwayTarget != -1 && puni->m_AwayTargetDistance < 100.0f) {
        g_PuniSystem->m_Attack = PUNI_MODEALL_AWAY;
        puni->m_SubMode = 0;
        return;
    }

    PuniMaze* maze = g_PuniMaze;
    if (!maze->m_Active && puni->m_MarioDistance == PUNI_NONE_PARAM) {
        puni->m_Anim = POSE_NOM_NUM;
        puni->m_SubMode = 0;
        puni->m_Mode = PUNI_MODE_HAGURE;
    }
    if (!maze->m_Enabled || !maze->m_Active) {
        return;
    }

    s32 bx, bz;
    puniMapPos2Blk(puni->m_Pos.get_x(), puni->m_Pos.get_z(), &bx, &bz);
    u32 cell = static_cast<s16>(maze->cell(bx, bz));
    if ((cell & 0xff) < 3) {
        // Near the exit: back to the line.
        puni->m_Mode = PUNI_MODE_PARENT;
        puni->m_Flags |= PUNI_FLAG_Option;
        return;
    }
    u32 left = static_cast<s16>(maze->cell(bx - 1, bz));
    u32 right = static_cast<s16>(maze->cell(bx + 1, bz));
    u32 up = static_cast<s16>(maze->cell(bx, bz - 1));
    u32 down = static_cast<s16>(maze->cell(bx, bz + 1));

    // The neighbours are tried from the cell's way out round the four sides.
    f32 x = 0.0f;
    f32 z = 0.0f;
    bool found = true;
    switch ((cell >> 8) & 0xf) {
    case 0:
        if (IsNextCell(left, cell)) {
            puniMapBlk2Pos(bx - 1, bz, &x, &z);
        } else if (IsNextCell(up, cell)) {
            puniMapBlk2Pos(bx, bz - 1, &x, &z);
        } else if (IsNextCell(right, cell)) {
            puniMapBlk2Pos(bx + 1, bz, &x, &z);
        } else if (IsNextCell(down, cell)) {
            puniMapBlk2Pos(bx, bz + 1, &x, &z);
        } else {
            found = false;
        }
        break;
    case 1:
        if (IsNextCell(up, cell)) {
            puniMapBlk2Pos(bx, bz - 1, &x, &z);
        } else if (IsNextCell(right, cell)) {
            puniMapBlk2Pos(bx + 1, bz, &x, &z);
        } else if (IsNextCell(down, cell)) {
            puniMapBlk2Pos(bx, bz + 1, &x, &z);
        } else if (IsNextCell(left, cell)) {
            puniMapBlk2Pos(bx - 1, bz, &x, &z);
        } else {
            found = false;
        }
        break;
    case 2:
        if (IsNextCell(right, cell)) {
            puniMapBlk2Pos(bx + 1, bz, &x, &z);
        } else if (IsNextCell(down, cell)) {
            puniMapBlk2Pos(bx, bz + 1, &x, &z);
        } else if (IsNextCell(left, cell)) {
            puniMapBlk2Pos(bx - 1, bz, &x, &z);
        } else if (IsNextCell(up, cell)) {
            puniMapBlk2Pos(bx, bz - 1, &x, &z);
        } else {
            found = false;
        }
        break;
    case 3:
        if (IsNextCell(down, cell)) {
            puniMapBlk2Pos(bx, bz + 1, &x, &z);
        } else if (IsNextCell(left, cell)) {
            puniMapBlk2Pos(bx - 1, bz, &x, &z);
        } else if (IsNextCell(up, cell)) {
            puniMapBlk2Pos(bx, bz - 1, &x, &z);
        } else if (IsNextCell(right, cell)) {
            puniMapBlk2Pos(bx + 1, bz, &x, &z);
        } else {
            found = false;
        }
        break;
    default:
        found = false;
        break;
    }
    if (!found) {
        x = 0.0f;
        z = 0.0f;
    }

    math::Vec3 offset(x - puni->m_Pos.get_x(), puni->m_Pos.get_y() - puni->m_Pos.get_y(),
                      z - puni->m_Pos.get_z());
    if (!(offset == math::Vec3(0.0f, 0.0f, 0.0f))) {
        offset.Normalize();
    }
    puni->m_Speed = 0.3f;
    puni->m_Velocity = puni->m_Velocity + math::Vec3(offset.get_x() * 0.1f, 0.0f, offset.get_z() * 0.1f);
}

}  // namespace mri
