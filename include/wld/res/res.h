#pragma once

// wld::res: the world's resources (RTTI wld::res::Res and its ResFile, ResModel, ResTexture,
// ResElf, ResScript and ResLight; wld::res::Manager). A resource is named by a wld::res::ResHandle
// (RTTI, derived from wld::Handle<wld::res::Res>). Slot 2 of each resource class returns the node
// of its class in the resources' type tree (ResElf's is 0x71003fb1a0); the handle's typed lookup
// walks that tree. The code is around 0x71003f8850, not decompiled yet; member names are
// invented (NAME_PROVENANCE.md).

#include "fs/elf_file.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"
#include "wld/handle.h"

namespace wld {
namespace res {

// A node of the resources' type tree: each class's node points at its base class's.
class ResType {
public:
    explicit ResType(const ResType* parent) : m_Parent(parent) {}

    // Whether this is `type` or a class derived from it.
    bool isKindOf(const ResType* type) const {
        const ResType* node = this;
        while (node != nullptr && node != type) {
            node = node->m_Parent;
        }
        return node != nullptr;
    }

    const ResType* m_Parent;
};

class Res;

// The node of T's class's base: every resource class derives from Res, the root.
template <class T>
struct ResParent {
    static const ResType* get();
};
template <>
struct ResParent<Res> {
    static const ResType* get() { return nullptr; }
};

// The node of T's class, made the first time it is asked for.
template <class T>
inline const ResType* GetResType() {
    static ResType s_Type(ResParent<T>::get());
    return &s_Type;
}

template <class T>
inline const ResType* ResParent<T>::get() {
    return GetResType<Res>();
}

// Kept (possibly original): the type nodes are instantiated in src/wld/res/manager.cpp only (see the end of the file).
extern template const ResType* GetResType<Res>();

// A resource, kept in one of the resource manager's lists (its node at 0x10) and in a slot of its
// pool (wld::res::Manager). The pool's slots have room for 64 more bytes, for the members of the
// derived classes (RTTI util::FastAllocLite<wld::res::Res, 64u>).
class Res : public nn::util::IntrusiveListBaseNode<Res>, public HandlePtr {
public:
    Res() : HandlePtr(HANDLE_TYPE_WORLD), m_RefCount(0), m_Name(), m_Category(0) {}

    // Slot 2: the node of the object's class.
    virtual const ResType* getType() const = 0;
    // Slot 3 queues the file for loading, slot 4 loads it on the calling thread (fs::Manager's
    // open and openNow forms), slot 5 frees it, slot 6 tells whether it has loaded (bit 2 of the
    // file's flags).
    virtual void load(const char* path) = 0;
    virtual void loadNow(const char* path) = 0;
    virtual void unload() = 0;
    virtual bool isLoaded() const = 0;

    // The handles in use: the manager frees the resource when the last one is released.
    u32 m_RefCount;  // 0x20
    u8 pad_24[0xa4 - 0x24];
    // The path it was loaded from; the manager finds a resource by it.
    char m_Name[0x80];  // 0xa4
    // The manager's list that holds it; 0 for the list current when it is released.
    u32 m_Category;  // 0x124
};
static_assert(sizeof(Res) == 0x128, "wld::res::Res layout");

// A data module (contents:/data/...elf) of the world.
class ResElf : public Res {
public:
    // Inline: main builds it in place (wld::fld::maplink::Manager holds one at 0x878).
    ResElf() : m_File(nullptr) {}

    ~ResElf() override;  // 0x71003f9f98

    const ResType* getType() const override;  // 0x71003fb1a0
    // FAKE: noinline (main calls these from Manager::load/loadNow<ResElf>; see res_light.h).
    __attribute__((noinline)) void load(const char* path) override;
    __attribute__((noinline)) void loadNow(const char* path) override;
    void unload() override;
    bool isLoaded() const override;

    // The module's exported object named `name`.
    void* getSymbol(const char* name) const { return m_File->getSymbol(name); }

    fs::ElfFile* m_File;  // 0x128
};
static_assert(sizeof(ResElf) == 0x130, "ResElf layout");
static_assert(offsetof(ResElf, m_File) == 0x128, "ResElf layout");

class ResHandle : public Handle<Res> {
public:
    // FAKE: the constructors are out of line in src/wld/manager.cpp, the vtable's unit: inline, every
    // unit that builds a handle would emit an available_externally copy of the vtable, which
    // takes dso_local from it, and Manager::loadNow<ResElf> would store it through the GOT.
    ResHandle();
    // FAKE: the vptr only, for BTLUNIT's constructor, which stores the fields itself.
    explicit ResHandle(NoInit fields);
    explicit ResHandle(Res* res);
    // FAKE: tag selecting HandleBase::setLink() for Manager::load/loadNow existing-hit returns.
    ResHandle(Res* res, util::Handle<Res>::DeferredTag tag);
    ResHandle(const ResHandle& other);
    // FAKE: out of line (src/wld/manager.cpp) so that the vtable is emitted there, where main
    // has it with the handle's deleting destructor (0x71002f2dac); the resource manager reaches
    // it through the GOT.
    ~ResHandle() override;

    // The resource as a T, or null when the handle names none or another kind of resource. Out
    // of line, one copy per resource class (ResElf's is 0x71003fb6f8).
    template <class T>
    T* getAs() const;
};

// Kept (possibly original): the type nodes are instantiated in src/wld/res/manager.cpp only, so that every other
// unit reaches them through the GOT, as main does (they sit in the resource manager's data).
extern template const ResType* GetResType<ResElf>();

}  // namespace res
}  // namespace wld
