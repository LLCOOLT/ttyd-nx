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
    const ResType* m_Parent;
};

// A resource, kept in one of the resource manager's lists (its node at 0x10) and in a slot of its
// pool (wld::res::Manager). The pool's slots have room for 64 more bytes, for the members of the
// derived classes (RTTI util::FastAllocLite<wld::res::Res, 64u>).
class Res : public HandlePtr, public nn::util::IntrusiveListBaseNode<Res> {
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
    void load(const char* path) override;
    void loadNow(const char* path) override;
    void unload() override;
    bool isLoaded() const override;

    // The module's exported object named `name`.
    void* getSymbol(const char* name) const { return m_File->getSymbol(name); }

    fs::ElfFile* m_File;  // 0x128
};

class ResHandle : public Handle<Res> {
public:
    ResHandle() {}
    explicit ResHandle(Res* res) : Handle<Res>(res) {}
    // FAKE: out of line (src/wld/manager.cpp) so that the vtable is emitted there, where main
    // has it with the handle's deleting destructor (0x71002f2dac); the resource manager reaches
    // it through the GOT.
    ~ResHandle() override;

    // The resource as a T, or null when the handle names none or another kind of resource. Out
    // of line, one copy per resource class (ResElf's is 0x71003fb6f8).
    template <class T>
    T* getAs() const;
};

}  // namespace res
}  // namespace wld
