#pragma once

// snd::Archive: the sound archives the library has open (class name from RTTI). It keeps two
// groups, each a main sound archive and up to eight additional archives added into it; a file
// of the snd::FileManager holds each additional archive's data until the back end has taken it.
// The manager makes the one instance (Create), opens archives through Open and calls Update once
// a frame. Only the parts decompiled so far are declared.

#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Manager;

class Archive {
public:
    // The archives of a group: the main one and the additional ones.
    static const s32 GROUP_COUNT = 2;
    static const s32 ENTRY_COUNT = 9;

    struct Entry {
        enum State {
            STATE_NONE,
            // An additional archive whose file is still loading.
            STATE_LOADING,
            STATE_OPEN,
        };

        Entry() : m_Name(), m_Path(), m_File(), m_State(STATE_NONE) {}

        char m_Name[0x40];
        char m_Path[0x100];
        // The file of an additional archive (a snd::target::File).
        Handle m_File;
        State m_State;
    };

    struct Group {
        // The main archive; the rest are added into it.
        Entry& GetMain() { return m_Entries[0]; }

        Entry m_Entries[ENTRY_COUNT];
    };

    explicit Archive(Manager* manager) : m_Manager(manager), m_Initialized(false) {}
    // Finalizes if initialized (0x710003d0b4).
    virtual ~Archive();

    // Makes the instance in the sound library's memory (0x710003d138).
    static Archive* Create(Manager* manager);
    // (0x710003d374, 0x710003d394)
    void Initialize();
    // Closes every archive.
    void Finalize();
    // Hands the loaded additional archives to the back end (0x710003d780, 0x710003d7ac).
    void Update();
    void UpdateGroup(Group& group);
    // Opens the sound archive at `path` as `name` ("noname" for null) in a free group
    // (0x710003dba8).
    void Open(const char* name, const char* path, bool add);

    // The instance (0x71024f4880).
    // Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
    static __attribute__((visibility("hidden"))) Archive* s_Instance;

    Group m_Groups[GROUP_COUNT];
    Manager* m_Manager;
    bool m_Initialized;

private:
    // The additional archive `name` of the open group whose main archive is `archive`, or null.
    Entry* FindAdditional(Group& group, const char* name);
};

}  // namespace snd
