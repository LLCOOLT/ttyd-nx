// The script namespace `eft`: effects (eft::Manager) and the script type eft::Handle.

#include <string.h>

#include <new>
#include <string>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "eft/emitter.h"
#include "eft/handle.h"
#include "eft/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/models/effect_model_obj.h"
#include "math/vector.h"
#include "nn/vfx/vfx_Emitter.h"
#include "script/game.h"
#include "wld/chr/handle.h"

using eft::g_Manager;

/** What scripts run to make, copy and destroy the handle of an effect. */
static void HandleConstruct(eft::Handle* self) {
    new (self) eft::Handle();
}

static void HandleCopyConstruct(const eft::Handle& other, eft::Handle* self) {
    new (self) eft::Handle(other);
}

static void HandleDestruct(eft::Handle* self) {}

/** The effect given the name `name`, or an empty handle. */
static eft::Handle GetHandle(const as::string& name) {
    as::Context::current()->done();
    eft::Manager* manager = g_Manager;
    const char* label = name.c_str();
    for (size_t i = 0; i < manager->m_Categories.size(); i++) {
        eft::EffectList& effects = manager->m_Categories[i]->m_Effects;
        for (eft::EffectList::iterator it = effects.begin(); it != effects.end(); ++it) {
            if (it->m_Name[0] != '\0' && strcmp(it->m_Name, label) == 0) {
                return eft::Handle(&*it, it->m_Id);
            }
        }
    }
    return eft::Handle();
}

/** Starts the effect `label` at a point, with its size and rotation. */
static eft::Handle Entry(const as::string& label, f32 x, f32 y, f32 z, f32 s, f32 rx, f32 ry, f32 rz) {
    eft::Handle handle = g_Manager->entry(label.c_str(), math::Vec3(x, y, z), math::Vec3(rx, ry, rz), s, false);
    as::Context::current()->done();
    return handle;
}

/** Starts the effect `label` at a point, with its size and rotation, given as vectors. */
static eft::Handle Entry(const as::string& label, const math::Vec3& pos, f32 s, const math::Vec3& rot) {
    eft::Handle handle = g_Manager->entry(label.c_str(), pos, rot, s, false);
    as::Context::current()->done();
    return handle;
}

/** Starts the effect `label` without its sound. */
static eft::Handle EntryNoSound(const as::string& label, f32 x, f32 y, f32 z, f32 s, f32 rx, f32 ry, f32 rz) {
    eft::Handle handle = g_Manager->entry(label.c_str(), math::Vec3(x, y, z), math::Vec3(rx, ry, rz), s, true);
    as::Context::current()->done();
    return handle;
}

/** Starts the effect `label` without its sound, with the point and the rotation as vectors. */
static eft::Handle EntryNoSound(const as::string& label, const math::Vec3& pos, f32 s, const math::Vec3& rot) {
    eft::Handle handle = g_Manager->entry(label.c_str(), pos, rot, s, true);
    as::Context::current()->done();
    return handle;
}

/** Starts the effect `label` on a bone of a character and lets it follow. */
static eft::Handle AutoEntry(const as::string& label, wld::chr::ChrHandle handle, const as::string& bone,
                             f32 s, f32 dx, f32 dy, f32 dz) {
    eft::Handle effect;
    if (handle.get() != nullptr) {
        effect = g_Manager->entry(label.c_str(), wld::chr::ChrHandle(handle), bone.c_str(),
                                  math::Vec3(dx, dy, dz), s);
    }
    as::Context::current()->done();
    return effect;
}

/** Starts the effect `label` on a bone of a character, with an offset as a vector, and lets it follow. */
static eft::Handle AutoEntry(const as::string& label, wld::chr::ChrHandle handle, const as::string& bone,
                             f32 s, const math::Vec3& diff) {
    eft::Handle effect;
    if (handle.get() != nullptr) {
        effect = g_Manager->entry(label.c_str(), wld::chr::ChrHandle(handle), bone.c_str(), diff, s);
    }
    as::Context::current()->done();
    return effect;
}

