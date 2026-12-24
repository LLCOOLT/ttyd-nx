// gfx::CaptureFloor: pictures of the turning floors of a train map, taken from above, which the floors show
// while they turn: four pairs of 128x128 textures. The textures are named after their formats.

#include "gfx/capture_floor.h"

#include <math.h>
#include <string.h>

#include <memory>
#include <string>

#include "as/string.h"
#include "fake.h"
#include "fs/elf_file.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/texture.h"
#include "gfx/env_obj.h"
#include "gfx/model_obj.h"
#include "math/interp.h"
#include "mem/manager.h"
#include "nn/g3d/g3d_Bounding.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/util/util_MathEst.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/cam/manager.h"
#include "wld/res/res.h"

namespace gfx {

static_assert(offsetof(CaptureFloor, m_Textures) == 0x5c0, "");
static_assert(sizeof(util::TextureSet) * CaptureFloor::BUFFER_COUNT == 0x130, "");

CaptureFloor::CaptureFloor(Manager& manager) : RenderObj(manager) {
    for (s32 i = 0; i < BUFFER_COUNT; i++) {
        m_Textures[TEXTURE_COLOR][i].initialize(128, 128, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, nullptr, [](TextureInitArg& arg) {
            arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture;
            arg.m_MemoryIndex = TextureInitArg::MEMORY_CACHED;
        }, nullptr);
        m_Finalizer += &m_Textures[TEXTURE_COLOR][i];
        m_Textures[TEXTURE_MASK][i].initialize(128, 128, nn::gfx::ImageFormat_R8_G8_Unorm, nullptr, [](TextureInitArg& arg) {
            arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture;
            arg.m_MemoryIndex = TextureInitArg::MEMORY_CACHED;
        }, nullptr);
        m_Finalizer += &m_Textures[TEXTURE_MASK][i];
        m_Textures[TEXTURE_SECOND_COLOR][i].initialize(128, 128, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, nullptr,
                                     [](TextureInitArg& arg) {
                                         arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture;
                                         arg.m_MemoryIndex = TextureInitArg::MEMORY_CACHED;
                                     }, nullptr);
        m_Finalizer += &m_Textures[TEXTURE_SECOND_COLOR][i];
        m_Textures[TEXTURE_THIRD_COLOR][i].initialize(128, 128, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, nullptr,
                                    [](TextureInitArg& arg) {
                                        arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture;
                                        arg.m_MemoryIndex = TextureInitArg::MEMORY_CACHED;
                                    }, nullptr);
        m_Finalizer += &m_Textures[TEXTURE_THIRD_COLOR][i];
    }
}

CaptureFloor::~CaptureFloor() {
    m_Finalizer.finalize();
}

/** The time-of-day nodes of the train's map models, by GSW_RSH_TIME_ZONE. */
static const char* const s_TrainTimeNodes[] = {"Evt_noon", "Evt_evening", "Evt_night", "Evt_moamoa"};

/** Hides the node `node` of the train's map models. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline void HideTrainNode(const std::string& node) {
    wld::fld::gmap::Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
    if (gmap != nullptr) {
        gmap->hideNode(node.c_str(), true);
    }
}

/** What GSW_RSH_TIME_ZONE says; the last one is only used here, for the moamoa scene. */
enum TrainTime {
    TRAIN_TIME_NOON = 0,
    TRAIN_TIME_EVENING = 1,
    TRAIN_TIME_NIGHT = 2,
    TRAIN_TIME_MOAMOA = 3,
};

/**
 * Shows the train's time of day (GSW_RSH_TIME_ZONE: noon, evening, night, or from STG6_46 to just before
 * STG6_48 the moamoa scene) by hiding the other nodes. On rsh_00 there is no moamoa node and the moamoa zone
 * shows noon.
 */
static void applyTrainEnvironment() {
    s32 zone = pouch::g_Switch->getGsw("GSW_RSH_TIME_ZONE");
    std::string map(pouch::g_PouchData->mapName.c_str());
    pouch::GswEvent event;
    if (event.CompareBW(as::string("STG6_46"), pouch::GetGswEventNo("STG6_48", -1))) {
        if (event.CompareBW(as::string("STG6_46"), pouch::GetGswEventNo("STG6_48", -1))) {
            zone = TRAIN_TIME_MOAMOA;
        }
    }
    if (map == "rsh_00") {
        switch (zone) {
        case TRAIN_TIME_NOON:
        case TRAIN_TIME_MOAMOA:
            HideTrainNode(std::string("Evt_evening"));
            HideTrainNode(std::string("Evt_night"));
            break;
        case TRAIN_TIME_EVENING:
            HideTrainNode(std::string("Evt_noon"));
            HideTrainNode(std::string("Evt_night"));
            break;
        case TRAIN_TIME_NIGHT:
            HideTrainNode(std::string("Evt_noon"));
            HideTrainNode(std::string("Evt_evening"));
            break;
        default:
            break;
        }
    } else {
        switch (zone) {
        case TRAIN_TIME_NOON:
            HideTrainNode(std::string("Evt_evening"));
            HideTrainNode(std::string("Evt_night"));
            HideTrainNode(std::string("Evt_moamoa"));
            break;
        case TRAIN_TIME_EVENING:
            HideTrainNode(std::string("Evt_noon"));
            HideTrainNode(std::string("Evt_night"));
            HideTrainNode(std::string("Evt_moamoa"));
            break;
        case TRAIN_TIME_NIGHT:
            HideTrainNode(std::string("Evt_noon"));
            HideTrainNode(std::string("Evt_evening"));
            HideTrainNode(std::string("Evt_moamoa"));
            break;
        case TRAIN_TIME_MOAMOA:
            HideTrainNode(std::string("Evt_noon"));
            HideTrainNode(std::string("Evt_evening"));
            HideTrainNode(std::string("Evt_night"));
            break;
        default:
            break;
        }
    }
}

/** Plays the train map's animation `name`. */
static void ChangeTrainAnime(const char* name) {
    std::string anime = name;
    wld::fld::gmap::Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
    if (gmap != nullptr) {
        gmap->changeAnime(anime.c_str(), 0, 0.0f, true, false);
    }
}

/** The SDK's VectorSinCosEst, with the sine's polynomial before the cosine's as calc has it. */
static inline void VectorSinCosEst(float32x4_t* pOutSin, float32x4_t* pOutCos, float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(::nn::util::detail::FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-::nn::util::detail::FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t s = vdupq_n_f32(-SinCoefficients[0]);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[1]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[2]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[3]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[4]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    s = vmulq_f32(x, s);
    float32x4_t c = vdupq_n_f32(-CosCoefficients[0]);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[1]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[2]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[3]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[4]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    *pOutSin = s;
    *pOutCos = c;
}

/**
 * The SDK's MatrixSetRotateXyz: the rotation by angles in radians about x, then y, then z, with no
 * translation.
 */
static inline float32x4x4_t MatrixSetRotateXyz(float32x4_t radian) {
    float32x4_t s, c;
    VectorSinCosEst(&s, &c, radian);
    float32x4x4_t m;
    float32x2_t cy = vdup_n_f32(vgetq_lane_f32(c, 1));
    float32x2_t cy_cy = vset_lane_f32(vgetq_lane_f32(c, 1), cy, 1);
    float32x2_t c_hi = vget_high_f32(c);
    float32x2_t czsz = vget_low_f32(vzip2q_f32(c, s));
    float32x2_t s_hi = vget_high_f32(s);
    float32x2_t row0_lo = vmul_f32(czsz, cy_cy);
    float32x2_t sy = vdup_n_f32(vgetq_lane_f32(s, 1));
    float32x2_t sy_0 = vset_lane_f32(0.0f, sy, 1);
    float32x2_t row0_hi = vmul_f32(sy_0, float32x2_t{-1.0f, 0.0f});
    m.val[0] = vcombine_f32(row0_lo, row0_hi);
    float32x2_t sy_sy = vset_lane_f32(vgetq_lane_f32(s, 1), sy, 1);
    float32x2_t q_lo = vmul_f32(sy_sy, czsz);
    float32x2_t cy_0 = vset_lane_f32(0.0f, cy, 1);
    float32x2_t q_hi = vmul_f32(cy_0, float32x2_t{1.0f, 0.0f});
    float32x4_t q = vcombine_f32(q_lo, q_hi);
    float32x2_t szcz2 = vzip1_f32(s_hi, c_hi);
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x4_t q_sx = vmulq_laneq_f32(q, s, 0);
    float32x4_t szcz_cx = vmulq_laneq_f32(szcz, c, 0);
    float32x4_t szcz_cx_n = vmulq_f32(szcz_cx, float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f});
    m.val[1] = vaddq_f32(szcz_cx_n, q_sx);
    float32x4_t szcz_sx = vmulq_laneq_f32(szcz, s, 0);
    float32x4_t szcz_sx_n = vmulq_f32(szcz_sx, float32x4_t{1.0f, -1.0f, 0.0f, 0.0f});
    float32x4_t q_cx = vmulq_laneq_f32(q, c, 0);
    m.val[2] = vaddq_f32(szcz_sx_n, q_cx);
    m.val[3] = vdupq_n_f32(0.0f);
    return m;
}

/**
 * Dresses the first train map for the time of day (GSW_RSH_TIME_ZONE). At noon it plays the "C5_moamoa"
 * animation while the story is at STG6_46.
 */
static void ShowTrain00() {
    s32 zone = pouch::g_Switch->getGsw("GSW_RSH_TIME_ZONE");
    if (zone == TRAIN_TIME_NOON) {
        ChangeTrainAnime("C1_noon");
        pouch::GswEvent event;
        if (event.CompareBW(as::string("STG6_45"), pouch::GetGswEventNo("STG6_48", -1))) {
            const pouch::GswEvent* gsw;
            if (static_cast<u32>(gsw->CompareNo(as::string("STG6_46").c_str())) <= 1) {
                ChangeTrainAnime("C5_moamoa");
            }
        }
    } else if (zone == TRAIN_TIME_EVENING) {
        ChangeTrainAnime("C2_evening");
    } else {
        ChangeTrainAnime("C3_night");
    }
    applyTrainEnvironment();
}

/**
 * Dresses the train of rsh_02 for the time of day (GSW_RSH_TIME_ZONE). At noon it plays the "C4_moamoa"
 * animation from STG6_46 to just before STG6_48.
 */
static void ShowTrain02() {
    s32 zone = pouch::g_Switch->getGsw("GSW_RSH_TIME_ZONE");
    if (zone == TRAIN_TIME_NOON) {
        bool moamoa;
        {
            pouch::GswEvent event;
            moamoa = event.CompareBW(as::string("STG6_46"), pouch::GetGswEventNo("STG6_48", -1));
        }
        if (moamoa) {
            ChangeTrainAnime("C4_moamoa");
        } else {
            ChangeTrainAnime("C1_noon");
        }
    } else if (zone == TRAIN_TIME_EVENING) {
        ChangeTrainAnime("C2_evening");
    } else {
        ChangeTrainAnime("C3_night");
    }
    applyTrainEnvironment();
}

/**
 * Dresses the train of rsh_07, which has only two nodes, for the time of day; it stays as it is in the
 * evening.
 */
static void ShowTrain07() {
    s32 zone = pouch::g_Switch->getGsw("GSW_RSH_TIME_ZONE");
    if (zone != TRAIN_TIME_EVENING) {
        if (zone == TRAIN_TIME_NOON) {
            ChangeTrainAnime("C1_noon");
            HideTrainNode("Evt_night");
        } else {
            ChangeTrainAnime("C3_night");
            HideTrainNode("Evt_noon");
        }
    }
}

/**
 * Takes the next step of the capture: points the camera down at the current floor, waits for it to get there,
 * lets draw copy the frame, then brings the camera back and moves on to the next floor.
 */
void CaptureFloor::calc() {
    wld::cam::Manager* camera = wld::cam::GetManager();
    s32 next = STATE_NEXT;
    switch (m_State) {
    case STATE_LOOK_DOWN: {
        // Look straight down at the floor from high enough for a 160 degree view to cover it.
        f32 halfSize = m_FloorSize._v[2] * 0.5f;
        f32 distance = halfSize / tanf(nn::util::DegreeToRadian(160.0f) * 0.5f);
        f32 aspect = static_cast<f32>(std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->m_Height) /
                     static_cast<f32>(m_Textures[TEXTURE_COLOR][0].m_Height);

        float32x4_t offset = nn::util::neon::VectorSet(0.0f, distance * aspect, 0.0f, 0.0f);
        float32x4x4_t rotate = MatrixSetRotateXyz(m_FloorRotations[m_BufferIndex]._v);
        // The floor's -Z axis: the up of the view.
        float32x4_t up = nn::util::neon::VectorTransform(nn::util::neon::VectorSet(0.0f, 0.0f, -1.0f, 0.0f), rotate);
        nn::util::Vector3fType position = m_FloorPositions[m_BufferIndex];
        float32x4_t eye = vaddq_f32(vaddq_f32(offset, position._v),
                                    vmulq_n_f32(up, -0.05f));

        camera->pushState(0.0f, 1.0f, ::math::MOVE_TYPE_SIN);
        if (camera->current()->m_UseRoad) {
            camera->current()->m_UseRoad = false;
        }
        // FAKE: the state is read through a volatile pointer, so that it is read again after the test above.
        wld::cam::MainCamera* state =
            const_cast<wld::cam::MainCamera* volatile*>(camera->m_States)[camera->m_Level];
        state->m_View->m_Eye._v = eye;
        camera->current()->m_View->m_At._v = position._v;
        camera->current()->m_View->m_Up._v = up;
        camera->current()->m_Projection->m_FovyDeg = 160.0f;

        // The train's maps: the time of day of the models, and the moamoa scene.
        const std::string& map = pouch::g_PouchData->mapName;
        if (strcmp(map.c_str(), "rsh_00") == 0) {
            ShowTrain00();
        }
        if (strcmp(pouch::g_PouchData->mapName.c_str(), "rsh_02") == 0) {
            ShowTrain02();
        }
        if (strcmp(pouch::g_PouchData->mapName.c_str(), "rsh_07") == 0) {
            ShowTrain07();
        }
        next = STATE_WAIT_CAMERA;
        break;
    }
    case STATE_WAIT_CAMERA:
        if (camera->m_ChangeCount < camera->m_ChangeFrames) {
            return;
        }
        next = STATE_COPY;
        break;
    case STATE_NEXT:
        camera->popState(0.0f, 1.0f, ::math::MOVE_TYPE_SIN);
        m_BufferIndex++;
        next = m_BufferIndex < m_FloorCount ? STATE_LOOK_DOWN : STATE_IDLE;
        break;
    case STATE_COPY:
        break;
    default:
        return;
    }
    m_State = next;
}

/** Once the floor is drawn (STATE_COPY), copies the G-buffer's colours into the current pair. */
void CaptureFloor::draw(CommandBuffer& buffer) {
    if (m_State != STATE_COPY) {
        return;
    }
    nn::gfx::TextureSubresource subresource;
    subresource.SetDefault();
    nn::gfx::TextureCopyRegion region;
    region.SetDefault();
    region.SetWidth(m_Textures[TEXTURE_COLOR][m_BufferIndex].m_Width);
    region.SetHeight(m_Textures[TEXTURE_COLOR][m_BufferIndex].m_Height);
    region.SetOffsetU((std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->m_Width - region.GetWidth()) >> 1);
    region.SetOffsetV((std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->m_Height - region.GetHeight()) >> 1);
    auto copyImage2D = [&](nn::gfx::Texture* dst, const nn::gfx::TextureSubresource& dstSubresource, s32 dstU, s32 dstV,
                           s32 dstW, const nn::gfx::Texture* src, const nn::gfx::TextureCopyRegion& srcCopyRegion) {
        NVNcopyRegion srcRegion{srcCopyRegion.GetOffsetU(), srcCopyRegion.GetOffsetV(), srcCopyRegion.GetOffsetW(),
                                srcCopyRegion.GetWidth(), srcCopyRegion.GetHeight(), srcCopyRegion.GetDepth()};
        NVNcopyRegion dstRegion{dstU, dstV, dstW, srcCopyRegion.GetWidth(), srcCopyRegion.GetHeight(),
                                srcCopyRegion.GetDepth()};
        NVNtextureView srcView;
        nvnTextureViewSetDefaults(&srcView);
        nvnTextureViewSetLevels(&srcView, srcCopyRegion.GetMipLevel(), 1);
        NVNtextureView dstView;
        nvnTextureViewSetDefaults(&dstView);
        nvnTextureViewSetLevels(&dstView, dstSubresource.GetMipLevel(), 1);
        nvnCommandBufferCopyTextureToTexture(buffer.current().GetNvnCommandBuffer(), src->ToData()->pNvnTexture, &srcView, &srcRegion,
                                             dst->ToData()->pNvnTexture, &dstView, &dstRegion,
                                             NVN_COPY_FLAGS_ENGINE_2D_BIT);
    };
    copyImage2D(m_Textures[TEXTURE_COLOR][m_BufferIndex].m_Texture->m_Texture.get(), subresource, 0, 0, 0,
                std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->m_Colors[0]->m_Texture.get(), region);
    copyImage2D(m_Textures[TEXTURE_MASK][m_BufferIndex].m_Texture->m_Texture.get(), subresource, 0, 0, 0,
                std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->m_Colors[2]->m_Texture.get(), region);
    copyImage2D(m_Textures[TEXTURE_THIRD_COLOR][m_BufferIndex].m_Texture->m_Texture.get(), subresource, 0, 0, 0,
                std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->m_Colors[2]->m_Texture.get(), region);
}

/**
 * One map object of the map's placement data ("wld::fld::data::s_disposMobj"); only what findFloorMobjs reads
 * has a name.
 */
struct DisposMobj {
    u8 pad_0[0x8];
    const char* m_Name;  // 0x08: of the map object
    const char* m_Kind;  // 0x10: the model kind, e.g. "クルリン床通常"
    f32 m_Position[3];   // 0x18
    f32 m_Rotation[3];   // 0x24: in degrees
    u8 pad_30[0x158 - 0x30];
};

/**
 * Finds the turning floors ("クルリン床通常", "クルリン床金属") among the map's objects and keeps their positions and
 * rotations, and the size of the first one.
 */
void CaptureFloor::findFloorMobjs() {
    m_FloorCount = 0;
    m_BufferIndex = 0;
    wld::res::ResElf* res = wld::fld::g_Manager->m_AobjElf.get();
    if (res == nullptr) {
        return;
    }
    fs::ElfFile* elf = res->m_File;
    if (elf != nullptr) {
        const s32* countSymbol = static_cast<const s32*>(elf->getSymbol("wld::fld::data::disposMobj_num"));
        s32 count = countSymbol != nullptr ? *countSymbol : 0;
        const f32 degreeToRadian = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
        for (s32 i = 0; i < count; i++) {
            const DisposMobj* entries = static_cast<const DisposMobj*>(elf->getSymbol("wld::fld::data::s_disposMobj"));
            const DisposMobj* entry = entries != nullptr ? &entries[i] : nullptr;
            if (strcmp(entry->m_Kind, "クルリン床通常") != 0 && strcmp(entry->m_Kind, "クルリン床金属") != 0) {
                continue;
            }
            auto& position = m_FloorPositions[m_FloorCount];
            position._v =
                nn::util::neon::VectorSet(entry->m_Position[0], entry->m_Position[1], entry->m_Position[2]);
            auto& rotation = m_FloorRotations[m_FloorCount];
            rotation._v =
                nn::util::neon::VectorSet(degreeToRadian * entry->m_Rotation[0], degreeToRadian * entry->m_Rotation[1],
                                          degreeToRadian * entry->m_Rotation[2]);
            if (m_FloorCount == 0) {
                wld::fld::mobj::MobjHandle handle = wld::fld::mobj::GetHandle(entry->m_Name, wld::fld::mobj::MobjHandle());
                wld::fld::mobj::Mobj* mobj = handle.get();
                if (mobj != nullptr) {
                    // The box around the submeshes of every shape of the model.
                    nn::g3d::Aabb box;
                    const nn::g3d::ModelObj* model =
                        static_cast<const nn::g3d::ModelObj*>(mobj->m_ModelLoads.m_Model->getObj()->getG3dModel());
                    s32 shapeCount = model->GetShapeCount();
                    for (s32 shapeIndex = 0; shapeIndex < shapeCount; shapeIndex++) {
                        const nn::g3d::ShapeObj* shape = model->GetShape(shapeIndex);
                        const nn::g3d::Aabb* bounds = shape->GetSubMeshBoundingArray();
                        if (shapeIndex == 0) {
                            box = bounds[0];
                        }
                        s32 subMeshCount = shape->GetResource()->GetSubMeshCount();
                        for (s32 j = 0; j < subMeshCount; j++) {
                            box.Merge(box, bounds[j]);
                        }
                    }
                    m_FloorSize._v = box.max._v - box.min._v;
                }
            }
            s32 found = m_FloorCount++;
            if (found > 0) {
                break;
            }
        }
    }
    if (m_FloorCount != 0) {
        m_State = STATE_LOOK_DOWN;
    }
}

/** The NVN texture of `set`. */
static const NVNtexture* NvnTexture(const util::TextureSet& set) {
    return set.m_Texture->m_Texture->ToData()->pNvnTexture;
}

/** Reads the texels of `set` into a new buffer of `size` bytes. */
static u8* ReadTexels(const util::TextureSet& set, const NVNcopyRegion& region, s32 size) {
    u8* texels = static_cast<u8*>(::mem::g_Manager->Alloc(size, 0x10, 0));
    memset(texels, 0, size);
    nvnTextureInvalidateTexels(NvnTexture(set), nullptr, &region);
    nvnTextureReadTexels(NvnTexture(set), nullptr, &region, texels);
    return texels;
}

/** Writes `texels` back into `set`. */
static void WriteTexels(const util::TextureSet& set, const NVNcopyRegion& region, const u8* texels) {
    nvnTextureWriteTexels(NvnTexture(set), nullptr, &region, texels);
    nvnTextureFlushTexels(NvnTexture(set), nullptr, &region);
}

/** Binds `set` as texture `sampler` of `material`. */
static void BindTexture(nn::g3d::MaterialObj* material, s32 sampler, const util::TextureSet& set) {
    nn::g3d::TextureRef ref;
    ref.pTextureView = set.m_Texture->m_Views.get();
    ref.descriptorSlot = set.m_TextureSlot;
    material->SetTexture(sampler, ref);
}

/** Frees a texel buffer. */
static void FreeTexels(u8* texels) {
    ::mem::g_Manager->Free(texels);
}

/** The region of the whole of `set`. */
static NVNcopyRegion WholeRegion(const util::TextureSet& set) {
    NVNcopyRegion region;
    region.xoffset = 0;
    region.yoffset = 0;
    region.zoffset = 0;
    region.width = set.m_Width;
    region.height = set.m_Height;
    region.depth = 1;
    return region;
}

/**
 * Fills the textures from the captured ones: the masks' second channel is inverted, and each second colour
 * gets the colour's alpha, then the inverted third colour's blue split at the environment's high-luminance
 * level (below it scaled into green, above it into blue). Then binds the colours, masks and second colours to
 * the samplers _a0, _d0 and _m0 of the floors' materials (Mt_FloorKururin, Mt_FloorKururinMetal).
 */
void CaptureFloor::initializeTextures() {
    s32 level;
    EnvObj* env = m_Manager->m_Renderer->find<EnvObj>("Environment");
    if (env == nullptr || env->m_HighLuminanceIntensity == 0.0f) {
        level = 0;
    } else {
        level = env->m_HighLuminanceBufferLevel;
    }

    for (s32 i = 0; i < BUFFER_COUNT; i++) {
        s32 width = m_Textures[TEXTURE_MASK][i].m_Width;
        s32 height = m_Textures[TEXTURE_MASK][i].m_Height;
        s64 size = width * height * 2;
        u8* texels = static_cast<u8*>(::mem::g_Manager->Alloc(size, 0x10, 0));
        memset(texels, 0, size);
        NVNcopyRegion region;
        region.xoffset = 0;
        region.yoffset = 0;
        region.zoffset = 0;
        region.width = width;
        region.height = height;
        region.depth = 1;
        nvnTextureInvalidateTexels(NvnTexture(m_Textures[TEXTURE_MASK][i]), nullptr, &region);
        nvnTextureReadTexels(NvnTexture(m_Textures[TEXTURE_MASK][i]), nullptr, &region, texels);
        s32 n = m_Textures[TEXTURE_MASK][i].m_Width * m_Textures[TEXTURE_MASK][i].m_Height * 2;
        for (s32 j = 0; j < n; j += 2) {
            texels[j + 1] = ~texels[j + 1];
        }
        WriteTexels(m_Textures[TEXTURE_MASK][i], region, texels);
        FreeTexels(texels);
    }

    s32 below = 0xff - level;
    s32 i = 0;
    for (util::TextureSet& set : m_Textures[TEXTURE_SECOND_COLOR]) {
        NVNcopyRegion region = WholeRegion(set);
        s32 size = set.m_Width * set.m_Height * 4;
        u8* third = ReadTexels(m_Textures[TEXTURE_THIRD_COLOR][i], region, size);
        u8* color = ReadTexels(m_Textures[TEXTURE_COLOR][i], region, set.m_Width * set.m_Height * 4);
        s32 outSize = set.m_Width * set.m_Height * 4;
        u8* out = static_cast<u8*>(::mem::g_Manager->Alloc(outSize, 0x10, 0));
        memset(out, 0, outSize);
        s32 n = set.m_Width * set.m_Height * 4;
        for (s32 j = 0; j < n; j += 4) {
            out[j + 0] = color[j + 3];
            u8 value = ~third[j + 2];
            out[j + 3] = 0xff;
            if (level < 0xff) {
                s32 low = value * 0xff / below;
                out[j + 1] = low < 0xff ? low : 0xff;
            } else {
                out[j + 1] = value;
            }
            if (level > 0) {
                s32 high = (value - below) * 0xff / level;
                out[j + 2] = high < 0 ? 0 : high;
            } else {
                out[j + 2] = 0;
            }
        }
        WriteTexels(set, region, out);
        FreeTexels(out);
        FreeTexels(color);
        FreeTexels(third);
        i++;
    }

    // Bind the textures to the floors' materials, the first floor's pair to the first floor.
    wld::res::ResElf* res = wld::fld::g_Manager->m_AobjElf.get();
    if (res == nullptr || res->m_File == nullptr) {
        return;
    }
    fs::ElfFile* elf = res->m_File;
    const s32* countSymbol = static_cast<const s32*>(elf->getSymbol("wld::fld::data::disposMobj_num"));
    s32 count = countSymbol != nullptr ? *countSymbol : 0;
    s32 floor = 0;
    for (s32 i = 0; i < count; i++) {
        const DisposMobj* entries = static_cast<const DisposMobj*>(elf->getSymbol("wld::fld::data::s_disposMobj"));
        const DisposMobj* entry = entries != nullptr ? &entries[i] : nullptr;
        if (strcmp(entry->m_Kind, "クルリン床通常") != 0 && strcmp(entry->m_Kind, "クルリン床金属") != 0) {
            continue;
        }
        wld::fld::mobj::MobjHandle handle = wld::fld::mobj::GetHandle(entry->m_Name, wld::fld::mobj::MobjHandle());
        wld::fld::mobj::Mobj* mobj = handle.get();
        if (mobj == nullptr) {
            continue;
        }
        nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(mobj->m_ModelLoads.m_Model->getObj()->getG3dModel());
        s32 materialCount = model->GetMaterialCount();
        for (s32 m = 0; m < materialCount; m++) {
            nn::g3d::MaterialObj* material = model->GetMaterial(m);
            const nn::g3d::ResMaterial* resource = material->GetResource();
            const char* name = resource->GetName();
            if (strcmp(name, "Mt_FloorKururin") != 0 && strcmp(name, "Mt_FloorKururinMetal") != 0) {
                continue;
            }
            s32 samplerCount = resource->GetSamplerCount();
            for (s32 sampler = 0; sampler < samplerCount; sampler++) {
                const nn::g3d::ResMaterial* res = material->GetResource();
                const char* samplerName = res->GetSamplerDic() != nullptr ? res->GetSamplerName(sampler) : nullptr;
                // FAKE: FAKE_VALUE has no effect; it keeps the case of a missing sampler name.
                FAKE_VALUE(samplerName);
                if (std::strcmp(samplerName, "_a0") == 0) {
                    BindTexture(material, sampler, m_Textures[TEXTURE_COLOR][floor]);
                } else if (std::strcmp(samplerName, "_d0") == 0) {
                    BindTexture(material, sampler, m_Textures[TEXTURE_MASK][floor]);
                } else if (std::strcmp(samplerName, "_m0") == 0) {
                    BindTexture(material, sampler, m_Textures[TEXTURE_SECOND_COLOR][floor]);
                }
            }
        }
        floor++;
        if (floor >= BUFFER_COUNT) {
            return;
        }
    }
}

/** Nothing to wait for: the caller may delete the object at once. */
bool CaptureFloor::destroy() {
    return true;
}

}  // namespace gfx
