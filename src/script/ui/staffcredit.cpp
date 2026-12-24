// The script namespace `ui::staffcredit`: the staff credits.

#include <new>
#include <string>
#include <vector>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/manager.h"
#include "math/vector.h"
#include "nn/diag/diag_Abort.h"
#include "nn/fs/fs_File.h"
#include "script/game.h"
#include "sys/proc/proc.h"
#include "ui/staffcredit/manager.h"
#include "util/color.h"
#include "util/split.h"
#include "gfx/scene_obj.h"

using ui::staffcredit::Manager;

/** The staff credits' process, while it runs. */
static Manager* FindManager() {
    return static_cast<Manager*>(sys::proc::g_Manager->find(Manager::NAME));
}

namespace ui {
namespace staffcredit {

// Constants that the scripts read.
const s32 CREDIT_NONE = 0;
const s32 CREDIT_PART = 1;
const s32 CREDIT_COMPANY = 2;
const s32 CREDIT_TWOPERSONS = 3;
const s32 CREDIT_ONEPERSON = 4;
const s32 CREDIT_PICTURE = 5;
const s32 CREDIT_BGANIMATION = 6;
const s32 CREDIT_BACKTREEFADE = 7;
const s32 CREDIT_FRONTTREEFADE = 8;
const s32 CREDIT_KARTMOVE = 9;
const s32 CREDIT_COMMAND = 10;
const s32 LOCATION_RIGHT = 0;
const s32 LOCATION_CENTER = 1;
const s32 LOCATION_LEFT = 2;
const s32 ALIGN_RIGHT = 0;
const s32 ALIGN_CENTER = 1;
const s32 ALIGN_LEFT = 2;
const s32 REGION_JAPAN = 1;
const s32 REGION_AMERICA = 2;
const s32 REGION_EUROPE = 4;
const s32 REGION_ASIA = 8;

// Manager::m_Phase. Names invented.
const s32 CREDIT_PHASE_LOAD = 0;
const s32 CREDIT_PHASE_READY = 1;  // loaded, or stopped by End
const s32 CREDIT_PHASE_START = 2;  // Begin was called: from the top at the next frame
const s32 CREDIT_PHASE_PLAY = 3;
const s32 CREDIT_PHASE_END = 4;    // all credits have been handed out

/** The column of a credits line that holds the value for `region` (the table; Japan's is the default). */
static s32 RegionColumn(s32 region) {
    switch (region) {
    case REGION_AMERICA:
        return 3;
    case REGION_EUROPE:
        return 4;
    case REGION_ASIA:
        return 5;
    default:
        return 2;
    }
}

/** The entry that ends the credits, at the end of the staff credit time. */
static inline void InsertEnd(Manager* manager) {
    f32 startTime = manager->m_Time * 60.0f;
    Credit end;
    end.startTime = startTime;
    end.type = Manager::CREDIT_END;
    end.label = "";
    end.lifeTime = 1.0f;
    end.start.x = 0.0f;
    end.start.y = 0.0f;
    end.end.x = 0.0f;
    end.end.y = 0.0f;
    end.location = LOCATION_CENTER;
    end.speed = 1.0f;
    end.rotZ = 0.0f;
    end.scale = 0.0f;
    end.scaleRegion1 = 0.0f;
    end.baseX = 0.0f;
    end.align = ALIGN_CENTER;
    // FAKE: no code; keeps the store of the align apart from the next two.
    FAKE_BARRIER();
    end.moveType = 0;
    end.animeChannel = 0;
    manager->insert(end);
}

/** Starts the process of the staff credits, unless it runs already. */
// FAKE: noinline: the game's Create() calls it; without the mark clang would inline it.
__attribute__((noinline)) void StartProcess() {
    sys::proc::Manager* procs = sys::proc::g_Manager;
    if (procs->find(Manager::NAME) != nullptr) {
        return;
    }
    sys::proc::Proc* parent = procs->m_Current;
    procs->m_NextName = Manager::NAME;
    procs->m_NextPriority = 0x1f;
    Manager* manager = new (procs->Alloc(sizeof(Manager), sys::proc::Manager::LINK_CHILD)) Manager();
    procs->m_Current = parent;
    procs->m_Lists[1].push_back(*manager);
}

Manager::Manager()
    : m_Loaded(false), m_Phase(CREDIT_PHASE_LOAD), m_PlayTime(0.0f), m_CurrentId(0), m_LoadTime(0.0f), m_PairCount(0),
      m_LastPairCount(0), m_Region(REGION_JAPAN), m_Credits(), m_ScrollSpeed(0.0f),
      m_OnePersonHeight(0.0f), m_CompanyHeight(0.0f), m_PartHeight(0.0f), m_CenterSpace(0.0f), m_Time(0.0f),
      m_OnePersonInterval(0.0f), m_CompanyInterval(0.0f), m_PartInterval(0.0f), m_ScreenTime(0.0f),
      m_TwoPersonsBaseX(), m_OnePersonBaseX(0.0f), m_CompanyBaseX(0.0f), m_PartBaseX(0.0f), m_Owned(),
      m_DebugRegion(REGION_JAPAN), m_UseDebugRegion(false), m_CreditVisible(true) {
    m_Credits.reserve(0x800);
    if (m_UseDebugRegion) {
        m_Region = m_DebugRegion;
    } else {
        // The region of each language of the console (nn::settings::Language order).
        switch (sys::g_Language) {
        case 0:  // Japanese
            m_Region = REGION_JAPAN;
            break;
        case 1:  // American English
            m_Region = REGION_AMERICA;
            break;
        case 2:  // French
            m_Region = REGION_EUROPE;
            break;
        case 3:  // German
            m_Region = REGION_EUROPE;
            break;
        case 4:  // Italian
            m_Region = REGION_EUROPE;
            break;
        case 5:  // Spanish
            m_Region = REGION_EUROPE;
            break;
        case 6:  // Chinese
            m_Region = REGION_ASIA;
            break;
        case 7:  // Korean
            m_Region = REGION_ASIA;
            break;
        case 8:  // Dutch
            m_Region = REGION_EUROPE;
            break;
        case 9:  // Portuguese
            m_Region = REGION_EUROPE;
            break;
        case 10:  // Russian
            m_Region = REGION_EUROPE;
            break;
        case 11:  // Taiwanese
            m_Region = REGION_ASIA;
            break;
        case 12:  // British English
            m_Region = REGION_EUROPE;
            break;
        case 13:  // Canadian French
            m_Region = REGION_AMERICA;
            break;
        case 14:  // Latin American Spanish
            m_Region = REGION_AMERICA;
            break;
        case 15:  // Simplified Chinese
            m_Region = REGION_ASIA;
            break;
        case 16:  // Traditional Chinese
            m_Region = REGION_ASIA;
            break;
        }
    }
    m_LoadTime = 0.0f;
    load();
    InsertEnd(this);
}

Manager::~Manager() {
    if (!m_CreditVisible) {
        gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
        gfx::SceneObj* fade = static_cast<gfx::SceneObj*>(renderer->find<gfx::RenderObj>("fade_scene"));
        gfx::SceneObj* scene2d = static_cast<gfx::SceneObj*>(renderer->find<gfx::RenderObj>("fldScene2d"));
        if (fade != nullptr) {
            fade->setHiddenByScript(false);
        }
        if (scene2d != nullptr) {
            scene2d->setHiddenByScript(false);
        }
        m_CreditVisible = true;
    }
    m_Credits.clear();
}

/** The layout scenes of the field's 2D and of the fade, which the credits hide. */
// FAKE: noinline, so that it stays a call, as in the game.
__attribute__((noinline)) void Manager::setCreditVisible(bool visible) {
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    gfx::RenderObj* fade = renderer->find<gfx::RenderObj>("fade_scene");
    gfx::RenderObj* scene2d = renderer->find<gfx::RenderObj>("fldScene2d");
    if (fade != nullptr) {
        fade->m_HideFlags = (fade->m_HideFlags & ~gfx::RenderObj::HIDE_BY_SCRIPT) | !visible;
    }
    if (scene2d != nullptr) {
        scene2d->m_HideFlags = (scene2d->m_HideFlags & ~gfx::RenderObj::HIDE_BY_SCRIPT) | !visible;
    }
    m_CreditVisible = visible;
}

/** The first frame marks the credits loaded; after Begin they start again from the top. */
bool Manager::exec() {
    switch (m_Phase) {
    case CREDIT_PHASE_LOAD:
        m_PairCount = 0;
        m_LastPairCount = 0;
        m_Phase = CREDIT_PHASE_READY;
        m_Loaded = true;
        break;
    case CREDIT_PHASE_START:
        m_CurrentId = 0;
        m_Phase = CREDIT_PHASE_PLAY;
        m_PlayTime = 0.0f;
        break;
    }
    return true;
}

/** Loads the credits anew and starts them from the beginning. */
// FAKE: noinline, so that it stays a call, as in the game.
__attribute__((noinline)) void Manager::reload() {
    m_LoadTime = 0.0f;
    load();
    InsertEnd(this);
}

/** Reads the table of the credits and works out when each one shows. */
void Manager::load() {
    m_Credits.clear();
    nn::fs::FileHandle file;
    NN_ABORT_UNLESS_RESULT_SUCCESS(
        nn::fs::OpenFile(&file, "contents:/data/staffcredit/data_staffcredit_Staff.tsv", nn::fs::OpenMode_Read));
    nn::fs::GetFileSize(&m_FileSize, file);
    char text[0x10000];
    size_t size;
    NN_ABORT_UNLESS_RESULT_SUCCESS(nn::fs::ReadFile(&size, file, 0, text, sizeof(text)));
    text[size] = '\0';
    nn::fs::CloseFile(file);
    m_PairCount = 0;

    std::vector<std::string> lines;
    util::Split(lines, std::string(text), '\n');
    for (const std::string& line : lines) {
        std::vector<std::string> cols;
        util::Split(cols, line, '\t');
        // Column 1: the regions the line is for.
        s32 regions = std::stoi(cols[1], nullptr, 10);
        if ((m_Region & regions) == 0) {
            continue;
        }
        if (cols[0].compare(0, 7, "SETTING") == 0) {
            f32 speed = std::stof(cols[RegionColumn(m_Region)], nullptr);
            f32 partHeight = std::stof(cols[6], nullptr);
            f32 companyHeight = std::stof(cols[7], nullptr);
            f32 onePersonHeight = std::stof(cols[8], nullptr);
            f32 centerSpace = std::stof(cols[9], nullptr);
            f32 time = std::stof(cols[10], nullptr);
            time += std::stof(cols[11], nullptr);
            time += std::stof(cols[12], nullptr);
            f32 partBaseX = std::stof(cols[13], nullptr);
            f32 companyBaseX = std::stof(cols[14], nullptr);
            f32 onePersonBaseX = std::stof(cols[15], nullptr);
            f32 leftBaseX = std::stof(cols[16], nullptr);
            f32 rightBaseX = std::stof(cols[17], nullptr);
            m_ScrollSpeed = speed;
            m_OnePersonHeight = onePersonHeight;
            m_CompanyBaseX = companyBaseX;
            m_PartBaseX = partBaseX;
            m_TwoPersonsBaseX[1] = rightBaseX;
            m_OnePersonBaseX = onePersonBaseX;
            m_CompanyHeight = companyHeight;
            m_PartHeight = partHeight;
            m_CenterSpace = centerSpace;
            m_Time = time;
            m_PartInterval = partHeight / speed;
            m_CompanyInterval = companyHeight / speed;
            m_OnePersonInterval = onePersonHeight / speed;
            m_ScreenTime = 1200.0f / speed;
            m_TwoPersonsBaseX[0] = leftBaseX;
        } else if (cols[0].compare(0, 4, "PART") == 0) {
            // Columns 3-8: the label, the scales of both layouts, the anime (not used) and the
            // anime channel.
            const char* label = cols[3].c_str();
            std::string scaleStr(cols[4].c_str());
            f32 scale = std::stof(scaleStr, nullptr);
            std::string scaleRegion1Str(cols[5].c_str());
            f32 scaleRegion1 = std::stof(scaleRegion1Str, nullptr);
            f32 baseX = m_PartBaseX;
            std::string anime(cols[7].c_str());
            std::string channelStr(cols[8].c_str());
            u32 channel = std::stoi(channelStr, nullptr, 10);
            addCredit(CREDIT_PART, label, scale, channel, scaleRegion1, baseX);
        } else if (cols[0].compare(0, 7, "COMPANY") == 0) {
            const char* label = cols[3].c_str();
            std::string scaleStr(cols[4].c_str());
            f32 scale = std::stof(scaleStr, nullptr);
            std::string scaleRegion1Str(cols[5].c_str());
            f32 scaleRegion1 = std::stof(scaleRegion1Str, nullptr);
            f32 baseX = m_CompanyBaseX;
            std::string anime(cols[7].c_str());
            std::string channelStr(cols[8].c_str());
            u32 channel = std::stoi(channelStr, nullptr, 10);
            addCredit(CREDIT_COMPANY, label, scale, channel, scaleRegion1, baseX);
        } else if (cols[0].compare(0, 9, "ONEPERSON") == 0) {
            const char* label = cols[3].c_str();
            std::string scaleStr(cols[4].c_str());
            f32 scale = std::stof(scaleStr, nullptr);
            std::string scaleRegion1Str(cols[5].c_str());
            f32 scaleRegion1 = std::stof(scaleRegion1Str, nullptr);
            f32 baseX = m_OnePersonBaseX;
            std::string anime(cols[7].c_str());
            std::string channelStr(cols[8].c_str());
            u32 channel = std::stoi(channelStr, nullptr, 10);
            addCredit(CREDIT_ONEPERSON, label, scale, channel, scaleRegion1, baseX);
        } else if (cols[0].compare(0, 10, "TWOPERSONS") == 0) {
            // The base X is column 6; addCredit replaces it with the pair's sides.
            const char* label = cols[3].c_str();
            std::string scaleStr(cols[4].c_str());
            f32 scale = std::stof(scaleStr, nullptr);
            std::string scaleRegion1Str(cols[5].c_str());
            f32 scaleRegion1 = std::stof(scaleRegion1Str, nullptr);
            std::string baseXStr(cols[6].c_str());
            f32 baseX = std::stof(baseXStr, nullptr);
            std::string anime(cols[7].c_str());
            std::string channelStr(cols[8].c_str());
            u32 channel = std::stoi(channelStr, nullptr, 10);
            addCredit(CREDIT_TWOPERSONS, label, scale, channel, scaleRegion1, baseX);
        } else if (cols[0].compare(0, 15, "INTERVAL_HEIGHT") == 0) {
            // A gap given in pixels.
            f32 height = std::stof(cols[RegionColumn(m_Region)], nullptr);
            if (m_ScrollSpeed != 0.0f) {
                if (m_PairCount == 1) {
                    m_PairCount = 0;
                    advance(m_OnePersonInterval);
                }
                m_LoadTime += height / m_ScrollSpeed;
            }
        } else if (cols[0].compare(0, 12, "INTERVAL_SEC") == 0) {
            // A gap given in seconds.
            f32 seconds = std::stof(cols[RegionColumn(m_Region)], nullptr);
            if (m_PairCount == 1) {
                m_PairCount = 0;
                advance(m_OnePersonInterval);
            }
            m_LoadTime = seconds * 60.0f + m_LoadTime;
        } else if (cols[0].compare(0, 8, "INTERVAL") == 0) {
            // A gap given in frames.
            advance(std::stof(cols[RegionColumn(m_Region)], nullptr));
        }
    }
}

/**
 * Adds the entry `label` of `type` at the load time and moves that time on by the interval of the type. Two names
 * (TWOPERSONS) share one line: the first moves the time on only with the second.
 */
void Manager::addCredit(s32 type, const char* label, f32 scale, u32 channel, f32 scaleRegion1, f32 baseX) {
    Credit credit;
    if (m_PairCount == 1 && channel == 0) {
        m_PairCount = 0;
        advance(m_OnePersonInterval);
    }
    s32 side = LOCATION_CENTER;
    f32 interval = -1.0f;
    switch (type) {
    case CREDIT_PART:
        interval = m_PartInterval;
        break;
    case CREDIT_COMPANY:
        interval = m_CompanyInterval;
        break;
    case CREDIT_TWOPERSONS: {
        s32 count = m_PairCount++;
        if (count == 0) {
            baseX = m_TwoPersonsBaseX[0];
            side = LOCATION_RIGHT;
        } else if (m_PairCount == 2) {
            baseX = m_TwoPersonsBaseX[1];
            m_PairCount = 0;
            side = LOCATION_LEFT;
            interval = m_OnePersonInterval;
        }
        break;
    }
    case CREDIT_ONEPERSON:
        interval = m_OnePersonInterval;
        break;
    }
    {
        Credit tmp;
        tmp.startTime = m_LoadTime;
        tmp.type = type;
        tmp.label = label;
        tmp.scaleRegion1 = scaleRegion1;
        tmp.location = side;
        tmp.start = math::Vec2(0.0f, 0.0f);
        tmp.end = math::Vec2(0.0f, 0.0f);
        tmp.lifeTime = 1.0f;
        tmp.rotZ = 0.0f;
        tmp.speed = 1.0f;
        tmp.scale = scale;
        tmp.baseX = baseX;
        tmp.align = side;
        tmp.moveType = 0;
        tmp.animeChannel = channel;
        credit = std::move(tmp);
    }
    if (interval > 0.0f) {
        advance(interval);
    }
    m_Credits.emplace_back(credit);
    m_LastPairCount = m_PairCount;
}

/** Moves the time of the next credit on by `frames`; a lone name of a pair first gets its own interval. */
void Manager::advance(f32 frames) {
    if (m_PairCount == 1) {
        m_PairCount = 0;
        advance(m_OnePersonInterval);
    }
    m_LoadTime += frames;
}

/** Puts `credit` into the list, which is sorted by start time. */
void Manager::insert(const Credit& credit) {
    for (std::vector<Credit>::iterator it = m_Credits.begin(); it != m_Credits.end(); ++it) {
        if (credit.startTime <= it->startTime) {
            m_Credits.insert(it, credit);
            return;
        }
    }
    m_Credits.emplace_back(credit);
}

}  // namespace staffcredit
}  // namespace ui