/** Starts the effect `label` as one of the map's own effects. */
static eft::Handle EntryByMap(const as::string& label, const math::Vec3& pos, f32 s, const math::Vec3& rot) {
    eft::Handle handle = g_Manager->entryByMap(label.c_str(), pos, rot, s, false);
    as::Context::current()->done();
    return handle;
}

/** Whether there is an effect called `label`. */
static bool IsExistData(const as::string& label) {
    as::Context::current()->done();
    eft::Manager* manager = g_Manager;
    const char* name = label.c_str();
    return manager->m_DataTable->find(name) != nullptr;
}

/** Names an effect, for GetHandle. */
static void SetName(eft::Handle handle, const as::string& name) {
    const char* str = name.c_str();
    eft::Effect* effect = handle.m_Effect;
    if (effect != nullptr && effect->m_Id == handle.m_Id && effect->m_Id != 0 && str != nullptr &&
        str[0] != '\0') {
        size_t length = strlen(str);
        if (length >= eft::Effect::NAME_LENGTH - 1) {
            length = eft::Effect::NAME_LENGTH - 1;
        }
        memcpy(effect->m_Name, str, length);
        effect->m_Name[length] = '\0';
    }
    as::Context::current()->done();
}

/** Puts an effect into the group `groupId`. */
static void SetGroupId(eft::Handle handle, const as::string& groupId) {
    const char* str = groupId.c_str();
    if (handle.isValid() && str != nullptr && str[0] != '\0') {
        handle.m_Effect->m_GroupId = str;
    }
    as::Context::current()->done();
}

/** Colours an effect. */
static void SetColor(eft::Handle handle, const math::Vec3& color) {
    if (handle.isValid()) {
        nn::util::Vector4fType rgba = {nn::util::neon::VectorSet(color.get_x(), color.get_y(), color.get_z(), 1.0f)};
        s32 count = handle.m_Effect->m_EmitterCount;
        for (s32 i = 0; i < count; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->m_Color = rgba;
            }
        }
    }
    as::Context::current()->done();
}

/** Colours an effect and sets how solid it is. */
static void SetColorAndAlpha(eft::Handle handle, const math::Vec3& color, const f32 alpha) {
    if (handle.isValid()) {
        nn::util::Vector4fType rgba = {nn::util::neon::VectorSet(color.get_x(), color.get_y(), color.get_z(), alpha)};
        s32 count = handle.m_Effect->m_EmitterCount;
        for (s32 i = 0; i < count; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->m_Color = rgba;
            }
        }
    }
    as::Context::current()->done();
}

/** Shows or hides one emitter of an effect. */
static void SetVisibleEmitter(eft::Handle handle, const as::string& name, bool show) {
    if (handle.isValid()) {
        eft::EffectEmitter* emitter = dynamic_cast<eft::EffectEmitter*>(handle.m_Effect->getEmitter(0));
        emitter->m_Handle.GetEmitterSet()->SetEmitterVisible(name.c_str(), show);
    }
    as::Context::current()->done();
}

/** Shows or hides an effect. */
static void SetVisible(eft::Handle handle, bool show) {
    if (handle.isValid()) {
        handle.m_Effect->m_IsVisible = show;
    }
    as::Context::current()->done();
}

/** Moves an effect. */
static void SetPos(eft::Handle handle, const math::Vec3& pos) {
    if (handle.isValid()) {
        eft::Effect* effect = handle.m_Effect;
        for (u32 i = 0; i < effect->m_EmitterCount; i++) {
            eft::Emitter* emitter = effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->m_Translate->set(pos);
            }
        }
    }
    as::Context::current()->done();
}

