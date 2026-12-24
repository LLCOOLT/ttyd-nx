// The script namespace `gor_Irai`.

#include <string>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "msg/manager.h"
#include "nn/util/util_CharacterEncoding.h"
#include "nn/util/util_StringUtil.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "script/gor_Irai.h"

#include "pouch/switch.h"
#include "script/game.h"
#include "wld/btl/unit/parts.h"
#include "wld/fld/item/data.h"

namespace gor_Irai {

// FAKE: `used` keeps its loads: the chosen request's title.
__attribute__((used)) const char* g_Wrk12;
extern __attribute__((visibility("hidden"))) s32 g_Wrk11;

/** Starts the board, works out the hint level of the request in progress and returns it. */
void StartIrai();
void PrepareHintLevel();
s32 GetProgressHintLevel();
/** The client message of request `no` (from 1), and the hint message of the request in progress. */
const char* GetIraiClient(s32 no);
const char* GetHintMsg();

}  // namespace gor_Irai

/** The message labels of each request's client, contents and title (the static initialiser fills them). */
static const wld::btl::unit::UnitWork s_IraiClients[gor_Irai::IRAI_MAX] = {
    "irai_client_01",
    "irai_client_02",
    "irai_client_03",
    "irai_client_04",
    "irai_client_05",
    "irai_client_06",
    "irai_client_07",
    "irai_client_08",
    "irai_client_09",
    "irai_client_10",
    "irai_client_11",
    "irai_client_12",
    "irai_client_13",
    "irai_client_14",
    "irai_client_15",
    "irai_client_16",
    "irai_client_17",
    "irai_client_18",
    "irai_client_19",
    "irai_client_20",
    "irai_client_21",
    "irai_client_22",
    "irai_client_23",
    "irai_client_24",
    "irai_client_25",
    "irai_client_26",
    "irai_client_27",
    "irai_client_28",
    "irai_client_29",
    "irai_client_30",
};
/** Read by the select window (ui::hud::SelectWindow::drawRow). */
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) extern const wld::btl::unit::UnitWork s_IraiContents[gor_Irai::IRAI_MAX] = {
    "irai_contents_01",
    "irai_contents_02",
    "irai_contents_03",
    "irai_contents_04",
    "irai_contents_05",
    "irai_contents_06",
    "irai_contents_07",
    "irai_contents_08",
    "irai_contents_09",
    "irai_contents_10",
    "irai_contents_11",
    "irai_contents_12",
    "irai_contents_13",
    "irai_contents_14",
    "irai_contents_15",
    "irai_contents_16",
    "irai_contents_17",
    "irai_contents_18",
    "irai_contents_19",
    "irai_contents_20",
    "irai_contents_21",
    "irai_contents_22",
    "irai_contents_23",
    "irai_contents_24",
    "irai_contents_25",
    "irai_contents_26",
    "irai_contents_27",
    "irai_contents_28",
    "irai_contents_29",
    "irai_contents_30",
};
static const wld::btl::unit::UnitWork s_IraiTitles[gor_Irai::IRAI_MAX] = {
    "irai_43",
    "irai_44",
    "irai_45",
    "irai_46",
    "irai_47",
    "irai_48",
    "irai_49",
    "irai_50",
    "irai_51",
    "irai_52",
    "irai_53",
    "irai_54",
    "irai_55",
    "irai_56",
    "irai_57",
    "irai_58",
    "irai_59",
    "irai_60",
    "irai_61",
    "irai_62",
    "irai_63",
    "irai_64",
    "irai_65",
    "irai_66",
    "irai_67",
    "irai_68",
    "irai_69",
    "irai_70",
    "irai_71",
    "irai_72",
};

/** The text of the last message read, as UTF-8. */
extern __attribute__((visibility("hidden"))) char g_HelpText[0xa00];

