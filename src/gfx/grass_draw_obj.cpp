// gfx::GrassDrawObj, gfx::GrassDrawObjOnForward.

#include "gfx/grass_draw_obj.h"

#include <algorithm>
#include <cstdlib>

#include "gfx/camera.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/grass/grass_model.h"
#include "gfx/models/batch_obj.h"
#include "gfx/models/default_obj.h"
#include "gfx/shader.h"
#include "gfx/util/state.h"
#include "sys/time/manager.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

namespace {

// The batched model of a group entry.
// FIXME: GobjManager::ModelEntry types it as a DefaultObj.
inline models::BatchObj* GetBatch(GobjManager::ModelEntry* entry) {
    return reinterpret_cast<models::BatchObj*>(entry->m_Model);
}

// The model a group's data is.
// FIXME: GobjGroup is the start of the grass::GrassModel (they share the layout past 0x998).
inline grass::GrassModel* GetModel(GobjGroup* data) {
    return reinterpret_cast<grass::GrassModel*>(data);
}

// The states a crush slot's animation reaches when it has played (GrassModel::calc steps the
// states ahead from the ones GobjManager starts them in).
const s32 INSTANCE_STATE_CRUSH_OVER = 2;
const s32 INSTANCE_STATE_RETURN_OVER = 4;

// Sets the viewport and the scissor rectangle to `x`, `y`, `width`, `height` (Manager::setViewport
// at an origin; inlined).
void SetViewport(Manager* manager, CommandBuffer& buffer, f32 x, f32 y, f32 width, f32 height) {
    nn::gfx::ViewportScissorState& state = manager->m_ViewportStates[manager->getDrawThreadIndex()].m_State;
    nn::gfx::ViewportScissorState::Data* data = state.ToData();
    data->viewport[0] = x;
    data->viewport[1] = y;
    data->viewport[2] = width;
    data->viewport[3] = height;
    data->depthRange[0] = 0.0;
    data->depthRange[1] = 1.0;
    data->scissor[0] = static_cast<s32>(x);
    data->scissor[1] = static_cast<s32>(y);
    data->scissor[2] = static_cast<s32>(width);
    data->scissor[3] = static_cast<s32>(height);
    buffer.current().SetViewportScissorState(&state);
}

// Builds `state` for one render target that adds with the given factors (main inlines this where
// it is used).
void InitializeBlendTarget(const RenderObj* obj, nn::gfx::BlendState* state, nn::gfx::BlendFactor sourceColor,
                           nn::gfx::BlendFactor destinationColor, nn::gfx::BlendFactor sourceAlpha,
                           nn::gfx::BlendFactor destinationAlpha) {
    nn::gfx::BlendStateInfo info = {};
    info.SetDefault();
    nn::gfx::BlendTargetStateInfo* target = new nn::gfx::BlendTargetStateInfo();
    target->SetDefault();
    target->SetBlendEnabled(true);
    target->SetColorBlendFunction(nn::gfx::BlendFunction_Add);
    target->SetAlphaBlendFunction(nn::gfx::BlendFunction_Add);
    target->SetSourceColorBlendFactor(sourceColor);
    target->SetDestinationColorBlendFactor(destinationColor);
    target->SetSourceAlphaBlendFactor(sourceAlpha);
    target->SetDestinationAlphaBlendFactor(destinationAlpha);
    info.SetBlendTargetStateInfoArray(target, 1);
    size_t size = nn::gfx::BlendState::GetRequiredMemorySize(info);
    state->SetMemory(mem::g_Manager->Alloc(size, 8, 3), size);
    state->Initialize(&obj->m_Manager->m_Device, info);
    delete target;
}

}  // namespace

