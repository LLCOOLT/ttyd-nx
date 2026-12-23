#pragma once

// gfx::GrassDrawObj, gfx::GrassDrawObjOnForward (RTTI names): the grass of the map's graphics
// objects (GobjManager), drawn in the deferred pass and again, through GrassDrawObjOnForward, in
// the forward pass. Things that touch the grass (GobjInfluencerComponent) leave influencers that
// bend it for a number of frames. Member names are invented (NAME_PROVENANCE.md); the members the
// constructor sets up are mapped from it, their use is not all traced.

#include <array>
#include <memory>
#include <vector>

#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_State.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

class Camera;
class SceneObj;
class Shader;

class GrassDrawObj : public RenderObj {
public:
    // Something that bends the grass around it (0x20 bytes).
    struct Influencer {
        nn::util::Vector4fType m_PositionRadius;  // 0x00: x, y, z of the centre and the radius
        s32 m_Frames = 0;                         // 0x10: left; the influencer is dropped at 0
    };
    static const size_t INFLUENCER_COUNT = 64;

    // What the grass vertex shader reads at slot 11 (0x1c bytes; calc writes it).
    struct GrassConstants {
        f32 m_MapOrigin[2];  // 0x00: the influence map's corner, negated: added to a world x, z
        f32 m_MapScale;      // 0x08: one over the 128 units the map covers
        f32 m_MapBias;       // 0x0c: half a texel back
        f32 m_Params[2];     // 0x10
        f32 m_Reach;         // 0x18: how far from an influencer's height the grass still bends
    };

    // The draw passes of drawGrass (a GobjGroup's m_GrassPass).
    enum Pass {
        PASS_DEFERRED = 0,
        PASS_FORWARD = 1,
    };

    // Loads the "grass" shaders (shader_pass 0 and 1), the constant buffers, the two 256x256
    // textures and the render states (0x7100376674; written in part).
    explicit GrassDrawObj(Manager& manager);
    ~GrassDrawObj() override;  // 0x71003772b4
    // Nothing to wait for: the caller may delete the object at once (0x710037a4c4).
    bool destroy() override;
    // Writes the influencers to their constant buffers (0x71003788f0; written in part).
    void calc() override;
    // Draws the deferred grass (0x710037948c; written in part).
    void draw(CommandBuffer& buffer) override;
    // Ages the influencers by a frame and drops the spent ones (0x7100379f04).
    void drawHidden(CommandBuffer& buffer) override;
    // Event 1 sets m_EventFlag; true when handled (0x710037a298).
    bool onEvent(s32 event, const void* arg) override;

    // Draws the grass into a shadow map; true when something was drawn (0x710037a008;
    // provisional name, the flag is not traced).
    bool drawShadowCaster(CommandBuffer& buffer, s32 shadowMap);
    // Binds the camera, the render states of `pass` and the grass constants, then draws the
    // grass models of this scene whose group is drawn in `pass` (0x7100379cb8).
    void drawGrass(CommandBuffer& buffer, s32 pass);
    // Adds an influencer, unless INFLUENCER_COUNT are already alive (0x710037a13c).
    void addInfluencer(const nn::util::Float3& position, f32 radius, s32 frames);