/** The key items each request gives Mario, taken back when it is cancelled. */
static const char* const s_ItemsNone[] = {""};
static const char* const s_ItemsHouseKey[] = {"ITEM_KEY_IRAI_HOUSE_KEY", ""};
static const char* const s_ItemsButsu[] = {"ITEM_KEY_IRAI_BUTSU", ""};
static const char* const s_ItemsPants[] = {"ITEM_KEY_SENSYU_PANTS", ""};
static const char* const s_ItemsPikkyoro[] = {"ITEM_KEY_PIKKYORO_B2", ""};
static const char* const s_ItemsKairanban[] = {"ITEM_KEY_KAIRANBAN", ""};
static const char* const s_ItemsRing[] = {"ITEM_KEY_WEDDING_RING", ""};
static const char* const s_ItemsMagazine[] = {"ITEM_KEY_PROWRES_MAGAZINE", ""};
static const char* const s_ItemsOtodoke[] = {"ITEM_KEY_IRAI_OTODOKEMONO", ""};
static const char* const s_ItemsPresent[] = {"ITEM_KEY_PRESENT", ""};
static const char* const* const s_IraiItems[gor_Irai::IRAI_MAX] = {
    s_ItemsHouseKey,
    s_ItemsButsu,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsPants,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsPikkyoro,
    s_ItemsKairanban,
    s_ItemsNone,
    s_ItemsRing,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsMagazine,
    s_ItemsNone,
    s_ItemsOtodoke,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsNone,
    s_ItemsPresent,
    s_ItemsNone,
};

/** The text a script value holds, or null. */
static inline const char* GetIraiStr(const wld::btl::unit::UnitWork& w) {
    if (w.m_Type == wld::btl::unit::UNITWORK_STRING) {
        return w.m_Value.str;
    }
    if (w.m_Type == wld::btl::unit::UNITWORK_POINTER) {
        return static_cast<const char*>(w.m_Value.pointer);
    }
    if (w.m_Type == wld::btl::unit::UNITWORK_INT) {
        return reinterpret_cast<const char*>(w.m_Value.i);
    }
    return nullptr;
}

/** The message label of the client of request `no` (from 1). */
const char* gor_Irai::GetIraiClient(s32 no) {
    return GetIraiStr(s_IraiClients[no - 1]);
}

namespace gor_Irai {

const char* const g_HintTips[IRAI_MAX + 1][7] = {
    {"", "", "", "", "", "", ""},  // 0
    {"", "irai_hint_ui_01_00", "", "", "", "", ""},  // 1
    {"", "", "", "", "", "", ""},  // 2
    {"", "", "", "", "", "", ""},  // 3
    {"", "irai_hint_ui_04_00", "irai_hint_ui_04_01", "irai_hint_ui_04_02", "", "", ""},  // 4
    {"", "", "", "", "", "", ""},  // 5
    {"", "", "", "", "", "", ""},  // 6
    {"irai_hint_ui_07_00", "", "", "", "", "", ""},  // 7
    {"", "", "", "", "", "", ""},  // 8
    {"", "irai_hint_ui_09_00", "", "", "", "", ""},  // 9
    {"irai_hint_ui_10_00", "", "", "", "", "", ""},  // 10
    {"", "", "", "", "", "", ""},  // 11
    {"irai_hint_ui_12_00", "", "", "", "", "", ""},  // 12
    {"", "irai_hint_ui_13_01", "", "", "", "", ""},  // 13
    {"irai_hint_ui_14_00", "irai_hint_ui_14_01", "irai_hint_ui_14_02", "", "", "", ""},  // 14
    {"", "irai_hint_ui_15_00", "irai_hint_ui_15_01", "", "", "", ""},  // 15
    {"irai_hint_ui_16_00", "irai_hint_ui_16_01", "", "", "", "", ""},  // 16
    {"", "irai_hint_ui_17_00", "irai_hint_ui_17_01", "irai_hint_ui_17_02", "", "", ""},  // 17
    {"", "irai_hint_ui_18_00", "", "", "", "", ""},  // 18
    {"", "irai_hint_ui_19_00", "", "", "", "", ""},  // 19
    {"", "", "", "", "", "", ""},  // 20
    {"irai_hint_ui_21_00", "irai_hint_ui_21_01", "", "", "", "", ""},  // 21
    {"irai_hint_ui_22_00", "", "", "", "", "", ""},  // 22
    {"", "", "", "", "", "", ""},  // 23
    {"", "irai_hint_ui_24_00", "", "", "", "", ""},  // 24
    {"", "", "irai_hint_ui_25_01", "irai_hint_ui_25_02", "irai_hint_ui_25_03", "", ""},  // 25
    {"irai_hint_ui_26_00", "", "", "", "", "", ""},  // 26
    {"", "irai_hint_ui_27_00", "", "", "", "", ""},  // 27
    {"", "", "", "", "", "", ""},  // 28
    {"", "irai_hint_ui_29_00", "irai_hint_ui_29_01", "irai_hint_ui_29_02", "irai_hint_ui_29_03", "", ""},  // 29
    {"", "irai_hint_ui_30_00", "", "", "", "", ""},  // 30
};

}  // namespace gor_Irai