/** Turns an effect. */
static void SetRotation(eft::Handle handle, const math::Vec3& rot) {
    if (handle.isValid()) {
        eft::Effect* effect = handle.m_Effect;
        for (u32 i = 0; i < effect->m_EmitterCount; i++) {
            eft::Emitter* emitter = effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->m_Rotate->set(rot);
            }
        }
    }
    as::Context::current()->done();
}

/** Sets the size of an effect. */
static void SetScale(eft::Handle handle, const math::Vec3& scl) {
    if (handle.isValid()) {
        eft::Effect* effect = handle.m_Effect;
        for (u32 i = 0; i < effect->m_EmitterCount; i++) {
            eft::Emitter* emitter = effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->m_Scale->set(scl);
            }
        }
    }
    as::Context::current()->done();
}

/** Gives an effect the emitter animation `name` in slot `idx`. */
static void AttachAnime(eft::Handle handle, const as::string& name, s32 idx) {
    const char* anime = name.c_str();
    if (handle.isValid()) {
        s32 count = handle.m_Effect->m_EmitterCount;
        for (s32 i = 0; i < count; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter == nullptr) {
                continue;
            }
            eft::ModelEmitter* model = dynamic_cast<eft::ModelEmitter*>(emitter);
            if (model == nullptr) {
                continue;
            }
            model->m_Model->m_AnimSet->play(anime, idx, 0);
        }
    }
    as::Context::current()->done();
}

/** Adds the emitter animation `name` after the one in slot `idx`. */
static void AppendAnime(eft::Handle handle, const as::string& name, s32 idx) {
    const char* anime = name.c_str();
    if (handle.isValid()) {
        s32 count = handle.m_Effect->m_EmitterCount;
        for (s32 i = 0; i < count; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter == nullptr) {
                continue;
            }
            eft::ModelEmitter* model = dynamic_cast<eft::ModelEmitter*>(emitter);
            if (model == nullptr) {
                continue;
            }
            model->m_Model->m_AnimSet->play(anime, idx, 0);
        }
    }
    as::Context::current()->done();
}

/** Sets the frame of an effect's animation. */
static void SetAnimeFrame(eft::Handle handle, f32 frame, s32 idx) {
    eft::SetAnimeFrame(handle, frame, idx);
    as::Context::current()->done();
}

/** Sets the speed of an effect's animation. */
static void SetAnimeSpeed(eft::Handle handle, f32 speed, s32 idx) {
    if (handle.isValid()) {
        s32 count = handle.m_Effect->m_EmitterCount;
        for (s32 i = 0; i < count; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter == nullptr) {
                continue;
            }
            eft::ModelEmitter* model = dynamic_cast<eft::ModelEmitter*>(emitter);
            if (model == nullptr) {
                continue;
            }
            gfx::ModelAnimSet* anims = model->m_Model->m_AnimSet;
            if (anims == nullptr) {
                continue;
            }
            gfx::ModelAnim* anim = anims->m_Anims.data()[idx].get();
            if (anim == nullptr) {
                continue;
            }
            anim->m_Speed = speed;
        }
    }
    as::Context::current()->done();
}

/** Whether an effect's animation has ended. */
static bool IsAnimeEnd(eft::Handle handle, s32 idx) {
    as::Context::current()->done();
    return eft::IsAnimeEnd(handle, idx);
}

/** Ends an effect at once. */
static void Kill(eft::Handle handle) {
    if (handle.isValid()) {
        g_Manager->killEffect(handle.m_Effect);
    }
    as::Context::current()->done();
}

/** Ends the effects that a skipped scene leaves behind. */
static void KillSkip() {
    eft::Manager* manager = g_Manager;
    for (std::unique_ptr<eft::Category>& category : manager->m_Categories) {
        category->killSkip();
    }
    as::Context::current()->done();
}

/** Lets an effect fade away. */
static void Fade(eft::Handle handle) {
    if (handle.isValid()) {
        g_Manager->fadeEffect(handle.m_Effect);
    }
    as::Context::current()->done();
}

