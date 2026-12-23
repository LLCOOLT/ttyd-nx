#pragma once

// The effect manager: the vfx system, the effect categories (loaded groups of effect data) and
// the pool of eft::Effect objects. The class name comes from the RTTI of the std::function that
// start-up binds to it (std::__bind<void (eft::Manager::*)(), eft::Manager*>); method and member
// names are invented (NAME_PROVENANCE.md).

#include <memory>
#include <string>
#include <vector>

#include "eft/data.h"
#include "eft/effect.h"
#include "eft/emitter.h"
#include "eft/handle.h"
#include "eft/resource.h"
#include "gfx/handle.h"
#include "nn/util/util_Vector.h"
#include "nn/util/util_IntrusiveList.h"
#include "nn/vfx/vfx_System.h"
#include "sys/time/manager.h"
#include "types.h"
#include "wld/chr/handle.h"

namespace gfx {
class RenderObj;
namespace cam {
class View;
}
}  // namespace gfx

namespace eft {

class EffectSignal;

typedef nn::util::IntrusiveList<Effect, nn::util::IntrusiveListBaseNodeTraits<Effect> > EffectList;
typedef nn::util::IntrusiveList<Emitter, nn::util::IntrusiveListBaseNodeTraits<Emitter> >
    EmitterList;

// One loaded group of effect data, with the effects and emitters created from it.
// While a newer category is pushed, the older one is suspended with its effects and emitters.
struct Category {
    Category(void* drawObj0, void* drawObj1, void* drawObj2)
        : m_IsSuspended(false), m_DrawObjs{drawObj0, drawObj1, drawObj2} {}
    ~Category();

    // Destroys every effect and emitter of the category.
    // FAKE: noinline: ResourceManager::loadStartup calls it out of line.
    __attribute__((noinline)) void clear();
    // Resumes a suspended category, destroying the emitters created since, or destroys
    // everything in an active one (0x71009380b8).
    void reset();
    // Kills the effects marked to be skipped (0x71009383c8; the script's eft::KillSkip).
    void killSkip();
    // Destroys what uses vfx resource `index`, before it is released (0x7100938240).
    void killResource(s32 index);
    // Suspends the category, its effects and their emitters.
    void suspend() {
        m_IsSuspended = true;
        for (Effect& effect : m_Effects) {
            effect.m_IsSuspended = true;
            for (u32 i = 0; i < effect.m_EmitterCount; i++) {
                if (effect.m_Emitters[i] != nullptr) {
                    effect.m_Emitters[i]->m_IsSuspended = true;
                }
            }
        }
    }

    bool m_IsSuspended;  // 0x00
    u8 pad_01[0x8 - 0x1];
    // The draw objects its effects are drawn with, one per EffectData::DrawType.
    void* m_DrawObjs[3];  // 0x08
    EffectList m_Effects;    // 0x20
    EmitterList m_Emitters;  // 0x30
};
static_assert(sizeof(Category) == 0x40, "Category layout");
static_assert(offsetof(Category, m_Emitters) == 0x30, "Category layout");

class Manager {
public:
    // Starts the effect `label` (0x710022c978), or at `pos`, rotated by `rot` (0x710022ccc4); an
    // empty handle when every effect is in use.
    Handle entry(const char* label);
    Handle entry(const char* label, const nn::util::Vector3fType& pos,
                 const nn::util::Vector3fType& rot, f32 scale, bool flag);
    // entry() with the variant of `label` for the current map (label_<map>) or course
    // (label_<course>) when the data has one (0x710022d27c; the script's EntryByMap).
    Handle entryByMap(const char* label, const nn::util::Vector3fType& pos,
                      const nn::util::Vector3fType& rot, f32 scale, bool flag);
    // Starts the effect `label` on the bone `bone` of a model (0x710022d0a0) or of a character's
    // model (0x710022cec0), offset by `offset`.
    Handle entry(const char* label, const gfx::Handle<gfx::models::DefaultObj>& model,
                 const char* bone, const nn::util::Vector3fType& offset, f32 scale);
    Handle entry(const char* label, const wld::chr::ChrHandle& chr, const char* bone,
                 const nn::util::Vector3fType& offset, f32 scale);
    // Detaches the effect's emitters and lets them fade out, then frees the effect (0x710022d540).
    void fadeEffect(Effect* effect);
    // Destroys the effect's emitters at once, then frees the effect (0x710022d650).
    void killEffect(Effect* effect);
    // Suspends the last category and adds a new one drawn with the given draw objects
    // (0x710022c3f4).
    void pushCategory(void* drawObj0, void* drawObj1, void* drawObj2);
    // Resets the last two categories and removes the last one (0x710022c694).
    void popCategory();
    // Hands the effects the camera: view and projection matrices, the view, and the near and far
    // planes (0x710022c268).
    void setCamera(const nn::util::MatrixRowMajor4x3fType& viewMtx, const nn::util::MatrixRowMajor4x4fType& projMtx,
                   const gfx::cam::View* view, f32 near, f32 far);
    // Draws the emitters of the draw paths in `drawPathFlag` into `cmd`, `drawObj` being the
    // render object they are drawn for (0x710022c0a4).
    bool draw(nn::gfx::CommandBuffer* cmd, u64 drawPathFlag, bool flag, gfx::RenderObj* drawObj);
    // Show or hide every effect of the group `groupId`, or every effect of the other groups
    // (0x710022d7dc, 0x710022d968, 0x710022dae8, 0x710022dc74).
    void showGroup(const std::string& groupId);
    void hideGroup(const std::string& groupId);
    void showOtherGroup(const std::string& groupId);
    void hideOtherGroup(const std::string& groupId);

