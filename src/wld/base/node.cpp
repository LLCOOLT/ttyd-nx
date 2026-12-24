// The node of a model that holds one object built from a resource model (wld::base::Node), and what the model's sound
// and effect signals follow (wld::base::SoundSignalTarget).

#include "wld/base/model.h"

#include <typeinfo>

#include "gfx/models/pera_chara.h"
#include "gfx/scene_obj.h"
#include "wld/res/res_model.h"
#include <algorithm>
#include <string.h>
#include "eft/manager.h"
#include "eft/sound_signal.h"
#include "gfx/anim/anim_set.h"
#include "gfx/camera.h"
#include "gfx/lct/locator.h"
#include "gfx/update_obj.h"
#include "fs/gfx_file.h"
#include "pouch/pouch.h"
#include "snd/effect_signal.h"
#include "wld/base/srt.h"
#include "wld/btl/mobj/mobj.h"
#include "wld/cam/manager.h"
#include "wld/fld/manager.h"
#include "wld/manager.h"
#include "snd/fnd/crc32.h"
#include "snd/gogo_s.h"
#include "snd/manager.h"
#include "snd/sound_signal.h"

namespace wld {
namespace base {

/**
 * Builds the render object `name` from `res` in the model's scene (a PeraChara for `type` 1, else a DefaultObj)
 * and adds it to the scene. `option` is not used.
 */
Node::Node(Model* model, const char* name, res::ResModel* res, s32 type, const s32& option) {
    (void)option;
    obj = nullptr;
    gfx::SceneObj* scene = model->m_Scene;
    gfx::models::DefaultObj::CreateArg arg;
    arg.m_File = res->m_File;
    arg.m_Option = nullptr;
    arg.m_Name = name;
    arg.m_Flags = 0;
    arg.m_MemoryPoolSet = scene->m_MemoryPoolSet;
    gfx::models::DefaultObj* created;
    const std::type_info* typeInfo;
    if (type == 1) {
        created = new gfx::models::PeraChara(*scene->m_Manager, scene, arg);
        typeInfo = &typeid(gfx::models::PeraChara);
    } else {
        created = new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
        typeInfo = &typeid(gfx::models::DefaultObj);
    }
    scene->addModel(created);
    obj = created;
    m_TypeInfo = reinterpret_cast<const gfx::RuntimeTypeInfo*>(typeInfo);
}

namespace {

/**
 * The point table of a light animation file: the header (fs::LightResFile::m_ExternalFile) with the number of points,
 * and the named points (m_ExternalData).
 */
struct LightPointHeader {
    u32 m_Version;
    u32 m_Count;  // 0x4
};
/** A named point of a light animation file. */
struct LightPoint {
    char m_Name[0x24];
    nn::util::Float3 m_Pos;  // 0x24
    u8 pad_30[0x60 - 0x30];
};

}  // namespace

/** Always true: the target goes with its model. */
bool SoundSignalTarget::isAlive() {
    return true;
}

/** Whether the current render object is shown. */
bool SoundSignalTarget::isDisp() {
    return (m_Model->getObj()->m_HideFlags & gfx::RenderObj::HIDE_MASK) == 0;
}

/** The frame of the animation in slot `index`, 0 for none. */
f32 SoundSignalTarget::getAnimeFrame(s32 index) {
    gfx::ModelAnim* anim = m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

/** The last frame of the animation in slot `index`, 0 for none. */
f32 SoundSignalTarget::getAnimeEndFrame(s32 index) {
    gfx::ModelAnim* anim = m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

/** The frame of the light animation in slot `index`, 0 while none plays. */
f32 SoundSignalTarget::getLightAnimeFrame(s32 index) {
    gfx::LightAnimSet* set = m_Model->getObj()->m_LightAnim;
    if (set != nullptr && set->m_Anims[index].m_IsPlaying) {
        return set->m_Anims[index].m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

/** The last frame of the light animation in slot `index`, 0 while none plays. */
f32 SoundSignalTarget::getLightAnimeEndFrame(s32 index) {
    gfx::LightAnimSet* set = m_Model->getObj()->m_LightAnim;
    if (set != nullptr && set->m_Anims[index].m_IsPlaying) {
        return set->m_Anims[index].m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

/** Always true for a model. */
bool SoundSignalTarget::isAnimeLooped(s32 index) {
    return true;
}

/** The name of the current render object. */
const char* SoundSignalTarget::getName() {
    return m_Model->getCurrentObj()->m_Name;
}

/** Despite its name, the name of the first model in the current render object's file; null without models. */
const char* SoundSignalTarget::getAnimeName() {
    const nn::g3d::ResDic* dic = m_Model->getObj()->m_G3dFile->GetModelDic();
    if (dic == nullptr) {
        return nullptr;
    }
    return dic->GetKeyString(0);
}

/** The position of the current render object. */
snd::fnd::Vec3 SoundSignalTarget::getPosition() {
    const float32x4_t& pos = m_Model->getObj()->m_Translate->m_Vec;
    return snd::fnd::Vec3(pos[0], pos[1], pos[2]);
}

/**
 * The place of the bone `bone` of the current render object, or of the light point `bone` for a name that starts with
 * "*" (setupPoints). The origin when there is none.
 */
snd::fnd::Vec3 SoundSignalTarget::getBonePosition(const char* bone) {
    if (bone[0] == '*') {
        u32 hash = snd::fnd::CalcCrc32(bone, 0);
        for (size_t i = 0; i < m_Points.size(); i++) {
            if (m_Points[i].m_Hash == hash) {
                const math::Vec3& pos = m_Points[i].m_Pos;
                return snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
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

/** Runs the animations of the current render object, unless they already ran this frame. */
void SoundSignalTarget::updateBones() {
    m_Model->getObj()->calcAnimOnce();
}

/** Does nothing. */
void SoundSignalTarget::update() {}

/**
 * A signal started `voice` for the model: while m_IsActive, the map between the camera and `actor` muffles it
 * (snd::RayVoice). An owner, a battle map object, keeps it among the sounds of its opening.
 */
void SoundSignalTarget::notifyVoice(snd::Handle voice, snd::Handle actor) {
    if (m_IsActive) {
        snd::g_GogoS->m_RayVoice->Add(voice, actor, 2.5f, 2.5f, 1.0f, 3);
    }
    if (m_Owner != nullptr) {
        snd::Handle sound = voice;
        static_cast<btl::mobj::Mobj*>(m_Owner)->addOpenSound(sound);
    }
}

/** Collects the named points of the current render object's light animation file, once. */
void SoundSignalTarget::setupPoints() {
    if (m_Points.size() != 0) {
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
        point.m_Name = "*" + std::string(points[i].m_Name);
        point.m_Pos.set_x(points[i].m_Pos.x);
        point.m_Pos.set_y(points[i].m_Pos.y);
        point.m_Pos.set_z(points[i].m_Pos.z);
        point.m_Hash = snd::fnd::CalcCrc32(point.m_Name.c_str(), 0);
        m_Points.push_back(point);
    }
}

SoundSignalTarget::~SoundSignalTarget() {}

/** Always false: a model is no effect. */
bool SoundSignalTarget::isEffect() {
    return false;
}

}  // namespace base
}  // namespace wld