/** Takes an effect off the bone it follows. */
static void ClearBind(eft::Handle handle, bool replace) {
    eft::ClearBind(handle, replace);
    as::Context::current()->done();
}

/** Lets an effect go on while it is not on the screen. */
static void SetForceCalculation(eft::Handle handle, bool calc) {
    if (handle.isValid()) {
        for (s32 i = 0; i < handle.m_Effect->m_EmitterCount; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->setStopCalc(calc);
            }
        }
    }
    as::Context::current()->done();
}

/** The index of the effect data's category `name`, or -1. */
static inline s32 FindCategoryIndex(const eft::DataTable* table, const char* name) {
    const char* const* names = static_cast<const char* const*>(table->m_Categories);
    for (s32 i = 0; i < static_cast<s32>(table->m_CategoryCount); i++) {
        if (strcmp(names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

/** Whether category `category` is loaded and kept. */
static inline bool IsCategoryReady(s32 category) {
    eft::Resource* resource = g_Manager->m_Resources->find(category);
    return resource != nullptr && !resource->m_IsReleasable;
}

/** Loads the category `name` into a free resident slot unless it is loaded already; its index, or -1. */
static s32 LoadCategory(const as::string& name) {
    eft::ResourceManager* resources = g_Manager->m_Resources;
    const char* label = name.c_str();
    for (s32 slot = 0; slot < eft::ResourceManager::RESIDENT_MAX; slot++) {
        if (resources->m_ResidentIndices[slot] >= 0) {
            continue;
        }
        s32 index = FindCategoryIndex(resources->m_Manager->m_DataTable, label);
        if (index >= 0) {
            eft::Resource* resource = resources->find(index);
            if (resource == nullptr || resource->m_IsReleasable) {
                resources->m_ResidentIndices[slot] = index;
                resources->load(label);
            }
        }
        break;
    }
    as::Context::current()->done();
    return FindCategoryIndex(g_Manager->m_DataTable, name.c_str());
}

/** Frees the resident slot of `category` and lets the category be released. */
static void UnloadCategory(s32 category) {
    eft::ResourceManager* resources = g_Manager->m_Resources;
    for (s32 slot = 0; slot < eft::ResourceManager::RESIDENT_MAX; slot++) {
        if (resources->m_ResidentIndices[slot] != category) {
            continue;
        }
        resources->m_ResidentIndices[slot] = -1;
        if (resources->m_Pending.empty() && category >= 0) {
            for (std::unique_ptr<eft::Category>& effects : resources->m_Manager->m_Categories) {
                effects->killResource(category);
            }
            eft::Resource* resource = resources->find(category);
            if (resource != nullptr) {
                resource->m_IsReleasable = true;
            }
        }
        break;
    }
    as::Context::current()->done();
}

/** Whether the effects of `category` are loaded. */
static bool IsReadyCategory(s32 category) {
    as::Context::current()->done();
    return IsCategoryReady(category);
}

/** Waits until category `category` is loaded. */
static void WaitReadyCategory(s32 category) {
    bool ready = IsCategoryReady(category);
    as::Context* context = as::Context::current();
    if (ready) {
        context->done();
    } else {
        context->wait();
    }
}

/** Sets how many frames an effect waits before it starts. */
static void SetDelayFrame(eft::Handle handle, s32 frame) {
    if (handle.isValid()) {
        for (s32 i = 0; i < handle.m_Effect->m_EmitterCount; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->m_Delay = frame;
            }
        }
    }
    as::Context::current()->done();
}

/** Sets how many frames of an effect are worked out ahead. */
static void SetForwardFrame(eft::Handle handle, s32 frame) {
    if (handle.isValid()) {
        for (s32 i = 0; i < handle.m_Effect->m_EmitterCount; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->m_ForceCalcFrames = frame;
            }
        }
    }
    as::Context::current()->done();
}

/** Turns the sounds an effect plays on or off. */
static void SetSoundSignal(eft::Handle handle, bool enable) {
    eft::SetSoundSignal(handle, enable);
    as::Context::current()->done();
}

/** Scales how many particles an effect makes at a time. */
static void SetEmissionRatioScale(eft::Handle handle, f32 ratio) {
    if (handle.isValid()) {
        for (s32 i = 0; i < handle.m_Effect->m_EmitterCount; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->setEmissionRatioScale(ratio);
            }
        }
    }
    as::Context::current()->done();
}

/** Scales the time between an effect's particles. */
static void SetEmissionIntervalScale(eft::Handle handle, f32 ratio) {
    if (handle.isValid()) {
        for (s32 i = 0; i < handle.m_Effect->m_EmitterCount; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->setEmissionIntervalScale(ratio);
            }
        }
    }
    as::Context::current()->done();
}

