#include "eft/srt.h"

#include <string.h>

#include "eft/effect.h"
#include "eft/emitter.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"

namespace eft {

Srt::~Srt() {
    clearOrders();
    operator delete(m_BindWork);
}

void Srt::bind(const wld::chr::ChrHandle& chr, const char* bone, u8 flags) {
    createBind();
    m_Bind->bind(chr, bone);
    m_Bind->m_BindFlags = flags;
}

void SrtBind::bind(const wld::chr::ChrHandle& chr, const char* bone) {
    m_IsBound = true;
    m_FollowsChr = true;
    m_Chr = chr;
    if (bone != nullptr) {
        strcpy(m_BoneName, bone);
        m_BoneIndex = -1;
        if (m_Chr.get() != nullptr) {
            gfx::models::DefaultObj* obj = m_Chr->m_Model->getCurrentObj();
            if (obj != nullptr) {
                m_BoneIndex = obj->m_Locators->findBoneIndex(m_BoneName);
            }
        }
    } else {
        m_BoneName[0] = 0;
        m_BoneIndex = -1;
    }
}

// Makes an order follow the bone `bone` of a model. A function of its own with internal linkage:
// as an inline member it is imported by the units that call eft::Srt::bind and stops being inlined
// here.
static void BindModel(SrtBind* bind, const gfx::Handle<gfx::models::DefaultObj>& model,
                      const char* bone) {
    bind->m_FollowsChr = false;
    bind->m_IsBound = true;
    bind->m_Model.set(model.get());
    gfx::models::DefaultObj* obj = static_cast<gfx::models::DefaultObj*>(model.get());
    bind->m_BoneIndex =
        obj != nullptr && bone != nullptr ? obj->m_Locators->findBoneIndex(bone) : -1;
}

void Srt::bind(const gfx::Handle<gfx::models::DefaultObj>& model, const char* bone, u8 flags) {
    createBind();
    BindModel(m_Bind, model, bone);
    m_Bind->m_BindFlags = flags;
}

bool SrtBind::update() {
    if (!m_IsBound || m_IsUpdated) {
        return false;
    }
    if (m_HasMatrix && m_KeepsMatrix) {
        return true;
    }
    gfx::models::DefaultObj* obj;
    if (m_FollowsChr) {
        wld::chr::Chr* chr = m_Chr.get();
        if (chr == nullptr) {
            return lose();
        }
        obj = chr->m_Model->getCurrentObj();
        gfx::Handle<gfx::ModelObj> old;
        old = m_Model;
        m_Model.set(obj);
        if (m_BoneIndex >= 0 && old.get() != m_Model.get()) {
            s32 index;
            if (m_BoneName[0] == 0 ||
                (index = obj->m_Locators->findBoneIndex(m_BoneName)) < 0) {
                m_Model.m_Index = util::HANDLE_INDEX_NONE;
                m_Model.m_Type = util::HANDLE_TYPE_NONE;
                m_IsUpdated = true;
                m_Model.m_Serial = 0;
                m_Model.m_Object = nullptr;
                m_BoneIndex = -1;
                return false;
            }
            if (m_BoneIndex >=
                static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetSkeleton()->GetBoneCount()) {
                m_BoneIndex = index;
            }
        }
        Emitter* emitter = static_cast<Emitter*>(m_Srt);
        if (emitter->m_Effect != nullptr) {
            bool visible = chr->isActive();
            emitter = static_cast<Emitter*>(m_Srt);
            if (visible) {
                visible = emitter->m_Effect->isShown();
            }
            emitter->m_IsFinished = visible;
        }
    } else {
        obj = static_cast<gfx::models::DefaultObj*>(m_Model.get());
        if (obj == nullptr) {
            return lose();
        }
        Emitter* emitter = static_cast<Emitter*>(m_Srt);
        Effect* effect = emitter->m_Effect;
        if (effect != nullptr) {
            bool visible = false;
            if (!obj->isHidden() && effect->isShown()) {
                if (m_BoneIndex < 0) {
                    visible = true;
                } else {
                    visible = obj->m_Locators->isBoneVisible(m_BoneIndex, true);
                    emitter = static_cast<Emitter*>(m_Srt);
                }
            }
            emitter->m_IsFinished = visible;
        }
    }
    if (m_BoneIndex < 0) {
        m_BoneMatrix = obj->m_Srt->m_WorldMatrix;
    } else {
        const nn::g3d::SkeletonObj* skeleton =
            static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetSkeleton();
        memmove(&m_BoneMatrix, &skeleton->GetWorldMtxArray()[m_BoneIndex], sizeof(m_BoneMatrix));
    }
    m_HasMatrix = true;
    return true;
}

SrtBind::~SrtBind() {}

void SrtBind::finalize() {}

}  // namespace eft
