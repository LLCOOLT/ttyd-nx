#pragma once

// gfx::lct: locators, transforms bound to a bone of a model, and the manager that keeps a model's
// locators (RTTI gfx::lct::Locator, gfx::lct::Manager::WorldCallback). Member names are invented
// (NAME_PROVENANCE.md).

#include "gfx/srt.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/util/util_IntrusiveList.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"

namespace gfx {
namespace lct {

class Manager;

// A transform that follows a bone of the manager's model, or overrides it.
class Locator : public Srt, public nn::util::IntrusiveListBaseNode<Locator> {
public:
    // A locator on bone `boneIndex` of the manager's model (0x7100254354).
    Locator(Manager* manager, s32 boneIndex);
    ~Locator() override;  // 0x7100254718

    Manager* m_Manager;  // 0x88
    s32 m_BoneIndex;     // 0x90
    u8 pad_94[0xa0 - 0x94];
    const char* m_Name;  // 0xa0: the bone's name (ui::Layer finds its part models by it)
    // The holders of the locator (ui::UI nodes release theirs and delete it at 0).
    s32 m_RefCount;      // 0xa8: 0 from the constructor (0x7100254354)
    u8 pad_ac[0xb0 - 0xac];
    SrtOrderVec3* m_Translate;  // 0xb0
    SrtOrderVec3* m_Scale;      // 0xb8
    SrtOrderVec3* m_Rotate;     // 0xc0: degrees
    u8 pad_c8[0xd0 - 0xc8];
    // The bone's world position, kept up to date by the model's calc.
    nn::util::Float3 m_WorldPos;  // 0xd0
    u8 pad_dc[0xf0 - 0xdc];
    bool m_IsVisible;          // 0xf0: ui::model::Show and Hide with a node set it
    u8 pad_f1[0xf4 - 0xf1];
    bool m_IsEnabled;          // 0xf4
    u8 pad_f5[0xf7 - 0xf5];
    bool m_SetsWorldMatrix;    // 0xf7: the bone takes the locator's world matrix
    bool m_SetsTranslation;    // 0xf8: the bone takes the locator's translation
    bool m_AddsTranslation;    // 0xf9: the locator's translation is added to the bone's
    u8 pad_fa[0x180 - 0xfa];
};

typedef nn::util::IntrusiveList<Locator, nn::util::IntrusiveListBaseNodeTraits<Locator> >
    LocatorList;

// The index of the bone called `name` in `skeleton`, or -1 (0x7100254e40).
s32 FindBoneIndex(const nn::g3d::SkeletonObj* skeleton, const char* name);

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

    // The locator on the bone called `name`, created if there is none yet, with its reference
    // count raised; null if the skeleton has no such bone (0x7100254d60).
    Locator* find(const char* name);
    // The locator on bone `boneIndex`, created if there is none yet, with its reference count
    // raised (0x7100254f40).
    Locator* find(s32 boneIndex);
    // Whether bone `boneIndex` is shown (and, with `recursive`, every bone above it;
    // 0x7100255314).
    bool isBoneVisible(s32 boneIndex, bool recursive);

    // The index of the bone called `name`, or -1.
    s32 findBoneIndex(const char* name) const { return FindBoneIndex(m_Skeleton, name); }

    // The locator on bone `boneIndex`, created and added if there is none yet, with its reference
    // count raised (inlined into find and DefaultObj::addLocator).
    Locator* add(s32 boneIndex) {
        Locator* locator = findLocator(boneIndex);
        if (locator != nullptr) {
            locator->m_RefCount++;
            return locator;
        }
        locator = new Locator(this, boneIndex);
        locator->m_RefCount++;
        m_Locators.push_back(*locator);
        return locator;
    }

    // The locator on bone `boneIndex`, or null.
    Locator* findLocator(s32 boneIndex) {
        LocatorList::iterator it = m_Locators.begin();
        for (; it != m_Locators.end(); ++it) {
            if (it->m_BoneIndex == boneIndex) {
                break;
            }
        }
        if (it == m_Locators.end()) {
            return nullptr;
        }
        return &*it;
    }
    // The locator on the bone called `name`, or null.
    Locator* findLocator(const char* name) {
        s32 boneIndex = FindBoneIndex(m_Skeleton, name);
        LocatorList::iterator it = m_Locators.begin();
        for (; it != m_Locators.end(); ++it) {
            if (it->m_BoneIndex == boneIndex) {
                break;
            }
        }
        if (it == m_Locators.end()) {
            return nullptr;
        }
        return &*it;
    }
    // A locator on the bone called `name` (find), enabled.
    Locator* createLocator(const char* name) {
        Locator* locator = find(name);
        if (locator != nullptr) {
            locator->m_IsEnabled = true;
        }
        return locator;
    }
    u8 pad_00[0x8];
    const nn::g3d::SkeletonObj* m_Skeleton;  // 0x08
    u8 pad_10[0x20 - 0x10];
    LocatorList m_Locators;  // 0x20
};

}  // namespace lct
}  // namespace gfx
