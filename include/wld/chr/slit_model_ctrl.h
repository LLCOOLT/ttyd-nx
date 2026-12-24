#pragma once

// wld::chr::SlitModelCtrl: the models Mario and the partner show beside their own in the slit mode
// ("_slit_front", "_slit_back", "_slit_dot") and the reflection model. Player::m_SubModel and
// party::Party::m_SlitModel point at one. Member names are invented.

#include <array>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "gfx/handle.h"
#include "types.h"
#include "wld/chr/chr.h"

namespace gfx {
class CombineAlbedoComponent;
class SceneObj;
}  // namespace gfx

namespace wld {
namespace base {
class Model;
}
namespace fld {
namespace data {
struct ModelSet;
}  // namespace data
}  // namespace fld

namespace chr {

/** The index of the model called `name` in `data`, or -1 (SlitModelCtrl::update). */
s32 FindModelIndex(const fld::data::ModelSet* data, std::string_view name);

class SlitModelCtrl {
public:
    /**
     * The slit modes: which animation the models play and the size of their combined albedo (an entry of the
     * table, 0x30 bytes).
     */
    enum Mode {
        MODE_SLIT = 0,          // "Slit", "SlitV", "Slit_R", "SlitV_R", "Slit_Twist", "Slit_Twist_R"
        MODE_BELLOWS = 1,       // "MAR_Bellows"
        MODE_PARTY_CHANGE = 2,  // "PartyChange"
        MODE_PARTY_ROLL = 3,    // "PartyRoll", "PartyRollV"
    };
    struct ModeParam {
        const std::string_view* names;  // 0x00: the animations that stand for the mode
        u64 nameCount;           // 0x08
        std::string_view anime;  // 0x10: what setMode plays ("静止", "ジャバラジャンプ構え", "停止")
        f32 width;               // 0x20: the combined albedo's size
        f32 height;              // 0x24
        bool backAlbedo;         // 0x28: update renames the albedo's "_front" textures "_back"
        u8 pad_29[0x30 - 0x29];
    };
    static const std::array<ModeParam, 4> s_ModeParams;

    // One of the models: a character's model loads (0x160 bytes; its scene is
    // "combineAlbedoScene").
    typedef ModelCtrl Model;

    /** The four models and their scene "combineAlbedoScene". */
    SlitModelCtrl();

    /**
     * Loads the models of `set` into the four models, the front, back and dot ones from their files (a file
     * kind each; the dot one by a name ending in "_Dot") with a CombineAlbedoComponent called
     * "<name>-_slit_front" and so on, and the reflection model from all of them (Player::init and
     * party::Party::init).
     */
    void initialize(const fld::data::ModelSet* set, const char* name);
    /**
     * Plays `name` on the front and back models, or on the dot one only in the dot mode (the warp, partner
     * change and pipe animations are not played).
     */
    void setAnime(std::string_view name, bool restart = false);
    /** Changes to the mode `mode` (MODE_*): its animation and its combined albedo size. */
    void setMode(s32 mode);
    /**
     * Whether the owner's animation `name` is one of the slit animations, changing to its mode when it is
     * (the owners' updateBefore).
     */
    bool hasAnime(std::string_view name);
    /**
     * Shows the slit models' combined albedo, or hides it and pauses their animations (with hasAnime's
     * result).
     */
    void setAnimeEnabled(bool enabled);
    /**
     * Draws only the dot model: the owner's shapes that combine the front or back albedo take the dot one
     * (the partner's updateBefore in its dot style).
     */
    void useDotTexture(const ModelCtrl& owner);
    /** Plays the animations of channel 0 again (on chr::color::OnSetBadgeColor). */
    void replayAnime();
    /**
     * Follows the owner `owner` once per frame: the reflection model takes its motion and animations while
     * the scene "ReflectionObj" reflects.
     */
    void update(const ModelCtrl& owner, bool slitMode);

    /** The model `index` (0 to 2) of the slit. */
    Model& getSlitModel(s32 index) {
        return index == 0 ? m_Loads : index == 1 ? m_Loads2
                                                 : m_Loads3;
    }

    Model m_Loads;       // 0x000: "_slit_front"
    Model m_Loads2;      // 0x160: "_slit_back"
    Model m_Loads3;      // 0x2c0: "_slit_dot"
    s32 m_Mode;          // 0x420: MODE_*
    // The set has no back model: the back takes the front's animations (hasAnime's fallback).
    bool m_NoBackModel;  // 0x424
    bool m_DotMode;      // 0x425: useDotTexture was called; only m_Loads3 plays
    u8 pad_426[0x428 - 0x426];
    s32 m_AnimeChannels;  // 0x428: 1 from the constructor; the channels update follows
    u8 pad_42c[0x430 - 0x42c];
    Model m_Loads4;      // 0x430: the reflection model
    // The reflection model's component (initialize), drawn while the scene reflects.
    gfx::CombineAlbedoComponent* m_ReflectionAlbedo;  // 0x590
};
static_assert(sizeof(SlitModelCtrl) == 0x598, "SlitModelCtrl size");
static_assert(sizeof(SlitModelCtrl::ModeParam) == 0x30, "SlitModelCtrl::ModeParam layout");
static_assert(offsetof(SlitModelCtrl::ModeParam, backAlbedo) == 0x28, "SlitModelCtrl::ModeParam layout");

}  // namespace chr
}  // namespace wld
