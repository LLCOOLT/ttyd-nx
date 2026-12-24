// wld::chr::KeyField::update and KeyControl's destructor.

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

// FAKE: the empty statement makes the body count as code, so that the vtable is still stored.
KeyControl::~KeyControl() {
    ;
}

// No function of this file reads it; the player makes it on first use.
KeyField** g_KeyFieldHolder;

void KeyField::update(KeyState* state) {
    u32 pad = hid::g_Manager->m_PadHold;
    f32 stickX = hid::g_Manager->m_Sticks[0];
    f32 stickY = hid::g_Manager->m_Sticks[1];
    // The pad's buttons as the character's keys (wld/fld/player/player.h names them).
    using namespace fld::player;
    u32 keys = stickX * stickX + stickY * stickY > 0.01f ? KEY_STICK : 0;
    if (pad & hid::PAD_A) {
        keys |= KEY_JUMP;
    }
    if (pad & hid::PAD_A) {
        keys |= KEY_ACCESS & ~KEY_ACCESS_NO_JUMP;
    }
    if (pad & hid::PAD_A) {
        keys |= KEY_ACCESS_NO_JUMP;
    }
    if (pad & hid::PAD_B) {
        keys |= KEY_MODE_END;
    }
    if (pad & hid::PAD_A) {
        keys |= KEY_HIP_ATTACK;
    }
    u32 keys9 = 0;
    if (pad & hid::PAD_ZL) {
        keys9 |= KEY_PARTY_HINT;
    }
    // X: KEY_PARTY_ABILITY and KEY_PARTY_ABILITY_HOLD.
    {
        u32 x = pad & hid::PAD_X;
        u64 x64 = static_cast<u64>(x) | (static_cast<u64>(x >> 2) << 12);
        // FAKE: the annotation hides `x64` from the compiler, so that it isn't joined with the test above.
        keys9 |= static_cast<u32>(__builtin_annotation(x64, "fake")) << 5;
    }
    // B: KEY_HAMMER and KEY_KOOPA_BREATH.
    keys9 += (pad & hid::PAD_B) * 0x80002u;
    keys |= keys9;
    if (pad & (hid::PAD_MINUS | hid::PAD_PLUS | hid::PAD_SELECT)) {
        keys |= KEY_MENU;
    }
    if (pad & hid::PAD_LEFT) {
        keys |= KEY_SHORTCUT_1;
    }
    if (pad & hid::PAD_UP) {
        keys |= KEY_SHORTCUT_2;
    }
    if (pad & hid::PAD_RIGHT) {
        keys |= KEY_SHORTCUT_3;
    }
    if (pad & hid::PAD_DOWN) {
        keys |= KEY_SHORTCUT_4;
    }
    if (pad & hid::PAD_R) {
        keys |= KEY_STATUS;
    }
    if (pad & hid::PAD_L) {
        keys |= KEY_QUICK_MENU;
    }
    if (pad & hid::PAD_Y) {
        keys |= KEY_PLANE_MODE;
    }
    if (pad & hid::PAD_ZR) {
        keys |= KEY_SLIT_MODE;
    }
    if (pad & hid::PAD_Y) {
        keys |= KEY_SHIP_MODE;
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
        float32x2_t lockDir = {state->lockDirX, state->lockDirY};
        float32x2_t stick = {stickX, stickY};
        float32x2_t prod = vmul_f32(stick, lockDir);
        if (vget_lane_f32(vpadd_f32(prod, prod), 0) > 0.0f) {
            stickX = 0.0f;
            stickY = 0.0f;
        } else {
            state->stickLocked = false;
        }
    }
    state->prevMask = mask;
    if (mask & KEY_STICK) {
        state->stickX = 0.0f;
        state->stickY = 0.0f;
    } else {
        state->stickX = stickX;
        state->stickY = stickY;
    }
}

}  // namespace chr
}  // namespace wld
