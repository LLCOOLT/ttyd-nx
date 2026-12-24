#pragma once

// wld::res: the world's resources (wld::res::Res and its ResFile, ResModel, ResTexture, ResElf, ResScript and
// ResLight; wld::res::Manager). A resource is named by a wld::res::ResHandle, derived from
// wld::Handle<wld::res::Res>. Each class returns its node in the resources' type tree; the handle's typed
// lookup walks that tree. The class names are the game's.

#include "fs/elf_file.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"
#include "wld/handle.h"

namespace wld {
namespace res {

/** A node of the resources' type tree: each class's node points at its base class's. */
class ResType {
public:
    /** A node under `parent`, or a root when it is null. */
    explicit ResType(const ResType* parent) : m_Parent(parent) {}

    /** Whether this is `type` or a class derived from it. */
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

/** The node of the base class of T: every resource class derives from Res, the root. */
template <class T>
struct ResParent {
    static const ResType* get();
};
template <>
struct ResParent<Res> {
    static const ResType* get() { return nullptr; }
};

/** The node of T's class, made the first time it is asked for. */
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

/**
 * A resource: a file the world uses, with the count of its users. It is kept in one of the lists of
 * wld::res::Manager and in a slot of its pool. A slot has 64 bytes more than a Res, for the members of the
 * derived classes.
 */
class Res : public nn::util::IntrusiveListBaseNode<Res>, public HandlePtr {
public:
    /** A resource without a file and without users. */
    Res() : HandlePtr(HANDLE_TYPE_WORLD), m_RefCount(0), m_Name(), m_Category(0) {}

    /** The node of the object's class. */
    virtual const ResType* getType() const = 0;
    /** Queues the file for loading and returns at once. */
    virtual void load(const char* path) = 0;
    /** Loads the file before it returns. */
    virtual void loadNow(const char* path) = 0;
    /** Lets go of the file. */
    virtual void unload() = 0;
    /** Whether the file has been loaded. */
    virtual bool isLoaded() const = 0;

    // The handles in use: the manager frees the resource when the last one is released.
    u32 m_RefCount;  // 0x20
    u8 pad_24[0xa4 - 0x24];
    /** The path it was loaded from; the manager finds a resource by it. */
    char m_Name[0x80];  // 0xa4
    // The manager's list that holds it; 0 for the list current when it is released.
    u32 m_Category;  // 0x124
};
static_assert(sizeof(Res) == 0x128, "wld::res::Res layout");

/** A data module (contents:/data/...elf) of the world. */
class ResElf : public Res {
public:
    ResElf() : m_File(nullptr) {}

    ~ResElf() override;

    const ResType* getType() const override;
    // FAKE: noinline: the game calls the two, where the compiler would copy them into the callers.
    __attribute__((noinline)) void load(const char* path) override;
    __attribute__((noinline)) void loadNow(const char* path) override;
    void unload() override;
    bool isLoaded() const override;

    /** The module's exported object named `name`. */
    void* getSymbol(const char* name) const { return m_File->getSymbol(name); }

    fs::ElfFile* m_File;  // 0x128
};
static_assert(sizeof(ResElf) == 0x130, "ResElf layout");
static_assert(offsetof(ResElf, m_File) == 0x128, "ResElf layout");

/** Names a resource; it is empty once the resource is gone. It does not count as a user. */
class ResHandle : public Handle<Res> {
public:
    /** Names nothing. */
    // FAKE: the constructors are defined in src/wld/manager.cpp, where the game has the class's vtable.
    ResHandle();
    /** Leaves the fields to the caller. */
    // FAKE: for BTLUNIT's constructor, which stores the fields itself.
    explicit ResHandle(NoInit fields);
    /** Names `res`. */
    explicit ResHandle(Res* res);
    /** Names `res`, for a resource that was already loaded. */
    // FAKE: the tag chooses a copy of HandleBase::set that gives the game's code where a resource was already
    // loaded.
    ResHandle(Res* res, util::Handle<Res>::DeferredTag tag);
    /** Names what `other` names. */
    ResHandle(const ResHandle& other);
    // FAKE: defined in src/wld/manager.cpp for the same reason as the constructors.
    ~ResHandle() override;

    /** The resource as a T, or null when the handle names none or another kind of resource. */
    template <class T>
    T* getAs() const;
};

// Kept (possibly original): the type nodes are instantiated in src/wld/res/manager.cpp only, where the game has
// them.
extern template const ResType* GetResType<ResElf>();

}  // namespace res
}  // namespace wld
