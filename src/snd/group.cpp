#include "snd/group.h"

#include <new>
#include <string.h>

#include "fake.h"
#include "snd/file_manager.h"
#include "snd/manager.h"
#include "snd/name.h"
#include "snd/proxy.h"
#include "snd/target/base.h"
#include "snd/target/base_nx.h"
#include "snd/target/file.h"

namespace snd {

Group* Group::s_Instance;

// 0x710002b60c
Group::Group(Manager* owner) : m_Owner(owner), m_LevelCount(0), m_Initialized(false), m_Updating(false) {}

// 0x710002b840
Group::~Group() {
    Clear();
}

// 0x710002b900
void Group::Clear() {
    if (!m_Initialized) {
        return;
    }
    m_Mutex.Lock();
    while (m_Commands.size() != 0) {
        m_Commands.front().reset(nullptr);
        m_Commands.pop_front();
    }
    m_Mutex.Unlock();
    m_Initialized = false;
}

// 0x710002baa8
Group* Group::Create(Manager* owner) {
    s_Instance = new (Alloc(sizeof(Group), ALLOC_ALIGNMENT)) Group(owner);
    return s_Instance;
}

// 0x710002bafc
void Group::Initialize() {
    if (m_Initialized) {
        return;
    }
    m_LevelCount = 0;
    m_Initialized = true;
}

// Has nothing to take down.
// 0x710002bb20
void Group::Finalize() {}

// 0x710002bb24
void Group::Update() {
    if (m_Updating) {
        return;
    }
    m_Updating = true;
    if (m_Mutex.TryLock()) {
        while (m_Commands.size() != 0) {
            Command* command = m_Commands.front().get();
            if (command->wait != 0) {
                command->wait--;
                continue;
            }
            switch (command->type) {
            case COMMAND_LOAD_ITEM:
                m_Owner->m_Mutex.Lock();
                target::g_Target->LoadData(command->id, command->archive);
                m_Owner->m_Mutex.Unlock();
                break;
            case COMMAND_LOAD_GROUP: {
                Level& level = m_Levels[m_LevelCount - 1];
                s32 index = level.fileCount;
                char path[0x80];
                Sprintf(path, sizeof(path), "%s%s.bfgrp.bin", g_Proxy->GetGroupDirectory(), command->name);
                Handle opened = m_Owner->m_FileManager->OpenFile(path, 0x20);
                Handle& file = level.files[index];
                file = opened;
                file.Get<target::File>()->Load();
                m_Mutex.Unlock();
                while (!file.Get<target::File>()->IsLoaded()) {
                    target::g_Target->Sleep(1);
                }
                m_Mutex.Lock();
                if (file.Get<target::File>()->GetSize() > 0x400) {
                    level.sizes[index] = static_cast<u32>(file.Get<target::File>()->GetSize());
                    level.data[index] = static_cast<GroupData*>(target::g_Target->AllocDataBuffer(
                        file.Get<target::File>()->GetData(), level.sizes[index], 0));
                    level.loadFlags[index] = 0;
                    GroupData* data = level.data[index];
                    s32 count = data->count;
                    const GroupData::Item* item = data->items;
                    for (s32 i = 0; i < count; i++, item++) {
                        s32 offset = item->offset;
                        s32 size = item->size;
                        m_Owner->m_Mutex.Lock();
                        // FIXME: slot 25 takes (data, size, archive) here; Base declares it
                        // (s32* id, void* heap, s32 archive).
                        target::g_Target->LoadDataTo(reinterpret_cast<s32*>(reinterpret_cast<u8*>(data) + offset),
                                                     reinterpret_cast<void*>(static_cast<intptr_t>(size)),
                                                     level.loadFlags[index]);
                        m_Owner->m_Mutex.Unlock();
                    }
                } else {
                    level.sizes[index] = 0;
                    level.data[index] = nullptr;
                }
                m_Owner->m_FileManager->CloseFile(file);
                file.clear();
                level.fileCount = index + 1;
                break;
            }
            case COMMAND_PUSH:
                m_Owner->m_Mutex.Lock();
                m_Levels[m_LevelCount].heapLevel = target::g_Target->GetHeapLevel();
                m_Owner->m_Mutex.Unlock();
                strcpy(m_Levels[m_LevelCount].name, command->name);
                m_LevelCount++;
                break;
            case COMMAND_POP: {
                Level* level;
                s32 count;
                while (true) {
                    level = &m_Levels[m_LevelCount - 1];
                    // Frees one group file per update, so a pop takes several.
                    for (s32 i = 0; i < level->fileCount; i++) {
                        if (level->data[i] != nullptr) {
                            m_Owner->m_Mutex.Lock();
                            // FIXME: slot 26 takes (data, size, archive) here; Base declares
                            // it (void* heap, void* data, s32 archive).
                            target::g_Target->LoadDataTo(static_cast<void*>(level->data[i]),
                                                         reinterpret_cast<void*>(static_cast<intptr_t>(level->sizes[i])), 0);
                            target::g_Target->FreeDataBuffer(level->data[i]);
                            m_Owner->m_Mutex.Unlock();
                            level->data[i] = nullptr;
                            goto done;
                        }
                    }
                    level->fileCount = 0;
                    if (level->heapLevel >= 0) {
                        m_Owner->m_Mutex.Lock();
                        target::g_Target->LoadHeapLevel(level->heapLevel);
                        m_Owner->m_Mutex.Unlock();
                        count = m_LevelCount - 1;
                        // FAKE: main schedules the store and the compare apart from the count, in both arms.
                        FAKE_NEW_BLOCK();
                        m_LevelCount = count;
                        if (strcmp(level->name, command->name) == 0) {
                            break;
                        }
                    } else {
                        count = m_LevelCount - 1;
                        // FAKE: what follows stays a block of its own.
                        FAKE_NEW_BLOCK();
                        m_LevelCount = count;
                        s32 difference = strcmp(level->name, command->name);
                        // FAKE: keeps this arm from being merged with the other one.
                        FAKE_VALUE(difference);
                        if (difference == 0) {
                            break;
                        }
                    }
                }
                break;
            }
            }
            m_Commands.front().reset(nullptr);
            m_Commands.pop_front();
        }
    done:
        m_Mutex.Unlock();
    }
    m_Updating = false;
}

// 0x710002c040
bool Group::IsDone() {
    bool done = true;
    if (!static_cast<target::BaseNX*>(target::g_Target)->m_Finalized) {
        if (m_Mutex.TryLock()) {
            done = m_Commands.size() == 0;
            m_Mutex.Unlock();
        } else {
            done = false;
        }
    }
    return done;
}

// 0x710002c0c4
void Group::Push(const char* name) {
    PushLevel(name);
}

// 0x710002c0c8
void Group::PushLevel(const char* name) {
    m_Mutex.Lock();
    for (s32 i = 0; i < m_LevelCount; i++) {
        if (strcmp(m_Levels[i].name, name) == 0) {
            m_Mutex.Unlock();
            return;
        }
    }
    m_Mutex.Unlock();
    Command* command = new (Alloc(sizeof(Command), ALLOC_ALIGNMENT)) Command();
    command->nameEnd = '\0';
    command->type = COMMAND_PUSH;
    strcpy(command->name, name);
    m_Mutex.Lock();
    m_Commands.emplace_back(command);
    m_Mutex.Unlock();
}

// 0x710002c1e0
void Group::Pop(const char* name) {
    PopLevel(name);
}

// 0x710002c1e4
void Group::PopLevel(const char* name) {
    m_Mutex.Lock();
    for (s32 i = 0; i < m_LevelCount; i++) {
        if (strcmp(m_Levels[i].name, name) == 0) {
            m_Mutex.Unlock();
            Command* command = new (Alloc(sizeof(Command), ALLOC_ALIGNMENT)) Command();
            command->nameEnd = '\0';
            command->type = COMMAND_POP;
            strcpy(command->name, name);
            m_Mutex.Lock();
            m_Commands.emplace_back(command);
            m_Mutex.Unlock();
            return;
        }
    }
    m_Mutex.Unlock();
}

// 0x710002c314
void Group::LoadItem(const char* name) {
    s32 archive;
    void* data;
    s32 id = target::g_Target->GetItemIdArchive(name, &archive, &data);
    if (data != nullptr || id == -1) {
        return;
    }
    s32 arc = archive;
    Command* command = new (Alloc(sizeof(Command), ALLOC_ALIGNMENT)) Command();
    command->type = COMMAND_LOAD_ITEM;
    command->id = id;
    command->archive = arc;
    command->nameEnd = '\0';
    m_Mutex.Lock();
    m_Commands.emplace_back(command);
    m_Mutex.Unlock();
}

// 0x710002c434
void Group::LoadGroup(const char* name) {
    Command* command = new (Alloc(sizeof(Command), ALLOC_ALIGNMENT)) Command();
    command->type = COMMAND_LOAD_GROUP;
    strcpy(command->name, name);
    m_Mutex.Lock();
    m_Commands.emplace_back(command);
    m_Mutex.Unlock();
}

}  // namespace snd