/** The hint message of each request at each hint level from 1, as the scripts read it. */
static const char* const s_HintMsg[31][7] = {
    {"", "", "", "", "", "", ""},  // 0
    {"", "irai_hint_012", "", "", "", "", ""},  // 1
    {"", "", "", "", "", "", ""},  // 2
    {"", "", "", "", "", "", ""},  // 3
    {"", "irai_hint_017", "irai_hint_018", "irai_hint_019", "", "", ""},  // 4
    {"", "", "", "", "", "", ""},  // 5
    {"", "", "", "", "", "", ""},  // 6
    {"irai_hint_021", "", "", "", "", "", ""},  // 7
    {"", "", "", "", "", "", ""},  // 8
    {"", "irai_hint_022", "", "", "", "", ""},  // 9
    {"irai_hint_023", "", "", "", "", "", ""},  // 10
    {"", "", "", "", "", "", ""},  // 11
    {"irai_hint_056", "", "", "", "", "", ""},  // 12
    {"", "irai_hint_025", "", "", "", "", ""},  // 13
    {"irai_hint_026", "irai_hint_027", "irai_hint_055", "", "", "", ""},  // 14
    {"", "irai_hint_028", "irai_hint_029", "", "", "", ""},  // 15
    {"irai_hint_057", "irai_hint_030", "", "", "", "", ""},  // 16
    {"", "irai_hint_031", "irai_hint_032", "irai_hint_033", "", "", ""},  // 17
    {"", "irai_hint_034", "", "", "", "", ""},  // 18
    {"", "irai_hint_035", "", "", "", "", ""},  // 19
    {"", "", "", "", "", "", ""},  // 20
    {"irai_hint_037", "irai_hint_038", "", "", "", "", ""},  // 21
    {"irai_hint_039", "", "", "", "", "", ""},  // 22
    {"", "", "", "", "", "", ""},  // 23
    {"", "irai_hint_040", "", "", "", "", ""},  // 24
    {"", "", "irai_hint_042", "irai_hint_043", "irai_hint_044", "", ""},  // 25
    {"irai_hint_046", "", "", "", "", "", ""},  // 26
    {"", "irai_hint_047", "", "", "", "", ""},  // 27
    {"", "", "", "", "", "", ""},  // 28
    {"", "irai_hint_048", "irai_hint_049", "irai_hint_050", "irai_hint_051", "", ""},  // 29
    {"", "irai_hint_054", "", "", "", "", ""},  // 30
};

/** The label of the current hint for the running request, or "" when there is none. */
const char* gor_Irai::GetHintMsg() {
    PrepareHintLevel();
    s32 num = pouch::g_Switch->getGsw("GSW_IRI_NUM");
    s32 level = pouch::g_Switch->getGsw("GSW_IRI_HINT_LEVEL");
    return level > 0 ? g_HintTips[num][level - 1] : "";
}

/** Starts the work of the request board. */
static void irai_start_func() {
    gor_Irai::StartIrai();
    as::Context::current()->done();
}

/** Cancels request `num`: the board is started over and the key items it gave are taken back. */
static void irai_cancel_func(s32 num) {
    gor_Irai::StartIrai();
    const char* const* items = s_IraiItems[num - 1];
    const char* item = *items;
    while (*item != '\0') {
        while (pouch::g_PouchData->checkItem(item) > 0) {
            pouch::g_PouchData->removeItem(item);
        }
        item = *++items;
    }
    as::Context::current()->done();
}

/** The text of message `label` (a string value, or none) as UTF-8, in g_HelpText. */
static const char* LoadIraiText(const wld::btl::unit::UnitWork& label) {
    const char* name;
    switch (label.m_Type) {
    case wld::btl::unit::UNITWORK_INT:
        name = reinterpret_cast<const char*>(label.m_Value.i);
        break;
    case wld::btl::unit::UNITWORK_POINTER:
        name = static_cast<const char*>(label.m_Value.pointer);
        break;
    case wld::btl::unit::UNITWORK_STRING:
        name = label.m_Value.str;
        break;
    default:
        name = nullptr;
        break;
    }
    if (name != nullptr) {
        u16 text[0x400];
        msg::g_Manager->copyLabelText(text, 0x800, name, false, false, false);
        nn::util::ConvertStringUtf16NativeToUtf8(g_HelpText, sizeof(g_HelpText), text);
    } else {
        g_HelpText[0] = '\0';
    }
    return g_HelpText;
}