/** Starts the staff credits and waits until their table is loaded. */
static void Create() {
    if (as::Context::running()->isFirstCall()) {
        ui::staffcredit::StartProcess();
    }
    Manager* manager = FindManager();
    if (manager != nullptr && !manager->m_Loaded) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** The kind of the credit that shows now. */
static s32 GetCurrentCreditType() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0;
    }
    return manager->m_Current->type;
}

/** The message label of the current credit. */
static as::string GetCurrentCreditLabel() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return as::string("");
    }
    return as::string(manager->m_Current->label.c_str());
}

/** The same as GetCurrentCreditLabel, for a name. */
static as::string GetCurrentCreditNameLabel() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return as::string("");
    }
    return as::string(manager->m_Current->label.c_str());
}

/** The same as GetCurrentCreditLabel, for a credit that names an animation. */
static as::string GetCurrentCreditAnime() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return as::string("");
    }
    return as::string(manager->m_Current->label.c_str());
}

/** Where on the screen the current credit belongs. */
static s32 GetCurrentCreditLocation() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 1;
    }
    return manager->m_Current->location;
}

/** When the current credit appears. */
static f32 GetCurrentCreditStartTime() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->startTime;
}

/** Where the current credit starts to move. */
static math::Vec2 GetCurrentCreditStart() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return math::Vec2(0.0f, 0.0f);
    }
    return manager->m_Current->start;
}