    SceneObj* m_Scene = nullptr;       // 0x598: the grass models drawn are those of this scene
    Camera* m_Camera = nullptr;        // 0x5a0: whose constants the grass is drawn with
    std::shared_ptr<Shader> m_Shader;        // 0x5a8: "grass", shader_pass 0
    std::shared_ptr<Shader> m_ShadowShader;  // 0x5b8: "grass", shader_pass 1
    UniformBuffer m_SceneBuffer;       // 0x5c8: 0x1c bytes
    std::array<UniformBuffer, INFLUENCER_COUNT> m_InfluencerBuffers;  // 0x668: 0x1c bytes each
    UniformBuffer m_GrassBuffer;       // 0x2e68: 0x1c bytes; constant buffer 0xb of the vertex stage
    // The influence map: a 256x256 texture covering 128 world units square around the player,
    // 2 texels a unit. Each influencer stamps a disc of the direction it pushes the grass in; the
    // map is moved along with the player. Two of them: the one drawn last frame is copied into
    // the other, shifted by the player's move.
    util::TextureSet m_InfluenceMaps[2];  // 0x2f08
    s32 m_CurrentMap;                  // 0x3038: the map written this frame
    u8 pad_303c[0x3040 - 0x303c];
    nn::gfx::BlendState m_DeferredBlendState;               // 0x3040
    nn::gfx::BlendState m_ForwardBlendState;                // 0x3068
    nn::gfx::DepthStencilState m_DeferredDepthState;        // 0x3090
    nn::gfx::DepthStencilState m_ForwardDepthState;         // 0x30ac
    nn::gfx::RasterizerState m_InfluenceRasterizerState;  // 0x30c8: of the influence passes
    nn::gfx::BlendState m_InfluenceFillBlendState;        // 0x30f8: the map's fill pass
    nn::gfx::BlendState m_InfluenceStampBlendState;       // 0x3120: each influencer's disc
    nn::gfx::DepthStencilState m_InfluenceDepthState;     // 0x3148
    // The corner of the influence map, in world units: the player less 64, truncated; and last
    // frame's.
    f32 m_MapOrigin[2] = {};           // 0x3164: x and z
    f32 m_PreviousMapOrigin[2] = {};   // 0x316c
    bool m_MapMoved = false;           // 0x3174: the origin changed this frame
    // Whether the grass casts into shadow map 0 and 1 (drawShadowCaster).
    bool m_CastsShadow[3];             // 0x3175
    // Whether the influence maps are kept up to date; without it they are cleared every frame
    // (nothing in this class sets it).
    bool m_UpdatesInfluence = false;   // 0x3178
    // Set by event 1: the maps are cleared at the next draw.
    bool m_EventFlag = false;          // 0x3179
    u8 pad_317a[0x317c - 0x317a];
    // The grass constants' second row (the shader's use of it is not traced).
    f32 m_GrassParams[2] = {0.0f, 0.8f};  // 0x317c: 0 and 0.8
    u8 pad_3184[0x3188 - 0x3184];
    std::vector<Influencer> m_Influencers;  // 0x3188
};
static_assert(sizeof(GrassDrawObj) == 0x31a0, "GrassDrawObj layout");
static_assert(offsetof(GrassDrawObj, m_Scene) == 0x598, "GrassDrawObj layout");
static_assert(offsetof(GrassDrawObj, m_CurrentMap) == 0x3038, "GrassDrawObj layout");
static_assert(offsetof(GrassDrawObj, m_InfluenceDepthState) == 0x3148, "GrassDrawObj layout");
static_assert(offsetof(GrassDrawObj, m_Influencers) == 0x3188, "GrassDrawObj layout");
static_assert(sizeof(GrassDrawObj::Influencer) == 0x20, "GrassDrawObj::Influencer layout");
static_assert(offsetof(GrassDrawObj::Influencer, m_Frames) == 0x10, "GrassDrawObj::Influencer layout");
static_assert(sizeof(GrassDrawObj::GrassConstants) == 0x1c, "GrassDrawObj::GrassConstants layout");
static_assert(offsetof(GrassDrawObj::GrassConstants, m_Reach) == 0x18, "GrassDrawObj::GrassConstants layout");

class GrassDrawObjOnForward : public RenderObj {
public:
    // Inlined into wld::GfxObj::initialize ("GrassForward").
    GrassDrawObjOnForward(Manager& manager, GrassDrawObj* owner) : RenderObj(manager), m_Owner(owner) {}
    ~GrassDrawObjOnForward() override;  // 0x710037a2b8
    // Nothing to wait for: the caller may delete the object at once (0x710037a4cc).
    bool destroy() override;
    // Nothing to update (0x710037a368).
    void calc() override;
    // Draws the owner's forward grass (0x710037a36c).
    void draw(CommandBuffer& buffer) override;

    GrassDrawObj* m_Owner;  // 0x598
};
static_assert(sizeof(GrassDrawObjOnForward) == 0x5a0, "GrassDrawObjOnForward layout");
static_assert(offsetof(GrassDrawObjOnForward, m_Owner) == 0x598, "GrassDrawObjOnForward layout");

// FAKE: (not a function in main) copies a position for addInfluencer as two 8-byte words with the
// high word read first, as main's copies do (ldp x10, x9 / stp x10, x9); a plain Vector3f copy
// reads the low word first (npc Return/FindPlayer::postCollision, JabaraHitFall::update).
inline void CopyInfluencerPos(nn::util::Vector3f& to, const nn::util::Vector3f& from) {
    const u64* words = reinterpret_cast<const u64*>(&from);
    u64 high = words[1];
    u64 low = words[0];
    reinterpret_cast<u64*>(&to)[0] = low;
    reinterpret_cast<u64*>(&to)[1] = high;
}

}  // namespace gfx