/** Makes the board: the requests open by the story's progress, and the texts of all of them. */
static void irai_init_func() {
    gor_Irai::g_Work = nullptr;
    gor_Irai::g_Wrk00 = 0;
    gor_Irai::g_Wrk12 = nullptr;
    gor_Irai::g_Wrk11 = 0;
    gor_Irai::IraiWork* work =
        static_cast<gor_Irai::IraiWork*>(g_ScriptAllocator.Allocate(sizeof(gor_Irai::IraiWork), 0x20));
    gor_Irai::g_Work = work;
    for (s32 i = 0; i < gor_Irai::IRAI_MAX; i++) {
        work->m_List[i] = 0;
    }
    work->m_State = 0;
    for (s32 i = 0; i < 6; i++) {
        work->m_List[i] = i + 1;
    }

    u32 num = 6;
    if (pouch::GswEvent().CompareLE("STG1_17")) {
        s32* list = gor_Irai::g_Work->m_List;
        list[num++] = 7;
        list[num++] = 8;
        list[num++] = 9;
    }
    if (pouch::GswEvent().CompareLE("STG2_25")) {
        s32* list = gor_Irai::g_Work->m_List;
        list[num++] = 10;
        list[num++] = 11;
        list[num++] = 12;
    }
    if (pouch::GswEvent().CompareLE("STG3_32")) {
        s32* list = gor_Irai::g_Work->m_List;
        list[num++] = 13;
        list[num++] = 14;
        list[num++] = 15;
    }
    if (pouch::GswEvent().CompareLE("STG4_15_05")) {
        s32* list = gor_Irai::g_Work->m_List;
        list[num++] = 16;
        list[num++] = 18;
    }
    if (pouch::GswEvent().CompareLE("STG5_43")) {
        s32* list = gor_Irai::g_Work->m_List;
        list[num++] = 20;
        list[num++] = 21;
    }
    if (pouch::GswEvent().CompareLE("STG5_END")) {
        s32* list = gor_Irai::g_Work->m_List;
        list[num++] = 19;
    }
    if (pouch::GswEvent().CompareLE("STG6_54")) {
        s32* list = gor_Irai::g_Work->m_List;
        list[num++] = 22;
        list[num++] = 23;
        list[num++] = 24;
    }
    if (pouch::GswEvent().CompareLE("STG7_20")) {
        s32* list = gor_Irai::g_Work->m_List;
        list[num++] = 17;
        list[num++] = 25;
        list[num++] = 27;
        if (pouch::g_Switch->getGswf("GSWF_IRI_COMP_18")) {
            gor_Irai::g_Work->m_List[num++] = 26;
        }
    }
    bool stage8 = pouch::GswEvent().CompareLE("STG8_16");
    gor_Irai::IraiWork* last = gor_Irai::g_Work;
    if (stage8) {
        s32* list = last->m_List;
        list[num++] = 28;
        list[num++] = 29;
        list[num++] = 30;
    }
    last->m_Num = num;

    for (s32 i = 0; i < gor_Irai::IRAI_MAX; i++) {
        const char* client = LoadIraiText(s_IraiClients[i]);
        nn::util::Strlcpy(gor_Irai::g_Work->m_Client[i], client, sizeof(gor_Irai::g_Work->m_Client[i]));
        const char* contents = LoadIraiText(s_IraiContents[i]);
        last = gor_Irai::g_Work;
        nn::util::Strlcpy(last->m_Contents[i], contents, sizeof(last->m_Contents[i]));
    }
    last->m_Cursor = 0;
    last->m_Top = 0;
    last->m_Select = 0;
    last->m_Result[0] = 0;
    last->m_Result[1] = 0;
    as::Context::current()->done();
}

/** Takes the chosen request's title for the script. */
static void irai_check_func() {
    if (gor_Irai::g_Wrk00 == -1) {
        gor_Irai::g_Wrk12 = nullptr;
    } else {
        gor_Irai::g_Wrk12 = GetIraiStr(s_IraiTitles[gor_Irai::g_Wrk00 - 1]);
    }
    gor_Irai::g_Wrk11 = gor_Irai::g_Wrk00;
    as::Context::current()->done();
}

/** Frees the work of the request board. */
static void irai_end_func() {
    g_ScriptAllocator.Free(gor_Irai::g_Work);
    as::Context::current()->done();
}

/**
 * For request 29, sets the flag of the hint on what present to buy: it depends on the present asked for and
 * on request 18.
 */