/** Where the current credit moves to. */
static math::Vec2 GetCurrentCreditEnd() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return math::Vec2(0.0f, 0.0f);
    }
    return manager->m_Current->end;
}

/** How long the current credit shows. */
static f32 GetCurrentCreditLifeTime() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->lifeTime;
}

/** The speed of the current credit. */
static f32 GetCurrentCreditSpeed() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->speed;
}

/** How far the current credit is turned. */
static f32 GetCurrentCreditRotZ() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->rotZ;
}

/** The size of the current credit; region 1 has a size of its own. */
static f32 GetCurrentCreditScale() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Region == ui::staffcredit::REGION_JAPAN ? manager->m_Current->scaleRegion1 : manager->m_Current->scale;
}

/** The appear rate of the current credit, kept in its start position's x. */
static f32 GetCurrentCreditAppearRate() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->start.x;
}

/** The x the current credit is lined up with. */
static f32 GetCurrentCreditBaseX() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->baseX;
}

/** Whether the current credit is lined up left, right or in the middle. */
static s32 GetCurrentCreditAlign() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 1;
    }
    return manager->m_Current->align;
}

/** How the current credit moves. */
static s32 GetCurrentCreditMoveType() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0;
    }
    return manager->m_Current->moveType;
}

/** The animation channel of the current credit. */
static s32 GetCurrentCreditAnimeChannel() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0;
    }
    return manager->m_Current->animeChannel;
}