// 0x7100376674
GrassDrawObj::GrassDrawObj(Manager& manager) : RenderObj(manager), m_CurrentMap(0) {
    m_SkipsHidden = false;

    // The influence pass (shader_pass 0) and the shadow pass (shader_pass 1) of the grass shaders.
    m_Shader = std::make_shared<Shader>("grass", "influence");
    m_Shader->addOption("shader_pass", 0)->selectProgram();
    m_ShadowShader = std::make_shared<Shader>("grass", "influence");
    m_ShadowShader->addOption("shader_pass", 1)->selectProgram();
    GpuMemory* memory = m_Manager->m_BufferMemory;

    // The constants of the influence fill pass, of each influencer's disc and of the grass: 0x1c
    // bytes each, zeroed.
    m_SceneBuffer.initialize(memory, sizeof(GrassConstants));
    m_SceneBuffer.zero();
    for (UniformBuffer& buffer : m_InfluencerBuffers) {
        buffer.initialize(memory, sizeof(GrassConstants));
        buffer.zero();
    }
    m_GrassBuffer.initialize(memory, sizeof(GrassConstants));
    m_GrassBuffer.zero();

    // The two influence maps: 256x256 half floats, read with a transparent border around them.
    for (s32 i = 0; i < 2; i++) {
        m_InfluenceMaps[i].initialize(256, 256, nn::gfx::ImageFormat_R16_G16_B16_A16_Float, nullptr,
                       [](nn::gfx::SamplerInfo& info) {
                           info.SetBorderColorType(nn::gfx::TextureBorderColorType_TransparentBlack);
                           info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
                           info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
                       });
    }
    m_CurrentMap = 0;

    // The deferred grass draws opaque into one target, the forward grass blends alpha into two.
    util::InitializeBlendState(&m_DeferredBlendState, 0, 1, nn::gfx::ChannelMask_All, false);
    util::InitializeBlendState(&m_ForwardBlendState, 1, 2, nn::gfx::ChannelMask_All, false);

    // The influence map's fill pass multiplies what is there by its colour and alpha; each
    // influencer's disc is added.
    InitializeBlendTarget(this, &m_InfluenceFillBlendState, nn::gfx::BlendFactor_Zero, nn::gfx::BlendFactor_SourceColor,
                          nn::gfx::BlendFactor_Zero, nn::gfx::BlendFactor_SourceAlpha);
    InitializeBlendTarget(this, &m_InfluenceStampBlendState, nn::gfx::BlendFactor_One, nn::gfx::BlendFactor_One,
                          nn::gfx::BlendFactor_One, nn::gfx::BlendFactor_Zero);

    // The influence passes: solid triangles, back-culled, scissored, no depth clip.
    {
        nn::gfx::RasterizerStateInfo info = {};
        info.SetDefault();
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetDepthClipEnabled(false);
        info.SetScissorEnabled(true);
        m_InfluenceRasterizerState.Initialize(&g_Manager->m_Device, info);
    }

    // The deferred grass writes stencil zero where it passes; the forward grass is plain depth.
    util::InitializeDepthStencilState(&m_DeferredDepthState, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilTestEnabled(true);
        info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
    });
    util::InitializeDepthStencilState(&m_ForwardDepthState, nullptr);
    // The influence passes draw without depth.
    util::InitializeDepthStencilState(&m_InfluenceDepthState, nullptr);
    pfnc_nvnDepthStencilStateSetDepthTestEnable(m_InfluenceDepthState.GetNvnDepthStencilState(), false);
    pfnc_nvnDepthStencilStateSetDepthWriteEnable(m_InfluenceDepthState.GetNvnDepthStencilState(), false);

    m_CastsShadow[0] = true;
    m_CastsShadow[1] = true;
    m_CastsShadow[2] = true;
    m_MapOrigin[0] = -64.0f;
    m_MapOrigin[1] = -64.0f;
    m_Influencers.reserve(INFLUENCER_COUNT);
    m_UpdatesInfluence = true;
    m_EventFlag = true;
    m_Manager->m_GobjManager->m_DrawsModel = true;
}

// 0x71003772b4
GrassDrawObj::~GrassDrawObj() {
    m_InfluenceMaps[0].finalize();
    m_InfluenceMaps[1].finalize();
    for (UniformBuffer& buffer : m_InfluencerBuffers) {
        buffer.finalize();
    }
    m_SceneBuffer.finalize();
    m_GrassBuffer.finalize();
    m_DeferredDepthState.Finalize(&g_Manager->m_Device);
    m_ForwardDepthState.Finalize(&g_Manager->m_Device);
    m_InfluenceDepthState.Finalize(&g_Manager->m_Device);
    m_InfluenceRasterizerState.Finalize(&g_Manager->m_Device);
    util::FinalizeBlendState(&m_DeferredBlendState);
    util::FinalizeBlendState(&m_ForwardBlendState);
    util::FinalizeBlendState(&m_InfluenceFillBlendState);
    util::FinalizeBlendState(&m_InfluenceStampBlendState);
}

// 0x71003788ac: the deleting destructor (operator delete through mem::Manager).