static void set_buy_hint_flag() {
    if (pouch::g_Switch->getGsw("GSW_IRI_NUM") == 29 && !pouch::g_Switch->getGswf("GSWF_IRI_29_NARIKINMAMA") &&
        pouch::g_PouchData->checkItem("ITEM_KEY_PRESENT") == 0 && pouch::g_Switch->getGswf("GSWF_IRI_29_KONARIKIN")) {
        switch (pouch::g_Switch->getGsw("GSW_IRI_29_PRESENT")) {
        case 0: {
            bool comp = pouch::g_Switch->getGswf("GSWF_IRI_COMP_18");
            pouch::Switch* sw = pouch::g_Switch;
            if (comp) {
                sw->setGswf("GSWF_IRI_29_BUY_HINT_MAKE_CAKE", true);
            } else {
                sw->setGswf("GSWF_IRI_29_BUY_HINT_NOT_MAKE_CAKE", true);
            }
            break;
        }
        case 1:
            pouch::g_Switch->setGswf("GSWF_IRI_29_BUY_HINT_MANGO", true);
            break;
        default:
            pouch::g_Switch->setGswf("GSWF_IRI_29_BUY_HINT_SHISSHI", true);
            break;
        }
    }
    as::Context::current()->done();
}

/** How many hints the progress of the running request opens. */
static s32 get_progress_hint_level() {
    s32 level = gor_Irai::GetProgressHintLevel();
    as::Context::current()->done();
    return level;
}

/** Sets the hint level of the running request for GetHintMsg. */
static void prepare_hint_level() {
    gor_Irai::PrepareHintLevel();
    as::Context::current()->done();
}

/** The label of the hint that fits the running request's progress, or "". */
static as::string get_progress_irai_hint_msg() {
    s32 num = pouch::g_Switch->getGsw("GSW_IRI_NUM");
    s32 level = gor_Irai::GetProgressHintLevel();
    const char* msg = level > 0 ? s_HintMsg[num][level - 1] : "";
    as::Context::current()->done();
    return msg;
}

/** The label of the hint at the level kept in GSW_IRI_HINT_LEVEL, or "". */
static as::string get_irai_hint_msg() {
    s32 num = pouch::g_Switch->getGsw("GSW_IRI_NUM");
    s32 level = pouch::g_Switch->getGsw("GSW_IRI_HINT_LEVEL");
    const char* msg = level > 0 ? s_HintMsg[num][level - 1] : "";
    as::Context::current()->done();
    return msg;
}

/** The request chosen on the board. */
static s32 get_irai_wrk00() {
    as::Context::current()->done();
    return gor_Irai::g_Wrk00;
}

/** The title of the request chosen on the board, or "". */
static as::string get_irai_wrk12() {
    as::Context::current()->done();
    if (gor_Irai::g_Wrk12 == nullptr) {
        return "";
    }
    return gor_Irai::g_Wrk12;
}

/** The number of the request chosen on the board. */
static s32 get_irai_wrk11() {
    as::Context::current()->done();
    return gor_Irai::g_Wrk11;
}

/**
 * For request 29, raises the hint level to the present Mario has to buy once its hint flag is set (2 to 5),
 * or puts it back to 1.
 */
void gor_Irai::PrepareHintLevel() {
    if (pouch::g_Switch->getGsw("GSW_IRI_NUM") != 29) {
        return;
    }
    s32 present;
    if (pouch::g_Switch->getGswf("GSWF_IRI_29_NARIKINMAMA")) {
        present = -3;
    } else if (pouch::g_PouchData->checkItem("ITEM_KEY_PRESENT") != 0) {
        present = 4;
    } else if (!pouch::g_Switch->getGswf("GSWF_IRI_29_KONARIKIN")) {
        present = -1;
    } else {
        s32 kind = pouch::g_Switch->getGsw("GSW_IRI_29_PRESENT");
        if (kind == 1) {
            present = 2;
        } else if (kind == 0) {
            present = !pouch::g_Switch->getGswf("GSWF_IRI_COMP_18");
        } else {
            present = 3;
        }
    }
    if (pouch::g_Switch->getGsw("GSW_IRI_HINT_LEVEL") == 0) {
        return;
    }
    const char* flag;
    switch (present) {
    case 0:
        flag = "GSWF_IRI_29_BUY_HINT_MAKE_CAKE";
        break;
    case 1:
        flag = "GSWF_IRI_29_BUY_HINT_NOT_MAKE_CAKE";
        break;
    case 2:
        flag = "GSWF_IRI_29_BUY_HINT_MANGO";
        break;
    case 3:
        flag = "GSWF_IRI_29_BUY_HINT_SHISSHI";
        break;
    default:
        return;
    }
    present += 2;
    bool bought = pouch::g_Switch->getGswf(flag);
    pouch::g_Switch->setGsw("GSW_IRI_HINT_LEVEL", bought ? present : 1);
}

