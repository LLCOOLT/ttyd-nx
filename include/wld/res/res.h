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

class Res : public HandlePtr, public nn::util::IntrusiveListBaseNode<Res> {
public:
    // Slot 2: the node of the object's class.
    virtual const ResType* getType() const = 0;
};

// A data module (contents:/data/...elf) of the world.
class ResElf : public Res {
public:
    const ResType* getType() const override;  // 0x71003fb1a0

    // The module's exported object named `name`.
    void* getSymbol(const char* name) const { return m_File->getSymbol(name); }

    u8 pad_20[0x128 - 0x20];
    fs::ElfFile* m_File;  // 0x128
};

class ResHandle : public Handle<Res> {
public:
    // The resource as a T, or null when the handle names none or another kind of resource. Out
    // of line, one copy per resource class (ResElf's is 0x71003fb6f8).
    template <class T>
    T* getAs() const;
};

}  // namespace res
}  // namespace wld
