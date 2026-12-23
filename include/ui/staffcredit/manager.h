#pragma once

// The staff credits (RTTI ui::staffcredit::Manager, a process named "StaffCreditsMgr"; its code
// is the unit at 0x71008bad0c). The script reads the credit being shown through it. Only the
// members the natives use are mapped.

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "math/vector.h"
#include "sys/proc/proc.h"
#include "types.h"

namespace ui {
namespace staffcredit {

// One entry of the credits (0x58 bytes).
struct Credit {
    f32 startTime;
    s32 type;
    std::string label;
    s32 location;
    f32 speed;
    // Where the entry moves (2D); startFrame and appearRate are read from the same place.
    math::Vec2 start;
    math::Vec2 end;
    f32 lifeTime;
    f32 rotZ;
    f32 scale;
    // The scale in region 1's layout.
    f32 scaleRegion1;
    f32 baseX;
    s32 align;
    s32 moveType;
    s32 animeChannel;
};
static_assert(sizeof(Credit) == 0x58, "Credit layout");

class Manager : public sys::proc::Proc {
public:
    // The name the manager runs under.
    static constexpr const char* NAME = "StaffCreditsMgr";

    // The type of the entry that ends the credits (added last by the constructor and reload).
    static const s32 CREDIT_END = 11;

    Manager();            // 0x71008bae0c
    ~Manager() override;  // 0x71008baf94
    bool exec() override;  // 0x71008bb358

    // Rebuilds the credits from the start (0x71008bb394); shows or hides them (0x71008bb204).
    void reload();
    void setCreditVisible(bool visible);
    // Reads the credits of the region from data_staffcredit_Staff.tsv (0x71008bb468).
    void load();
    // Adds an entry of `type` at the load time; `scale`, `scaleRegion1` and `baseX` go to the
    // entry, `channel` to its anime channel (0x71008bc7ac).
    void addCredit(s32 type, const char* label, f32 scale, u32 channel, f32 scaleRegion1, f32 baseX);
    // Moves the load time on by `frames`, closing a pair of names left open (0x71008bcc00).
    void advance(f32 frames);
    // Puts `credit` before the first entry that starts at or after it (0x71008bcc50).
    void insert(const Credit& credit);

    bool m_Loaded;  // 0x58 (Create waits until it is set)
    u8 pad_59[0x5c - 0x59];
    s32 m_Phase;  // 0x5c: 1 ended, 2 running (Begin, End), 3 and 4 while Next advances
    f32 m_PlayTime;  // 0x60 (SetPlayTimeFrame)
    s32 m_CurrentId;
    f32 m_LoadTime;    // 0x68: the start of the next entry while loading
    s32 m_PairCount;   // 0x6c: the names of a TWOPERSONS pair added so far (0 or 1)
    s32 m_LastPairCount;  // 0x70: m_PairCount after the last entry
    s32 m_Region;
    Credit* m_Current;
    std::vector<Credit> m_Credits;
    f32 m_ScrollSpeed;
    // The settings line: the heights between entries of each kind, in pixels.
    f32 m_OnePersonHeight;  // 0x9c
    f32 m_CompanyHeight;    // 0xa0
    f32 m_PartHeight;       // 0xa4
    f32 m_CenterSpace;
    f32 m_Time;
    // The same heights in frames at m_ScrollSpeed, and the frames the screen's height takes.
    f32 m_OnePersonInterval;  // 0xb0
    f32 m_CompanyInterval;    // 0xb4
    f32 m_PartInterval;       // 0xb8
    f32 m_ScreenTime;         // 0xbc
    f32 m_TwoPersonsBaseX[2];  // 0xc0: the left and right name of a pair
    f32 m_OnePersonBaseX;      // 0xc8
    f32 m_CompanyBaseX;        // 0xcc
    f32 m_PartBaseX;           // 0xd0
    u8 pad_d4[0xe0 - 0xd4];
    // An object released through a deleter function (not seen being set; the destructor frees it).
    std::unique_ptr<void, std::function<void(void*)>> m_Owned;  // 0xe0
    s64 m_FileSize;  // 0x120: of the credits file
    s32 m_DebugRegion;  // 0x128: the region shown while m_UseDebugRegion is set
    bool m_UseDebugRegion;
    bool m_CreditVisible;  // 0x12d
};
static_assert(sizeof(Manager) == 0x130, "Manager layout");
static_assert(offsetof(Manager, m_Loaded) == 0x58, "Manager layout");
static_assert(offsetof(Manager, m_CompanyHeight) == 0xa0, "Manager layout");
static_assert(offsetof(Manager, m_OnePersonBaseX) == 0xc8, "Manager layout");
static_assert(offsetof(Manager, m_CreditVisible) == 0x12d, "Manager layout");

// Starts the credits' process unless it runs already (0x71008bad0c).
void StartProcess();

}  // namespace staffcredit
}  // namespace ui
