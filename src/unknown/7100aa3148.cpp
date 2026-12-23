// The partner's hints (the Hint command): the table of hints of data_param_partyhint.elf, the
// choice of the hint that fits the story, the partner, the map and the place Mario stands, and
// the script "party_hint_command" that the CommandHint state starts. The file name is not known.

#include <algorithm>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "as/context.h"
#include "as/manager.h"
#include "fs/elf_file.h"
#include "math/random.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "util/split.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"
#include "wld/res/res_script.h"

namespace wld {
namespace fld {
namespace party {

// What a hint's condition (HintData::condType) asks for.
enum HintCondType {
    HINT_COND_NONE = 0,
    HINT_COND_SCRIPT = 1,  // the script function `cond` returns true
    HINT_COND_ALL = 2,     // every flag of the list `cond` is set ("-" for clear)
    HINT_COND_ANY = 3,     // one flag of the list is
    HINT_COND_ALWAYS = 4,
};

// The priority of a hint that is drawn at random among its equals.
const s32 HINT_PRIORITY_RANDOM = -99;

// One record of the hint table (wld::fld::data::s_data of data_param_partyhint.elf, 0x50 bytes;
// member names are invented).
struct HintData {
    const char* eventFrom;  // 0x00: the story events the hint is given between
    const char* eventTo;    // 0x08: empty for eventFrom alone
    const char* maps;       // 0x10: the course or map names, comma-separated ("-" excludes one)
    const char* boxes;      // 0x18: the bounding boxes Mario stands in, the same way
    const char* party;      // 0x20: the partner who gives it, empty for any
    s32 condType;           // 0x28 (HintCondType)
    u8 pad_2c[0x30 - 0x2c];
    const char* cond;       // 0x30
    s32 priority;           // 0x38: HINT_PRIORITY_RANDOM, or higher first
    u8 pad_3c[0x40 - 0x3c];
    const char* partyNeeded;  // 0x40: the partner who must have joined, empty for none
    const char* label;        // 0x48: the hint's message label (what SelectHint returns)
};

// A hint of the table with what SelectHint needs of it (0x20 bytes).
struct HintEntry {
    s32 eventFrom;     // 0x00
    s32 eventTo;       // 0x04
    bool hasPlace;     // 0x08: the record names maps or boxes
    u8 pad_09[0xc - 0x9];
    s32 partyId;       // 0x0c: 0 for any
    s32 partyNeeded;   // 0x10
    u8 pad_14[0x18 - 0x14];
    const HintData* data;  // 0x18
};

// A hint that fits, with its score: 1 for a map that matches, 2 for a box, 3 more for the
// partner, 6 more for the condition.
// (a std::pair: the sort's swaps move the members one by one; first is the hint, second its
// score)
using HintCandidate = std::pair<const HintEntry*, s32>;

// The hints, sorted by eventFrom (0x7102616c40).
static std::vector<HintEntry> s_HintEntries;
// The script the hints' functions are in, and the "party_hint_command" thread
// (0x7102616c58, 0x7102616c78).
static res::ResHandle s_HintScript;
// Hidden: main reaches it directly from the CommandHint state, which is likely the same file.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) as::ContextHandle g_HintContext;

// The record `index` of the hint table.
static inline const HintData* GetHintData(s32 index) {
    const HintData* data = static_cast<const HintData*>(
        g_Wld->m_PartyHintData.getAs<res::ResElf>()->getSymbol("wld::fld::data::s_data"));
    return data != nullptr ? &data[index] : nullptr;
}

// Builds s_HintEntries from the hint table (0x7100aa3180).
// 0x7100aa3180
void LoadHintData() {
    s_HintEntries.clear();
    const s32* num = static_cast<const s32*>(
        g_Wld->m_PartyHintData.getAs<res::ResElf>()->getSymbol("wld::fld::data::s_data_num"));
    s32 count = 0;
    if (num != nullptr) {
        count = *num;
    }
    for (s32 i = 0; i < count; i++) {
        const HintData* data = GetHintData(i);
        HintEntry entry;
        entry.eventFrom = pouch::GetGswEventNo(data->eventFrom, 0);
        entry.eventTo = entry.eventFrom;
        {
            std::string eventTo(data->eventTo);
            if (eventTo.size() != 0) {
                entry.eventTo = pouch::GetGswEventNo(data->eventTo, 0);
            }
        }
        entry.hasPlace = std::string(data->maps).size() != 0 || std::string(data->boxes).size() != 0;
        entry.partyId = pouch::GetPartyId(data->party);
        entry.partyNeeded = pouch::GetPartyId(data->partyNeeded);
        entry.data = data;
        s_HintEntries.emplace_back(entry);
    }
}

// Loads the hints' script, dropping the handle of the one loaded before (inlined into
// fld::Manager::loadScripts).
void LoadHintScript() {
    if (s_HintScript.get() != nullptr) {
        s_HintScript = res::ResHandle();
    }
    s_HintScript = res::g_ResManager->load<res::ResScript>("contents:/script/wld/fld/party/party_hint.bin");
}

// Starts the hint script's "void call(void)" as the thread "party_hint_command", when the script
// has it (0x7100aa3700; CommandHint::enter).
// 0x7100aa3700
void StartHintCommand() {
    std::string decl = "void call(void)";
    if (as::g_Manager->findFunction(s_HintScript.getAs<res::ResScript>()->getScript().get(), decl.c_str(), nullptr,
                                    false) == nullptr) {
        return;
    }
    g_HintContext = as::g_Manager->createNamedContext(
        "party_hint_command", as::ScriptHandle(s_HintScript.getAs<res::ResScript>()->getScript()), decl.c_str(), 0,
        0x10, 2);
    if (g_HintContext.get() != nullptr) {
        as::g_Manager->executeContext(g_HintContext);
    }
}

// Whether the flag `name` is set: a "GSWF..." or "GF..." name is a story flag, anything else a
// flag of the group "COURCE" (0x7100aa4b90).
// 0x7100aa4b90
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) static bool IsHintFlagSet(const std::string& name) {
    bool global = name.substr(0, 4) == "GSWF" || name.substr(0, 2) == "GF";
    if (global) {
        return pouch::g_Switch->getGswf(name.c_str());
    }
    return pouch::g_Switch->getLswf("COURCE", name.c_str());
}

// Whether every flag of `list` is as it asks ("-" in front for clear; HINT_COND_ALL).
static inline bool CheckHintFlagsAll(std::string str) {
    if (str.empty()) {
        return true;
    }
    std::vector<std::string> names;
    util::Split(names, str, ',');
    bool result = true;
    for (std::string& name : names) {
        std::string flag = name;
        bool wanted = true;
        if (flag.find('-') == 0) {
            flag = flag.substr(1, flag.size() - 1);
            wanted = false;
        }
        result = wanted == IsHintFlagSet(flag);
        if (!result) {
            break;
        }
    }
    return result;
}

// Whether one flag of `list` is (HINT_COND_ANY).
static inline bool CheckHintFlagsAny(std::string str) {
    if (str.empty()) {
        return true;
    }
    std::vector<std::string> names;
    util::Split(names, str, ',');
    bool result = false;
    for (std::string& name : names) {
        std::string flag = name;
        bool wanted = true;
        if (flag.find('-') == 0) {
            flag = flag.substr(1, flag.size() - 1);
            wanted = false;
        }
        result = wanted == IsHintFlagSet(flag);
        if (result) {
            break;
        }
    }
    return result;
}

// The steps of a hint's script condition (src/wld/fld/party/state/command_hint.cpp).
as::Script* FindHintScript(const as::ScriptHandle& handle);
as::ScriptHandle GetHintScript(const as::ScriptHandle& handle);
void RunHintContext(const as::ContextHandle& context, bool* result);

// The label of the hint that fits best now, or "" (0x7100aa3970). Hints of the current event
// range whose needed partner has joined count when their place and partner fit; the highest
// score wins, a random one among them when every candidate has HINT_PRIORITY_RANDOM.
// 0x7100aa3970
std::string SelectHint() {
    static pouch::GswEvent s_Event;
    s32 event = s_Event.get_no();
    std::string hint = "";
    // The first entry past the current event.
    std::vector<HintEntry>::iterator end = std::upper_bound(
        s_HintEntries.begin(), s_HintEntries.end(), event,
        [](s32 no, const HintEntry& entry) { return no < entry.eventFrom; });
    if (s_HintEntries.begin() == end) {
        return hint;
    }

    // Whether Mario stands in a box of the list (comma-separated, "-" in front of an excluded
    // one): in none of the excluded ones, and in one of the others when the list names any.
    auto isInBox = [](std::string list) {
        std::vector<std::string> names;
        util::Split(names, list, ',');
        math::Vec3 pos = player::g_Manager->find("mario")->m_Position;
        bool result = false;
        for (std::string& name : names) {
            if (name.find('-') == 0) {
                std::string box = name.substr(1);
                if (g_Manager->m_ColManager->isContainBoundingBox(box, pos, 0.0f)) {
                    return false;
                }
                result = true;
            }
        }
        for (std::string& name : names) {
            if (name.find('-') != 0) {
                result = g_Manager->m_ColManager->isContainBoundingBox(name, pos, 0.0f);
                if (result) {
                    break;
                }
            }
        }
        return result;
    };
    // Whether the current course or map is one of the list, the same way (an excluded short name
    // is a course name, a longer one a map name).
    auto isOnMap = [](std::string list) {
        std::vector<std::string> names;
        util::Split(names, list, ',');
        pouch::PouchData* pouch = pouch::g_PouchData;
        const char* course = pouch->courseName.c_str();
        const char* map = pouch->mapName.c_str();
        bool result = false;
        for (std::string& name : names) {
            if (name.find('-') == 0) {
                std::string excluded = name.substr(1);
                if (excluded.compare(excluded.size() > 3 ? map : course) == 0) {
                    return false;
                }
                result = true;
            }
        }
        for (std::string& name : names) {
            if (name.find('-') != 0) {
                result = name.compare(course) == 0 || name.compare(map) == 0;
                if (result) {
                    break;
                }
            }
        }
        return result;
    };

    std::vector<HintCandidate> candidates;
    for (std::vector<HintEntry>::iterator it = s_HintEntries.begin(); it != end; ++it) {
        const HintEntry& entry = *it;
        if (entry.eventTo < event) {
            continue;
        }
        const pouch::PouchParty& needed = pouch::g_PouchData->party[entry.partyNeeded];
        if (!needed.joined || needed.away) {
            continue;
        }
        const HintData* data = entry.data;
        s32 score;
        if (isInBox(data->boxes)) {
            score = 2;
        } else if (isOnMap(entry.data->maps)) {
            score = 1;
        } else if (entry.hasPlace) {
            continue;
        } else {
            score = 0;
        }
        if (entry.partyId != 0) {
            if (entry.partyId != pouch::g_PouchData->followingParty) {
                continue;
            }
            score += 3;
        }
        if (data->condType != HINT_COND_NONE) {
            bool ok = false;
            switch (data->condType) {
            case HINT_COND_SCRIPT: {
                std::string decl;
                decl = "as_u8 " + std::string(data->cond) + "(void)";
                if (as::g_Manager->findFunction(FindHintScript(s_HintScript.getAs<res::ResScript>()->m_Script), decl.c_str(),
                                                nullptr, false) != nullptr) {
                    as::ContextHandle context = as::g_Manager->createNamedContext(
                        "party_hint_script_check", GetHintScript(s_HintScript.getAs<res::ResScript>()->m_Script),
                        decl.c_str(), 0, 0x10, 2);
                    RunHintContext(context, &ok);
                }
                break;
            }
            case HINT_COND_ALL:
                ok = CheckHintFlagsAll(data->cond);
                break;
            case HINT_COND_ANY:
                ok = CheckHintFlagsAny(data->cond);
                break;
            case HINT_COND_ALWAYS:
                ok = true;
                break;
            default:
                break;
            }
            if (!ok) {
                continue;
            }
            score += 6;
        }
        candidates.push_back(std::make_pair(&entry, score));
    }
    if (candidates.size() == 0) {
        return hint;
    }

    size_t chosen = 0;
    bool random = true;
    for (HintCandidate& candidate : candidates) {
        if (candidate.first->data->priority != HINT_PRIORITY_RANDOM) {
            random = false;
            break;
        }
    }
    if (random) {
        std::uniform_int_distribution<s32> dist(0, static_cast<s32>(candidates.size()) - 1);
        chosen = dist(math::g_RandomEngine);
    } else {
        // 0x7100aa4d50 and the helpers after it: the sort, by score and then priority.
        std::sort(candidates.begin(), candidates.end(), [](const HintCandidate& a, const HintCandidate& b) {
            if (a.second == b.second) {
                return a.first->data->priority > b.first->data->priority;
            }
            return a.second > b.second;
        });
    }
    hint = candidates[chosen].first->data->label;
    return hint;
}

}  // namespace party
}  // namespace fld
}  // namespace wld
