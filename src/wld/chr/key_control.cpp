// wld::chr::KeyField::update and KeyControl's destructor: their own unit in main (0x710041fb74-0x710041fd2c,
// after the material unit's deferred functions, before chr::Manager's unit). Split from chr.cpp.

#include "wld/chr/kind_cast.h"
#include "wld/chr/chr.h"
#include <cfloat>
#include <cmath>
#include <random>
#include "as/manager.h"
#include "collision/dbg/debug_flag.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/hit_info.h"
#include "collision/hit/shape_obj.h"
#include "collision/hit/shape_obj_manager.h"
#include "collision/mesh/mesh_data.h"
#include "collision/object/obj_root.h"
#include "dbg/draw_manager.h"
#include "eft/effect.h"
#include "eft/emitter.h"
#include "eft/manager.h"
#include "eft/srt.h"
#include "gfx/anim/anim_set.h"
#include "gfx/anim/skeletal_blend.h"
#include "gfx/cam/viewproj.h"
#include "gfx/lct/locator.h"
#include "gfx/models/pera_chara.h"
#include "global/c_b_shape_data.h"
#include "global/c_collision_scene.h"
#include "math/angle.h"
#include "math/math.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/actor.h"
#include "snd/effect_signal.h"
#include "snd/evt/evt.h"
#include "snd/evt/trigger.h"
#include "snd/gogo_s.h"
#include "snd/manager.h"
#include "snd/seq_voice.h"
#include "snd/sound_signal.h"
#include "snd/voice.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "wld/base/srt.h"
#include "wld/cam/manager.h"
#include "wld/cam/target.h"
#include "wld/chr/key_control.h"
#include "wld/chr/sync_bones.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/manager.h"
#include "wld/res/res.h"
#include "wld/system.h"

namespace wld {
namespace chr {

// 0x710041fd18
// FAKE: the empty statement makes the body non-trivial, so clang keeps the vtable store the
// original has (as FxBase's destructor).
KeyControl::~KeyControl() { ; }

// 0x7102554d88: no function of this file reads it; the player makes it on first use.
KeyField** g_KeyFieldHolder;

// 0x710041fb74
void KeyField::update(KeyState* state) {
    u32 pad = hid::g_Manager->m_PadHold;
    f32 stickX = hid::g_Manager->m_Sticks[0];
    f32 stickY = hid::g_Manager->m_Sticks[1];
    // The pad's buttons as the character's keys.
    u32 keys = stickX * stickX + stickY * stickY > 0.01f ? KEY_STICK : 0;
    if (pad & hid::PAD_A) {
        keys |= 0x1 | 0x2 | 0x8 | 0x40000;
    }
    if (pad & hid::PAD_B) {
        keys |= 0x4 | 0x80000 | 0x100000;
    }
    if (pad & hid::PAD_X) {
        keys |= 0x80 | 0x20000;
    }
    if (pad & hid::PAD_Y) {
        keys |= 0x200 | 0x800;
    }
    if (pad & (hid::PAD_MINUS | hid::PAD_PLUS | hid::PAD_SELECT)) {
        keys |= 0x40;
    }
    if (pad & hid::PAD_ZL) {
        keys |= 0x20;
    }
    if (pad & hid::PAD_ZR) {
        keys |= 0x400;
    }
    if (pad & hid::PAD_L) {
        keys |= 0x100;
    }
    if (pad & hid::PAD_R) {
        keys |= 0x10000;
    }
    if (pad & hid::PAD_UP) {
        keys |= 0x2000;
    }
    if (pad & hid::PAD_DOWN) {
        keys |= 0x8000;
    }
    if (pad & hid::PAD_LEFT) {
        keys |= 0x1000;
    }
    if (pad & hid::PAD_RIGHT) {
        keys |= 0x4000;
    }
    u32 mask = state->mask;
    u32 hold = (~state->keep & ~mask & keys) | (state->hold & state->keep);
    u32 prev = (state->prevMask & ~mask & state->raw) | state->hold;
    u32 changed = hold ^ prev;
    state->release = changed & prev;
    state->raw = keys;
    state->hold = hold;
    state->trigger = changed & (~state->keep & ~mask & keys);
    if (state->stickLocked) {
        if (stickX * state->lockDirX + stickY * state->lockDirY <= 0.0f) {
            state->stickLocked = false;
        } else {
            stickX = 0.0f;
            stickY = 0.0f;
        }
    }
    state->prevMask = mask;
    if (mask & KEY_STICK) {
        stickX = 0.0f;
        stickY = 0.0f;
    }
    state->stickX = stickX;
    state->stickY = stickY;
}

}  // namespace chr
}  // namespace wld