/** The index of the current credit, -1 without credits. */
static s32 GetCurrentCreditId() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return -1;
    }
    return manager->m_CurrentId;
}

/** The start frame of the current credit, kept in its start position's x. */
static f32 GetCurrentCreditStartFrame() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->start.x;
}

/** Goes back to the first credit. */
static void CorrectCurrentCredit() {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        manager->m_CurrentId = 0;
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

/** Waits for the time of the next credit and goes to it; false for the entry that ends the list. */
static bool Next() {
    Manager* manager = FindManager();
    if (manager == nullptr) {
        as::Context::current()->done();
        return false;
    }
    ui::staffcredit::Credit* credits = manager->m_Credits.data();
    s32 phase = manager->m_Phase;
    s32 index = manager->m_CurrentId;
    bool waiting = false;
    if (phase == ui::staffcredit::CREDIT_PHASE_PLAY) {
        if ((size_t)(s64)index >= manager->m_Credits.size()) {
            manager->m_Phase = ui::staffcredit::CREDIT_PHASE_END;
            waiting = true;
        }
    } else if ((size_t)(s64)index >= manager->m_Credits.size() || phase != ui::staffcredit::CREDIT_PHASE_END) {
        waiting = true;
    } else {
        manager->m_Phase = ui::staffcredit::CREDIT_PHASE_PLAY;
    }
    if (!waiting && !(credits[index].startTime <= manager->m_PlayTime)) {
        waiting = true;
    }
    if (waiting) {
        as::Context::running()->wait();
        return true;
    }
    // Lines of text (CREDIT_PART to CREDIT_ONEPERSON) that scrolled out of the screen are skipped.
    f32 threshold = manager->m_PlayTime + -1200.0f / manager->m_ScrollSpeed;
    while ((size_t)(s64)index < manager->m_Credits.size()) {
        const ui::staffcredit::Credit& credit = credits[index];
        if ((u32)(credit.type - 1) > 3 || !(credit.startTime <= threshold)) {
            break;
        }
        index++;
        manager->m_CurrentId = index;
    }
    manager->m_CurrentId = index + 1;
    ui::staffcredit::Credit* current = &credits[index];
    manager->m_Current = current;
    bool more = current->type != Manager::CREDIT_END;
    as::Context::current()->done();
    return more;
}

/** How fast the credits scroll. */
static f32 GetScrollSpeed() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_ScrollSpeed;
}

