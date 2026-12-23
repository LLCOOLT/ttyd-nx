// The script namespace `inn`: the inns, described to the natives by an InnInfo.

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/fld/npc/npc.h"

namespace inn {

// An inn as the script describes it (script type inn::InnInfo, a reference type).
class InnInfo {
public:
    InnInfo() : m_RefCount(0) {}
    ~InnInfo();

    // Notes one more user of the inn.
    // 0x7100699790
    void AddRef() { asAtomicInc(m_RefCount); }
    void Release();

    math::Vec3 get_breakfastPos() const { return m_BreakfastPos; }
    void set_breakfastPos(math::Vec3 v) { m_BreakfastPos = v; }
    math::Vec3 get_bed() const { return m_Bed; }
    void set_bed(math::Vec3 v) { m_Bed = v; }
    math::Vec3 get_bed_side() const { return m_BedSide; }
    void set_bed_side(math::Vec3 v) { m_BedSide = v; }
    math::Vec3 get_camPt() const { return m_CamPt; }
    void set_camPt(math::Vec3 v) { m_CamPt = v; }
    math::Vec3 get_camAt() const { return m_CamAt; }
    void set_camAt(math::Vec3 v) { m_CamAt = v; }
    math::Vec3 get_npctalk() const { return m_NpcTalk; }
    void set_npctalk(math::Vec3 v) { m_NpcTalk = v; }

    as::string m_HouseId;
    as::string m_Breakfast;  // the breakfast item
    math::Vec3 m_BreakfastPos;
    s32 m_Coin;  // the price
    math::Vec3 m_Bed;
    math::Vec3 m_BedSide;
    math::Vec3 m_CamPt;
    math::Vec3 m_CamAt;
    f32 m_CamFovy;
    f32 m_BedDeg;
    math::Vec3 m_NpcTalk;
    as::string m_Name;  // the innkeeper NPC
    CScriptArray* m_MsgLabel = nullptr;
    as::string m_CustomToBed;
    as::string m_CustomFromBed;
    s32 m_RefCount;
};
static_assert(sizeof(InnInfo) == 0x110, "InnInfo layout");

// 0x710069a7dc
InnInfo::~InnInfo() {}

// Notes one user less of the inn, and frees it after the last one.
// 0x7100699798
void InnInfo::Release() {
    if (asAtomicDec(m_RefCount) == 0) {
        if (m_MsgLabel != nullptr) {
            m_MsgLabel->Release();
        }
        delete this;
    }
}

// The inn being stayed at (0x71025b2758; Setup sets it). Hidden: main reaches it directly.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) InnInfo* g_Inn;

}  // namespace inn

using inn::InnInfo;
using inn::g_Inn;
using pouch::g_PouchData;

const s32 INN_MSG_0 = 0;
const s32 INN_MSG_1 = 1;
const s32 INN_MSG_2 = 2;
const s32 INN_MSG_3 = 3;
const s32 INN_MSG_4 = 4;
const s32 INN_MSG_5 = 5;
const s32 INN_MSG_6 = 6;
const s32 INN_MSG_7 = 7;
const s32 INN_MSG_8 = 8;
const s32 INN_MSG_9 = 9;
const s32 INN_MSG_10 = 10;
const s32 INN_MSG_11 = 11;
const s32 INN_MSG_12 = 12;
const s32 INN_MSG_13 = 13;

// A new inn without any details.
// 0x71006994a0
static InnInfo* CreateInnInfo() {
    InnInfo* info = new InnInfo();
    info->AddRef();
    return info;
}

