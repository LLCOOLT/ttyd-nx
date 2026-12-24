// The maze search mode of the Punies (PUNI_MODE_SEARCH): a Puni lost in a maze walks from cell to
// cell towards the exit, and joins the line again near it.

#include "snd/snd.h"
#include "wld/fld/map/mri.h"

namespace mri {

/** The cell of the maze at (`x`, `z`), -1 for none (PuniMaze::cell without its narrowing to u16). */
static inline s32 MazeCell(s32 x, s32 z) {
    s32 index = x + g_PuniMaze->m_Width * z;
    u16 info = g_PuniMaze->m_Cells[index];
    return (info & 0xff) == 0 ? -1 : info;
}

/**
 * Whether a neighbour (the low byte and the layer bits of its cell) is the cell after the
 * current one on the way out: one step nearer, on the same layer or the one next to it.
 */
static inline bool IsNextCell(s32 nextDist, u16 nextLayer, s32 dist, u16 layer) {
    if (nextDist != dist) {
        return false;
    }
    s32 diff = nextLayer - layer;
    return static_cast<u32>(diff < 0 ? -diff : diff) <= 0x1000;
}

/** One step of `puni` through the maze towards the cell after its own. */
static inline void WalkMaze(Puni* puni) {
    s32 bx, bz;
    puniMapPos2Blk(puni->m_Pos.get_x(), puni->m_Pos.get_z(), &bx, &bz);
    s32 cell = MazeCell(bx, bz);
    if ((cell & 0xff) < 3) {
        // Near the exit: back to the line.
        puni->m_Mode = PUNI_MODE_PARENT;
        puni->m_Flags |= PUNI_FLAG_Option;
        return;
    }
    s32 left = MazeCell(bx - 1, bz);
    s32 up = MazeCell(bx, bz - 1);
    s32 right = MazeCell(bx + 1, bz);
    s32 down = MazeCell(bx, bz + 1);
    u16 layer = cell & 0xf000;
    s32 dist = (cell & 0xff) - 1;
    u16 leftLayer = left & 0xf000;
    u16 upLayer = up & 0xf000;
    u16 rightLayer = right & 0xf000;
    u16 downLayer = down & 0xf000;
    s32 leftDist = left & 0xff;
    s32 upDist = up & 0xff;
    s32 rightDist = right & 0xff;
    s32 downDist = down & 0xff;

    // The neighbours are tried from the cell's way out round the four sides.
    f32 x;
    f32 z;
    bool found = true;
    switch ((cell >> 8) & 0xf) {
    case 0:
        if (IsNextCell(leftDist, leftLayer, dist, layer)) {
            puniMapBlk2Pos(bx - 1, bz, &x, &z);
        } else if (IsNextCell(upDist, upLayer, dist, layer)) {
            puniMapBlk2Pos(bx, bz - 1, &x, &z);
        } else if (IsNextCell(rightDist, rightLayer, dist, layer)) {
            puniMapBlk2Pos(bx + 1, bz, &x, &z);
        } else if (IsNextCell(downDist, downLayer, dist, layer)) {
            puniMapBlk2Pos(bx, bz + 1, &x, &z);
        } else {
            found = false;
        }
        break;
    case 1:
        if (IsNextCell(upDist, upLayer, dist, layer)) {
            puniMapBlk2Pos(bx, bz - 1, &x, &z);
        } else if (IsNextCell(rightDist, rightLayer, dist, layer)) {
            puniMapBlk2Pos(bx + 1, bz, &x, &z);
        } else if (IsNextCell(downDist, downLayer, dist, layer)) {
            puniMapBlk2Pos(bx, bz + 1, &x, &z);
        } else if (IsNextCell(leftDist, leftLayer, dist, layer)) {
            puniMapBlk2Pos(bx - 1, bz, &x, &z);
        } else {
            found = false;
        }
        break;
    case 2:
        if (IsNextCell(rightDist, rightLayer, dist, layer)) {
            puniMapBlk2Pos(bx + 1, bz, &x, &z);
        } else if (IsNextCell(downDist, downLayer, dist, layer)) {
            puniMapBlk2Pos(bx, bz + 1, &x, &z);
        } else if (IsNextCell(leftDist, leftLayer, dist, layer)) {
            puniMapBlk2Pos(bx - 1, bz, &x, &z);
        } else if (IsNextCell(upDist, upLayer, dist, layer)) {
            puniMapBlk2Pos(bx, bz - 1, &x, &z);
        } else {
            found = false;
        }
        break;
    case 3:
        if (IsNextCell(downDist, downLayer, dist, layer)) {
            puniMapBlk2Pos(bx, bz + 1, &x, &z);
        } else if (IsNextCell(leftDist, leftLayer, dist, layer)) {
            puniMapBlk2Pos(bx - 1, bz, &x, &z);
        } else if (IsNextCell(upDist, upLayer, dist, layer)) {
            puniMapBlk2Pos(bx, bz - 1, &x, &z);
        } else if (IsNextCell(rightDist, rightLayer, dist, layer)) {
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

    math::Vec3 target(puni->m_Pos);
    target.set_x(x);
    target.set_z(z);
    math::Vec3 offset;
    offset = target - puni->m_Pos;
    if (!(offset == math::Vec3(0.0f, 0.0f, 0.0f))) {
        math::Normalize(offset, &offset);
    }
    offset.set_y(0.0f);
    puni->m_Speed = 0.3f;
    math::Vec3 move;
    move = offset * 0.1f;
    puni->m_Velocity = puni->m_Velocity + move;
}

/** One frame of looking for the way out of the maze. */
void puniModeSearch(Puni* puni) {
    if (puni->m_Wind > 10.0f) {
        puni->m_PrevMode = puni->m_Mode;
        ResetPuni(puni);
        puni->m_Opponent = g_PuniSystem->m_Mario;
        puni->m_Mode = PUNI_MODE_WIND;
        if (!(puni->m_Flags & PUNI_FLAG_ChibiToge)) {
            puni->m_WindSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_Voice1", puni->m_Pos.get_x(),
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

    if (!g_PuniMaze->m_Active && puni->m_MarioDistance == PUNI_NONE_PARAM) {
        puni->m_Anim = POSE_NOM_NUM;
        puni->m_SubMode = 0;
        puni->m_Mode = PUNI_MODE_HAGURE;
    }
    if (!g_PuniMaze->m_Enabled || !g_PuniMaze->m_Active) {
        return;
    }

    WalkMaze(puni);
}

}  // namespace mri