bool GrassDrawObj::destroy() {
    return true;
}

// 0x71003788f0
// The influence map, the crushed grass and the batched models of every group for this frame.
void GrassDrawObj::calc() {
    // The influence map is a window of 128 world units around the player: its corner is the
    // player's x and z less 64, truncated to whole units.
    m_MapMoved = false;
    m_PreviousMapOrigin[0] = m_MapOrigin[0];
    m_PreviousMapOrigin[1] = m_MapOrigin[1];
    const math::Vec3& player = m_Manager->m_Renderer->m_PlayerPosition;
    s32 originX = static_cast<s32>(player.get_x() - 64.0f);
    s32 originZ = static_cast<s32>(player.get_z() - 64.0f);
    if (static_cast<s32>(m_MapOrigin[0]) != originX || static_cast<s32>(m_MapOrigin[1]) != originZ) {
        m_MapMoved = true;
        m_MapOrigin[0] = static_cast<f32>(originX);
        m_MapOrigin[1] = static_cast<f32>(originZ);
    }

    GobjManager* gobj = m_Manager->m_GobjManager;

    // Instances that something crushed: when the crush animation of their slot is over they wait
    // (state SLOT_COUNT) for m_RestoreFrames of game time, then the grow-back animation starts;
    // when that is over the instance goes back to its idle sway.
    for (GobjManager::ModelEntry& entry : gobj->m_Models) {
        GobjGroup* group = gobj->m_Groups[entry.m_GroupIndex].m_Data.get();
        if (group == nullptr) {
            continue;
        }
        s32 count = static_cast<s32>(GetBatch(&entry)->m_Instances.size());
        for (s32 i = 0; i < count; i++) {
            s32 slot = entry.m_StateSlots[i];
            if (slot < 0) {
                continue;
            }
            // The entry's own group, looked up again from its owner.
            GobjGroup* own = entry.m_Owner->m_Groups[entry.m_GroupIndex].m_Data.get();
            if (own != nullptr && static_cast<u32>(slot) < GobjGroup::SLOT_COUNT &&
                own->m_InstanceStates[slot] == INSTANCE_STATE_CRUSH_OVER) {
                entry.m_StateSlots[i] = GobjGroup::SLOT_COUNT;
                entry.m_Timers[i] = 0;
                continue;
            }
            if (entry.m_StateSlots[i] == GobjGroup::SLOT_COUNT) {
                // Game time: nothing passes while the animations are paused.
                GobjManager* manager = m_Manager->m_GobjManager;
                f32 step = 0.0f;
                if (!manager->m_IsAnimePaused) {
                    const sys::time::Timer* clock = static_cast<const sys::time::Timer*>(manager->m_AnimClock);
                    step = clock != nullptr ? clock->m_Rate : 1.0f;
                }
                entry.m_Timers[i] += step;
                if (static_cast<s32>(entry.m_Timers[i]) >= m_Manager->m_GobjManager->m_RestoreFrames) {
                    entry.restoreInstance(i);
                }
            } else if (group->m_InstanceStates[entry.m_StateSlots[i]] == INSTANCE_STATE_RETURN_OVER) {
                entry.m_StateSlots[i] = -1;
            }
        }
    }

    // Every group's model steps its animation sets and works out its bone matrices.
    for (GobjManager::Group& group : gobj->m_Groups) {
        if (group.m_Data != nullptr) {
            GetModel(group.m_Data.get())->calc();
            GetModel(group.m_Data.get())->calcWorld();
        }
    }

    // What each instance hands the grass shader (the instance's material rows): which bone
    // matrices to take, how its model rotates and bends, its albedo layer and tint.
    for (GobjManager::ModelEntry& entry : gobj->m_Models) {
        GobjGroup* data = gobj->m_Groups[entry.m_GroupIndex].m_Data.get();
        if (data == nullptr) {
            continue;
        }
        grass::GrassModel* group = GetModel(data);
        models::BatchObj* batch = GetBatch(&entry);
        s32 count = static_cast<s32>(batch->m_Instances.size());
        for (s32 i = 0; i < count; i++) {
            models::BatchObj::Instance& instance = batch->m_Instances[i];
            // m_UserData: x the variant (the albedo texture-array layer; option bit 2
            // "albedo_pattern" means a pattern array is bound), y the sway phase, z a
            // bend-strength offset in percent (it lowers m_BendStrength; the size is not touched).
            f32 variant = nn::util::VectorGetX(instance.m_UserData);
            s32 phase = static_cast<s32>(nn::util::VectorGetY(instance.m_UserData));
            f32 percent = nn::util::VectorGetZ(instance.m_UserData);

            // The matrices the shader skins the instance with: a crushed instance takes the bank
            // of its crush slot (after the 16 idle ones); an idle one of 16 sway banks: four
            // phases (the animation sets run "C1" a frame offset apart) times its own index
            // modulo 4.
            s32 slot = entry.m_StateSlots[i];
            s32 bank = slot >= 0 ? slot + 0x10 : (i & 3) | (phase % 4) * 4;

            f32 pattern = (group->m_Behavior & 4) != 0 ? 1.0f : 0.0f;
            f32 height;
            if (group->m_HasBoundingBox) {
                height = group->m_BoundingMax.y - group->m_BoundingMin.y;
            } else {
                height = data->m_Shape->m_Radius * 2.0f;
            }
            s32 rotationY = group->m_RotationFlags[1];
            s32 rotationX = group->m_RotationFlags[0];
            f32 bend = group->m_BendStrength;
            // The alpha of the shape the instance's run is of (1 without a source model).
            f32 alpha = 1.0f;
            if (batch->m_Source != nullptr) {
                alpha = batch->m_Source->getAlpha(batch->m_Groups[instance.m_Group].m_Shape);
            }
            // The group's per-variant colour (zero without any) and detail layer (0 without).
            nn::util::Vector4fType tint;
            tint._v = nn::util::neon::VectorZero();
            if (!group->m_List68.empty()) {
                tint = group->m_List68[static_cast<s32>(variant)];
            }
            s32 detail = group->m_DetailLayers.empty() ? 0 : group->m_DetailLayers[static_cast<s32>(variant)];
            models::BatchObj* target = GetBatch(&entry);
            target->m_Instances[i].m_Material[0] = static_cast<f32>(rotationY);
            target->m_Instances[i].m_Material[1] = static_cast<f32>(bank);
            target->m_Instances[i].m_Material[2] = static_cast<f32>(rotationX);
            target->m_Instances[i].m_Material[3] = std::max(bend + percent * -0.01f, 0.0f);
            target->m_Instances[i].m_Material[4] = variant;  // the albedo array layer
            target->m_Instances[i].m_Material[5] = pattern;
            target->m_Instances[i].m_Material[6] = height;
            target->m_Instances[i].m_Material[7] = alpha;
            target->m_Instances[i].m_Material[8] = nn::util::VectorGetX(tint);
            target->m_Instances[i].m_Material[9] = nn::util::VectorGetY(tint);
            target->m_Instances[i].m_Material[10] = nn::util::VectorGetZ(tint);
            target->m_Instances[i].m_Material[11] = static_cast<f32>(detail);
        }
    }

    // The batched models take the sway settings, then update.
    for (GobjManager::ModelEntry& entry : gobj->m_Models) {
        GetBatch(&entry)->m_TiltsBySway = gobj->m_TiltsBySway;
        GetBatch(&entry)->m_SwayScale = gobj->m_SwayScale;
        GetBatch(&entry)->calc();
        GetBatch(&entry)->calcWorld();
    }

    // The influence pass's constants: the fill value, twice.
    {
        f32* fill = m_SceneBuffer.map<f32>();
        if (fill != nullptr) {
            f32 value = m_Manager->m_GobjManager->m_InfluenceMode == 1 ? gobj->m_InfluenceFill[1] : gobj->m_InfluenceFill[0];
            fill[0] = value;
            fill[1] = value;
            m_SceneBuffer.unmap();
        }
    }
    // One constant buffer per influencer: each takes its other buffer for this frame (draw
    // writes the influencer into it).
    for (UniformBuffer& buffer : m_InfluencerBuffers) {
        buffer.m_Current ^= 1;
    }
    // The grass constants, bound to the vertex shader as slot 11: where the influence map is
    // (the origin negated, one over its 128 units, half a texel back), the second row, and how
    // far from an influencer's height the grass still bends.
    GrassConstants* grass = m_GrassBuffer.map<GrassConstants>();
    if (grass != nullptr) {
        grass->m_MapOrigin[0] = -m_MapOrigin[0];
        grass->m_MapOrigin[1] = -m_MapOrigin[1];
        grass->m_MapScale = 1.0f / 128.0f;
        grass->m_MapBias = -1.0f / 512.0f;
        grass->m_Params[0] = m_GrassParams[0];
        grass->m_Params[1] = m_GrassParams[1];
        grass->m_Reach = m_Manager->m_GobjManager->m_InfluenceReach;
        m_GrassBuffer.unmap();
    }
}

