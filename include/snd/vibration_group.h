#pragma once

// snd::VibrationGroup: the vibration groups (class name from RTTI). A group is a set of
// "<name>.bnvib.group.bin" files from the proxy's vibration directory; once a file has loaded,
// each vibration it packs (a table of offsets and sizes at its start, each vibration's name in the
// 0x40 bytes before its data) gets an entry the vibration voices find by name. There is one,
// made at start-up (Create).

#include <cstring>

#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Manager;
struct VibrationFile;

class VibrationGroup {
public:
    static const s32 GROUP_COUNT = 8;
    static const s32 GROUP_FILE_COUNT = 32;
    static const s32 VIBRATION_COUNT = 0x400;
    // The length of the name before a packed vibration's data.
    static const s32 VIBRATION_NAME_SIZE = 0x40;

    /** Where a group's file is. */
    enum FileState {
        FILE_STATE_NONE,
        FILE_STATE_LOADING,
        FILE_STATE_READY,
    };

    struct Group {
        // FAKE: the assumes keep the clears of the name and the states apart from the zero stores next to
        // them; no code.
        Group() {
            std::memset(name, 0, sizeof(name));
            __builtin_assume(states[0] == FILE_STATE_NONE);
            for (s32 i = 0; i < GROUP_FILE_COUNT; i++) {
                files[i].clear();
            }
            std::memset(states, 0, sizeof(states));
            // FAKE: as above; no code.
            __builtin_assume(fileCount == 0);
            fileCount = 0;
        }

        char name[0x40];
        Handle files[GROUP_FILE_COUNT];
        FileState states[GROUP_FILE_COUNT];
        s32 fileCount;
    };

    /** A vibration of a loaded file: the file, its data and size, and its name. */
    struct Vibration {
        Vibration() : data(nullptr), size(0), name(nullptr) {}

        Handle file;
        const VibrationFile* data;
        s32 size;
        const char* name;
    };

    explicit VibrationGroup(Manager* owner);
    virtual ~VibrationGroup();

    /** Makes the instance. */
    static VibrationGroup* Create(Manager* owner);
    /** Starts with no group. */
    void Initialize();
    /** Releases the files of the group called `name`. */
    void Unload(const char* name);
    /**
     * Whether every file has loaded, listing the vibrations of the newly loaded ones; the same for
     * the update.
     */
    bool IsLoaded();
    bool Update();
    /** Makes an empty group called `name`, unless there is one. */
    void AddGroup(const char* name);
    void LoadFile(const char* name);
    /** The data and size of the vibration called `name`. */
    bool FindVibration(const char* name, const VibrationFile** data, s32* size);

    Group m_Groups[GROUP_COUNT];
    Vibration m_Vibrations[VIBRATION_COUNT];
    Manager* m_Owner;
    s32 m_GroupCount;
    bool m_Initialized;
};

// The instance.
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) VibrationGroup* g_VibrationGroup;

}  // namespace snd