/** Scales how long an effect's particles live. */
static void SetParticleLifeScale(eft::Handle handle, f32 ratio) {
    if (handle.isValid()) {
        for (s32 i = 0; i < handle.m_Effect->m_EmitterCount; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->setParticleLifeScale(ratio);
            }
        }
    }
    as::Context::current()->done();
}

/** Sets the first colour of an effect's particles. */
static void SetColor0(eft::Handle handle, f32 r, f32 g, f32 b, f32 a) {
    float32x4_t color = {r, g, b, a};
    if (handle.isValid()) {
        for (s32 i = 0; i < handle.m_Effect->m_EmitterCount; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->setColor0(&color);
            }
        }
    }
    as::Context::current()->done();
}

/** Sets the second colour of an effect's particles. */
static void SetColor1(eft::Handle handle, f32 r, f32 g, f32 b, f32 a) {
    float32x4_t color = {r, g, b, a};
    if (handle.isValid()) {
        for (s32 i = 0; i < handle.m_Effect->m_EmitterCount; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->setColor1(&color);
            }
        }
    }
    as::Context::current()->done();
}

/** Sets the system flags that pause an effect. */
static void SetSystemFlag(eft::Handle handle, u32 flags) {
    eft::Effect* effect = handle.m_Effect;
    effect->m_PauseFlags = flags;
    for (s32 i = 0; i < eft::Effect::EMITTER_MAX; i++) {
        if (effect->m_Emitters[i] != nullptr) {
            effect->m_Emitters[i]->m_PauseFlags = effect->m_PauseFlags;
        }
    }
    as::Context::current()->done();
}

/** Tells the effects whether a scene is being skipped. */
static void SetSkip(bool skip) {
    g_Manager->m_IsSkip = skip;
    as::Context::current()->done();
}

/** Shows or hides an effect. */
static inline void SetEffectVisible(eft::Effect* effect, bool visible) {
    effect->m_IsVisible = visible;
}

/** Shows or hides every effect made from the data `name`. */
static void SetVisibleAll(const as::string& name, bool visible) {
    eft::EffectList& effects = g_Manager->m_Categories.back()->m_Effects;
    for (eft::EffectList::iterator it = effects.begin(); it != effects.end(); ++it) {
        if (name.compare(it->m_Data->m_Name) == 0) {
            SetEffectVisible(&*it, visible);
        }
    }
    as::Context::current()->done();
}

/** Inline in the game: the bool is converted where it is stored, inside the loop. */
static inline void SetEffectSkip(eft::Effect* effect, bool skip) {
    effect->m_IsSkip = skip;
    for (s32 i = 0; i < eft::Effect::EMITTER_MAX; i++) {
        if (effect->m_Emitters[i] != nullptr) {
            effect->m_Emitters[i]->m_IsSkip = skip;
        }
    }
}