// 0x710037948c
void GrassDrawObj::draw(CommandBuffer& buffer) {
    // The influence maps. Event 1 (or a pass that does not keep the maps) clears both of them.
    if (m_EventFlag || !m_UpdatesInfluence) {
        {
            s32 current = buffer.m_Current;
            nn::gfx::ColorTargetView* target = m_InfluenceMaps[0].m_Texture->m_Targets.get();
            buffer.m_Buffers[current].ClearColor(target, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
        }
        {
            s32 current = buffer.m_Current;
            nn::gfx::ColorTargetView* target = m_InfluenceMaps[1].m_Texture->m_Targets.get();
            buffer.m_Buffers[current].ClearColor(target, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
        }
        m_EventFlag = false;
    }
    if (m_UpdatesInfluence) {
        buffer.current().SetRasterizerState(&m_InfluenceRasterizerState);
        buffer.current().SetDepthStencilState(&m_InfluenceDepthState);

        // When the player has moved, last frame's map is copied into the other map shifted by the
        // move (two texels a unit) so that what was trampled stays where it was in the world.
        // Without a move the same map is drawn into again.
        bool moved = m_MapMoved;
        s64 map = m_CurrentMap;
        if (moved) {
            map = 1 - map;
            nn::gfx::TextureSubresource subresource;
            subresource.SetDefault();
            subresource.SetMipLevel(0);
            subresource.SetArrayIndex(0);
            s32 shiftX = static_cast<s32>((m_MapOrigin[0] - m_PreviousMapOrigin[0]) * 2.0f);
            s32 shiftZ = static_cast<s32>((m_MapOrigin[1] - m_PreviousMapOrigin[1]) * 2.0f);
            nn::gfx::TextureCopyRegion region = {};
            region.SetDefault();
            region.SetOffsetU(std::max(shiftX, 0));
            region.SetOffsetV(std::max(shiftZ, 0));
            region.SetWidth(std::max(256 - std::abs(shiftX), 0));
            region.SetHeight(std::max(256 - std::abs(shiftZ), 0));
            region.EditSubresource().SetDefault();
            region.SetMipLevel(0);
            region.SetArrayIndex(0);
            {
                s32 current = buffer.m_Current;
                nn::gfx::ColorTargetView* target = m_InfluenceMaps[map].m_Texture->m_Targets.get();
                buffer.m_Buffers[current].ClearColor(target, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
            }
            if (region.GetWidth() >= 1 && region.GetHeight() >= 1) {
                s32 current = buffer.m_Current;
                nn::gfx::Texture* destination = m_InfluenceMaps[map].m_Texture->m_Texture.get();
                nn::gfx::Texture* source = m_InfluenceMaps[m_CurrentMap].m_Texture->m_Texture.get();
                buffer.m_Buffers[current].CopyImage(destination, subresource, shiftX > 0 ? 0 : -shiftX,
                                                    shiftZ > 0 ? 0 : -shiftZ, 0, source, region);
            }
        }
        m_CurrentMap = map;

        // The map is the render target. First every texel is multiplied by the fill value (the
        // maps ease back to neutral), with one triangle over the whole map.
        {
            const nn::gfx::ColorTargetView* view = m_InfluenceMaps[map].m_Texture->m_Targets.get();
            buffer.current().SetRenderTargets(1, &view, nullptr);
        }
        m_Shader->m_Program->Load(&buffer.current());
        nn::gfx::GpuAddress sceneAddress;
        m_SceneBuffer.getGpuAddress(&sceneAddress);
        buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, sceneAddress, m_SceneBuffer.m_Size);
        buffer.current().SetBlendState(&m_InfluenceFillBlendState);
        m_Manager->setViewport(buffer, 256.0f, 256.0f);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);

        // Then each influencer adds a disc, in a square of 2 * 2 * radius + 1 texels around its
        // place in the map (half a texel back), drawn by the influencer's own constants.
        m_ShadowShader->m_Program->Load(&buffer.current());
        buffer.current().SetBlendState(&m_InfluenceStampBlendState);
        const Influencer* first = m_Influencers.data();
        UniformBuffer* nextConstants = m_InfluencerBuffers.data();
        for (const Influencer& influencer : m_Influencers) {
            UniformBuffer& constants = *nextConstants;
            f32 mapX = m_MapOrigin[0];
            f32 mapZ = m_MapOrigin[1];
            f32 x = vgetq_lane_f32(influencer.m_PositionRadius._v, 0);
            f32 z = vgetq_lane_f32(influencer.m_PositionRadius._v, 2);
            f32 radius = vgetq_lane_f32(influencer.m_PositionRadius._v, 3);
            nn::util::Vector4fType* data = static_cast<nn::util::Vector4fType*>(constants.m_Buffers[constants.m_Current].m_Buffer.Map());
            if (data != nullptr) {
                data->_v = influencer.m_PositionRadius._v;
            }
            constants.unmap();

            s32 halfSize = static_cast<s32>(radius + radius);
            s32 left = static_cast<s32>(((x - mapX) * (1.0f / 128.0f) - 1.0f / 512.0f) * 256.0f) - halfSize;
            s32 top = static_cast<s32>(((z - mapZ) * (1.0f / 128.0f) - 1.0f / 512.0f) * 256.0f) - halfSize;
            s32 current = buffer.m_Current;
            const nn::gfx::GpuAddress& address = constants.gpuAddress();
            buffer.m_Buffers[current].SetConstantBuffer(3, nn::gfx::ShaderStage_Pixel, address, constants.m_Size);
            f32 size = static_cast<f32>(halfSize * 2 + 1);
            SetViewport(m_Manager, buffer, static_cast<f32>(left), static_cast<f32>(top), size, size);
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
            if (&influencer - first == INFLUENCER_COUNT - 1) {
                break;
            }
            nextConstants++;
        }
    }
    // What was drawn is read by the grass vertex shader (slot 7), from the map drawn last.
    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_INVALIDATE_TEXTURE_BIT | NVN_BARRIER_ORDER_PRIMITIVES_BIT |
                                NVN_BARRIER_ORDER_FRAGMENTS_BIT);
    {
        const util::TextureSet& texture = m_InfluenceMaps[m_CurrentMap];
        const nn::gfx::DescriptorSlot& textureSlot = texture.m_TextureSlot;
        const nn::gfx::DescriptorSlot& samplerSlot = texture.m_SamplerSlot;
        buffer.current().SetTextureAndSampler(7, nn::gfx::ShaderStage_Vertex, textureSlot, samplerSlot);
    }

    if (m_Manager->m_GobjManager->m_DrawsModel) {
        {
            std::shared_ptr<FrameBuffer> gbuffer = m_Manager->m_GBuffer;
            gbuffer->setRenderTargets(buffer);
        }
        m_Manager->setScreenViewport(buffer);
        drawGrass(buffer, PASS_DEFERRED);
    }
    // Each influencer lasts the frames it was given.
    for (Influencer& influencer : m_Influencers) {
        influencer.m_Frames--;
    }
    m_Influencers.erase(std::remove_if(m_Influencers.begin(), m_Influencers.end(),
                                       [](const Influencer& influencer) { return influencer.m_Frames <= 0; }),
                        m_Influencers.end());
}

