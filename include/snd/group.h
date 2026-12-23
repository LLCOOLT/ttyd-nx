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
    static const s32 NAME_LENGTH = 0x80;
    static const s32 COMMAND_NAME_LENGTH = 0x81;

    /** What a request does. */
    enum CommandType {
        COMMAND_LOAD_ITEM = 0,
        COMMAND_LOAD_GROUP = 1,
        COMMAND_PUSH = 2,
        COMMAND_POP = 3,
    };

    /**
     * An aggregate: `new Command()` zeroes the whole object (its padding too) before the
     * member initializers run.
     */
    struct Command {
        s32 type = COMMAND_LOAD_ITEM;
        // The item and its archive (COMMAND_LOAD_ITEM).
        s32 id = -1;
        s32 archive = 0;
        // Updates to skip before it runs.
        s32 wait = 0;
        /**
         * The group file (COMMAND_LOAD_GROUP) or the level (COMMAND_PUSH, COMMAND_POP): 128
         * characters, then the terminator byte, which only the value-initialisation clears;
         * LoadItem, PushLevel and PopLevel store it again, LoadGroup does not.
         */
        char name[COMMAND_NAME_LENGTH - 1] = {};
        char nameEnd;
    };

    /**
     * The items of a group file, as the back end hands its data back: where each starts in the
     * data and its size.
     */
    struct GroupData {
        struct Item {
            s32 offset;
            s32 size;
        };
        s32 count;
        Item items[1];
    };

    /** A pushed level of the sound heap. */
    struct Level {
        // FAKE: the volatile stores keep the clears of heapLevel, loadFlags and fileCount apart from
        // those of their neighbours; always_inline keeps the constructor in its callers.
        struct VolatileZero {
            __attribute__((always_inline)) VolatileZero(s32& x) { *reinterpret_cast<volatile s32*>(&x) = 0; }
        };
        struct Zero256 {
            __attribute__((always_inline)) Zero256(void* p) {
                typedef u64 __attribute__((aligned(4))) u64_a4;
                volatile u64_a4* dst = reinterpret_cast<volatile u64_a4*>(p);
                for (s32 i = 0; i < 32; i++) {
                    dst[i] = 0;
                }
            }
        };
        // FAKE: always_inline: keeps Level() inlined in Group::Group and Group::Create.
        __attribute__((always_inline))
        Level() : heapLevelInit(heapLevel), zero256(loadFlags), data(), sizes(), fileCountInit(fileCount) {}

        s32 heapLevel;
        [[no_unique_address]] VolatileZero heapLevelInit;
        u32 loadFlags[FILE_COUNT];
        [[no_unique_address]] Zero256 zero256;
        char name[NAME_LENGTH];
        Handle files[FILE_COUNT];
        GroupData* data[FILE_COUNT];
        size_t sizes[FILE_COUNT];
        s32 fileCount;
        [[no_unique_address]] VolatileZero fileCountInit;
    };

    explicit Group(Manager* owner);
    virtual ~Group();

    /** Makes the group loader. */
    static Group* Create(Manager* owner);
    void Initialize();
    void Finalize();
    /** Drops the requests not run yet. */
    void Clear();
    /** Runs the queued requests; whether none are left. */
    void Update();
    bool IsDone();
    /** Queues a push of the level `name` unless it is pushed, and a pop back to it if it is. */
    void Push(const char* name);
    void PushLevel(const char* name);
    void Pop(const char* name);
    void PopLevel(const char* name);
    /** Queues the loading of the item `name` unless it is loaded, and of the group file `name`. */
    void LoadItem(const char* name);
    void LoadGroup(const char* name);

    // The group loader.
    // Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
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