/**
 * The hint level the request in progress has reached by its flags and items: 1 at its start, -1 once it is
 * done (no hint), 0 for none.
 */
s32 gor_Irai::GetProgressHintLevel() {
    switch (pouch::g_Switch->getGsw("GSW_IRI_NUM")) {
    case 1:
        if (pouch::g_PouchData->checkItem("ITEM_KEY_IRAI_HOUSE_KEY") != 0) {
            return -1;
        }
        return pouch::g_Switch->getGswf("GSWF_IRI_FLAG_01_00") ? 2 : 1;
    case 2:
        return pouch::g_Switch->getGswf("GSWF_IRI_FLAG_02_01") ? -1 : 1;
    case 3:
    case 5:
    case 6:
    case 7:
    case 8:
    case 10:
    case 11:
    case 12:
    case 22:
    case 23:
    case 26:
    case 28:
        break;
    case 4:
        if (pouch::g_Switch->getGswf("GSWF_IRI_FLAG_04_02")) {
            return 4;
        }
        if (pouch::g_Switch->getGswf("GSWF_IRI_FLAG_04_01")) {
            return 3;
        }
        return pouch::g_Switch->getGswf("GSWF_IRI_FLAG_04_00") ? 2 : 1;
    case 9:
        return pouch::g_Switch->getGswf("GSWF_IRI_09_TALK") ? 2 : 1;
    case 13:
        if (!pouch::g_Switch->getGswf("GSWF_IRI_13_RENRAKU")) {
            return 1;
        }
        return pouch::g_PouchData->checkItem("ITEM_KEY_SENSYU_PANTS") != 0 ? 2 : -1;
    case 14:
        if (pouch::g_Switch->getGswf("GSWF_IRI_14_MADOWASE")) {
            return 3;
        }
        return pouch::g_Switch->getGswf("GSWF_IRI_14_TALK_KINOBESU") ? 2 : 1;
    case 15:
        if (pouch::g_Switch->getGswf("GSWF_IRI_15_HOTDOG2")) {
            return 3;
        }
        return pouch::g_Switch->getGswf("GSWF_IRI_15_TALK") ? 2 : 1;
    case 16:
        if (pouch::g_Switch->getGswf("GSWF_IRI_16_BADGE")) {
            return -1;
        }
        return pouch::g_Switch->getGswf("GSWF_IRI_16_TALK") ? 2 : 1;
    case 17:
        if (pouch::g_Switch->getGswf("GSWF_IRI_17_NOK")) {
            return 4;
        }
        if (pouch::g_Switch->getGswf("GSWF_IRI_17_MRI")) {
            return 3;
        }
        return pouch::g_Switch->getGswf("GSWF_IRI_17_USU") ? 2 : 1;
    case 18:
        if (pouch::g_PouchData->checkItem("ITEM_KEY_COOKING__BOOK") != 0) {
            return -1;
        }
        return pouch::g_Switch->getGswf("GSWF_IRI_18_TALK") ? 2 : 1;
    case 19:
        if (pouch::g_Switch->getGswf("GSWF_IRI_19_RING")) {
            return -1;
        }
        return pouch::g_Switch->getGswf("GSWF_IRI_19_TALK") ? 2 : 1;
    case 20:
        return pouch::g_Switch->getGswf("GSWF_IRI_20_MASTER") ? -1 : 1;
    case 21:
        return pouch::g_Switch->getGswf("GSWF_IRI_21_TALK") ? 2 : 1;
    case 24:
        return pouch::g_Switch->getGswf("GSWF_IRI_24_TALK") ? 2 : 1;
    case 25:
        if (pouch::g_Switch->getGswf("GSWF_IRI_25_WHITE_OTODOKE")) {
            return -1;
        }
        if (pouch::g_Switch->getGswf("GSWF_IRI_25_NARIKINPAPA")) {
            return 6;
        }
        if (pouch::g_Switch->getGswf("GSWF_IRI_25_TOU_MASTER")) {
            return 5;
        }
        if (pouch::g_Switch->getGswf("GSWF_IRI_25_DEALE")) {
            return 4;
        }
        if (pouch::g_Switch->getGswf("GSWF_IRI_25_BOMHEI")) {
            return 3;
        }
        return pouch::g_Switch->getGswf("GSWF_IRI_25_OTODOKEMONO") ? 2 : 1;
    case 27:
        return pouch::g_Switch->getGswf("GSWF_IRI_27_TALK") ? 2 : 1;
    case 29:
        if (pouch::g_Switch->getGswf("GSWF_IRI_29_NARIKINMAMA")) {
            return -1;
        }
        if (pouch::g_PouchData->checkItem("ITEM_KEY_PRESENT") != 0) {
            return 6;
        }
        if (!pouch::g_Switch->getGswf("GSWF_IRI_29_KONARIKIN")) {
            return 1;
        }
        switch (pouch::g_Switch->getGsw("GSW_IRI_29_PRESENT")) {
        case 1:
            return 4;
        case 0:
            return pouch::g_Switch->getGswf("GSWF_IRI_COMP_18") ? 2 : 3;
        default:
            return 5;
        }
    case 30:
        if (pouch::g_Switch->getGswf("GSWF_IRI_30_BOMB_RAKUGAKI")) {
            return -1;
        }
        if (pouch::g_Switch->getGswf("GSWF_IRI_30_RAKUGAKI_TOUCH")) {
            return 2;
        }
        return pouch::g_Switch->getGswf("GSWF_IRI_30_TALK") ? 2 : 1;
    default:
        return 0;
    }
    return 1;
}