// 0x7100379cb8
void GrassDrawObj::drawGrass(CommandBuffer& buffer, s32 pass) {
    {
        nn::gfx::GpuAddress cameraAddress;
        m_Camera->m_Uniform.getGpuAddress(&cameraAddress);
        nn::gfx::CommandBuffer& command = buffer.current();
        command.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, cameraAddress, sizeof(Camera::Uniform));
        command.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, cameraAddress, sizeof(Camera::Uniform));
    }
    // The states and constants bound below are not the ones the draw thread's cache remembers.
    m_Manager->m_Renderer->clearDrawCache();
    if (pass == PASS_FORWARD) {
        buffer.current().SetDepthStencilState(&m_ForwardDepthState);
        buffer.current().SetBlendState(&m_ForwardBlendState);
    } else {
        buffer.current().SetDepthStencilState(&m_DeferredDepthState);
        buffer.current().SetBlendState(&m_DeferredBlendState);
    }
    {
        nn::gfx::GpuAddress grassAddress;
        m_GrassBuffer.getGpuAddress(&grassAddress);
        buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, grassAddress, m_GrassBuffer.m_Size);
    }

    GobjManager* gobj = m_Manager->m_GobjManager;
    gobj->m_DrawPass = 0;
    for (GobjManager::ModelEntry& entry : gobj->m_Models) {
        if (entry.m_Model->isHidden() || entry.m_Model->m_Scene != m_Scene) {
            continue;
        }
        GobjGroup* group = gobj->m_Groups[entry.m_GroupIndex].m_Data.get();
        if (group == nullptr || group->m_GrassPass != pass) {
            continue;
        }
        gobj->pad_3a4 = 0;
        entry.m_Model->m_GobjGroup = group;
        entry.m_Model->draw(buffer);
    }
}