    static const s32 EFFECT_COUNT = 0x200;

    // Builds the pool of effects, all of them free (0x710022b688).
    Manager();
    // Creates the vfx system, the data table and the resource manager; effects run on the
    // timers of `time` (0x710022b844).
    void initialize(sys::time::Manager* time);
    // Once a frame: kills the empty effects, steps the emitters and the vfx system
    // (0x710022bdd8).
    void main();

    s32 m_EffectCount;  // 0x00: EFFECT_COUNT
    u8 pad_004[0x8 - 0x4];
    nn::vfx::Config m_Config;      // 0x08: what the vfx system is created with
    nn::vfx::Heap* m_Heap;         // 0x60: an eft::VfxHeap
    nn::vfx::System* m_System;     // 0x68: the vfx system the effects run in
    ResourceManager* m_Resources;  // 0x70
    DataTable* m_DataTable;        // 0x78
    u8 pad_080[0x98 - 0x80];       // three pointers, cleared by the constructor
    sys::time::Manager* m_Time;    // 0x98: whose timers step the vfx system
    // An identity matrix set by the constructor (nothing reads it outside the constructor).
    nn::util::MatrixRowMajor4x4fType m_IdentityMatrix;  // 0xa0
    // The user parameters handed to the custom shader and custom action callbacks while drawing
    // (-1 until set).
    s64 m_DrawUserParam0;  // 0xe0
    s64 m_DrawUserParam1;  // 0xe8
    // Copied from the vfx system after each calculation; the effect draw objects' drawHidden runs
    // the system's stream-out pass once and clears it.
    bool m_HasStreamOut;  // 0xf0
    bool m_IsSkip;  // 0xf1: given to each new effect (script eft::SetSkip)
    u8 pad_0f2[0xf4 - 0xf2];
    s32 m_LastId;   // 0xf4: the id of the last effect entered
    Effect* m_Effects;      // 0xf8: the pool, m_EffectCount long
    Effect* m_FreeEffects;  // 0x100
    std::vector<std::unique_ptr<Category> > m_Categories;  // 0x108
    // main() calls every active emitter's finalize after stepping them.
    bool m_FinalizesEmitters;  // 0x120
    // draw() draws nothing.
    bool m_IsHidden;  // 0x121
    // While set, the hidden vfx emitters are not calculated (unless they have a custom shader).
    bool m_SkipsHiddenCalc;  // 0x122
    // Set by the constructor (nothing reads it).
    bool m_Flag123;  // 0x123
    bool m_Flag124;  // 0x124: cleared by the constructor
    u8 pad_125[0x128 - 0x125];
    // The effect signal the sound system starts effects through (eft::EffectSignal, holding
    // the manager).
    EffectSignal* m_EffectSignal;  // 0x128
};
static_assert(sizeof(Manager) == 0x130, "Manager layout");
static_assert(offsetof(Manager, m_DrawUserParam0) == 0xe0, "Manager layout");
static_assert(offsetof(Manager, m_FinalizesEmitters) == 0x120, "Manager layout");
static_assert(offsetof(Manager, m_EffectSignal) == 0x128, "Manager layout");

// Register the callbacks the vfx system calls for the game's custom shaders (the draw paths and
// the custom field), then for its custom actions (the lights of emitters and particles); defined
// with them in emitter.cpp.
void SetUpDrawPathCallbacks(nn::vfx::System& system);
void SetUpLightCallbacks(nn::vfx::System& system);

// Requests the resource files the effect `label` needs, unless they are all loaded already
// (0x710022cb40).
void RequestResources(const char* label);

// What the script's natives call on a handle's effect: the frame of the animation `index` of its
// model emitters (0x710022acf0), whether that animation ended (0x710022ab80), detaching it from what
// it follows (0x710022ae00) and its sound signal (0x710022af70).
void SetAnimeFrame(const Handle& handle, f32 frame, s32 index);
bool IsAnimeEnd(const Handle& handle, s32 index);
void ClearBind(const Handle& handle, bool replace);
void SetSoundSignal(const Handle& handle, bool enable);

// The manager in use (0x7102525070).
extern Manager* g_Manager;

}  // namespace eft