// A new inn with all its details: the house, the breakfast and where it lies, the price, the bed,
// the camera, where Mario talks to the innkeeper, the innkeeper, the messages, and events of its
// own for going to bed and getting up.
// 0x7100699530
static InnInfo* CreateInnInfoWith(as::string houseId, as::string breakfast, math::Vec3 breakfastPos, s32 coin,
                                  math::Vec3 bed, math::Vec3 bed_side, math::Vec3 camPt, math::Vec3 camAt,
                                  f32 camFovy, f32 bedDeg, math::Vec3 npctalk, as::string name,
                                  CScriptArray* msg_label, as::string custom_to_bed, as::string custom_from_bed) {
    InnInfo* info = new InnInfo();
    info->m_HouseId = houseId;
    info->m_Breakfast = breakfast;
    info->m_BreakfastPos = breakfastPos;
    info->m_Coin = coin;
    info->m_Bed = bed;
    info->m_BedSide = bed_side;
    info->m_CamPt = camPt;
    info->m_CamAt = camAt;
    info->m_CamFovy = camFovy;
    info->m_BedDeg = bedDeg;
    info->m_NpcTalk = npctalk;
    info->m_Name = name;
    info->m_CustomToBed = custom_to_bed;
    info->m_CustomFromBed = custom_from_bed;
    if (msg_label == nullptr) {
        info->m_MsgLabel = nullptr;
    } else {
        info->m_MsgLabel = CScriptArray::Create(msg_label->GetArrayObjectType());
        info->m_MsgLabel->Resize(msg_label->GetSize());
        for (asUINT i = 0; i < msg_label->GetSize(); i++) {
            as::string label = *static_cast<as::string*>(msg_label->At(i));
            *static_cast<as::string*>(info->m_MsgLabel->At(i)) = label;
        }
        msg_label->Release();
    }
    info->AddRef();
    return info;
}

// 0x7100699960
// Makes `data` the inn being stayed at and gives its innkeeper the inn's talk event.
static void Setup(InnInfo* data) {
    wld::fld::npc::NpcHandle npc = wld::fld::npc::GetHandle(data->m_Name.c_str(), wld::fld::npc::NpcHandle());
    if (npc.get() != nullptr) {
        npc->setTalkEvent("inn::kinopio_house_talk_evt", as::ScriptHandle(as::Context::current()->m_Script.get()));
    }
    g_Inn = data;
    data->Release();
    as::Context::current()->done();
}

// The price for a night at the inn.
static s32 GetRyoukin() {
    as::Context::current()->done();
    return g_Inn->m_Coin;
}

// The name of the innkeeper.
static as::string GetNpcName() {
    as::Context::current()->done();
    return g_Inn->m_Name;
}

// The label of message `msg_id` of the inn.
static as::string GetMsg(s32 msg_id) {
    as::Context::current()->done();
    return *static_cast<as::string*>(g_Inn->m_MsgLabel->At(msg_id));
}

// 0x7100699e20
// Whether Mario's HP, FP and star power and every partner's HP are full. The partner search stops
// at the first one not full; main returns through a branch on the last test.
static bool CheckMaxPower() {
    s32 i;
    for (i = 0; i < pouch::PARTY_COUNT; i++) {
        const pouch::PouchParty& party = g_PouchData->party[i];
        if (party.joined && party.hp != party.maxHp) {
            break;
        }
    }
    bool partiesFull = i == pouch::PARTY_COUNT;
    as::Context::current()->done();
    if (g_PouchData->hp == g_PouchData->maxHp && g_PouchData->fp == g_PouchData->maxFp &&
        (partiesFull & (g_PouchData->ap == g_PouchData->maxAp))) {
        return true;
    }
    return false;
}

// The event of its own that the inn uses when Mario goes to bed, empty for the usual one.
static as::string GetToBedEvent() {
    as::Context::current()->done();
    return g_Inn->m_CustomToBed;
}

// The event of its own that the inn uses when Mario gets up, empty for the usual one.
static as::string GetFromBedEvent() {
    as::Context::current()->done();
    return g_Inn->m_CustomFromBed;
}

// Where the camera is, what it looks at and how wide its view is while Mario sleeps.
static void GetCameraPos(math::Vec3& camPt, math::Vec3& camAt, f32& camFovy) {
    InnInfo* info = g_Inn;
    camPt = info->m_CamPt;
    camAt = info->m_CamAt;
    camFovy = info->m_CamFovy;
    as::Context::current()->done();
}

// Where Mario lies in bed.
static math::Vec3 GetBedPos() {
    as::Context::current()->done();
    return g_Inn->m_Bed;
}

// Where Mario stands beside the bed.
static math::Vec3 GetBedSidePos() {
    as::Context::current()->done();
    return g_Inn->m_BedSide;
}

// The direction in which the bed stands, in degrees.
static f32 GetBedDeg() {
    as::Context::current()->done();
    return g_Inn->m_BedDeg;
}