// 0x7100379f04
void GrassDrawObj::drawHidden(CommandBuffer& buffer) {
    for (Influencer& influencer : m_Influencers) {
        influencer.m_Frames--;
    }
    m_Influencers.erase(std::remove_if(m_Influencers.begin(), m_Influencers.end(),
                                       [](const Influencer& influencer) { return influencer.m_Frames <= 0; }),
                        m_Influencers.end());
}

// 0x710037a008
bool GrassDrawObj::drawShadowCaster(CommandBuffer& buffer, s32 shadowMap) {
    if (!m_Manager->m_GobjManager->m_DrawsModel || !m_CastsShadow[shadowMap]) {
        return false;
    }
    nn::gfx::GpuAddress grass;
    m_GrassBuffer.getGpuAddress(&grass);
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, grass, m_GrassBuffer.m_Size);
    GobjManager* gobj = m_Manager->m_GobjManager;
    gobj->m_DrawPass = 1;
    bool drawn = false;
    for (GobjManager::ModelEntry& entry : gobj->m_Models) {
        if (entry.m_Model->isHidden() || entry.m_Model->m_Scene != m_Scene) {
            continue;
        }
        s32 groupIndex = entry.m_GroupIndex;
        gobj->pad_3a4 = 0;
        entry.m_Model->m_GobjGroup = gobj->m_Groups[groupIndex].m_Data.get();
        entry.m_Model->draw(buffer);
        drawn = true;
    }
    return drawn;
}