/** Sets the skip flag of every effect made from the data `label`. */
static void SetSkipFlagAll(const as::string& label, bool skip) {
    eft::EffectList& effects = g_Manager->m_Categories.back()->m_Effects;
    for (eft::EffectList::iterator it = effects.begin(); it != effects.end(); ++it) {
        if (label.compare(it->m_Data->m_Name) == 0) {
            SetEffectSkip(&*it, skip);
        }
    }
    as::Context::current()->done();
}

/** Shows the effects of the group `groupId`. */
static void ShowGroup(const as::string& groupId) {
    g_Manager->showGroup(std::string(groupId.c_str()));
    as::Context::current()->done();
}

/** Hides the effects of the group `groupId`. */
static void HideGroup(const as::string& groupId) {
    g_Manager->hideGroup(std::string(groupId.c_str()));
    as::Context::current()->done();
}

/** Shows the effects of every other group. */
static void ShowOtherGroup(const as::string& groupId) {
    g_Manager->showOtherGroup(std::string(groupId.c_str()));
    as::Context::current()->done();
}

/** Hides the effects of every other group. */
static void HideOtherGroup(const as::string& groupId) {
    g_Manager->hideOtherGroup(std::string(groupId.c_str()));
    as::Context::current()->done();
}

/** Sets whether an effect vanishes nearer than `dist` to the camera. */
static void SetNearClip(eft::Handle handle, bool clip, f32 dist) {
    if (handle.isValid()) {
        for (s32 i = 0; i < handle.m_Effect->m_EmitterCount; i++) {
            eft::Emitter* emitter = handle.m_Effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->m_CullsNear = clip;
                emitter->m_CullDepth = dist;
            }
        }
    }
    as::Context::current()->done();
}