/** Clears every request's flags and values, for a new request. */
void gor_Irai::StartIrai() {
    pouch::g_Switch->setGswf("GSWF_IRI_ITEM_01_HOUSE_KEY", false);
    pouch::g_Switch->setGswf("GSWF_IRI_FLAG_01_00", false);
    pouch::g_Switch->setGswf("GSWF_IRI_FLAG_02_00", false);
    pouch::g_Switch->setGswf("GSWF_IRI_FLAG_02_01", false);
    pouch::g_Switch->setGswf("GSWF_IRI_FLAG_04_00", false);
    pouch::g_Switch->setGswf("GSWF_IRI_FLAG_04_01", false);
    pouch::g_Switch->setGswf("GSWF_IRI_FLAG_04_02", false);
    pouch::g_Switch->setGswf("GSWF_IRI_FLAG_04_03", false);
    pouch::g_Switch->setGswf("GSWF_IRI_FLAG_05_00", false);
    pouch::g_Switch->setGswf("GSWF_IRI_FLAG_06_00", false);
    pouch::g_Switch->setGswf("GSWF_IRI_09_TALK", false);
    pouch::g_Switch->setGsw("GSW_IRI_09_FLOWER", 0);
    pouch::g_Switch->setGswf("GSWF_IRI_12_TALK_KINO", false);
    pouch::g_Switch->setGswf("GSWF_IRI_12_TALK_MAKKINO", false);
    pouch::g_Switch->setGswf("GSWF_IRI_12_MAKKINO_RETURN", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_TALK_KINOSIKOWA", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_RENRAKU", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_TALK_KURIDO", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_00", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_01", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_02", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_03", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_04", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_05", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_06", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_07", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_08", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_09", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_10", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_11", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_12", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_13", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_14", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_15", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_16", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_17", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_18", false);
    pouch::g_Switch->setGswf("GSWF_IRI_13_PANTS_19", false);
    pouch::g_Switch->setGswf("GSWF_IRI_14_TALK_KINOBESU", false);
    pouch::g_Switch->setGswf("GSWF_IRI_14_MADOWASE", false);
    pouch::g_Switch->setGswf("GSWF_IRI_15_TALK", false);
    pouch::g_Switch->setGswf("GSWF_IRI_15_HOTDOG1", false);
    pouch::g_Switch->setGswf("GSWF_IRI_15_HOTDOG2", false);
    pouch::g_Switch->setGswf("GSWF_IRI_16_TALK", false);
    pouch::g_Switch->setGswf("GSWF_IRI_16_CLOUD", false);
    pouch::g_Switch->setGswf("GSWF_IRI_16_BADGE", false);
    // The pikkyoro's collected flag, so that it can be found again.
    // FAKE: the lambda keeps the read of `pouch::g_Switch` after the call of `GetCollectedFlag`.
    ([](const char* f) { pouch::g_Switch->setGswf(f, false); })(
        wld::fld::item::GetCollectedFlag("ITEM_KEY_PIKKYORO_B2").c_str());
    pouch::g_Switch->setGswf("GSWF_IRI_17_USU", false);
    pouch::g_Switch->setGswf("GSWF_IRI_17_MRI", false);
    pouch::g_Switch->setGswf("GSWF_IRI_17_NOK", false);
    pouch::g_Switch->setGswf("GSWF_IRI_18_TALK", false);
    pouch::g_Switch->setGswf("GSWF_IRI_19_TALK", false);
    pouch::g_Switch->setGswf("GSWF_IRI_19_RING", false);
    pouch::g_Switch->setGswf("GSWF_IRI_20_TALK", false);
    pouch::g_Switch->setGswf("GSWF_IRI_20_MASTER", false);
    pouch::g_Switch->setGswf("GSWF_IRI_21_TALK", false);
    pouch::g_Switch->setGswf("GSWF_IRI_22_TALK", false);
    pouch::g_Switch->setGsw("GSW_IRI_22_SYOKUZAI", 0);
    pouch::g_Switch->setGswf("GSWF_IRI_24_TALK", false);
    pouch::g_Switch->setGswf("GSWF_IRI_25_OTODOKEMONO", false);
    pouch::g_Switch->setGswf("GSWF_IRI_25_BOMHEI", false);
    pouch::g_Switch->setGswf("GSWF_IRI_25_DEALE", false);
    pouch::g_Switch->setGswf("GSWF_IRI_25_TOU_MASTER", false);
    pouch::g_Switch->setGswf("GSWF_IRI_25_NARIKINPAPA", false);
    pouch::g_Switch->setGswf("GSWF_IRI_25_WHITE_OKOSU", false);
    pouch::g_Switch->setGswf("GSWF_IRI_25_WHITE_OTODOKE", false);
    pouch::g_Switch->setGswf("GSWF_IRI_27_TALK", false);
    pouch::g_Switch->setGswf("GSWF_IRI_28_TALK", false);
    pouch::g_Switch->setGsw("GSW_IRI_28_DEAD", 0);
    pouch::g_Switch->setGswf("GSWF_IRI_29_KONARIKIN", false);
    pouch::g_Switch->setGswf("GSWF_IRI_29_NARIKINMAMA", false);
    pouch::g_Switch->setGswf("GSWF_IRI_29_BUY_HINT_MAKE_CAKE", false);
    pouch::g_Switch->setGswf("GSWF_IRI_29_BUY_HINT_NOT_MAKE_CAKE", false);
    pouch::g_Switch->setGswf("GSWF_IRI_29_BUY_HINT_MANGO", false);
    pouch::g_Switch->setGswf("GSWF_IRI_29_BUY_HINT_SHISSHI", false);
    pouch::g_Switch->setGsw("GSW_IRI_29_PRESENT", 0);
    pouch::g_Switch->setGswf("GSWF_IRI_30_TALK", false);
    pouch::g_Switch->setGsw("GSW_IRI_HINT_LEVEL", 0);
}

