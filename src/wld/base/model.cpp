#include "wld/base/model.h"

#include <algorithm>
#include <string.h>

#include "eft/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/camera.h"
#include "gfx/lct/locator.h"
#include "gfx/models/pera_chara.h"
#include "gfx/scene_obj.h"
#include "gfx/update_obj.h"
#include "fs/gfx_file.h"
#include "pouch/pouch.h"
#include "snd/effect_signal.h"
#include "snd/fnd/crc32.h"
#include "snd/manager.h"
#include "snd/sound_signal.h"
#include "wld/base/srt.h"
#include "wld/cam/manager.h"
#include "wld/fld/manager.h"
#include "wld/manager.h"
#include "wld/res/res_model.h"

// The debug marker the sound signal targets draw (0x710083b58c; not decompiled yet).
void DrawDebugSphere(f32 radius, f32 height, f32 alpha, void* drawer, const snd::fnd::Vec3& pos,
                     const void* color, s32 type);
// Moves what a sound signal target's owner shows to `pos` (0x710079fdb0; not decompiled yet).
void SetOwnerPosition(void* owner, const snd::fnd::Vec3& pos);
// The global the debug marker's drawer hangs from (0x7102525030; the drawer is at +0x250).
struct DebugDrawRoot {
    u8 pad_0[0x250];
    void* m_Drawer;  // 0x250
};
extern DebugDrawRoot* g_DebugDrawRoot;

namespace gfx {

// 0x71003c91bc
// 0x71003c91c0
UpdateObj::~UpdateObj() {}

// 0x71003c8eac
void UpdateObj::setName(const char* name) {
    const char* src = name != nullptr ? name : "<noname>";
    // Copies up to 31 characters, then walks to the end of the source (the copy's length is
    // computed and dropped).
    size_t i = 0;
    for (; i < sizeof(m_Name) - 1 && src[i] != '\0'; i++) {
        m_Name[i] = src[i];
    }
    m_Name[i] = '\0';
    while (src[i] != '\0') {
        i++;
    }
}

}  // namespace gfx

