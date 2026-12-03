// The caption that opens a battle (unit wld/btl/ui/ui_caption, 0x7100800d60).

#include "wld/btl/ui/ui_caption.h"

#include <cstdlib>
#include <cstring>

#include "sys/time/manager.h"
#include "wld/fld/map/mri.h"

namespace wld {
namespace btl {
namespace ui {

UICaption::~UICaption() {}

// 0x7100800da8
void UICaption::entry() {
    if (m_Entried) {
        return;
    }
    m_State = CAPTION_STATE_NONE;
    m_Layer = new UILayer(m_Manager);
    addChild(m_Layer);
    m_Layer->loadFront("encount", "ui/cmn", "Trans_Battle_Firstmove");
    UIBase::entry();
}

void UICaption::release() {
    UIBase::release();
    m_Layer = nullptr;
}

void UICaption::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == CAPTION_STATE_READY) {
        switch (m_Step) {
        case CAPTION_STEP_IN:
            if (m_Layer->isAnimeLooped(1)) {
                m_Layer->changeAnime(m_WaitAnime, 1, 0, 0.0f);
                m_Step = CAPTION_STEP_WAIT;
            }
            break;
        case CAPTION_STEP_WAIT:
            m_Timer -= sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate;
            if (m_Timer <= 0.0f) {
                m_Layer->changeAnime("Trans_Battle_Firstmove_Out", 1, 0, 0.0f);
                m_Step = CAPTION_STEP_OUT;
            }
            break;
        case CAPTION_STEP_OUT:
            if (m_Layer->isAnimeLooped(1)) {
                m_Layer->hide();
                m_Step = CAPTION_STEP_NONE;
            }
            break;
        }
    }
}

void UICaption::draw() {
    if (m_State == CAPTION_STATE_READY &&
        (m_Step == CAPTION_STEP_IN || m_Step == CAPTION_STEP_WAIT || m_Step == CAPTION_STEP_OUT)) {
        m_Layer->setText(m_Text, "Txt_Firstmove", 0x10004, 1.0f);
    }
    UIBase::draw();
}

void UICaption::show() {
    UIBase::show();
}

void UICaption::hide() {
    UIBase::hide();
}

// 0x7100801230
void UICaption::startReceived() {
    m_Layer->changeAnime("Trans_Battle_Firstmove_In", 1, 0, 0.0f);
    m_Layer->changeAnime("Trans_Battle_Firstmove_Received", 0, 0, 0.0f);
    m_Layer->m_Position = math::Vec3(0.0f, 0.0f, 195.0f);
    m_Layer->show();
    m_Text = "Battle_Trans_02";
    m_Step = CAPTION_STEP_IN;
    m_Timer = 120.0f;
    m_WaitAnime = "Trans_Battle_Firstmove_Loop_Received";
}

void UICaption::setup() {
    if (m_Layer->isReady()) {
        m_Layer->hide();
        m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        show();
        m_Ready = true;
        m_State = CAPTION_STATE_READY;
    }
}

const UIType* UICaption::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld

// The maze of the puni maps (the GameCube game's puniMapPos2Blk, puniMapBlk2Pos and
// puniMapFindbuff). The cells are laid out from an origin of each map: s_Position4 for mri_06,
// s_Position5 for mri_09 and s_Position8 for mri_16; mri_17's are absolute.
namespace mri {

// The cell index of `v` among the upper bounds `bounds` (cells 1 to count), -1 outside.
static inline s32 FindCell(f32 v, f32 origin, f32 lower, const f32* bounds, s32 count) {
    if (v <= origin + lower) {
        return -1;
    }
    for (s32 i = 0; i < count; i++) {
        if (v <= origin + bounds[i]) {
            return i + 1;
        }
    }
    return -1;
}

static const f32 s_Mri06BoundX[11] = {-35.0f, -25.0f, -20.0f, -10.0f, -5.0f, 5.0f,
                                      10.0f,  20.0f,  25.0f,  35.0f,  40.0f};
static const f32 s_Mri06BoundZ[3] = {-5.0f, 11.0f, 16.2f};
static const f32 s_Mri09BoundX[5] = {-20.0f, -9.0f, 9.0f, 20.0f, 32.0f};
static const f32 s_Mri09BoundZ[4] = {-10.0f, 10.0f, 12.0f, 20.0f};
static const f32 s_Mri16BoundX[9] = {-20.0f, -15.0f, -10.0f, -5.0f, 0.0f, 5.0f, 10.0f, 15.0f, 35.0f};
static const f32 s_Mri16BoundZ[7] = {-8.0f, -1.0f, 6.0f, 9.0f, 12.0f, 15.0f, 18.0f};
static const f32 s_Mri17BoundX[3] = {11.0f, 20.0f, 40.0f};
static const f32 s_Mri17BoundZ[3] = {-9.5f, 6.0f, 15.0f};

// The centres of the cells, from the same origins.
static const f32 s_Mri06CentreX[11] = {-37.5f, -30.0f, -22.5f, -15.0f, -7.5f, 0.0f,
                                       7.5f,   15.0f,  22.5f,  30.0f,  37.5f};
static const f32 s_Mri06CentreZ[3] = {-10.0f, 3.0f, 13.5f};
static const f32 s_Mri09CentreX[5] = {-25.0f, -14.5f, 0.0f, 14.5f, 26.0f};
static const f32 s_Mri09CentreZ[4] = {-12.0f, 0.0f, 10.5f, 16.0f};
static const f32 s_Mri16CentreX[9] = {-22.0f, -17.5f, -12.5f, -7.5f, -2.5f, 2.5f, 7.5f, 12.5f, 17.0f};
static const f32 s_Mri16CentreZ[7] = {-12.0f, -4.5f, 2.5f, 7.5f, 10.5f, 13.5f, 16.5f};
static const f32 s_Mri17CentreX[3] = {5.0f, 5.0f, 33.0f};
static const f32 s_Mri17CentreZ[3] = {-12.0f, 12.0f, 12.0f};

// 0x71008013d0
void puniMapPos2Blk(f32 x, f32 z, s32* bx, s32* bz) {
    switch (g_PuniSystem->m_MazeMode) {
    case PUNI_MAZEMODE_MRI_06:
        *bx = FindCell(x, s_Position4.get_x(), -42.0f, s_Mri06BoundX, 11);
        *bz = FindCell(z, s_Position4.get_z(), -15.0f, s_Mri06BoundZ, 3);
        break;
    case PUNI_MAZEMODE_MRI_09:
        *bx = FindCell(x, s_Position5.get_x(), -30.0f, s_Mri09BoundX, 5);
        *bz = FindCell(z, s_Position5.get_z(), -15.0f, s_Mri09BoundZ, 4);
        break;
    case PUNI_MAZEMODE_MRI_16:
        *bx = FindCell(x, s_Position8.get_x(), -35.0f, s_Mri16BoundX, 9);
        *bz = FindCell(z, s_Position8.get_z(), -15.0f, s_Mri16BoundZ, 7);
        break;
    case PUNI_MAZEMODE_MRI_17:
        *bx = FindCell(x, 0.0f, 0.0f, s_Mri17BoundX, 3);
        *bz = FindCell(z, 0.0f, -15.0f, s_Mri17BoundZ, 3);
        break;
    default:
        break;
    }
}

// The centre of cell `index` (from 1) of `count` from `origin`, `none` outside.
static inline f32 CellCentre(s32 index, f32 origin, const f32* centres, s32 count, f32 none) {
    if (index < 1 || index > count) {
        return none;
    }
    return origin + centres[index - 1];
}

// 0x7100801a40
void puniMapBlk2Pos(s32 bx, s32 bz, f32* x, f32* z) {
    switch (g_PuniSystem->m_MazeMode) {
    case PUNI_MAZEMODE_MRI_06:
        *x = CellCentre(bx, s_Position4.get_x(), s_Mri06CentreX, 11, -1000.0f);
        *z = CellCentre(bz, s_Position4.get_z(), s_Mri06CentreZ, 3, -1000.0f);
        break;
    case PUNI_MAZEMODE_MRI_09:
        *x = CellCentre(bx, s_Position5.get_x(), s_Mri09CentreX, 5, -1000.0f);
        *z = CellCentre(bz, s_Position5.get_z(), s_Mri09CentreZ, 4, -1000.0f);
        break;
    case PUNI_MAZEMODE_MRI_16:
        *x = CellCentre(bx, s_Position8.get_x(), s_Mri16CentreX, 9, -1000.0f);
        *z = CellCentre(bz, s_Position8.get_z(), s_Mri16CentreZ, 7, -1000.0f);
        break;
    case PUNI_MAZEMODE_MRI_17:
        *x = CellCentre(bx, 0.0f, s_Mri17CentreX, 3, -100.0f);
        *z = CellCentre(bz, 0.0f, s_Mri17CentreZ, 3, -100.0f);
        break;
    default:
        break;
    }
}

// Gives the neighbour `cell` of a cell at distance `level` and layer `layer` the distance
// level + 1 when it has none yet and lies at most one layer away.
static inline void SpreadLevel(u16& cell, u32 layer, u16 level, bool& changed) {
    if ((cell & 0xff) == 0 && level != 0) {
        s32 diff = static_cast<s32>(cell & 0xf000) - static_cast<s32>(layer);
        if (std::abs(diff) <= 0x1000) {
            cell |= static_cast<u16>(level + 1);
            changed = true;
        }
    }
}

// Fills the maze with the walking distances from the cell under `pos`.
// 0x7100801e10
void puniMapFindbuff(const math::Vec3& pos) {
    PuniMaze* maze = g_PuniMaze;
    if (!maze->m_Enabled) {
        return;
    }
    if (maze->m_MaxY < pos.get_y() || pos.get_y() < maze->m_MinY) {
        maze->m_Active = 0;
        return;
    }
    memcpy(maze->m_Cells, maze->m_Source, maze->m_Size);
    maze->m_Active = 1;
    s32 bx;
    s32 bz;
    puniMapPos2Blk(pos.get_x(), pos.get_z(), &bx, &bz);
    s32 start = bx + maze->m_Width * bz;
    if (start < 0) {
        maze->m_Active = 0;
        return;
    }
    maze->m_Cells[start] |= 1;
    for (u16 level = 1;; level++) {
        s32 count = maze->m_Width * maze->m_Height;
        if (count < 1) {
            return;
        }
        bool changed = false;
        for (s32 i = 0; i < count; i++) {
            u16* cells = maze->m_Cells;
            u16 info = cells[i];
            if (info == 0xffff || (info & 0xfff) != level) {
                continue;
            }
            u32 layer = info & 0xf000;
            SpreadLevel(cells[i - maze->m_Width], layer, level, changed);
            SpreadLevel(cells[i + maze->m_Width], layer, level, changed);
            SpreadLevel(cells[i - 1], layer, level, changed);
            SpreadLevel(cells[i + 1], layer, level, changed);
        }
        if (!changed) {
            return;
        }
    }
}

}  // namespace mri