/** The script API of namespace `gor_Irai`. */
static as::RegisterGlobalFunction s_irai_start_func("gor_Irai", asFUNCTION(irai_start_func), "void irai_start_func()");
static as::RegisterGlobalFunction s_irai_cancel_func("gor_Irai", asFUNCTION(irai_cancel_func), "void irai_cancel_func(as_s32 num)");
static as::RegisterGlobalFunction s_irai_init_func("gor_Irai", asFUNCTION(irai_init_func), "void irai_init_func()");
static as::RegisterGlobalFunction s_irai_check_func("gor_Irai", asFUNCTION(irai_check_func), "void irai_check_func()");
static as::RegisterGlobalFunction s_irai_end_func("gor_Irai", asFUNCTION(irai_end_func), "void irai_end_func()");
static as::RegisterGlobalFunction s_get_progress_hint_level("gor_Irai", asFUNCTION(get_progress_hint_level), "int get_progress_hint_level()");
static as::RegisterGlobalFunction s_prepare_hint_level("gor_Irai", asFUNCTION(prepare_hint_level), "void prepare_hint_level()");
static as::RegisterGlobalFunction s_set_buy_hint_flag("gor_Irai", asFUNCTION(set_buy_hint_flag), "void set_buy_hint_flag()");
static as::RegisterGlobalFunction s_get_progress_irai_hint_msg("gor_Irai", asFUNCTION(get_progress_irai_hint_msg), "string get_progress_irai_hint_msg()");
static as::RegisterGlobalFunction s_get_irai_hint_msg("gor_Irai", asFUNCTION(get_irai_hint_msg), "string get_irai_hint_msg()");
static as::RegisterGlobalFunction s_get_irai_wrk00("gor_Irai", asFUNCTION(get_irai_wrk00), "as_s32 get_irai_wrk00()");
static as::RegisterGlobalFunction s_get_irai_wrk12("gor_Irai", asFUNCTION(get_irai_wrk12), "string get_irai_wrk12()");
static as::RegisterGlobalFunction s_get_irai_wrk11("gor_Irai", asFUNCTION(get_irai_wrk11), "as_s32 get_irai_wrk11()");
