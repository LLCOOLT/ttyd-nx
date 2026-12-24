#pragma once

// save::data::Pouch (RTTI name, from the std::bind of its members): the save files of the pouch
// (pouch::PouchData), one per slot ("<base>_<slot>.bin" on the save mount). Its file work runs
// on the save thread (save::Storage::post). Member and field names are invented
// (docs/NAME_PROVENANCE.md). Each public function sets the paths and posts a "...Task" function, which does the work;
// all but save, revert and revertTemp work on the file alone, not on the pouch.

#include <string>

#include "types.h"

namespace save {
namespace data {

class Pouch {
public:
    // The size of a slot's file buffer.
    static const size_t BUFFER_SIZE = 0x100000;
    // The slot kept in memory only (m_TempBuffer), and the one that means "the current slot".
    static const s32 SLOT_TEMP = 4;
    static const s32 SLOT_CURRENT = 5;

    /** Both buffers cleared, everything else 0. */
    Pouch() : m_CheckSlot(0) {
        m_Buffer = new u8[BUFFER_SIZE]();
        m_TempBuffer = new u8[BUFFER_SIZE]();
        m_IsLoaded = false;
        m_HasTemp = false;
        m_IsMissing = false;
        m_Slot = 0;
        m_RemoveSlot = 0;
        m_WriteSlot = 0;
    }

    /**
     * Writes the pouch to slot `slot` (SLOT_CURRENT: m_Slot, SLOT_TEMP: only into memory) with the time of the save,
     * and updates the settings that follow the progress; writeTask does the writing.
     */
    const char* save(s32 slot, const char* path);
    void writeTask();
    /** Reads the pouch back from m_Buffer, the last slot read. */
    void revert();
    /** Reads the pouch back from m_TempBuffer when it holds one. */
    void revertTemp();
    /** Takes the slot from the base path's "_<digit>" suffix. */
    void initSlot();
    /**
     * Reads slot `slot`'s file (SLOT_CURRENT: m_Slot, which `slot` becomes otherwise) into m_Buffer
     * on the save thread; readTask does it.
     */
    const char* read(s32 slot, const char* path);
    void readTask();
    /**
     * Deletes slot `slot`'s file and its backups `path` names (null: the base path), on the save
     * thread; removeTask does it.
     */
    const char* remove(s32 slot, const char* path);
    void removeTask();
    /**
     * Copies slot `fromSlot`'s file to slot `slot` (SLOT_CURRENT: m_Slot, which `slot` becomes
     * otherwise) on the save thread; copyTask does it.
     */
    const char* copy(s32 slot, s32 fromSlot);
    void copyTask();
    /**
     * Checks on the save thread that slot `slot` (SLOT_CURRENT: m_Slot) has a file; checkTask does
     * it and sets m_IsMissing when it has not.
     */
    const char* check(s32 slot, const char* path);
    void checkTask();

    u8* m_Buffer;       // 0x00
    u8* m_TempBuffer;   // 0x08: SLOT_TEMP's data
    bool m_IsLoaded;    // 0x10: m_Buffer holds a slot's file
    bool m_HasTemp;     // 0x11: m_TempBuffer holds data
    bool m_IsMissing;   // 0x12: the last read found no file or a damaged one
    u8 pad_13;
    s32 m_Slot;         // 0x14: the current slot
    s32 m_RemoveSlot;   // 0x18: what removeTask deletes
    s32 m_WriteSlot;    // 0x1c: what writeTask writes
    s32 m_CheckSlot;    // 0x20: what checkTask looks for
};
static_assert(sizeof(Pouch) == 0x28, "Pouch layout");
static_assert(offsetof(Pouch, m_CheckSlot) == 0x20, "Pouch layout");

}  // namespace data
}  // namespace save