/** The space between the two columns of the credits. */
static f32 GetCenterSpace() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_CenterSpace;
}

/** The time of the credits. */
static f32 GetStaffCreditTime() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Time;
}

/** Sets the time the credits are to be at, in frames. */
static void SetPlayTimeFrame(f32 frame) {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        manager->m_PlayTime = frame;
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

/** Starts the credits, once they are ready. */
static void Begin() {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        if (manager->m_Phase == ui::staffcredit::CREDIT_PHASE_READY) {
            manager->m_Phase = ui::staffcredit::CREDIT_PHASE_START;
        }
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

/** Stops the credits; Begin can start them again. */
static void End() {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        manager->m_Phase = ui::staffcredit::CREDIT_PHASE_READY;
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

/** Reads the table of the credits again. */
static void Reload() {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        manager->reload();
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

/** Sets the region the credits are shown for, while the debug region is in use. */
static void ChangeDebugRegion(s32 region) {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        if (manager->m_UseDebugRegion) {
            manager->m_DebugRegion = region;
            manager->m_Region = region;
        }
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

/** The region the credits are shown for. */
static s32 GetRegion() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0;
    }
    return manager->m_Region;
}

/** Picks between the debug region and the one of the console's language. */
static void SetUseDebugRegion(bool f) {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        manager->m_UseDebugRegion = f;
        if (f) {
            manager->m_Region = manager->m_DebugRegion;
        } else {
            switch (static_cast<s32>(sys::g_Language)) {
            case nn::settings::Language_Japanese:
                manager->m_Region = ui::staffcredit::REGION_JAPAN;
                break;
            case nn::settings::Language_AmericanEnglish:
            case nn::settings::Language_CanadianFrench:
            case nn::settings::Language_LatinAmericanSpanish:
                manager->m_Region = ui::staffcredit::REGION_AMERICA;
                break;
            case nn::settings::Language_French:
            case nn::settings::Language_German:
            case nn::settings::Language_Italian:
            case nn::settings::Language_Spanish:
            case nn::settings::Language_Dutch:
            case nn::settings::Language_Portuguese:
            case nn::settings::Language_Russian:
            case nn::settings::Language_BritishEnglish:
                manager->m_Region = ui::staffcredit::REGION_EUROPE;
                break;
            case nn::settings::Language_Chinese:
            case nn::settings::Language_Korean:
            case nn::settings::Language_Taiwanese:
            case nn::settings::Language_SimplifiedChinese:
            case nn::settings::Language_TraditionalChinese:
                manager->m_Region = ui::staffcredit::REGION_ASIA;
                break;
            }
        }
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

/** Whether the debug region is in use. */
static bool GetUseDebugRegion() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return false;
    }
    return manager->m_UseDebugRegion;
}

/** Shows or hides the credits. */
static void DebugCreditVisible(bool f) {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        manager->setCreditVisible(f);
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

/** The script API. */
static as::RegisterNamespace s_Namespace("ui::staffcredit");
static as::RegisterGlobalProperty s_CREDIT_NONE("ui::staffcredit", "const as_s32 CREDIT_NONE", &ui::staffcredit::CREDIT_NONE);
static as::RegisterGlobalProperty s_CREDIT_PART("ui::staffcredit", "const as_s32 CREDIT_PART", &ui::staffcredit::CREDIT_PART);
static as::RegisterGlobalProperty s_CREDIT_COMPANY("ui::staffcredit", "const as_s32 CREDIT_COMPANY", &ui::staffcredit::CREDIT_COMPANY);
static as::RegisterGlobalProperty s_CREDIT_TWOPERSONS("ui::staffcredit", "const as_s32 CREDIT_TWOPERSONS", &ui::staffcredit::CREDIT_TWOPERSONS);
static as::RegisterGlobalProperty s_CREDIT_ONEPERSON("ui::staffcredit", "const as_s32 CREDIT_ONEPERSON", &ui::staffcredit::CREDIT_ONEPERSON);
static as::RegisterGlobalProperty s_CREDIT_PICTURE("ui::staffcredit", "const as_s32 CREDIT_PICTURE", &ui::staffcredit::CREDIT_PICTURE);
static as::RegisterGlobalProperty s_CREDIT_BGANIMATION("ui::staffcredit", "const as_s32 CREDIT_BGANIMATION", &ui::staffcredit::CREDIT_BGANIMATION);
static as::RegisterGlobalProperty s_CREDIT_BACKTREEFADE("ui::staffcredit", "const as_s32 CREDIT_BACKTREEFADE", &ui::staffcredit::CREDIT_BACKTREEFADE);
static as::RegisterGlobalProperty s_CREDIT_FRONTTREEFADE("ui::staffcredit", "const as_s32 CREDIT_FRONTTREEFADE", &ui::staffcredit::CREDIT_FRONTTREEFADE);
static as::RegisterGlobalProperty s_CREDIT_KARTMOVE("ui::staffcredit", "const as_s32 CREDIT_KARTMOVE", &ui::staffcredit::CREDIT_KARTMOVE);
static as::RegisterGlobalProperty s_CREDIT_COMMAND("ui::staffcredit", "const as_s32 CREDIT_COMMAND", &ui::staffcredit::CREDIT_COMMAND);
static as::RegisterGlobalProperty s_LOCATION_RIGHT("ui::staffcredit", "const as_s32 LOCATION_RIGHT", &ui::staffcredit::LOCATION_RIGHT);
static as::RegisterGlobalProperty s_LOCATION_CENTER("ui::staffcredit", "const as_s32 LOCATION_CENTER", &ui::staffcredit::LOCATION_CENTER);
static as::RegisterGlobalProperty s_LOCATION_LEFT("ui::staffcredit", "const as_s32 LOCATION_LEFT", &ui::staffcredit::LOCATION_LEFT);
static as::RegisterGlobalProperty s_ALIGN_RIGHT("ui::staffcredit", "const as_s32 ALIGN_RIGHT", &ui::staffcredit::ALIGN_RIGHT);
static as::RegisterGlobalProperty s_ALIGN_CENTER("ui::staffcredit", "const as_s32 ALIGN_CENTER", &ui::staffcredit::ALIGN_CENTER);
static as::RegisterGlobalProperty s_ALIGN_LEFT("ui::staffcredit", "const as_s32 ALIGN_LEFT", &ui::staffcredit::ALIGN_LEFT);
static as::RegisterGlobalProperty s_REGION_JAPAN("ui::staffcredit", "const as_s32 REGION_JAPAN", &ui::staffcredit::REGION_JAPAN);
static as::RegisterGlobalProperty s_REGION_AMERICA("ui::staffcredit", "const as_s32 REGION_AMERICA", &ui::staffcredit::REGION_AMERICA);
static as::RegisterGlobalProperty s_REGION_EUROPE("ui::staffcredit", "const as_s32 REGION_EUROPE", &ui::staffcredit::REGION_EUROPE);
static as::RegisterGlobalProperty s_REGION_ASIA("ui::staffcredit", "const as_s32 REGION_ASIA", &ui::staffcredit::REGION_ASIA);
static as::RegisterGlobalFunction s_Create("ui::staffcredit", asFUNCTION(Create), "void Create()");
static as::RegisterGlobalFunction s_GetCurrentCreditType("ui::staffcredit", asFUNCTION(GetCurrentCreditType), "int GetCurrentCreditType()");
static as::RegisterGlobalFunction s_GetCurrentCreditLabel("ui::staffcredit", asFUNCTION(GetCurrentCreditLabel), "::string GetCurrentCreditLabel()");
static as::RegisterGlobalFunction s_GetCurrentCreditNameLabel("ui::staffcredit", asFUNCTION(GetCurrentCreditNameLabel), "::string GetCurrentCreditNameLabel()");
static as::RegisterGlobalFunction s_GetCurrentCreditAnime("ui::staffcredit", asFUNCTION(GetCurrentCreditAnime), "::string GetCurrentCreditAnime()");
static as::RegisterGlobalFunction s_GetCurrentCreditLocation("ui::staffcredit", asFUNCTION(GetCurrentCreditLocation), "int GetCurrentCreditLocation()");
static as::RegisterGlobalFunction s_GetCurrentCreditStartTime("ui::staffcredit", asFUNCTION(GetCurrentCreditStartTime), "float GetCurrentCreditStartTime()");
static as::RegisterGlobalFunction s_GetCurrentCreditStart("ui::staffcredit", asFUNCTION(GetCurrentCreditStart), "math::Vec2 GetCurrentCreditStart()");
static as::RegisterGlobalFunction s_GetCurrentCreditEnd("ui::staffcredit", asFUNCTION(GetCurrentCreditEnd), "math::Vec2 GetCurrentCreditEnd()");
static as::RegisterGlobalFunction s_GetCurrentCreditLifeTime("ui::staffcredit", asFUNCTION(GetCurrentCreditLifeTime), "float GetCurrentCreditLifeTime()");
static as::RegisterGlobalFunction s_GetCurrentCreditSpeed("ui::staffcredit", asFUNCTION(GetCurrentCreditSpeed), "float GetCurrentCreditSpeed()");
static as::RegisterGlobalFunction s_GetCurrentCreditRotZ("ui::staffcredit", asFUNCTION(GetCurrentCreditRotZ), "float GetCurrentCreditRotZ()");
static as::RegisterGlobalFunction s_GetCurrentCreditScale("ui::staffcredit", asFUNCTION(GetCurrentCreditScale), "float GetCurrentCreditScale()");
static as::RegisterGlobalFunction s_GetCurrentCreditAppearRate("ui::staffcredit", asFUNCTION(GetCurrentCreditAppearRate), "float GetCurrentCreditAppearRate()");
static as::RegisterGlobalFunction s_GetCurrentCreditBaseX("ui::staffcredit", asFUNCTION(GetCurrentCreditBaseX), "float GetCurrentCreditBaseX()");
static as::RegisterGlobalFunction s_GetCurrentCreditAlign("ui::staffcredit", asFUNCTION(GetCurrentCreditAlign), "int GetCurrentCreditAlign()");
static as::RegisterGlobalFunction s_GetCurrentCreditMoveType("ui::staffcredit", asFUNCTION(GetCurrentCreditMoveType), "int GetCurrentCreditMoveType()");
static as::RegisterGlobalFunction s_GetCurrentCreditAnimeChannel("ui::staffcredit", asFUNCTION(GetCurrentCreditAnimeChannel), "int GetCurrentCreditAnimeChannel()");
static as::RegisterGlobalFunction s_GetCurrentCreditId("ui::staffcredit", asFUNCTION(GetCurrentCreditId), "int GetCurrentCreditId()");
static as::RegisterGlobalFunction s_GetCurrentCreditStartFrame("ui::staffcredit", asFUNCTION(GetCurrentCreditStartFrame), "float GetCurrentCreditStartFrame()");
static as::RegisterGlobalFunction s_CorrectCurrentCredit("ui::staffcredit", asFUNCTION(CorrectCurrentCredit), "void CorrectCurrentCredit()");
static as::RegisterGlobalFunction s_Next("ui::staffcredit", asFUNCTION(Next), "bool Next()");
static as::RegisterGlobalFunction s_GetScrollSpeed("ui::staffcredit", asFUNCTION(GetScrollSpeed), "float GetScrollSpeed()");
static as::RegisterGlobalFunction s_GetCenterSpace("ui::staffcredit", asFUNCTION(GetCenterSpace), "float GetCenterSpace()");
static as::RegisterGlobalFunction s_GetStaffCreditTime("ui::staffcredit", asFUNCTION(GetStaffCreditTime), "float GetStaffCreditTime()");
static as::RegisterGlobalFunction s_SetPlayTimeFrame("ui::staffcredit", asFUNCTION(SetPlayTimeFrame), "void SetPlayTimeFrame(float frame)");
static as::RegisterGlobalFunction s_Begin("ui::staffcredit", asFUNCTION(Begin), "void Begin()");
static as::RegisterGlobalFunction s_End("ui::staffcredit", asFUNCTION(End), "void End()");
static as::RegisterGlobalFunction s_Reload("ui::staffcredit", asFUNCTION(Reload), "void Reload()");
static as::RegisterGlobalFunction s_ChangeDebugRegion("ui::staffcredit", asFUNCTION(ChangeDebugRegion), "void ChangeDebugRegion(int region)");
static as::RegisterGlobalFunction s_GetRegion("ui::staffcredit", asFUNCTION(GetRegion), "int GetRegion()");
static as::RegisterGlobalFunction s_SetUseDebugRegion("ui::staffcredit", asFUNCTION(SetUseDebugRegion), "void SetUseDebugRegion(bool f)");
static as::RegisterGlobalFunction s_GetUseDebugRegion("ui::staffcredit", asFUNCTION(GetUseDebugRegion), "bool GetUseDebugRegion()");
static as::RegisterGlobalFunction s_DebugCreditVisible("ui::staffcredit", asFUNCTION(DebugCreditVisible), "void DebugCreditVisible(bool f)");
