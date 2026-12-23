// Chr::playMaterialEffect and playMaterialSE: the effects and sounds of the ground a character steps on.

#include "wld/chr/kind_cast.h"
#include "wld/chr/chr.h"
#include <cfloat>
#include <cmath>
#include <random>
#include "as/manager.h"
#include "fake.h"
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

/** The names of the floor materials (Chr::m_SurfaceMaterial; "Plain" past the table). */
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) const char* const g_MaterialNames[MATERIAL_NAME_COUNT];

/** The name of a ground material ("Plain" beyond the table). */
static const char* GetMaterialName(u32 material) {
    return material < MATERIAL_NAME_COUNT ? g_MaterialNames[material] : "Plain";
}

// The names a material sound or effect is looked up by, best first: `base`, the material and the
// style, then each of the player's variant, the floor attribute and the map, course and stage
// names after it; then `base` with the walk or run of `chr` and the material; then without the
// variants. `play` tries one name.
// FAKE: the two functions spell the lookup out each in their own lambda.
#define TRY_MATERIAL_NAME(play, chr, test, name, s_Name, s_Try)                                \
    if (test) {                                                                                \
        s_Try = s_Name;                                                                        \
        s_Try += "_";                                                                          \
        s_Try += name;                                                                         \
        if (play(chr, s_Try)) {                                                                \
            return true;                                                                       \
        }                                                                                      \
    }
#define SE_VARIANT_NAME GetSEVariant(fld::player::g_Manager->m_Param->m_AccessName)
#define TRY_MATERIAL_NAMES(play, chr, attribute, style, base, material, s_Name, s_Try)         \
    s_Name = base;                                                                             \
    s_Name += "_";                                                                             \
    s_Name += GetMaterialName(material);                                                       \
    if (style != nullptr) {                                                                    \
        s_Name += "_";                                                                         \
        s_Name += style;                                                                       \
    }                                                                                          \
    TRY_MATERIAL_NAME(play, chr, SE_VARIANT_NAME != nullptr, SE_VARIANT_NAME, s_Name, s_Try)   \
    TRY_MATERIAL_NAME(play, chr, IsNamed(attribute), attribute, s_Name, s_Try)                 \
    TRY_MATERIAL_NAME(play, chr, IsNamed(pouch::g_PouchData->mapName.c_str()),                 \
                      pouch::g_PouchData->mapName.c_str(), s_Name, s_Try)                      \
    TRY_MATERIAL_NAME(play, chr, IsNamed(pouch::g_PouchData->courseName.c_str()),              \
                      pouch::g_PouchData->courseName.c_str(), s_Name, s_Try)                   \
    TRY_MATERIAL_NAME(play, chr, IsNamed(pouch::g_PouchData->stageName.c_str()),               \
                      pouch::g_PouchData->stageName.c_str(), s_Name, s_Try)                    \
    /* FAKE: a check that is folded only after the last value numbering, so */ \
    /* the last lookup takes `play` afresh as in main. */                                      \
    if (!__builtin_constant_p(material)) {                                                     \
        bool walk = chr->isWalkSpeed();                                                        \
        s_Try = base;                                                                          \
        if (walk) {                                                                            \
            s_Try += "_Walk_";                                                                 \
            /* FAKE: keeps the two appends apart, as in main. */               \
            __builtin_assume(material <= 0xffff);                                              \
        } else {                                                                               \
            s_Try += "_Run_";                                                                  \
        }                                                                                      \
        s_Try += GetMaterialName(material);                                                    \
        if (play(chr, s_Try)) {                                                                \
            return true;                                                                       \
        }                                                                                      \
    }                                                                                          \
    return play(chr, s_Name);

/** The player's variant, or null without one. */
static inline const char* GetSEVariant(const std::string& variant) {
    bool empty = variant.empty();
    const char* name = variant.c_str();
    return empty ? nullptr : name;
}

/** Whether `name` is not empty. */
static inline bool IsNamed(const char* name) {
    return name != nullptr && *name != '\0';
}

/**
 * Plays the sound or effect `base` for the material: with `suffix` first, then without it, then for material 0, else
 * the one called `name`.
 */
template <class F, class P>
static inline void TryMaterialNames(const F& names, const P& play, Chr* chr, const char* name,
                                    const char* suffix, u32 material, const std::string& base) {
    F tryNames = names;
    if (suffix != nullptr && *suffix != '\0') {
        std::string label(base);
        label += "_";
        label += suffix;
        if (tryNames(label.c_str(), material)) {
            return;
        }
    }
    if (tryNames(base, material)) {
        return;
    }
    if (tryNames(base, 0)) {
        return;
    }
    std::string label(name);
    play(chr, label);
}

