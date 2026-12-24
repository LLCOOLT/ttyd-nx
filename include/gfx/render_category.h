#pragma once

// What picks a shape's draw elements out of a scene, and with which shader they are drawn.

#include "types.h"

namespace gfx {

/**
 * The render category of a shape (Shape::m_RenderCategory) and of the draw elements a model collects for it
 * (element::Element::m_RenderCategory). The scenes and render objects pick their elements by it. Most values
 * come from the "SpecialMask" user data of the shape's bones, whose strings the names follow; the type's name
 * is the game's. The UNUSED ones are drawn like
 * the default category; no shape is given them.
 */
enum SpecialMaskFlag : s32 {
    RENDER_CATEGORY_DEFAULT = 0,                     // drawn with the model
    RENDER_CATEGORY_PAPER_WATER_SURFACE = 1,         // "PaperWaterSurface"
    RENDER_CATEGORY_IGNORE_PAPER_WATER_FILTER = 2,   // "IgnorePaperWaterFilter"
    RENDER_CATEGORY_PERA_PARTICLE = 3,               // "PeraParticle"
    RENDER_CATEGORY_PERA_PARTICLE_NEAR_EQUAL = 4,    // "PeraParticleNearEqual"
    RENDER_CATEGORY_DECAL = 5,                       // "DecalParams", chr::SetOpacityToDecal
    RENDER_CATEGORY_DECAL_RECEIVER = 6,              // "DecalReceiver"
    RENDER_CATEGORY_DECAL_RECEIVER_ON_FORWARD = 7,   // "DecalReceiverOnForward"
    RENDER_CATEGORY_PLAYER_SILHOUETTE = 8,           // the player's elements for his silhouette
    RENDER_CATEGORY_EVENT_SILHOUETTE_SOURCE = 9,     // "EventSilhouetteSource"
    RENDER_CATEGORY_EVENT_SILHOUETTE_TARGET = 10,    // "EventSilhouetteTarget"
    RENDER_CATEGORY_EVENT_SILHOUETTE_SOURCE2 = 11,   // "EventSilhouetteSource2"
    RENDER_CATEGORY_EVENT_SILHOUETTE_TARGET2 = 12,   // "EventSilhouetteTarget2"
    // "OthersNoDraw": left out of the scenes. The masks of models masked from the filters have it too, and
    // the elements only the off-screen and virtual scenes draw.
    RENDER_CATEGORY_OTHERS_NO_DRAW = 13,
    RENDER_CATEGORY_PLANAR_REFLECTION = 14,          // "PlanarReflection"
    RENDER_CATEGORY_MONITOR = 15,                    // "Monitor"
    RENDER_CATEGORY_EFFECT_MASK = 16,                // "EffectMask"
    RENDER_CATEGORY_ANISO_COATING = 17,              // "Coating" "aniso"
    RENDER_CATEGORY_SPARKLY_COATING = 18,
    RENDER_CATEGORY_HIGHLIGHT_COATING = 19,
    RENDER_CATEGORY_UNUSED_20 = 20,
    RENDER_CATEGORY_UNUSED_21 = 21,
    RENDER_CATEGORY_REFLECTION_MAP = 22,             // "ReflectionMap"
    RENDER_CATEGORY_TWO_PASS_TRANSPARENT = 23,       // "TwoPassTransparent"
    RENDER_CATEGORY_FADE = 24,                       // a fading model or a hologram
    RENDER_CATEGORY_MODEL_TRANSLUCENT = 25,          // a model made translucent as a whole
    RENDER_CATEGORY_UNUSED_27 = 27,
    RENDER_CATEGORY_COLOR_METAL = 28,                // display type 6 with a "color_metal" shader
    RENDER_CATEGORY_EVENT_FILTER_MASK = 30,          // fade models that uncover the background (EventFilter)
    RENDER_CATEGORY_INSIDE_SHADOW = 32,              // "InsideShadow"
    RENDER_CATEGORY_TRACING_PAPER = 34,              // "layerd_tracing_paper" materials
    RENDER_CATEGORY_BUBBLE_BLOWER = 35,              // "bubble_blower" materials
    RENDER_CATEGORY_UNUSED_36 = 36,
    RENDER_CATEGORY_AFTER_UI = 37,                   // models::NODE_CATEGORY_AFTER_UI
    RENDER_CATEGORY_MESH_FOG = 38,                   // "MeshFog"
    RENDER_CATEGORY_MASKED_MODEL = 39,               // "MaskedModel"
    RENDER_CATEGORY_OVER_WRITE_COLOR = 40,           // models::NODE_CATEGORY_ALBEDO_AND_EMISSION
    RENDER_CATEGORY_AURORA_COATING = 41,             // "Coating" "aurora"
    RENDER_CATEGORY_UNUSED_42 = 42,
    RENDER_CATEGORY_MASKED_OFFSCREEN = 43,           // chr::SetMaskedOffscreenEnable
    RENDER_CATEGORY_DARKNESS_HAND = 44,              // chr::SetupDarknessEvent
    RENDER_CATEGORY_DECAL_SHIELD = 45,               // "DecalShield"
    RENDER_CATEGORY_SSR_DISABLE_MASK = 46,           // "SSR_DisableMask"
    RENDER_CATEGORY_PLANAR_SHADOW = 48,              // "PlanarShadow"
    RENDER_CATEGORY_PLANAR_SHADOW_RECEIVER = 49,     // "PlanarShadowReceiver"
    RENDER_CATEGORY_REFLECTION_PLANE = 50,           // "ReflectionPlane"
};

/** The render categories whose elements the scenes draw themselves, one bit each. */
const u64 RENDER_CATEGORIES_DRAWN_WITH_SCENE =
    1ULL << RENDER_CATEGORY_DEFAULT |
    1ULL << RENDER_CATEGORY_IGNORE_PAPER_WATER_FILTER |
    1ULL << RENDER_CATEGORY_PERA_PARTICLE_NEAR_EQUAL |
    1ULL << RENDER_CATEGORY_MONITOR |
    1ULL << RENDER_CATEGORY_ANISO_COATING |
    1ULL << RENDER_CATEGORY_SPARKLY_COATING |
    1ULL << RENDER_CATEGORY_HIGHLIGHT_COATING |
    1ULL << RENDER_CATEGORY_UNUSED_20 |
    1ULL << RENDER_CATEGORY_UNUSED_21 |
    1ULL << RENDER_CATEGORY_UNUSED_27 |
    1ULL << RENDER_CATEGORY_INSIDE_SHADOW |
    1ULL << RENDER_CATEGORY_UNUSED_36 |
    1ULL << RENDER_CATEGORY_AFTER_UI |
    1ULL << RENDER_CATEGORY_AURORA_COATING |
    1ULL << RENDER_CATEGORY_UNUSED_42;
const u32 RENDER_CATEGORY_DRAWN_WITH_SCENE_LAST = RENDER_CATEGORY_UNUSED_42;

/**
 * Which of a material's shaders a shape is drawn with: the index into models::ModelMaterial::m_Shaders that
 * models::DefaultObj::_createMaterials fills. Each value is named after the shader it stands for; the comments
 * give the shader archive, then the shading models tried in turn ("own" is the material's own pair).
 * The type's name is the game's, the values' names are invented.
 */
enum ModelShaderType : u64 {
    MODEL_SHADER_BASE = 0,                      // own (the G-buffer or forward draw)
    MODEL_SHADER_SHADOW = 1,                    // "shadow": "<archive>_<model>", "<archive>", "base"
    MODEL_SHADER_SHADOW_VSM = 2,                // the same, with option new_vsm_method
    // No material has a shader for the next two, 10 and 0x13: what asks for one is not drawn.
    MODEL_SHADER_STATIC_SHADOW = 3,             // the second static shadow pass
    MODEL_SHADER_SHADOW_DRAW_PASS = 4,          // the shadow passes of draw passes 10 and 11
    MODEL_SHADER_OMNI_SHADOW = 5,               // "shadow": "omni_<archive>_<model>", "omni_<archive>", "omni"
    MODEL_SHADER_SPOT_SHADOW = 6,               // "shadow": "spot_..." the same way
    MODEL_SHADER_CHANGE_LAYER = 7,              // "change_layer": "<archive>_<model>", "<archive>", "base"
    MODEL_SHADER_CHANGE_LAYER_2D = 8,           // "change_layer": the name of 7 + "_2d", "base_2d"
    MODEL_SHADER_PHOTO = 10,                    // a model shown as a photo
    MODEL_SHADER_MODEL_FADE = 0xb,              // "change_layer": "model_fade_<archive>_<model>", "model_fade"
    MODEL_SHADER_MODEL_FADE_GI = 0xc,           // the same, with option apply_gi
    MODEL_SHADER_PLANE_CLIP = 0xd,              // own, with option plane_clip
    MODEL_SHADER_SHADOW_PLANE_CLIP = 0xe,       // "shadow": "base_plane_clip"
    MODEL_SHADER_COLOR_METAL = 0xf,             // "<archive>": "color_metal", when the archive has it
    MODEL_SHADER_COATING = 0x10,                // "lighting": "<coating>_coating", for a "Coating" user data
    MODEL_SHADER_DEPTH_EQUAL = 0x12,            // own, with option depth_test_equal
    MODEL_SHADER_MUL = 0x13,                    // a material set to multiply (element::BLEND_TYPE_MUL)
    MODEL_SHADER_DECAL_RECEIVE_MASK = 0x14,     // "decal": "receive_mask"
    MODEL_SHADER_LOD_DITHER = 0x15,             // own, with option lod_dither_change ("base" "base" only)
    MODEL_SHADER_OFFSCREEN_SHADOW = 0x16,       // "ui"/"vat": "<model>_shadow", "offscreen_shadow"
    MODEL_SHADER_PERA_SHADOW = 0x17,            // "shadow": "pera_shadow"
    // "filter": "<archive>_<model>", "<archive>_pera" (mario), "<archive>", "base"
    MODEL_SHADER_FILTER = 0x18,
    MODEL_SHADER_FILTER_BLEND_EX = 0x19,        // the same, with option for_blend_ex
    MODEL_SHADER_COMBINE = 0x1a,                // "<archive>": "<model>_combine"
    MODEL_SHADER_COMBINE_SHADING = 0x1b,        // "<archive>": "<model>_combine_shading"
    MODEL_SHADER_REFLECTION_MESH = 0x1c,        // "reflection": "reflection_mesh"
    MODEL_SHADER_ALPHA_ONLY = 0x1d,             // "ui"/"font": "alpha_only"
    MODEL_SHADER_SSR_FORWARD = 0x1e,            // "reflection": "ssr_raytrace_forward"
    MODEL_SHADER_SSR_FORWARD_SINGLE_DEPTH = 0x1f,  // the same, with option single_depth
    MODEL_SHADER_REFLECTION = 0x20,             // own, or "change_layer": "reflection" for "base" "base"
    // "filter": "glow_mask_<archive>_<model>", "glow_mask_<archive>", "glow_mask"
    MODEL_SHADER_GLOW_MASK = 0x21,
    MODEL_SHADER_PLANAR_SHADOW_RECEIVE = 0x22,  // "shadow": "planar_shadow_receive"
    MODEL_SHADER_CHARGE = 0x23,                 // "base_ex": "charge", for "base" "base"
    // Not a shader: the model chooses one from the pass and its display type
    // (models::DefaultObj::resolveShaderType).
    MODEL_SHADER_AUTO = 0x25,
};
/** The number of shaders a material keeps, one per ModelShaderType below MODEL_SHADER_AUTO. */
static const s32 MODEL_SHADER_TYPE_COUNT = 0x24;

}  // namespace gfx
