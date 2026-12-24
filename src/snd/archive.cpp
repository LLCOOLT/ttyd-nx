#include "snd/archive.h"

#include <string.h>

#include <new>

#include "snd/file_manager.h"
#include "snd/manager.h"
#include "snd/name.h"
#include "snd/proxy.h"
#include "snd/snd.h"
#include "snd/target/base.h"
#include "snd/target/file.h"

namespace snd {

Archive* Archive::s_Instance;

/** Closes the archives. */
Archive::~Archive() {
    if (m_Initialized) {
        Finalize();
        m_Initialized = false;
    }
}

/** Makes the instance in the sound library's memory. */
Archive* Archive::Create(Manager* manager) {
    Archive* archive = new (snd::Alloc(sizeof(Archive), ALLOC_ALIGNMENT)) Archive(manager);
    s_Instance = archive;
    return archive;
}

/** Marks the archives as set up, once. */
void Archive::Initialize() {
    if (m_Initialized) {
        return;
    }
    m_Initialized = true;
}

/** The additional archive called `name` in a group, null when it is not there. */
Archive::Entry* Archive::FindAdditional(Group& group, const char* name) {
    for (s32 i = 1; i < ENTRY_COUNT; i++) {
        Entry& entry = group.m_Entries[i];
        if (entry.m_State != Entry::STATE_NONE && strcmp(entry.m_Name, name) == 0) {
            return &entry;
        }
    }
    return nullptr;
}

/** Closes every archive. */
void Archive::Finalize() {
    for (s32 index = 0; index < GROUP_COUNT; index++) {
        Group& group = m_Groups[index];
        const char* name = group.GetMain().m_Name;
        if (group.GetMain().m_State == Entry::STATE_OPEN) {
            for (s32 i = 1; i < ENTRY_COUNT; i++) {
                Entry& entry = group.m_Entries[i];
                if (entry.m_State != Entry::STATE_OPEN) {
                    continue;
                }
                // The group the additional archive went into: the first open group with the same
                // main archive name.
                Group* owner = nullptr;
                if (m_Groups[0].GetMain().m_State != Entry::STATE_NONE &&
                    (index == 0 || strcmp(m_Groups[0].GetMain().m_Name, name) == 0)) {
                    owner = &m_Groups[0];
                } else if (m_Groups[1].GetMain().m_State != Entry::STATE_NONE &&
                           (index == 1 || strcmp(m_Groups[1].GetMain().m_Name, name) == 0)) {
                    owner = &m_Groups[1];
                }
                if (owner == nullptr) {
                    g_Proxy->PrintError("#SoundLibrary error : Can't open SoundArchive [%s]\n",
                                        name);
                } else {
                    Entry* added = FindAdditional(*owner, entry.m_Name);
                    if (added == nullptr) {
                        g_Proxy->PrintError(
                            "#SoundLibrary error : Can't open AdditionalSoundArchive into [%s]\n",
                            name);
                    } else {
                        m_Manager->RemoveAddonArchive(owner->GetMain().m_Name, added->m_Name);
                        m_Manager->m_FileManager->CloseFile(added->m_File.Get<target::File>());
                        added->m_File.Invalidate();
                        added->m_State = Entry::STATE_NONE;
                    }
                }
                g_Target->Sleep(16);
            }
            m_Manager->RemoveArchive(name);
        }
        group.GetMain().m_State = Entry::STATE_NONE;
    }
}

/** Hands the loaded additional archives to the back end. */
void Archive::Update() {
    UpdateGroup(m_Groups[0]);
    UpdateGroup(m_Groups[1]);
}

/**
 * Hands the additional archives of `group` that have loaded to the back end, once its main archive
 * is open.
 */
void Archive::UpdateGroup(Group& group) {
    if (group.GetMain().m_State != Entry::STATE_OPEN) {
        return;
    }
    for (s32 i = 1; i < ENTRY_COUNT; i++) {
        Entry& entry = group.m_Entries[i];
        if (entry.m_State != Entry::STATE_LOADING) {
            continue;
        }
        target::File* file = entry.m_File.Get<target::File>();
        if (file->IsLoaded()) {
            m_Manager->AddAddonArchive(group.GetMain().m_Name,
                                            entry.m_File.Get<target::File>()->GetData(),
                                            entry.m_File.Get<target::File>()->GetSize(),
                                            entry.m_Name);
            entry.m_State = Entry::STATE_OPEN;
        }
    }
}

/** Opens the sound archive at `path` as `name` ("noname" for null) in a free group. */
void Archive::Open(const char* name, const char* path, bool add) {
    s32 index;
    if (m_Groups[0].GetMain().m_State == Entry::STATE_NONE) {
        index = 0;
    } else if (m_Groups[1].GetMain().m_State == Entry::STATE_NONE) {
        index = 1;
    } else {
        g_Proxy->PrintError("#SoundLibrary error : Can't open sound archive\n");
        return;
    }
    if (name == nullptr) {
        name = "noname";
    }
    Entry& entry = m_Groups[index].GetMain();
    strcpy(entry.m_Name, name);
    strcpy(entry.m_Path, path);
    entry.m_File.clear();
    entry.m_State = Entry::STATE_OPEN;
    m_Manager->AddArchive(path, name, add);
}

}  // namespace snd