// Where Mario stands to talk to the innkeeper.
static math::Vec3 GetNpcTalkPos() {
    as::Context::current()->done();
    return g_Inn->m_NpcTalk;
}

// The id of the house the inn is in.
static as::string GetHouseId() {
    as::Context::current()->done();
    return g_Inn->m_HouseId;
}

// The item served as breakfast.
static as::string GetBreakfastName() {
    as::Context::current()->done();
    return g_Inn->m_Breakfast;
}

// Where the breakfast lies.
static math::Vec3 GetBreakfastPos() {
    as::Context::current()->done();
    return g_Inn->m_BreakfastPos;
}

// The script API of namespace `inn`.
static as::RegisterGlobalProperty s_INN_MSG_0("inn", "const as_s32 INN_MSG_0", &INN_MSG_0);
static as::RegisterGlobalProperty s_INN_MSG_1("inn", "const as_s32 INN_MSG_1", &INN_MSG_1);
static as::RegisterGlobalProperty s_INN_MSG_2("inn", "const as_s32 INN_MSG_2", &INN_MSG_2);
static as::RegisterGlobalProperty s_INN_MSG_3("inn", "const as_s32 INN_MSG_3", &INN_MSG_3);
static as::RegisterGlobalProperty s_INN_MSG_4("inn", "const as_s32 INN_MSG_4", &INN_MSG_4);
static as::RegisterGlobalProperty s_INN_MSG_5("inn", "const as_s32 INN_MSG_5", &INN_MSG_5);
static as::RegisterGlobalProperty s_INN_MSG_6("inn", "const as_s32 INN_MSG_6", &INN_MSG_6);
static as::RegisterGlobalProperty s_INN_MSG_7("inn", "const as_s32 INN_MSG_7", &INN_MSG_7);
static as::RegisterGlobalProperty s_INN_MSG_8("inn", "const as_s32 INN_MSG_8", &INN_MSG_8);
static as::RegisterGlobalProperty s_INN_MSG_9("inn", "const as_s32 INN_MSG_9", &INN_MSG_9);
static as::RegisterGlobalProperty s_INN_MSG_10("inn", "const as_s32 INN_MSG_10", &INN_MSG_10);
static as::RegisterGlobalProperty s_INN_MSG_11("inn", "const as_s32 INN_MSG_11", &INN_MSG_11);
static as::RegisterGlobalProperty s_INN_MSG_12("inn", "const as_s32 INN_MSG_12", &INN_MSG_12);
static as::RegisterGlobalProperty s_INN_MSG_13("inn", "const as_s32 INN_MSG_13", &INN_MSG_13);
static as::RegisterObjectType s_Type_InnInfo("inn", "InnInfo", 0x0, 0x1);
static as::RegisterObjectBehaviour s_f("inn", "InnInfo", asFUNCTION(CreateInnInfo), "InnInfo@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_f2("inn", "InnInfo", asFUNCTION(CreateInnInfoWith), "InnInfo@ f(string houseId, string breakfast, math::Vec3 breakfastPos, int coin, math::Vec3 bed, math::Vec3 bed_side, math::Vec3 camPt, math::Vec3 camAt, float camFovy, float bedDeg, math::Vec3 npctalk, string name, array<string>@ msg_label, string custom_to_bed, string custom_from_bed)", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_f3("inn", "InnInfo", asMETHOD(InnInfo, AddRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_f4("inn", "InnInfo", asMETHOD(InnInfo, Release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectProperty s_Prop_breakfast("inn", "InnInfo", "int breakfast", 0x18);
static as::RegisterObjectMethod s_get_breakfastPos("inn", "InnInfo", asMETHOD(InnInfo, get_breakfastPos), "math::Vec3 get_breakfastPos() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_set_breakfastPos("inn", "InnInfo", asMETHOD(InnInfo, set_breakfastPos), "void set_breakfastPos(math::Vec3 v) property", asCALL_THISCALL);
static as::RegisterObjectProperty s_Prop_coin("inn", "InnInfo", "int coin", 0x40);
static as::RegisterObjectMethod s_get_bed("inn", "InnInfo", asMETHOD(InnInfo, get_bed), "math::Vec3 get_bed() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_set_bed("inn", "InnInfo", asMETHOD(InnInfo, set_bed), "void set_bed(math::Vec3 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_get_bed_side("inn", "InnInfo", asMETHOD(InnInfo, get_bed_side), "math::Vec3 get_bed_side() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_set_bed_side("inn", "InnInfo", asMETHOD(InnInfo, set_bed_side), "void set_bed_side(math::Vec3 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_get_camPt("inn", "InnInfo", asMETHOD(InnInfo, get_camPt), "math::Vec3 get_camPt() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_set_camPt("inn", "InnInfo", asMETHOD(InnInfo, set_camPt), "void set_camPt(math::Vec3 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_get_camAt("inn", "InnInfo", asMETHOD(InnInfo, get_camAt), "math::Vec3 get_camAt() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_set_camAt("inn", "InnInfo", asMETHOD(InnInfo, set_camAt), "void set_camAt(math::Vec3 v) property", asCALL_THISCALL);
static as::RegisterObjectProperty s_Prop_bedDeg("inn", "InnInfo", "float bedDeg", 0x94);
static as::RegisterObjectMethod s_get_npctalk("inn", "InnInfo", asMETHOD(InnInfo, get_npctalk), "math::Vec3 get_npctalk() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_set_npctalk("inn", "InnInfo", asMETHOD(InnInfo, set_npctalk), "void set_npctalk(math::Vec3 v) property", asCALL_THISCALL);
static as::RegisterObjectProperty s_Prop_name("inn", "InnInfo", "string name", 0xb0);
static as::RegisterObjectProperty s_Prop_msg_label("inn", "InnInfo", "array<string> msg_label", 0xc8);
static as::RegisterObjectProperty s_Prop_custom_to_bed("inn", "InnInfo", "string custom_to_bed", 0xd0);
static as::RegisterObjectProperty s_Prop_custom_from_bed("inn", "InnInfo", "string custom_from_bed", 0xe8);
static as::RegisterGlobalFunction s_Setup("inn", asFUNCTION(Setup), "void Setup(InnInfo@ data)");
static as::RegisterGlobalFunction s_GetRyoukin("inn", asFUNCTION(GetRyoukin), "as_s32 GetRyoukin()");
static as::RegisterGlobalFunction s_GetNpcName("inn", asFUNCTION(GetNpcName), "string GetNpcName()");
static as::RegisterGlobalFunction s_GetMsg("inn", asFUNCTION(GetMsg), "string GetMsg(as_s32 msg_id)");
static as::RegisterGlobalFunction s_CheckMaxPower("inn", asFUNCTION(CheckMaxPower), "bool CheckMaxPower()");
static as::RegisterGlobalFunction s_GetToBedEvent("inn", asFUNCTION(GetToBedEvent), "string GetToBedEvent()");
static as::RegisterGlobalFunction s_GetFromBedEvent("inn", asFUNCTION(GetFromBedEvent), "string GetFromBedEvent()");
static as::RegisterGlobalFunction s_GetCameraPos("inn", asFUNCTION(GetCameraPos), "void GetCameraPos(math::Vec3& camPt, math::Vec3& camAt, float& camFovy)");
static as::RegisterGlobalFunction s_GetBedPos("inn", asFUNCTION(GetBedPos), "math::Vec3 GetBedPos()");
static as::RegisterGlobalFunction s_GetBedSidePos("inn", asFUNCTION(GetBedSidePos), "math::Vec3 GetBedSidePos()");
static as::RegisterGlobalFunction s_GetBedDeg("inn", asFUNCTION(GetBedDeg), "as_f32 GetBedDeg()");
static as::RegisterGlobalFunction s_GetNpcTalkPos("inn", asFUNCTION(GetNpcTalkPos), "math::Vec3 GetNpcTalkPos()");
static as::RegisterGlobalFunction s_GetHouseId("inn", asFUNCTION(GetHouseId), "as::string GetHouseId()");
static as::RegisterGlobalFunction s_GetBreakfastName("inn", asFUNCTION(GetBreakfastName), "as::string GetBreakfastName()");
static as::RegisterGlobalFunction s_GetBreakfastPos("inn", asFUNCTION(GetBreakfastPos), "math::Vec3 GetBreakfastPos()");