namespace wld {
namespace base {

namespace {

// The point table of a light animation file's external data (fs::LightResFile::m_ExternalFile
// and m_ExternalData): a count, then 0x60-byte named points.
struct LightPointHeader {
    u32 m_Version;
    u32 m_Count;  // 0x4
};
struct LightPoint {
    char m_Name[0x24];
    nn::util::Float3 m_Pos;  // 0x24
    u8 pad_30[0x60 - 0x30];
};

// The table the octant arctangent below scales by (0x7100d18094).
static const f32 s_AtanOctantTable[91] = {
    1.0f,        1.27318704f, 1.27303004f, 1.27276802f, 1.27240205f, 1.27193201f, 1.27135801f,
    1.27068102f, 1.26990199f, 1.26902103f, 1.26803803f, 1.26695597f, 1.26577401f, 1.26449394f,
    1.263116f,   1.26164305f, 1.26007497f, 1.25841296f, 1.25665903f, 1.25481498f, 1.25288105f,
    1.25085902f, 1.248752f,   1.24655998f, 1.24428499f, 1.24192905f, 1.23949397f, 1.23698103f,
    1.234393f,   1.23173106f, 1.22899699f, 1.226192f,   1.22332001f, 1.22038198f, 1.21737897f,
    1.21431506f, 1.21118903f, 1.20800602f, 1.20476604f, 1.20147097f, 1.19812405f, 1.19472694f,
    1.19128096f, 1.18778706f, 1.18425f,    1.18066895f, 1.17704701f, 1.17338598f, 1.16968703f,
    1.16595197f, 1.162184f,   1.15838397f, 1.15455306f, 1.15069306f, 1.146806f,   1.14289296f,
    1.13895702f, 1.13499796f, 1.13101804f, 1.12701905f, 1.12300205f, 1.11896896f, 1.11492002f,
    1.11085796f, 1.10678303f, 1.10269701f, 1.09860098f, 1.09449601f, 1.09038401f, 1.08626604f,
    1.082142f,   1.07801402f, 1.07388306f, 1.06974995f, 1.06561601f, 1.06148195f, 1.05734801f,
    1.05321598f, 1.04908705f, 1.04496002f, 1.040838f,   1.03672099f, 1.03261006f, 1.02850401f,
    1.02440596f, 1.020316f,   1.01623404f, 1.01215994f, 1.00809705f, 1.00404298f, 1.0f,
};

// The angle (0 to 360 degrees) of the direction (dx, dz) on the ground, by the octant
// approximation the field uses.
f32 GetAngleXZ(f32 dx, f32 dz) {
    f32 ax = __builtin_fabsf(dx);
    f32 az = __builtin_fabsf(dz);
    f32 angle;
    f32 base;
    if (ax > az) {
        angle = (az / ax) * 45.0f;
        f32 t = angle + angle;
        s32 index = t >= 0.0f ? static_cast<s32>(t + 0.5f) : -static_cast<s32>(0.5f - t);
        angle *= s_AtanOctantTable[index];
        if (dx >= 0.0f) {
            base = 90.0f;
            if (dz >= 0.0f) {
                return angle + base;
            }
            return base - angle;
        }
        base = 270.0f;
        if (dz >= 0.0f) {
            return base - angle;
        }
        return angle + base;
    }
    if (dz == 0.0f) {
        return 0.0f;
    }
    angle = (ax / az) * 45.0f;
    f32 t = angle + angle;
    s32 index = t >= 0.0f ? static_cast<s32>(t + 0.5f) : -static_cast<s32>(0.5f - t);
    angle *= s_AtanOctantTable[index];
    if (dz >= 0.0f) {
        base = 180.0f;
        if (dx >= 0.0f) {
            return base - angle;
        }
        return angle + base;
    }
    if (dx >= 0.0f) {
        return angle;
    }
    return 360.0f - angle;
}

}  // namespace

// 0x71003c7354
Model::Model(gfx::SceneObj* scene) : gfx::UpdateObj(nullptr) {
    // TODO: main builds a wld::base::Srt (0x71003c9d08) at 0x40 and sets 0x119 and 0x11a.
    m_CurrentObj = 0;
    m_Visible = true;
    m_SoundSignalTarget = nullptr;
    m_Scene = scene;
    m_CamManager = nullptr;
    memset(m_SignalAddName, 0, sizeof(m_SignalAddName));
    if (!fld::g_Manager->isBattle() && !pouch::g_PouchData->gameoverNoCheck && scene != nullptr) {
        cam::Manager* manager = static_cast<cam::Manager*>(scene->m_Camera->m_Controller->m_State);
        if (manager != nullptr) {
            m_CamManager = manager;
        }
    }
    m_SignalAddName[0] = '\0';
    enableSoundSignal(true, true);
}

// 0x71003c767c
// 0x71003c7a90
Model::~Model() {
    SoundSignalTarget* target = m_SoundSignalTarget;
    m_SoundSignalTarget = nullptr;
    delete target;
}

// 0x71003c7544
void Model::enableSoundSignal(bool sound, bool effect) {
    if (!sound && !effect) {
        return;
    }
    if (m_SoundSignalTarget == nullptr) {
        SoundSignalTarget* target = new SoundSignalTarget;
        target->m_IsActive = true;
        target->m_Owner = nullptr;
        target->m_Model = this;
        m_SoundSignalTarget = target;
    }
    if (sound && !m_SoundSignal.isValid()) {
        m_SoundSignal = snd::g_Manager->CreateSoundSignal(m_Name, 8, 1);
        snd::SoundSignal::SetAddName(m_SoundSignal.Get<snd::SoundSignal>(), m_SignalAddName);
    }
    if (effect && !m_EffectSignal.isValid()) {
        // FIXME: snd::Manager::CreateEffectSignal takes the effect manager's signal interface
        // and a group here (x1 = eft::g_Manager->m_EffectSignal, w3 = 8), not a Handle.
        m_EffectSignal = snd::g_Manager->CreateEffectSignal(*reinterpret_cast<const snd::Handle*>(eft::g_Manager->m_EffectSignal), m_Name, 8);
    }
}

// 0x71003c805c
void Model::disableSoundSignal(bool sound, bool effect) {
    if ((!sound && !effect) || m_SoundSignalTarget == nullptr) {
        return;
    }
    if (sound && m_SoundSignal.isValid()) {
        // Keeps the added name for the next signal.
        strcpy(m_SignalAddName, m_SoundSignal.Get<snd::SoundSignal>()->m_AddName);
        snd::g_Manager->ReleaseSoundSignal(m_SoundSignal);
        m_SoundSignal.clear();
    }
    if (effect && m_EffectSignal.isValid()) {
        snd::g_Manager->ReleaseEffectSignal(m_EffectSignal);
        m_EffectSignal.clear();
    }
    if (!m_SoundSignal.isValid() && !m_EffectSignal.isValid()) {
        SoundSignalTarget* target = m_SoundSignalTarget;
        m_SoundSignalTarget = nullptr;
        delete target;
    }
}

// 0x71003c7f00
bool Model::destroy() {
    disableSoundSignal(true, true);
    for (Node* node : m_Objs) {
        if (node == nullptr) {
            continue;
        }
        if (node->obj != nullptr) {
            node->obj->destroy();
            node->obj = nullptr;
            node->m_TypeInfo = nullptr;
        }
        g_Wld->m_NodeAlloc.Free(node);
    }
    m_Objs.clear();
    std::vector<gfx::UpdateObj*>& objs = m_Scene->m_UpdateObjs;
    objs.erase(std::remove(objs.begin(), objs.end(), static_cast<gfx::UpdateObj*>(this)), objs.end());
    // The UpdateObj's deleting destructor, as a tail call.
    delete static_cast<gfx::UpdateObj*>(this);
    return true;
}

// 0x71003c82b8
void Model::calc() {
    updateShow();
    m_Srt.update();
    for (Node* node : m_Objs) {
        if (node == nullptr) {
            continue;
        }
        gfx::models::DefaultObj* obj = node->obj;
        gfx::SrtOrderMtx43* matrix = obj->m_Matrix;
        matrix->m_Mtx = m_Srt.m_WorldMatrix;
        *matrix->m_OwnerDirty = true;
        bool dirty = obj->m_Srt->m_IsDirty;
        obj->m_Srt->m_IsDirty = false;
        const float32x4_t& row = m_Srt.m_WorldMatrix._m.val[3];
        obj->m_Translate->setX(row[0]);
        obj->m_Translate->setY(row[1]);
        obj->m_Translate->setZ(row[2]);
        gfx::Srt* srt = obj->m_Srt;
        if (!obj->m_LocatorChanged && srt->m_IsDirty) {
            obj->m_LocatorChanged = true;
        }
        srt->m_IsDirty |= dirty;
    }
}

// 0x71003c8404
__attribute__((noinline)) void Model::updateShow() {
    // Only the current model object is shown, and only while the model is; the others are hidden
    // and their light animations stopped.
    bool hidden = !m_Visible;
    s32 index = -1;
    for (Node* node : m_Objs) {
        index++;
        if (node == nullptr) {
            continue;
        }
        gfx::models::DefaultObj* obj = node->obj;
        if (m_CurrentObj == static_cast<u32>(index)) {
            obj->setHiddenByScript(hidden);
            continue;
        }
        obj->setHiddenByScript(true);
        gfx::LightAnimSet* lights = node->obj->m_LightAnim;
        if (lights == nullptr) {
            continue;
        }
        for (s32 i = 0; i < gfx::LightAnimSet::CHANNEL_COUNT; i++) {
            if (lights->m_Anims[i].m_IsPlaying) {
                lights->m_Anims[i].stop();
            }
        }
    }
}

// 0x71003c871c
void Model::addObj(const char* name, res::ResModel* res, s32 type, const s32& option) {
    Node* node = new (g_Wld->m_NodeAlloc.Alloc()) Node(this, name, res, type, option);
    m_Objs.push_back(node);
}

// 0x71003c91dc
Node::Node(Model* model, const char* name, res::ResModel* res, s32 type, const s32& option) {
    (void)option;
    obj = nullptr;
    gfx::SceneObj* scene = model->m_Scene;
    gfx::models::DefaultObj::CreateArg arg;
    arg.m_Name = name;
    arg.m_File = res->m_File;
    arg.m_Option = nullptr;
    arg.m_Flags = 0;
    arg.m_MemoryPoolSet = scene->m_MemoryPoolSet;
    gfx::models::DefaultObj* created;
    const gfx::RuntimeTypeInfo* typeInfo;
    if (type == 1) {
        created = new gfx::models::PeraChara(*scene->m_Manager, scene, arg);
        typeInfo = gfx::models::PeraChara::getRuntimeTypeInfoStatic();
    } else {
        created = new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
        typeInfo = gfx::models::DefaultObj::getRuntimeTypeInfoStatic();
    }
    scene->addModel(created);
    obj = created;
    m_TypeInfo = typeInfo;
}

// 0x71003c8890
void Model::changeAnime(const char* name, s32 index, u64 flags) {
    if (m_SoundSignal.isValid()) {
        snd::SoundSignal::StartAnime(m_SoundSignal.Get<snd::SoundSignal>(), m_SoundSignalTarget, name, index);
    }
    if (m_EffectSignal.isValid()) {
        snd::EffectSignal::StartAnime(m_EffectSignal.Get<snd::EffectSignal>(), m_SoundSignalTarget, name, index);
    }
    // Only the low word of the flags reaches the animation set.
    getObj()->m_AnimSet->play(name, index, static_cast<u32>(flags));
}

// 0x71003c8950
void Model::destroyAnime(s32 index) {
    if (m_SoundSignal.isValid()) {
        snd::SoundSignal::StopAnime(m_SoundSignal.Get<snd::SoundSignal>(), index, false, 33.0f);
    }
    if (m_EffectSignal.isValid()) {
        snd::EffectSignal::StopAnime(m_EffectSignal.Get<snd::EffectSignal>(), index, false);
    }
    gfx::ModelAnimSet* set = getObj()->m_AnimSet;
    gfx::ModelAnim* anim = set->m_Anims[index];
    if (anim != nullptr) {
        anim->unbind();
        gfx::ModelAnim* old = set->m_Anims[index];
        set->m_Anims[index] = nullptr;
        delete old;
    }
}

// 0x71003c8a34
void Model::destroyAllAnime() {
    s32 count = static_cast<s32>(getObj()->m_AnimSet->m_Anims.size());
    for (s32 i = 0; i < count; i++) {
        if (m_SoundSignal.isValid()) {
            snd::SoundSignal::StopAnime(m_SoundSignal.Get<snd::SoundSignal>(), i, false, 33.0f);
        }
        if (m_EffectSignal.isValid()) {
            snd::EffectSignal::StopAnime(m_EffectSignal.Get<snd::EffectSignal>(), i, false);
        }
        gfx::ModelAnimSet* set = getObj()->m_AnimSet;
        gfx::ModelAnim* anim = set->m_Anims[i];
        if (anim != nullptr) {
            anim->unbind();
            gfx::ModelAnim* old = set->m_Anims[i];
            set->m_Anims[i] = nullptr;
            delete old;
        }
    }
}

// 0x71003c8b58
void Model::setAnimeFrame(f32 frame, s32 index) {
    if (m_SoundSignal.isValid()) {
        snd::SoundSignal::SetAnimeFrame(m_SoundSignal.Get<snd::SoundSignal>(), index, frame);
    }
    if (m_EffectSignal.isValid()) {
        snd::EffectSignal::SetAnimeFrame(m_EffectSignal.Get<snd::EffectSignal>(), frame, index);
    }
    gfx::ModelAnim* anim = getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        gfx::AnimFrameCtrl* ctrl = anim->m_FrameCtrl;
        ctrl->m_Frame = ctrl->m_PlayPolicy(frame, ctrl->m_StartFrame, ctrl->m_EndFrame, ctrl->m_UserData);
        anim->m_IsEnded = false;
        anim->m_IsLooped = false;
    }
}

// 0x71003c8c30
void Model::changeLightAnime(const char* name, s32 index) {
    if (getObj()->m_LightAnim == nullptr) {
        return;
    }
    if (m_SoundSignal.isValid()) {
        m_SoundSignalTarget->setupPoints();
        snd::SoundSignal::StartLightAnime(m_SoundSignal.Get<snd::SoundSignal>(), m_SoundSignalTarget, name, index);
    }
    getObj()->m_LightAnim->play(name, index);
}

// 0x71003c8cdc
f32 Model::getCameraAngle() {
    if (m_CamManager != nullptr) {
        return -m_CamManager->current()->m_ViewAngleY;
    }
    const gfx::cam::View* view = m_Scene->m_Camera->m_View;
    float32x4_t eye = view->m_Eye._v;
    float32x4_t at = view->m_At._v;
    float32x4_t diff = vsubq_f32(at, eye);
    return GetAngleXZ(diff[0], diff[2]);
}

// 0x71003c8e18
const gfx::RuntimeTypeInfo* Model::getRuntimeTypeInfo() const { return getRuntimeTypeInfoStatic(); }

// 0x71003c92a8
bool SoundSignalTarget::isAlive() { return true; }

// 0x71003c92b0
bool SoundSignalTarget::isEnd() { return (m_Model->getObj()->m_HideFlags & 7) == 0; }

// 0x71003c92d4
f32 SoundSignalTarget::getAnimeFrame(s32 index) {
    gfx::ModelAnim* anim = m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

// 0x71003c930c
f32 SoundSignalTarget::getAnimeSpeed(s32 index) {
    gfx::ModelAnim* anim = m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

// 0x71003c9344
f32 SoundSignalTarget::getAnimeStartFrame(s32 index) {
    gfx::LightAnimSet* set = m_Model->getObj()->m_LightAnim;
    if (set != nullptr && set->m_Anims[index].m_IsPlaying) {
        return set->m_Anims[index].m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

// 0x71003c938c
f32 SoundSignalTarget::getAnimeEndFrame(s32 index) {
    gfx::LightAnimSet* set = m_Model->getObj()->m_LightAnim;
    if (set != nullptr && set->m_Anims[index].m_IsPlaying) {
        return set->m_Anims[index].m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

// 0x71003c93d4
bool SoundSignalTarget::isVisible(s32 index) { return true; }

// 0x71003c93dc
const char* SoundSignalTarget::getName() { return m_Model->getCurrentObj()->m_Name; }

// 0x71003c940c
const char* SoundSignalTarget::getAnimeName() {
    const nn::g3d::ResDic* dic = m_Model->getObj()->m_G3dFile->GetModelDic();
    if (dic == nullptr) {
        return nullptr;
    }
    return dic->GetKeyString(0);
}

// 0x71003c9440
snd::fnd::Vec3 SoundSignalTarget::getPosition() {
    const float32x4_t& pos = m_Model->getObj()->m_Translate->m_Vec;
    return snd::fnd::Vec3(pos[0], pos[1], pos[2]);
}

// 0x71003c9478
snd::fnd::Vec3 SoundSignalTarget::getBonePosition(const char* bone) {
    if (bone[0] == '*') {
        u32 hash = snd::fnd::CalcCrc32(bone, 0);
        for (size_t i = 0; i < m_Points.size(); i++) {
            if (m_Points[i].m_Hash == hash) {
                const nn::util::Float3& pos = m_Points[i].m_Pos;
                return snd::fnd::Vec3(pos.x, pos.y, pos.z);
            }
        }
        return snd::fnd::Vec3();
    }
    gfx::models::DefaultObj* obj = m_Model->getObj();
    if (gfx::lct::FindBoneIndex(obj->m_Locators->m_Skeleton, bone) == -1) {
        return snd::fnd::Vec3();
    }
    gfx::lct::Locator* locator = obj->m_Locators->findLocator(bone);
    if (locator == nullptr) {
        locator = obj->m_Locators->find(bone);
        obj->calcAnimOnce();
    }
    if (locator == nullptr) {
        return snd::fnd::Vec3();
    }
    const math::Vec3& pos = locator->m_WorldPos;
    return snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
}

// 0x71003c95e4
void SoundSignalTarget::updateBones() {
    m_Model->getObj()->calcAnimOnce();
}

// 0x71003c9628
void SoundSignalTarget::update() {}

// 0x71003c962c
void SoundSignalTarget::notifyPosition(const snd::fnd::Vec3& pos, const void* color) {
    if (m_IsActive) {
        DrawDebugSphere(2.5f, 2.5f, 1.0f, g_DebugDrawRoot->m_Drawer, pos, color, 3);
    }
    if (m_Owner != nullptr) {
        snd::fnd::Vec3 copy = pos;
        SetOwnerPosition(m_Owner, copy);
    }
}

// 0x71003c96a4
void SoundSignalTarget::setupPoints() {
    if (!m_Points.empty()) {
        return;
    }
    const fs::LightResFile* file =
        static_cast<const fs::LightResFile*>(m_Model->getObj()->m_LightAnim->m_File);
    const LightPointHeader* header = static_cast<const LightPointHeader*>(file->m_ExternalFile);
    const LightPoint* points = static_cast<const LightPoint*>(file->m_ExternalData);
    if (header == nullptr || points == nullptr) {
        return;
    }
    for (u32 i = 0; i < header->m_Count; i++) {
        Point point;
        point.m_Name = std::string(points[i].m_Name).insert(0, "*");
        point.m_Pos = points[i].m_Pos;
        point.m_Hash = snd::fnd::CalcCrc32(point.m_Name.c_str(), 0);
        m_Points.push_back(point);
    }
}

// 0x71003c9b20
// 0x71003c9bf0
SoundSignalTarget::~SoundSignalTarget() {}

// 0x71003c9cd4
bool SoundSignalTarget::isEffect() { return false; }

// 0x71003c9d08
Srt::Srt() {
    m_Scale = createSrtOrder_MulScaleVec3(nullptr);
    m_Scale->m_Name = "スケール";
    m_RotateOffset = createSrtOrder_MulTranslateVec3(nullptr);
    m_RotateOffset->m_Name = "回転前のオフセット";
    m_Rotate1 = createSrtOrder_MulRotateVec3(0, nullptr);
    m_Rotate1->m_Name = "回転（１）";
    m_Rotate2 = createSrtOrder_MulRotateVec3(0, nullptr);
    m_Rotate2->m_Name = "回転（２）";
    gfx::SrtOrder* undo = createSrtOrder_MulTranslateVec3Inverse(m_RotateOffset);
    undo->m_Name = "回転後のオフセット戻す";
    m_Pos = createSrtOrder_MulTranslateVec3(nullptr);
    m_Pos->m_Name = "座標";
    memset(pad_a0, 0, sizeof(pad_a0));
}

// 0x71003ca0b4
// 0x71003ca148
Srt::~Srt() {}

}  // namespace base
}  // namespace wld
