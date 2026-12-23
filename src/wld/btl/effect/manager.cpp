// What owns the battle's effects (wld::btl::effect::Manager) and the effects' entry functions.

#include <cstring>
#include <new>

#include "eft/manager.h"
#include "fake.h"
#include "math/vector.h"
#include "wld/btl/effect.h"
#include "wld/btl/unit/model.h"
#include "wld/btl/unit/parts.h"
#include "wld/chr/handle.h"

namespace wld {
namespace btl {
namespace effect {

// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) Manager* g_Manager = nullptr;

inline EffectHandle::EffectHandle(Effect* object) : Handle<Effect>(object) {}

namespace {

// `effect` as an Effect, or null when its class is not one (the type tree of Effect::getType).
Effect* CastEffect(Effect* effect) {
    const EffectType* type = effect->getType();
    const EffectType* target = Effect::GetStaticType();
    if (type != target) {
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
        effect = type == nullptr ? nullptr : effect;
    }
    return effect;
}

// Puts a new effect in the manager's list, or gives its slot back when its eft effect could not
// start; the handle names it, or nothing.
EffectHandle Finish(Manager* owner, Effect* effect) {
    if (!effect->m_Handle.isValid()) {
        effect->~Effect();
        owner->m_Alloc.Free(effect);
        effect = nullptr;
    } else {
        owner->m_List.push_back(*effect);
    }
    return EffectHandle(effect);
}

// FAKE: Finish with the handle test split as main has it for the scaled Entry (the id read through
// the handle's own address).
EffectHandle FinishSplit(Manager* owner, Effect* effect) {
    eft::Handle* handle = &effect->m_Handle;
    bool valid = false;
    auto* target = handle->m_Effect;
    if (target != nullptr) {
        FAKE_VALUE_VOLATILE(handle);
        valid = target->m_Id == handle->m_Id;
    }
    if (!valid) {
        effect->~Effect();
        owner->m_Alloc.Free(effect);
        effect = nullptr;
    } else {
        owner->m_List.push_back(*effect);
    }
    return EffectHandle(effect);
}

}  // namespace

Manager::Manager(void* owner) : m_Owner(owner) {
    new (&m_Alloc) util::FastAllocLite<Effect, 0>;
    m_Alloc.Initialize(0x200, 0x20);
}

// 0x71007ace48 (the deleting destructor 0x71007acf9c follows it)
Manager::~Manager() {
    // FIXME: the pool is a member of a union here, so it is destroyed by hand.
    m_Alloc.Finalize();
    m_Alloc.~FastAllocLite<Effect, 0>();
}

// 0x71007ad068
Effect* Manager::find(const char* name) {
    for (Effect& node : m_List) {
        Effect* effect = CastEffect(&node);
        if (std::strcmp(effect->m_Name, name) == 0) {
            return effect;
        }
    }
    return nullptr;
}

// FAKE: the 0x14-byte handle copy written as head, id word and tail pieces, each loaded just before
// it is needed. A plain assignment right after the call stores the tail first; main stores the head
// first, then the id word, then the tail.
static inline void AssignHeadFirst(eft::Handle& dst, const eft::Handle& src) {
    u64 a, b;
    u32 c;
    std::memcpy(&a, &src, 8);
    std::memcpy(&b, reinterpret_cast<const u8*>(&src) + 8, 8);
    std::memcpy(&dst, &a, 8);
    std::memcpy(&c, reinterpret_cast<const u8*>(&src) + 0x10, 4);
    std::memcpy(reinterpret_cast<u8*>(&dst) + 8, &b, 8);
    std::memcpy(reinterpret_cast<u8*>(&dst) + 0x10, &c, 4);
}

// 0x71007ad14c
EffectHandle Entry(Manager* owner, const char* name, const char* label, const math::Vec3& pos,
                   f32 scale, const math::Vec3& rot) {
    Effect* effect = new (owner->m_Alloc.Alloc()) Effect(owner);
    std::strcpy(effect->m_Name, name);
    std::strcpy(effect->m_Label, label);
    effect->m_Position = pos;
    effect->m_Scale = math::Vec3(scale, scale, scale);
    effect->m_Rot = rot;
    AssignHeadFirst(effect->m_Handle, eft::g_Manager->entry(label, pos, rot, scale, false));
    effect->setDefaultRotateOrder();
    return FinishSplit(owner, effect);
}

// 0x71007ad388
EffectHandle Entry(Manager* owner, const char* name, const char* label, unit::UNITPARTS* parts,
                   const char* locator) {
    // Only effects of the "Eff_" kind can be put on a part.
    if (std::strncmp(label, "Eff_", 4) != 0) {
        return EffectHandle();
    }
    Effect* effect = new (owner->m_Alloc.Alloc()) Effect(owner);
    std::strcpy(effect->m_Name, name);
    std::strcpy(effect->m_Label, label);
    if (parts != nullptr) {
        AssignHeadFirst(effect->m_Handle,
                        eft::g_Manager->entry(label, chr::ChrHandle(parts->m_Model.get()), locator,
                                              nn::util::Vector3f::ConstantZero, 1.0f));
    }
    return Finish(owner, effect);
}

}  // namespace effect
}  // namespace btl
}  // namespace wld

// The manager's pool set-up, out of line here; BattleWork::init calls it (0x71007ad8bc).
template void util::FastAllocBase<wld::btl::effect::Effect, 0, u16>::Pool::Initialize(u16 capacity, u32 alignment);
// Kept (possibly original): explicit instantiation, the counterpart of the extern template in the field object unit.
template class util::FastAllocLite<wld::btl::effect::Effect, 0>;
