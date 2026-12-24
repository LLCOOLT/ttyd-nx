// The caption that opens a battle, and the maze of the Punies' maps, whose code follows it in the original.

#include "wld/btl/ui/ui_caption.h"

#include <cstdlib>
#include <cstring>

#include "fake.h"
#include "sys/time/manager.h"
#include "wld/fld/map/mri.h"

namespace wld {
namespace btl {
namespace ui {

UICaption::~UICaption() {}

/** Loads the caption that tells who got the first strike. */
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

/** Frees the caption. */
void UICaption::release() {
    UIBase::release();
    m_Layer = nullptr;
}

/** Slides the caption in, holds it for its time (120 frames), then slides it out. */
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

/** Writes the caption's text while it is up. */
void UICaption::draw() {
    if (m_State == CAPTION_STATE_READY &&
        (m_Step == CAPTION_STEP_IN || m_Step == CAPTION_STEP_WAIT || m_Step == CAPTION_STEP_OUT)) {
        m_Layer->setText(m_Text, "Txt_Firstmove", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
    }
    UIBase::draw();
}

/** Lets the caption be drawn. */
void UICaption::show() {
    UIBase::show();
}

/** Stops drawing the caption. */
void UICaption::hide() {
    UIBase::hide();
}

/**
 * Brings in the caption of an enemy's first strike, "Battle_Trans_02" (fld::StateBattle::update calls it for
 * the enemy's first attack).
 */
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

/** Brings in the caption of a first strike by Mario's side, "Battle_Trans_01". */
void UICaption::startSuccess() {
    m_Layer->changeAnime("Trans_Battle_Firstmove_In", 1, false, 0.0f);
    m_Layer->changeAnime("Trans_Battle_Firstmove_Success", 0, false, 0.0f);
    m_Layer->m_Position = math::Vec3(0.0f, 0.0f, 195.0f);
    m_Layer->show();
    m_Text = "Battle_Trans_01";
    m_Step = CAPTION_STEP_IN;
    m_Timer = 120.0f;
    m_WaitAnime = "Trans_Battle_Firstmove_Loop_Success";
}

/** Once the layout is loaded, hides it and shows the caption. */
void UICaption::setup() {
    if (m_Layer->isReady()) {
        m_Layer->hide();
        m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        show();
        m_Ready = true;
        m_State = CAPTION_STATE_READY;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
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

// The maze of the current map (InitPuniCallback allocates it). Defined here, not with the Punies' code
// (src/script/puni/puni_core.cpp), which reaches it as from another file in the original.
PuniMaze* g_PuniMaze;

/** The bounds from an origin lie one part in 2^26 beyond the edges of the cells. */
static constexpr f64 Edge(f64 v) {
    return v * (1.0 + 0x1p-26);
}

/** The cell of the Punies' maze that holds the place (`x`, `z`) of the map, -1 outside. */
void puniMapPos2Blk(f32 x, f32 z, s32* bx, s32* bz) {
    switch (g_PuniSystem->m_MazeMode) {
    case PUNI_MAZEMODE_MRI_06:
        if (x <= s_Position4.get_x() + Edge(-42.0)) {
            *bx = -1;
        } else if (x <= s_Position4.get_x() + Edge(-35.0)) {
            *bx = 1;
        } else if (x <= s_Position4.get_x() + Edge(-25.0)) {
            *bx = 2;
        } else if (x <= s_Position4.get_x() + Edge(-20.0)) {
            *bx = 3;
        } else if (x <= s_Position4.get_x() + Edge(-10.0)) {
            *bx = 4;
        } else if (x <= s_Position4.get_x() + Edge(-5.0)) {
            *bx = 5;
        } else if (x <= s_Position4.get_x() + Edge(5.0)) {
            *bx = 6;
        } else if (x <= s_Position4.get_x() + Edge(10.0)) {
            *bx = 7;
        } else if (x <= s_Position4.get_x() + Edge(20.0)) {
            *bx = 8;
        } else if (x <= s_Position4.get_x() + Edge(25.0)) {
            *bx = 9;
        } else if (x <= s_Position4.get_x() + Edge(35.0)) {
            *bx = 10;
        } else if (x <= s_Position4.get_x() + Edge(40.0)) {
            *bx = 11;
        } else {
            *bx = -1;
        }
        if (z <= s_Position4.get_z() + Edge(-15.0)) {
            *bz = -1;
        } else if (z <= s_Position4.get_z() + Edge(-5.0)) {
            *bz = 1;
        } else if (z <= s_Position4.get_z() + Edge(11.0)) {
            *bz = 2;
        } else if (z <= s_Position4.get_z() + Edge(16.2)) {
            *bz = 3;
        } else {
            *bz = -1;
        }
        break;
    case PUNI_MAZEMODE_MRI_09:
        if (x <= s_Position5.get_x() + Edge(-30.0)) {
            *bx = -1;
        } else if (x <= s_Position5.get_x() + Edge(-20.0)) {
            *bx = 1;
        } else if (x <= s_Position5.get_x() + Edge(-9.0)) {
            *bx = 2;
        } else if (x <= s_Position5.get_x() + Edge(9.0)) {
            *bx = 3;
        } else if (x <= s_Position5.get_x() + Edge(20.0)) {
            *bx = 4;
        } else if (x <= s_Position5.get_x() + Edge(32.0)) {
            *bx = 5;
        } else {
            *bx = -1;
        }
        if (z <= s_Position5.get_z() + Edge(-15.0)) {
            *bz = -1;
        } else if (z <= s_Position5.get_z() + Edge(-10.0)) {
            *bz = 1;
        } else if (z <= s_Position5.get_z() + Edge(10.0)) {
            *bz = 2;
        } else if (z <= s_Position5.get_z() + Edge(12.0)) {
            *bz = 3;
        } else if (z <= s_Position5.get_z() + Edge(20.0)) {
            *bz = 4;
        } else {
            *bz = -1;
        }
        break;
    case PUNI_MAZEMODE_MRI_16:
        if (x <= s_Position8.get_x() + Edge(-35.0)) {
            *bx = -1;
        } else if (x <= s_Position8.get_x() + Edge(-20.0)) {
            *bx = 1;
        } else if (x <= s_Position8.get_x() + Edge(-15.0)) {
            *bx = 2;
        } else if (x <= s_Position8.get_x() + Edge(-10.0)) {
            *bx = 3;
        } else if (x <= s_Position8.get_x() + Edge(-5.0)) {
            *bx = 4;
        } else if (x <= s_Position8.get_x() + Edge(0.0)) {
            *bx = 5;
        } else if (x <= s_Position8.get_x() + Edge(5.0)) {
            *bx = 6;
        } else if (x <= s_Position8.get_x() + Edge(10.0)) {
            *bx = 7;
        } else if (x <= s_Position8.get_x() + Edge(15.0)) {
            *bx = 8;
        } else if (x <= s_Position8.get_x() + Edge(35.0)) {
            *bx = 9;
        } else {
            *bx = -1;
        }
        if (z <= s_Position8.get_z() + Edge(-15.0)) {
            *bz = -1;
        } else if (z <= s_Position8.get_z() + Edge(-8.0)) {
            *bz = 1;
        } else if (z <= s_Position8.get_z() + Edge(-1.0)) {
            *bz = 2;
        } else if (z <= s_Position8.get_z() + Edge(6.0)) {
            *bz = 3;
        } else if (z <= s_Position8.get_z() + Edge(9.0)) {
            *bz = 4;
        } else if (z <= s_Position8.get_z() + Edge(12.0)) {
            *bz = 5;
        } else if (z <= s_Position8.get_z() + Edge(15.0)) {
            *bz = 6;
        } else if (z <= s_Position8.get_z() + Edge(18.0)) {
            *bz = 7;
        } else {
            *bz = -1;
        }
        break;
    case PUNI_MAZEMODE_MRI_17:
        if (x <= 0.0f) {
            *bx = -1;
        } else if (x <= 11.0f) {
            *bx = 1;
        } else if (x <= 20.0f) {
            *bx = 2;
        } else if (x <= 40.0f) {
            *bx = 3;
        } else {
            *bx = -1;
        }
        if (z <= -15.0f) {
            *bz = -1;
        } else if (z <= -9.5f) {
            *bz = 1;
        } else if (z <= 6.0f) {
            *bz = 2;
        } else if (z <= 15.0f) {
            *bz = 3;
        } else {
            *bz = -1;
        }
        break;
    default:
        break;
    }
}

/**
 * The place on the floor (`x`, `z`) of the middle of block `bx`, `bz` of the maze the Punies walk in; -1000 (-100
 * in mri_17) for a block that does not exist.
 */
void puniMapBlk2Pos(s32 bx, s32 bz, f32* x, f32* z) {
    switch (g_PuniSystem->m_MazeMode) {
    case PUNI_MAZEMODE_MRI_06:
        switch (bx) {
        case 1:
            *x = s_Position4.get_x() + -37.5f;
            break;
        case 2:
            *x = s_Position4.get_x() + -30.0f;
            break;
        case 3:
            *x = s_Position4.get_x() + -22.5f;
            break;
        case 4:
            *x = s_Position4.get_x() + -15.0f;
            break;
        case 5:
            *x = s_Position4.get_x() + -7.5f;
            break;
        case 6:
            *x = s_Position4.get_x();
            break;
        case 7:
            *x = s_Position4.get_x() + 7.5f;
            break;
        case 8:
            *x = s_Position4.get_x() + 15.0f;
            break;
        case 9:
            *x = s_Position4.get_x() + 22.5f;
            break;
        case 10:
            *x = s_Position4.get_x() + 30.0f;
            break;
        case 11:
            *x = s_Position4.get_x() + 37.5f;
            break;
        default:
            *x = -1000.0f;
            break;
        }
        switch (bz) {
        case 1:
            *z = s_Position4.get_z() + -10.0f;
            break;
        case 2:
            *z = s_Position4.get_z() + 3.0f;
            break;
        case 3:
            *z = s_Position4.get_z() + 13.5f;
            break;
        default:
            *z = -1000.0f;
            break;
        }
        break;
    case PUNI_MAZEMODE_MRI_09:
        switch (bx) {
        case 1:
            *x = s_Position5.get_x() + -25.0f;
            break;
        case 2:
            *x = s_Position5.get_x() + -14.5f;
            break;
        case 3:
            *x = s_Position5.get_x() + 0.0f;
            break;
        case 4:
            *x = s_Position5.get_x() + 14.5f;
            break;
        case 5:
            *x = s_Position5.get_x() + 26.0f;
            break;
        default:
            *x = -1000.0f;
            break;
        }
        switch (bz) {
        case 1:
            *z = s_Position5.get_z() + -12.0f;
            break;
        case 2:
            *z = s_Position5.get_z() + 0.0f;
            break;
        case 3:
            *z = s_Position5.get_z() + 10.5f;
            break;
        case 4:
            *z = s_Position5.get_z() + 16.0f;
            break;
        default:
            *z = -1000.0f;
            break;
        }
        break;
    case PUNI_MAZEMODE_MRI_16:
        switch (bx) {
        case 1:
            *x = s_Position8.get_x() + -22.0f;
            break;
        case 2:
            *x = s_Position8.get_x() + -17.5f;
            break;
        case 3:
            *x = s_Position8.get_x() + -12.5f;
            break;
        case 4:
            *x = s_Position8.get_x() + -7.5f;
            break;
        case 5:
            *x = s_Position8.get_x() + -2.5f;
            break;
        case 6:
            *x = s_Position8.get_x() + 2.5f;
            break;
        case 7:
            *x = s_Position8.get_x() + 7.5f;
            break;
        case 8:
            *x = s_Position8.get_x() + 12.5f;
            break;
        case 9:
            *x = s_Position8.get_x() + 17.0f;
            break;
        default:
            *x = -1000.0f;
            break;
        }
        switch (bz) {
        case 1:
            *z = s_Position8.get_z() + -12.0f;
            break;
        case 2:
            *z = s_Position8.get_z() + -4.5f;
            break;
        case 3:
            *z = s_Position8.get_z() + 2.5f;
            break;
        case 4:
            *z = s_Position8.get_z() + 7.5f;
            break;
        case 5:
            *z = s_Position8.get_z() + 10.5f;
            break;
        case 6:
            *z = s_Position8.get_z() + 13.5f;
            break;
        case 7:
            *z = s_Position8.get_z() + 16.5f;
            break;
        default:
            *z = -1000.0f;
            break;
        }
        break;
    case PUNI_MAZEMODE_MRI_17:
        switch (bx) {
        case 1:
            *x = 5.0f;
            break;
        case 2:
            *x = 5.0f;
            break;
        case 3:
            *x = 33.0f;
            break;
        default:
            *x = -100.0f;
            break;
        }
        switch (bz) {
        case 1:
            *z = -12.0f;
            break;
        case 2:
            *z = 12.0f;
            break;
        case 3:
            *z = 12.0f;
            break;
        default:
            *z = -100.0f;
            break;
        }
        break;
    default:
        break;
    }
}

/**
 * Gives the neighbour `cell` of a cell at distance `level` and layer `layer` the distance level + 1 when it
 * has none yet and lies at most one layer away.
 */
static inline void SpreadLevel(u16& cell, u32 layer, u16 level, s32& changed) {
    if ((cell & 0xff) == 0 && level != 0) {
        s32 diff = static_cast<s32>(cell & 0xf000) - static_cast<s32>(layer);
        if (std::abs(diff) <= 0x1000) {
            cell |= static_cast<u16>(level + 1);
            changed = 1;
        }
    }
}

/** Fills the maze with the walking distances from the cell under `pos`. */
void puniMapFindbuff(const math::Vec3& pos) {
    if (!g_PuniMaze->m_Enabled) {
        return;
    }
    s32 bx;
    s32 bz;
    s32 start;
    s32* active;
    // Kept (possibly original): __builtin_expect: keeps the inactive return block inline here.
    if (__builtin_expect(g_PuniMaze->m_MaxY < pos.get_y() || g_PuniMaze->m_MinY > pos.get_y(), 1)) {
        active = &g_PuniMaze->m_Active;
        goto inactive;
    }
    memcpy(g_PuniMaze->m_Cells, g_PuniMaze->m_Source, static_cast<u32>(g_PuniMaze->m_Size));
    g_PuniMaze->m_Active = 1;
    puniMapPos2Blk(pos.get_x(), pos.get_z(), &bx, &bz);
    start = g_PuniMaze->m_Width * bz + bx;
    active = &g_PuniMaze->m_Active;
    if (start < 0) {
    inactive:
        *active = 0;
        return;
    }
    if (!*active) {
        return;
    }
    g_PuniMaze->m_Cells[start] |= 1;
    u16 level = 1;
    s32 changed;
    do {
        s32 count = g_PuniMaze->m_Width * g_PuniMaze->m_Height;
        if (count < 1) {
            return;
        }
        changed = 0;
        for (s32 i = 0; i < count; i++) {
            u16* cells = g_PuniMaze->m_Cells;
            u16 info = cells[i];
            u16 dist = info & 0xfff;
            if (info == 0xffff || dist != level) {
                continue;
            }
            u32 layer = info & 0xf000;
            u32 w = static_cast<u32>(g_PuniMaze->m_Width);
            SpreadLevel(cells[i - w], layer, level, changed);
            u64 downIdx = static_cast<u32>(w + i);
            // FAKE: hides the index from the compiler, for the original's way of addressing the table.
            FAKE_VALUE(downIdx);
            u16& down = cells[downIdx];
            u16& left = cells[i - 1];
            SpreadLevel(down, layer, level, changed);
            SpreadLevel(left, layer, level, changed);
            SpreadLevel(cells[i + 1], layer, level, changed);
        }
        level++;
    } while (changed);
}

}  // namespace mri
