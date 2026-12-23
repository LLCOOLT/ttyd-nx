#pragma once

// gfx::lct: locators, transforms bound to a bone of a model, and the manager that keeps a model's
// locators (RTTI gfx::lct::Locator, gfx::lct::Manager::WorldCallback). Member names are invented
// (NAME_PROVENANCE.md).

#include <algorithm>
#include "gfx/srt.h"
#include "math/vector.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/util/util_IntrusiveList.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"

namespace gfx {
class ModelObj;
namespace lct {

class Manager;

// A transform that follows a bone of the manager's model, or overrides it. The list node is the first
// base (the constructor sets its self links before the Srt is built), while Srt, being dynamic, is
// still the primary base at offset 0 and the node sits at 0x78.
class Locator : public nn::util::IntrusiveListBaseNode<Locator>, public Srt {
public:
    // A locator on bone `boneIndex` of the manager's model (0x7100254354).
    Locator(Manager* manager, s32 boneIndex);
    ~Locator() override;  // 0x7100254718

    // Before the skeleton is calculated: saves the bone's local transform and replaces it by the
    // locator's (or hides the bone), once per calculation (0x710025485c; DefaultObj::calcAnim).
    void applyToBone();
    // After it: reads back the bone's positions, restores the saved local transform and, with
    // m_KeepsBounds, keeps the bone's shape bounds (0x7100254a84).
    void updateFromBone();
    // The box around the bounding boxes of the bone's shape (0x7100254c64).
    void getShapeBounds(nn::util::Vector3fType* min, nn::util::Vector3fType* max) const;
    // FAKE: the same, for TextPane::draw, which main inlines it into at the link.
    void getShapeBoundsLate(nn::util::Vector3fType* min, nn::util::Vector3fType* max) const;

    Manager* m_Manager;  // 0x88
    s32 m_BoneIndex;     // 0x90
    // The first shape of the model the bone carries (an index into DefaultObj::m_Shapes), or -1;
    // ui::UI puts its text pane on it.
    s32 m_ShapeIndex;    // 0x94
    const nn::g3d::SkeletonObj* m_Skeleton;  // 0x98: the model's
    const char* m_Name;  // 0xa0: the bone's name (ui::Layer finds its part models by it)
    // The holders of the locator (ui::UI nodes release theirs and delete it at 0).
    s32 m_RefCount;      // 0xa8: 0 from the constructor (0x7100254354)
    u8 pad_ac[0xb0 - 0xac];
    SrtOrderVec3* m_Translate;  // 0xb0
    SrtOrderVec3* m_Scale;      // 0xb8
    SrtOrderVec3* m_Rotate;     // 0xc0: degrees
    u8 pad_c8[0xd0 - 0xc8];
    // The bone's world position, kept up to date by the model's calc.
    nn::util::Vector3f m_WorldPos;  // 0xd0
    // The same in the space of the bone's parent (its local transform).
    nn::util::Vector3fType m_LocalPos;  // 0xe0
    bool m_IsVisible;          // 0xf0: ui::model::Show and Hide with a node set it
    // A hidden locator zeroes its bone's scale instead of hiding the bone.
    u8 m_HidesByScale;         // 0xf1
    bool m_IsBoneVisible;      // 0xf2: the bone's visibility when the locator was made
    bool m_IsApplied;          // 0xf3: applyToBone replaced the bone's transform
    bool m_IsEnabled;          // 0xf4
    bool m_KeepsBounds;        // 0xf5: updateFromBone keeps m_BoundsMin and m_BoundsMax
    bool m_ReplacesLocal;      // 0xf6: the bone's local matrix becomes the locator's, unmultiplied
    bool m_SetsWorldMatrix;    // 0xf7: the bone takes the locator's world matrix
    bool m_SetsTranslation;    // 0xf8: the bone takes the locator's translation
    bool m_AddsTranslation;    // 0xf9: the locator's translation is added to the bone's
    u8 pad_fa[0x100 - 0xfa];
    nn::g3d::LocalMtx m_SavedLocal;  // 0x100: the bone's own local transform
    nn::util::Vector3fType m_BoundsMin;  // 0x160
    nn::util::Vector3fType m_BoundsMax;  // 0x170
};
static_assert(sizeof(Locator) == 0x180, "Locator layout");
static_assert(offsetof(Locator, m_Manager) == 0x88, "Locator layout");
static_assert(offsetof(Locator, m_LocalPos) == 0xe0, "Locator layout");
static_assert(offsetof(Locator, m_KeepsBounds) == 0xf5, "Locator layout");
static_assert(offsetof(Locator, m_BoundsMax) == 0x170, "Locator layout");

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
        explicit WorldCallback(Manager* manager) : m_Manager(manager) {}
        ~WorldCallback() override;  // 0x7100254d5c
        void Exec(nn::g3d::CalculateWorldCallbackArg& arg, nn::g3d::WorldMtxManip& manip) override;  // 0x710025500c