// 0x710037a13c
// FAKE: noinline keeps ThinLTO from importing the body (71 instructions before the link, limit 100). Its callers
// would then know that the position does not escape, and HammerKaitenSwing::postCollision differs from main.
__attribute__((noinline))
void GrassDrawObj::addInfluencer(const nn::util::Float3& position, f32 radius, s32 frames) {
    if (m_Influencers.size() >= INFLUENCER_COUNT) {
        return;
    }
    Influencer influencer;
    influencer.m_PositionRadius._v = vcombine_f32(vget_low_f32(vld1q_f32(&position.x)), vset_lane_f32(radius, vdup_n_f32(position.z), 1));
    influencer.m_Frames = frames;
    m_Influencers.emplace_back(influencer);
}

// 0x710037a298
bool GrassDrawObj::onEvent(s32 event, const void* arg) {
    if (event == 1) {
        m_EventFlag = true;
    }
    return event == 1;
}

// 0x710037a2b8 (complete), 0x710037a2fc (deleting): GrassDrawObjOnForward's destructors are
// RenderObj's.

GrassDrawObjOnForward::~GrassDrawObjOnForward() = default;

bool GrassDrawObjOnForward::destroy() {
    return true;
}

// 0x710037a368
void GrassDrawObjOnForward::calc() {}

// 0x710037a36c
void GrassDrawObjOnForward::draw(CommandBuffer& buffer) {
    GrassDrawObj* owner = m_Owner;
    if (owner->isHidden() || !owner->m_Manager->m_GobjManager->m_DrawsModel) {
        return;
    }
    // FIXME: the command buffer function of GOT entry 0x7100f0afe8, read as the NVN barrier.
    nvnCommandBufferBarrier(buffer.currentNvn(), 1);
    {
        // The grass is drawn into the scene's frame buffer.
        std::shared_ptr<FrameBuffer> frameBuffer = owner->m_Manager->m_FrameBuffer;
        frameBuffer->setRenderTargets(buffer);
    }
    owner->m_Manager->setScreenViewport(buffer);
    owner->drawGrass(buffer, GrassDrawObj::PASS_FORWARD);
}

}  // namespace gfx
