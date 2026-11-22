#pragma once

// gfx::lct: locators, transforms bound to a bone of a model, and the manager that keeps a model's
// locators (RTTI gfx::lct::Locator, gfx::lct::Manager::WorldCallback). Member names are invented
// (NAME_PROVENANCE.md).

#include "gfx/srt.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace gfx {
namespace lct {

class Manager;

// A transform that follows a bone of the manager's model, or overrides it.
class Locator : public Srt, public nn::util::IntrusiveListBaseNode<Locator> {
public:
    ~Locator() override;  // 0x7100254718

    Manager* m_Manager;  // 0x88
    s32 m_BoneIndex;     // 0x90
    u8 pad_94[0xa8 - 0x94];
    // The holders of the locator (ui::UI nodes release theirs and delete it at 0).
    s32 m_RefCount;      // 0xa8: 0 from the constructor (0x7100254354)
    u8 pad_ac[0xf4 - 0xac];
    bool m_IsEnabled;          // 0xf4
    u8 pad_f5[0xf7 - 0xf5];
    bool m_SetsWorldMatrix;    // 0xf7: the bone takes the locator's world matrix
    bool m_SetsTranslation;    // 0xf8: the bone takes the locator's translation
    bool m_AddsTranslation;    // 0xf9: the locator's translation is added to the bone's
    u8 pad_fa[0x180 - 0xfa];
};

typedef nn::util::IntrusiveList<Locator, nn::util::IntrusiveListBaseNodeTraits<Locator> >
    LocatorList;

// The locators of one model.
class Manager {
public:
    // Hands each bone a locator overrides to it.
    class WorldCallback : public nn::g3d::ICalculateWorldCallback {
    public:
        ~WorldCallback() override;  // 0x7100254d5c
        void Exec(nn::g3d::CalculateWorldCallbackArg& arg, nn::g3d::WorldMtxManip& manip) override;  // 0x710025500c

        Manager* m_Manager;  // 0x08
    };

    // The locator called `name` (0x7100254d60).
    Locator* find(const char* name);

    // The locator on bone `boneIndex`, or null.
    Locator* findLocator(s32 boneIndex) {
        for (LocatorList::iterator it = m_Locators.begin(); it != m_Locators.end(); ++it) {
            if (it->m_BoneIndex == boneIndex) {
                return &*it;
            }
        }
        return nullptr;
    }

    u8 pad_00[0x20];
    LocatorList m_Locators;  // 0x20
};

}  // namespace lct
}  // namespace gfx