        Manager* m_Manager;  // 0x08
    };

    // The locators of `model`, whose skeleton is `skeleton` (inlined into DefaultObj's
    // constructor).
    Manager(ModelObj* model, const nn::g3d::SkeletonObj* skeleton)
        : m_Model(model), m_Skeleton(skeleton), m_Callback(this) {}
    // The same, taking the skeleton of the model's g3d model (defined with DefaultObj's
    // constructor, which inlines it).
    explicit Manager(ModelObj* model);
    // Releases every locator's references until each is deleted (inlined into DefaultObj's
    // constructor and destructor).
    ~Manager() {
        while (!m_Locators.empty()) {
            Locator& locator = m_Locators.back();
            if (--locator.m_RefCount <= 0) {
                LocatorList::iterator position = m_Locators.iterator_to(locator);
                LocatorList::iterator next = position;
                ++next;
                if (next != position && position != m_Locators.end()) {
                    position.GetNode()->Unlink(next.GetNode());
                }
                delete &locator;
            }
        }
    }

    // The locator on the bone called `name`, created if there is none yet, with its reference
    // count raised; null if the skeleton has no such bone (0x7100254d60).
    Locator* find(const char* name);
    // The locator on bone `boneIndex`, created if there is none yet, with its reference count
    // raised (0x7100254f40).
    Locator* find(s32 boneIndex);
    // Whether bone `boneIndex` is shown (and, with `recursive`, every bone above it;
    // 0x7100255314).
    bool isBoneVisible(s32 boneIndex, bool recursive);
    // The world matrix of bone `boneIndex` in the space of its parent bone, in `out`; `out`
    // (0x710025514c).
    nn::util::MatrixRowMajor4x3fType* getBoneLocalMatrix(nn::util::MatrixRowMajor4x3fType* out,
                                                         s32 boneIndex) const;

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
        LocatorList::iterator it = std::find_if(m_Locators.begin(), m_Locators.end(), [boneIndex](
            const Locator& locator) { return locator.m_BoneIndex == boneIndex; });
        return it == m_Locators.end() ? nullptr : &*it;
    }
    // The locator on the bone called `name`, or null.
    Locator* findLocator(const char* name) {
        s32 boneIndex = FindBoneIndex(m_Skeleton, name);
        LocatorList::iterator it = std::find_if(m_Locators.begin(), m_Locators.end(), [boneIndex](
            const Locator& locator) { return locator.m_BoneIndex == boneIndex; });
        return it == m_Locators.end() ? nullptr : &*it;
    }
    // A locator on the bone called `name` (find), enabled.
    Locator* createLocator(const char* name) {
        Locator* locator = find(name);
        if (locator != nullptr) {
            locator->m_IsEnabled = true;
        }
        return locator;
    }
    ModelObj* m_Model;  // 0x00: whose bones the locators follow
    const nn::g3d::SkeletonObj* m_Skeleton;  // 0x08
    // Installed on the skeleton while a locator overrides its bone (DefaultObj::calcLocators).
    WorldCallback m_Callback;  // 0x10
    LocatorList m_Locators;  // 0x20
};
static_assert(sizeof(Manager) == 0x30, "Manager layout");
static_assert(offsetof(Manager, m_Locators) == 0x20, "Manager layout");
static_assert(sizeof(Manager::WorldCallback) == 0x10, "Manager::WorldCallback layout");
static_assert(offsetof(Manager::WorldCallback, m_Manager) == 0x8, "Manager::WorldCallback layout");

// The locator on bone `boneIndex` of `manager`, or null (Manager::findLocator out of line;
// gfx/lct/locator.cpp).
Locator* FindLocator(Manager* manager, s32 boneIndex);

// The locator on bone `boneIndex` of `manager`, created if there is none yet, with its reference
// count raised (Manager::add out of line; gfx/lct/locator.cpp).
Locator* AddLocator(Manager* manager, s32 boneIndex);

}  // namespace lct
}  // namespace gfx
