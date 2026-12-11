#pragma once

// snd::Group: loads the sound data in groups (class name from RTTI). Requests go into a queue
// that the back end's load thread works through (Update): loading one item, loading a group file
// ("<group directory><name>.bfgrp.bin") and the items it lists, and pushing or popping a level of
// the sound heap. Each pushed level remembers the heap's state and the group files loaded into
// it, so popping back to a level frees them. The manager makes the only one.

#include <list>

#include "snd/fnd/mutex.h"
#include "snd/fnd/unique_ptr.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Manager;

class Group {
public:
    // The most group files one level holds, and the most levels.
    static const s32 FILE_COUNT = 32;
    static const s32 LEVEL_COUNT = 8;
    static const s32 NAME_LENGTH = 0x84;
    static const s32 COMMAND_NAME_LENGTH = 0x81;

    // What a request does.
    enum CommandType {
        COMMAND_LOAD_ITEM = 0,
        COMMAND_LOAD_GROUP = 1,
        COMMAND_PUSH = 2,
        COMMAND_POP = 3,
    };

    // An aggregate: `new Command()` zeroes the whole object (its padding too) before the
    // member initializers run.
    struct Command {
        s32 type = COMMAND_LOAD_ITEM;
        // The item and its archive (COMMAND_LOAD_ITEM).
        s32 id = -1;
        s32 archive = 0;
        // Updates to skip before it runs.
        s32 wait = 0;
        // The group file (COMMAND_LOAD_GROUP) or the level (COMMAND_PUSH, COMMAND_POP): 128
        // characters, then the terminator byte, which only the value-initialisation clears;
        // LoadItem, PushLevel and PopLevel store it again (main's `strb wzr` at +0x90),
        // LoadGroup does not.
        char name[COMMAND_NAME_LENGTH - 1] = {};
        char nameEnd;
    };

    // The items of a group file, as the back end hands its data back: where each starts in the
    // data and its size.
    struct GroupData {
        struct Item {
            s32 offset;
            s32 size;
        };
        s32 count;
        Item items[1];
    };

    // A pushed level of the sound heap.
    struct Level {
        Level() : heapLevel(0), loadFlags(), name(), data(), sizes(), fileCount(0) {}

        s32 heapLevel;
        u32 loadFlags[FILE_COUNT];
        char name[NAME_LENGTH];
        Handle files[FILE_COUNT];
        GroupData* data[FILE_COUNT];
        size_t sizes[FILE_COUNT];
        s32 fileCount;
    };

    // (0x710002b60c)
    explicit Group(Manager* owner);
    // (0x710002b840, 0x710002b9dc)
    virtual ~Group();

    // Makes the group loader (0x710002baa8).
    static Group* Create(Manager* owner);
    // (0x710002bafc, 0x710002bb20)
    void Initialize();
    void Finalize();
    // Drops the requests not run yet (0x710002b900).
    void Clear();
    // Runs the queued requests (0x710002bb24); whether none are left (0x710002c040).
    void Update();
    bool IsDone();
    // Queues a push of the level `name` unless it is pushed (0x710002c0c4, 0x710002c0c8), and a
    // pop back to it if it is (0x710002c1e0, 0x710002c1e4).
    void Push(const char* name);
    void PushLevel(const char* name);
    void Pop(const char* name);
    void PopLevel(const char* name);
    // Queues the loading of the item `name` unless it is loaded (0x710002c314), and of the group
    // file `name` (0x710002c434).
    void LoadItem(const char* name);
    void LoadGroup(const char* name);

    // The group loader (0x71024d4208).
    static __attribute__((visibility("hidden"))) Group* s_Instance;

    Level m_Levels[LEVEL_COUNT];
    Manager* m_Owner;
    s32 m_LevelCount;
    bool m_Initialized;
    std::list<fnd::UniquePtr<Command>> m_Commands;
    fnd::Mutex m_Mutex;
    bool m_Updating;
};

}  // namespace snd
