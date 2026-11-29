// wld::chr::SyncBones: the bodies of an attached resource that follow the "Sync_<n>" bones of a
// character's model (Chr + 0x6f0), and the static tables of the file.

#include "wld/chr/sync_bones.h"

#include <stdio.h>
#include <string.h>

#include "gfx/lct/locator.h"
#include "gfx/model_obj.h"
#include "sys/system.h"
#include "wld/fld/player/state.h"

namespace wld {
namespace chr {

namespace {

// The number after "Sync_" in `name`, or -1.
s32 GetSyncIndex(const char* name) {
    if (strncmp(name, "Sync_", 5) != 0) {
        return -1;
    }
    u32 index = 0;
    if (sscanf(name + 5, "%u", &index) == 0) {
        return -1;
    }
    return static_cast<s32>(index);
}

}  // namespace

// 0x71003d7830
SyncBones::Bone::Bone() {
    m_Locator = nullptr;
    m_Body = nullptr;
    m_Parent = nullptr;
    m_Mode = 0;
    m_Settled = false;
    m_WasActive = false;
    m_Fixed = false;
    // Both matrices start as the identity (a function-local static copy of it).
    static const math::Mtx43 s_Identity(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
    m_Matrix = s_Identity;
    m_PrevMatrix = s_Identity;
    // TODO: the rest of the 0x120 bytes (0xa0 on) is set from the same static.
}

// 0x71003d7af0
bool SyncBones::Bone::setMatrix(const math::Mtx43* mtx, bool force) {
    math::Mtx43 local;
    if (m_Mode == 0 && m_Locator != nullptr) {
        // The bone's world matrix from its locator's skeleton.
        // TODO: m_Locator->m_Manager's skeleton matrices (+0x98, +0x20), index m_BoneIndex.
        local = m_Matrix;
        mtx = &local;
    }
    bool changed = force;
    if (!force) {
        changed = memcmp(&m_Matrix, mtx, sizeof(m_Matrix)) != 0;
    }
    if (changed) {
        m_PrevMatrix = m_Matrix;
        m_Matrix = *mtx;
    }
    return changed;
}

// 0x71003d7d48
void SyncBones::Bone::calc() {
    if (m_Parent != nullptr) {
        return;
    }
    if (!m_Fixed) {
        // TODO: the body's transform from m_Matrix and m_PrevMatrix (the move between them as
        // its velocity).
    }
}

// 0x71003d7ec4
void SyncBones::setup(const void* source, gfx::ModelObj* model) {
    if (m_Setup) {
        for (size_t i = 0; i < m_Bones.size(); i++) {
            delete m_Bones[i];
        }
    }
    m_Bones.clear();
    m_Setup = true;
    if (source == nullptr) {
        return;
    }
    // TODO: for each of the source's bodies (count at +0x2f8, 0x1d0-byte bodies at +0x308, the
    // name from their slot 6), a Bone is made; a "Sync_<n>" body takes the model's bone named
    // "Sync_<n>" (the skeleton's names, model slot 17) as its locator.
    (void)model;
    (void)GetSyncIndex;
}

// 0x71003d83b8
void SyncBones::update(const void* matrices, bool sleep, bool force) {
    bool newFrame = m_Frame != static_cast<s32>(sys::g_Counter);
    m_Frame = static_cast<s32>(sys::g_Counter);
    for (size_t i = 0; i < m_Bones.size(); i++) {
        Bone* bone = m_Bones[i];
        Body* body = bone->m_Body;
        bool wasActive = bone->m_WasActive;
        u32 flags = body->m_Flags;
        bone->m_WasActive = flags != 0;
        bool awake = sleep ? true : (static_cast<u32>(body->m_State) >> 31) != 0;
        bool settled = bone->m_Settled;
        if (force || newFrame) {
            bone->m_Settled = false;
        }
        if (flags != 0 || !awake) {
            body->m_Velocity = 0;
        }
        bool restarted = wasActive && flags == 0;
        if (bone->m_Mode == 0 && bone->m_Parent == nullptr) {
            bool moved = restarted || force;
            if (flags == 0) {
                moved |= bone->setMatrix(static_cast<const math::Mtx43*>(matrices), restarted || force);
            }
            if (awake) {
                if (restarted || force) {
                    bone->calc();
                }
                (void)settled;
                (void)moved;
                // TODO: the chain of parents (m_Parent) is walked to the root and moved with it
                // (0x71003d84f0-0x71003d87a4).
            }
        }
    }
}

// 0x71003d87a8
void SyncBones::updateVisible(const void* chrState, bool hidden) {
    const ChrState* state = static_cast<const ChrState*>(chrState);
    u8 mode;
    bool hide;
    if (!hidden) {
        hide = (state->m_StatusFlags & 0x80110000) != 0;
        mode = hide ? 2 : 1;
        if (!hide && (state->m_StyleFlags & 3) == 1) {
            // By bone: each body is shown as its bone is.
            m_VisibleMode = 0;
            for (size_t i = 0; i < m_Bones.size(); i++) {
                Bone* bone = m_Bones[i];
                Body* body = bone->m_Body;
                if (body == nullptr) {
                    continue;
                }
                u32 bit = 0;
                if (bone->m_Locator != nullptr &&
                    !bone->m_Locator->m_Manager->isBoneVisible(bone->m_Locator->m_BoneIndex, true)) {
                    bit = 2;
                }
                body->m_Flags = (body->m_Flags & ~2u) | bit;
            }
            return;
        }
    } else {
        mode = 2;
        hide = true;
    }
    if (m_VisibleMode == mode) {
        return;
    }
    m_VisibleMode = mode;
    u32 bit = hide ? 2 : 0;
    for (size_t i = 0; i < m_Bones.size(); i++) {
        Body* body = m_Bones[i]->m_Body;
        if (body != nullptr) {
            body->m_Flags = (body->m_Flags & ~2u) | bit;
        }
    }
}

// 0x71003d8d60
// TODO: _GLOBAL__sub_I_sync_bones.cpp, 7.4 KB: the file's static tables. It builds a vector of
// 11 pairs of names (two std::string and a u64 each, 0x38 bytes), vectors of names, of int
// pairs ((2, 3), (3, 3), (1, 4) ... (3, 10)), of Color4f (1, 1, 1, 1) and of float vectors, the
// 0x68-byte array destroyed by 0x71003d8b50 and two vectors of 0x38-byte polymorphic entries
// (0x71003dad74). Not written.

}  // namespace chr
}  // namespace wld

namespace wld {
namespace fld {
namespace player {
namespace state {

// The util::Property slots of PlaneMode::Params, emitted in this file.
// 0x71003dae18
const char* PlaneMode::Params::GetName() const { return ""; }

// 0x71003dae24
const char* PlaneMode::Params::GetGroup() const { return ""; }

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