/** The entry called `name` among `range` of `table` (a binary search), or null. */
static inline const eft::EffectData*
SearchRange(const eft::DataTable* table, const char* name,
            std::pair<const eft::EffectData*, const eft::EffectData*> range) {
    if (table->m_Data != nullptr && name != nullptr && name[0] != '\0' && range.first != nullptr &&
        range.first != &eft::g_DefaultEffectData) {
        u32 hi;
        u32 lo = static_cast<u32>(range.first - table->m_Data);
        hi = static_cast<u32>(range.second - table->m_Data);
        if (lo != hi) {
            for (;;) {
                u32 mid = (lo + hi) >> 1;
                s32 cmp = strcmp(table->m_Data[mid].m_Name, name);
                if (cmp == 0) {
                    return &table->m_Data[mid];
                }
                hi = cmp < 0 ? hi : mid;
                lo = cmp < 0 ? mid + 1 : lo;
                if (lo == hi) {
                    break;
                }
            }
        }
    }
    return nullptr;
}

eft::Handle Chr::playMaterialEffect(const char* name, const char* suffix, u32 material,
                                    const math::Mtx43* mtx, const char* attribute, const char* style,
                                    bool follow) {
    eft::Handle result;
    if (name == nullptr) {
        return result;
    }
    std::pair<const eft::EffectData*, const eft::EffectData*> range =
        eft::g_Manager->m_DataTable->findCached(name, false);
    if (range.first == nullptr) {
        return result;
    }
    auto play = [mtx, &result, range, follow](Chr* chr, const std::string& label) -> bool {
        eft::DataTable* table = eft::g_Manager->m_DataTable;
        const char* name = label.c_str();
        const eft::EffectData* data = SearchRange(table, name, range);
        if (data == nullptr) {
            return false;
        }
        math::Vec3 offset(0.0f, 0.0f, 0.0f);
        if (chr->m_SurfaceFound || chr->m_OnSurface) {
            offset.set_y(chr->m_SurfaceHeight);
        }
        result = follow ? chr->entryEffectAtPos(name, offset) : chr->entryEffect(name, offset);
        if (eft::Effect* effect = result.isValid() ? result.m_Effect : nullptr) {
            if ((effect->m_Data->m_BindFlags & 1) == 0) {
                math::Vec3 pos = chr->m_Position + offset;
                for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
                    if (eft::Emitter* emitter = effect->getEmitter(i)) {
                        gfx::SrtOrderVec3* translate = emitter->m_Translate;
                        eft::SetOrderX(translate, pos.get_x());
                        eft::SetOrderY(translate, pos.get_y());
                        eft::SetOrderZ(translate, pos.get_z());
                    }
                }
            }
            if (const math::Mtx43* matrix = mtx) {
                eft::Effect* target = result.m_Effect;
                for (u32 i = 0; i < static_cast<u32>(target->m_EmitterCount); i++) {
                    if (eft::Emitter* emitter = target->getEmitter(i)) {
                        emitter->setWorldMatrix(*matrix);
                    }
                }
            }
        }
        return true;
    };
    static std::string s_Base;
    static std::string s_Try;
    static std::string s_Name;
    s_Base = name;
    TryMaterialNames(
        [chr = this, attribute, style, play](const std::string& base, u32 material) -> bool {
            TRY_MATERIAL_NAMES(play, chr, attribute, style, base, material, s_Name, s_Try)
        },
        play, this, name, suffix, material, s_Base);
    return result;
}

snd::VoiceHandle Chr::playMaterialSE(const char* name, const char* suffix, u32 material, bool ray,
                                     f32 vol, f32 lpf) {
    snd::VoiceHandle result;
    if (name == nullptr || *name == '\0') {
        return result;
    }
    const char* attribute = nullptr;
    const char* style = nullptr;
    // Plays `label` when the sound data has it.
    auto play = [vol, lpf, ray, &result](Chr* chr, const std::string& label) -> bool {
        u32 id = snd::g_Manager->FindData(label.c_str());
        if (id != 0xffffffff) {
            result = chr->playSE(label.c_str(), vol, 0.0f);
            if (result.isValid()) {
                result.Get<snd::Voice>()->SetLpf(lpf, 0.0f);
                if (ray) {
                    if (snd::SeqVoice* voice = result.DynamicCast<snd::SeqVoice>()) {
                        voice->m_Prepared = true;
                    }
                }
            }
        }
        return id != 0xffffffff;
    };
    static std::string s_Base;
    static std::string s_Try;
    static std::string s_Name;
    s_Base = name;
    TryMaterialNames(
        [chr = this, attribute, style, play](const std::string& base, u32 material) -> bool {
            TRY_MATERIAL_NAMES(play, chr, attribute, style, base, material, s_Name, s_Try)
        },
        play, this, name, suffix, material, s_Base);
    // FAKE: FAKE_USE_VOLATILE: keeps `ray` live to the end so greedy allocates it before `result`.
    FAKE_USE_VOLATILE(ray);
    return result;
}
#undef TRY_MATERIAL_NAMES

}  // namespace chr
}  // namespace wld
