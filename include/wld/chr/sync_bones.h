#pragma once

// The bodies of a resource attached to a character that follow the character's "Sync_<n>" bones
// (the 0x20-byte object at Chr + 0x6f0; no RTTI). Every name here is invented
// (NAME_PROVENANCE.md).

#include <vector>

#include "math/matrix.h"
#include "types.h"

namespace gfx {
class ModelObj;
namespace lct {
class Locator;
}  // namespace lct
}  // namespace gfx

namespace wld {
namespace chr {

class SyncBones {
public:
    // A body of the attached resource (0x1d0 bytes there; only these members are read).
    struct Body {
        virtual ~Body();
        virtual void vfunc2();
        virtual void vfunc3();
        virtual void vfunc4();
        virtual void vfunc5();
        virtual const char* getName() const;

        u8 pad_8[0x48 - 8];
        s32 m_State;  // 0x48: negative while the body sleeps
        u8 pad_4c[0x19c - 0x4c];
        u32 m_Flags;  // 0x19c: bit 1 hides the body; zero while it follows its bone
        u8 pad_1a0[0x1a8 - 0x1a0];
        const math::Mtx43* m_Work;  // 0x1a8: CMeshWiiU::m_Work, cleared when the body is moved by hand
    };

    // The flags of the character SyncBones reads (Chr + 0x97c).
    struct ChrState {
        u8 pad_0[8];
        u32 m_StatusFlags;  // 0x8: Chr::m_StatusFlags
        u32 m_StyleFlags;   // 0xc: Chr::m_StyleFlags
    };

    // One body and the bone it follows (0x120 bytes).
    struct Bone {
        Bone();  // 0x71003d7830
        // Takes the bone's matrix (or `mtx`) when it moved or with `force`; true when it moved
        // (0x71003d7af0).
        bool setMatrix(const math::Mtx43* mtx, bool force);
        // Moves the body to the bone (0x71003d7d48).
        void calc();
        // The first bone of the chain.
        Bone* getRoot() {
            Bone* root = this;
            while (root->m_Parent != nullptr) {
                root = root->m_Parent;
            }
            return root;
        }

        gfx::lct::Locator* m_Locator;  // 0x00: the bone's locator, or null
        Body* m_Body;                  // 0x08
        Bone* m_Parent;                // 0x10
        s32 m_Mode;                    // 0x18: 0 follows the locator
        bool m_Settled;                // 0x1c
        bool m_WasActive;              // 0x1d
        bool m_Fixed;                  // 0x1e
        u8 pad_1f;
        math::Mtx43 m_Matrix;          // 0x20: identity from the constructor
        math::Mtx43 m_PrevMatrix;      // 0x60
        math::Mtx43 m_PrevInvMatrix;   // 0xa0
        math::Mtx43 m_MtxE0;           // 0xe0
    };

    SyncBones() : m_Frame(0), m_Setup(false), m_VisibleMode(0) {}
    // Frees the bones (inline in Chr::~Chr and Mobj::init).
    ~SyncBones() {
        for (size_t i = 0; i < m_Bones.size(); i++) {
            delete m_Bones[i];
        }
    }

    // Pairs the bodies of `source` with the "Sync_<n>" bones of `model` (0x71003d7ec4).
    void setup(const void* source, gfx::ModelObj* model);
    // Once a frame: the bodies follow their bones (0x71003d83b8).
    void update(const void* matrices, bool sleep, bool force);
    // Shows or hides the bodies as the character and their bones are shown (0x71003d87a8).
    void updateVisible(const void* chrState, bool hidden);

    s32 m_Frame;          // 0x00: the frame of the last update
    bool m_Setup;         // 0x04
    u8 m_VisibleMode;     // 0x05: 1 shown, 2 hidden, 0 by bone
    u8 pad_6[8 - 6];
    std::vector<Bone*> m_Bones;  // 0x08
};
static_assert(sizeof(SyncBones) == 0x20, "SyncBones layout");
static_assert(offsetof(SyncBones, m_Bones) == 0x8, "SyncBones layout");
static_assert(offsetof(SyncBones::Body, m_Work) == 0x1a8, "SyncBones::Body layout");
static_assert(sizeof(SyncBones::ChrState) == 0x10, "SyncBones::ChrState layout");
static_assert(offsetof(SyncBones::ChrState, m_StyleFlags) == 0xc, "SyncBones::ChrState layout");
static_assert(sizeof(SyncBones::Bone) == 0x120, "SyncBones::Bone layout");
static_assert(offsetof(SyncBones::Bone, m_PrevMatrix) == 0x60, "SyncBones::Bone layout");
static_assert(offsetof(SyncBones::Bone, m_MtxE0) == 0xe0, "SyncBones::Bone layout");

}  // namespace chr
}  // namespace wld