/** The script API. */
static as::RegisterNamespace s_Namespace("eft");
static as::RegisterObjectType s_Handle("eft", "Handle", 0x18, 0x302);
static as::RegisterObjectBehaviour s_Handle_construct("eft", "Handle", asFUNCTION(HandleConstruct), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Handle_construct2("eft", "Handle", asFUNCTION(HandleCopyConstruct), "void f(const Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Handle_destruct("eft", "Handle", asFUNCTION(HandleDestruct), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_Handle_opAssign("eft", "Handle", asMETHODPR(eft::Handle, operator=, (const eft::Handle&), eft::Handle&), "Handle &opAssign(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Handle_opEquals("eft", "Handle", asMETHODPR(eft::Handle, operator==, (const eft::Handle&) const, bool), "bool opEquals(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Handle_isValid("eft", "Handle", asMETHOD(eft::Handle, isValid), "bool isValid(void) const", asCALL_THISCALL);
static as::RegisterGlobalFunction s_GetHandle("eft", asFUNCTION(GetHandle), "Handle GetHandle(const string& name)");
static as::RegisterGlobalFunction s_Entry("eft", asFUNCTIONPR(Entry, (const as::string&, f32, f32, f32, f32, f32, f32, f32), eft::Handle), "Handle Entry(const string& label, float x, float y, float z, float s=1.0f, float rx=0.0f, float ry=0.0f, float rz=0.0f)");
static as::RegisterGlobalFunction s_Entry2("eft", asFUNCTIONPR(Entry, (const as::string&, const math::Vec3&, f32, const math::Vec3&), eft::Handle), "Handle Entry(const string& label, const math::Vec3& pos, float s=1.0f, const math::Vec3& rot = math::Vec3Static::Zero())");
static as::RegisterGlobalFunction s_EntryNoSound("eft", asFUNCTIONPR(EntryNoSound, (const as::string&, f32, f32, f32, f32, f32, f32, f32), eft::Handle), "Handle EntryNoSound(const string& label, float x, float y, float z, float s=1.0f, float rx=0.0f, float ry=0.0f, float rz=0.0f)");
static as::RegisterGlobalFunction s_EntryNoSound2("eft", asFUNCTIONPR(EntryNoSound, (const as::string&, const math::Vec3&, f32, const math::Vec3&), eft::Handle), "Handle EntryNoSound(const string& label, const math::Vec3& pos, float s=1.0f, const math::Vec3& rot = math::Vec3Static::Zero())");
static as::RegisterGlobalFunction s_AutoEntry("eft", asFUNCTIONPR(AutoEntry, (const as::string&, wld::chr::ChrHandle, const as::string&, f32, f32, f32, f32), eft::Handle), "Handle AutoEntry(const string& label, chr::Handle handle, const string& bone=\"\", float s=1.0f, float dx=0.0f, float dy=0.0f, float dz=0.0f)");
static as::RegisterGlobalFunction s_AutoEntry2("eft", asFUNCTIONPR(AutoEntry, (const as::string&, wld::chr::ChrHandle, const as::string&, f32, const math::Vec3&), eft::Handle), "Handle AutoEntry(const string& label, chr::Handle handle, const string& bone, float s, const math::Vec3& diff)");
static as::RegisterGlobalFunction s_EntryByMap("eft", asFUNCTION(EntryByMap), "Handle EntryByMap(const string& label, const math::Vec3& pos, float s=1.0f, const math::Vec3& rot = math::Vec3Static::Zero())");
static as::RegisterGlobalFunction s_IsExistData("eft", asFUNCTION(IsExistData), "bool IsExistData(const string& label)");
static as::RegisterGlobalFunction s_SetName("eft", asFUNCTION(SetName), "void SetName(Handle handle, const string& name)");
static as::RegisterGlobalFunction s_SetGroupId("eft", asFUNCTION(SetGroupId), "void SetGroupId(Handle handle, const string& groupId)");
static as::RegisterGlobalFunction s_SetColor("eft", asFUNCTION(SetColor), "void SetColor(Handle handle, const math::Vec3& color)");
static as::RegisterGlobalFunction s_SetColorAndAlpha("eft", asFUNCTION(SetColorAndAlpha), "void SetColorAndAlpha(Handle handle, const math::Vec3& color, const f32 alpha)");
static as::RegisterGlobalFunction s_SetVisibleEmitter("eft", asFUNCTION(SetVisibleEmitter), "void SetVisibleEmitter(Handle handle, const string& name, bool show)");
static as::RegisterGlobalFunction s_SetVisible("eft", asFUNCTION(SetVisible), "void SetVisible(Handle handle, bool show)");
static as::RegisterGlobalFunction s_SetPos("eft", asFUNCTION(SetPos), "void SetPos(Handle handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetRotation("eft", asFUNCTION(SetRotation), "void SetRotation(Handle handle, const math::Vec3& rot)");
static as::RegisterGlobalFunction s_SetScale("eft", asFUNCTION(SetScale), "void SetScale(Handle handle, const math::Vec3& scl)");
static as::RegisterGlobalFunction s_AttachAnime("eft", asFUNCTION(AttachAnime), "void AttachAnime(Handle handle, const string& name, int idx=0)");
static as::RegisterGlobalFunction s_AppendAnime("eft", asFUNCTION(AppendAnime), "void AppendAnime(Handle handle, const string& name, int idx=0)");
static as::RegisterGlobalFunction s_SetAnimeFrame("eft", asFUNCTION(SetAnimeFrame), "void SetAnimeFrame(Handle handle, float frame, int idx)");
static as::RegisterGlobalFunction s_SetAnimeSpeed("eft", asFUNCTION(SetAnimeSpeed), "void SetAnimeSpeed(Handle handle, float speed, int idx)");
static as::RegisterGlobalFunction s_IsAnimeEnd("eft", asFUNCTION(IsAnimeEnd), "bool IsAnimeEnd(Handle handle, int idx=0)");
static as::RegisterGlobalFunction s_Kill("eft", asFUNCTION(Kill), "void Kill(Handle handle)");
static as::RegisterGlobalFunction s_KillSkip("eft", asFUNCTION(KillSkip), "void KillSkip()");
static as::RegisterGlobalFunction s_Fade("eft", asFUNCTION(Fade), "void Fade(Handle handle)");
static as::RegisterGlobalFunction s_ClearBind("eft", asFUNCTION(ClearBind), "void ClearBind(Handle handle, bool replace=true)");
static as::RegisterGlobalFunction s_SetForceCalculation("eft", asFUNCTION(SetForceCalculation), "void SetForceCalculation(Handle handle, bool calc)");
static as::RegisterGlobalFunction s_LoadCategory("eft", asFUNCTION(LoadCategory), "int LoadCategory(const string& name)");
static as::RegisterGlobalFunction s_UnloadCategory("eft", asFUNCTION(UnloadCategory), "void UnloadCategory(int category)");
static as::RegisterGlobalFunction s_IsReadyCategory("eft", asFUNCTION(IsReadyCategory), "bool IsReadyCategory(int category)");
static as::RegisterGlobalFunction s_WaitReadyCategory("eft", asFUNCTION(WaitReadyCategory), "void WaitReadyCategory(int category)");
static as::RegisterGlobalFunction s_SetDelayFrame("eft", asFUNCTION(SetDelayFrame), "void SetDelayFrame(Handle handle, int frame)");
static as::RegisterGlobalFunction s_SetForwardFrame("eft", asFUNCTION(SetForwardFrame), "void SetForwardFrame(Handle handle, int frame)");
static as::RegisterGlobalFunction s_SetSoundSignal("eft", asFUNCTION(SetSoundSignal), "void SetSoundSignal(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetEmissionRatioScale("eft", asFUNCTION(SetEmissionRatioScale), "void SetEmissionRatioScale(Handle handle, float ratio)");
static as::RegisterGlobalFunction s_SetEmissionIntervalScale("eft", asFUNCTION(SetEmissionIntervalScale), "void SetEmissionIntervalScale(Handle handle, float ratio)");
static as::RegisterGlobalFunction s_SetParticleLifeScale("eft", asFUNCTION(SetParticleLifeScale), "void SetParticleLifeScale(Handle handle, float ratio)");
static as::RegisterGlobalFunction s_SetColor0("eft", asFUNCTION(SetColor0), "void SetColor0(Handle handle, float r, float g, float b, float a)");
static as::RegisterGlobalFunction s_SetColor1("eft", asFUNCTION(SetColor1), "void SetColor1(Handle handle, float r, float g, float b, float a)");
static as::RegisterGlobalFunction s_SetSystemFlag("eft", asFUNCTION(SetSystemFlag), "void SetSystemFlag(Handle handle, as_u32 sys_flag=0xfffffffe)");
static as::RegisterGlobalFunction s_SetSkip("eft", asFUNCTION(SetSkip), "void SetSkip(bool is_skip)");
static as::RegisterGlobalFunction s_SetVisibleAll("eft", asFUNCTION(SetVisibleAll), "void SetVisibleAll(const string& name, bool visible)");
static as::RegisterGlobalFunction s_SetSkipFlagAll("eft", asFUNCTION(SetSkipFlagAll), "void SetSkipFlagAll(const string& label, bool is_skip)");
static as::RegisterGlobalFunction s_ShowGroup("eft", asFUNCTION(ShowGroup), "void ShowGroup(const string& gorupId)");
static as::RegisterGlobalFunction s_HideGroup("eft", asFUNCTION(HideGroup), "void HideGroup(const string& gorupId)");
static as::RegisterGlobalFunction s_ShowOtherGroup("eft", asFUNCTION(ShowOtherGroup), "void ShowOtherGroup(const string& gorupId)");
static as::RegisterGlobalFunction s_HideOtherGroup("eft", asFUNCTION(HideOtherGroup), "void HideOtherGroup(const string& gorupId)");
static as::RegisterGlobalFunction s_SetNearClip("eft", asFUNCTION(SetNearClip), "void SetNearClip(Handle handle, bool clip, float dist)");
