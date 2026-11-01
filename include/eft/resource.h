#pragma once

// The effect resource files the manager has loaded (the object at eft::Manager + 0x70). The class
// has no RTTI; its name and member names are invented (NAME_PROVENANCE.md).

#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace fs {
class File;
}

namespace eft {

class Manager;

// One loaded resource file (by index in the effect data).
struct Resource : public nn::util::IntrusiveListBaseNode<Resource> {
    s32 m_Index;          // 0x10
    u8 pad_14[0x18 - 0x14];
    fs::File* m_Files[2];  // 0x18
    u8 pad_28[0x29 - 0x28];
    // Set once no effect needs the file; the next request releases it.
    bool m_IsReleasable;  // 0x29
};

typedef nn::util::IntrusiveList<Resource, nn::util::IntrusiveListBaseNodeTraits<Resource> >
    ResourceList;

class ResourceManager {
public:
    // Makes resource `index` loaded and kept, and releases the releasable others (0x7100932f70).
    void request(s32 index);

    // The loaded resource `index`, or null.
    Resource* find(s32 index) {
        for (Resource& resource : m_Resources) {
            if (resource.m_Index == index) {
                return &resource;
            }
        }
        return nullptr;
    }

    Manager* m_Manager;          // 0x00
    ResourceList m_Resources;    // 0x08
};

}  // namespace eft
