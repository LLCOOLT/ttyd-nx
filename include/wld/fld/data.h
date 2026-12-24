#pragma once

// The setup tables of contents:/data that wld::Manager::loadData indexes by name. Only the
// name and the size of each record are here; the records of the other kinds are
// with their users (npc::NpcData, item::ItemData).

#include "nn/util/util_MathTypes.h"
#include <stddef.h>

#include "types.h"

namespace fs {
class ElfFile;
}  // namespace fs

namespace wld {
namespace fld {
namespace npc {
struct NpcData;
}  // namespace npc

namespace mobj {

/**
 * One entry of a map object's item set: the item (or the item lot) given, and how many times it is given before the next entry.
 */
struct MobjItemSet {
    const char* id;
    s32 count;
};

/** How many entries an item set has. */
const s32 MOBJ_ITEM_SET_NUM = 3;

/** The setup record of a map object kind (an entry of "wld::fld::data::s_mobjData" or "s_aobjData"). */
struct MobjData {
    const char* id;  // 0x00: what the map object is known by (Mobj::getId)
    u8 pad_08[0x10 - 0x08];
    const char* model;  // 0x10: the kind's model (data::FindModelMobj)
    u8 pad_18[0x20 - 0x18];
    MobjItemSet itemSets[MOBJ_ITEM_SET_NUM];  // 0x20: the kind's item set (Mobj::getItemSet)
    // The kind's script ("default/mobj_default_rsh", "mobj_Locker", ...), or null.
    const char* script;  // 0x50
    // The script functions of its init and main (Mobj::runInit, runMain), or null.
    const char* funcInit;  // 0x58
    const char* funcMain;  // 0x60
    const char* funcAction;  // 0x68: the script function of its action (mobj::GetFuncAction), or null
    u8 pad_70[0x80 - 0x70];
    bool noSoundActor;  // 0x80: init gives the object no sound actor of its name
    bool inactive;      // 0x81 (init stores its negation in Mobj::m_KindActive)
    u8 pad_82[0x90 - 0x82];
    const char* helpLabel;     // 0x90: Chr::m_HelpLabel
    const char* soundTrigger;  // 0x98: unless the dispos record names one
    const char* soundAction;   // 0xa0: the same
};
static_assert(sizeof(MobjData) == 0xa8, "MobjData layout");
static_assert(offsetof(MobjData, script) == 0x50, "MobjData layout");
static_assert(offsetof(MobjData, soundAction) == 0xa0, "MobjData layout");

}  // namespace mobj

namespace data {

/** The record of the NPC kind `id` in "wld::fld::data::s_npcData". */
const npc::NpcData* FindNpcData(const char* id);

/** A partner's record ("wld::fld::data::s_partyData"). */
struct PartyData {
    const char* id;       // 0x00: "P_LUG" for Luigi
    const char* model;    // 0x08: its NPC model (data::FindModelNpc)
    const char* texture;  // 0x10: the model's texture variant, or null
    bool fixedPera;       // 0x18: the partner keeps the plain pera type
    u8 pad_19[0x24 - 0x19];
    bool floating;  // 0x24: it floats (party::IsFloating)
    u8 pad_25[0x28 - 0x25];
    // The partner's action script, "contents:/script/wld/fld/party/<script>.bin", or null, and the namespace of
    // its functions ("void <namespace>::force_cancel_action(void)").
    const char* script;           // 0x28
    const char* scriptNamespace;  // 0x30
    // The partner acts on its own: the party manager skips it when it looks for the partner that follows Mario,
    // and asks less of it before an ability starts.
    bool independent;  // 0x38
    u8 pad_39[0x40 - 0x39];
    // The partner's sound and effect labels (party::ChangeEffectSESet copies the set ones).
    const char* landingSE;  // 0x40
    u8 pad_48[0x50 - 0x48];
    const char* jumpSE;     // 0x50
    const char* hammerSE;   // 0x58
    u8 pad_60[0x68 - 0x60];
    const char* voiceSE;    // 0x68
    const char* inSE;              // 0x70
    const char* outSE;             // 0x78
    const char* loopSE;            // 0x80
    const char* hammerEffect;      // 0x88
    const char* landingEffect;     // 0x90
    const char* inEffect;          // 0x98
    const char* outEffect;         // 0xa0
    const char* loopEffect;        // 0xa8
    const char* loopStopEffect;    // 0xb0
};
static_assert(sizeof(PartyData) == 0xb8, "PartyData layout");
static_assert(offsetof(PartyData, voiceSE) == 0x68, "PartyData layout");
static_assert(offsetof(PartyData, loopStopEffect) == 0xb0, "PartyData layout");

/** The record of the partner `id`. */
const PartyData* FindPartyData(const char* id);

/**
 * One file of a model: "contents:/<dir>/<name>.bfres", with the texture variant "<dir>/<name>.<texture>.bntx"
 * when set (fld::LoadNpcModel).
 */
struct ModelFile {
    const char* m_Directory;
    const char* m_Name;
    const char* m_Texture;
    // 0 for a paper model (the battle's map objects and unit models give those a back face;
    // a unit model of kind 1 is drawn with Direction::setPeraType(chr::PeraType_3D)).
    s32 m_Kind;  // 0x18
    // The slit model the file belongs to (chr::SlitModelCtrl::initialize: 1 the front, 2 the back).
    s32 m_SlitPart;  // 0x1c
};
static_assert(sizeof(ModelFile) == 0x20, "ModelFile layout");
static_assert(offsetof(ModelFile, m_SlitPart) == 0x1c, "ModelFile layout");

/** A model's record (the "wld::fld::data::s_model*" tables): its files, its sizes and its motions. */
struct ModelSet {
    /** One animation: the name a motion asks for and the model's animation it plays. */
    struct Anime {
        const char* key;    // 0x0: null for an empty slot
        const char* anime;  // 0x8
    };
    /** The animations of one model (by its index in `m_Files`) for a style. */
    struct ModelAnimes {
        s32 model;            // 0x0
        u8 pad_4[0x8 - 0x4];
        const Anime* animes;  // 0x8
        u32 animeCount;       // 0x10
        u8 pad_14[0x18 - 0x14];
    };
    /** The animations of one model style of a motion. */
    struct StyleAnimes {
        s16 style;                  // 0x0
        u8 pad_2[0x8 - 0x2];
        const ModelAnimes* models;  // 0x8
        u32 modelCount;             // 0x10
        u8 pad_14[0x18 - 0x14];
    };
    /** A motion: its name and its animations for each model style. */
    struct Motion {
        const char* name;           // 0x0
        const StyleAnimes* styles;  // 0x8
        u32 styleCount;             // 0x10
        u8 pad_14[0x18 - 0x14];
    };

    const char* id;
    // The collision box a field item takes from its model (item::Action::setupModel).
    f32 m_HitWidth;   // 0x08
    f32 m_HitHeight;  // 0x0c
    f32 m_HitDepth;   // 0x10
    s16 m_Weight;     // 0x14
    s16 m_HitShapeKind;  // 0x16: collision::hit::SHAPE_KIND_*, SHAPE_KIND_NONE for the default
    s16 m_HitCorrect;  // 0x18
    u8 pad_1a[0x1c - 0x1a];
    nn::util::Float3 m_HitOffset;  // 0x1c
    bool m_HasAccess;              // 0x28
    u8 pad_29[0x2c - 0x29];
    s32 m_AccessDirType;           // 0x2c: Chr::m_AccessDirType (Mobj::init)
    u8 pad_30[0x34 - 0x30];
    s32 m_AccessType;              // 0x34
    f32 m_AccessSize[3];           // 0x38
    f32 m_AccessOffset[3];         // 0x44
    bool m_HasHammerHit;                 // 0x50
    u8 pad_51[0x54 - 0x51];
    nn::util::Float3 m_HammerHitSize;    // 0x54
    nn::util::Float3 m_HammerHitOffset;  // 0x60
    f32 m_RenderWidth;   // 0x6c
    f32 m_RenderHeight;  // 0x70
    f32 m_RenderDepth;   // 0x74
    const ModelFile* m_Files;  // 0x78
    u32 m_FileCount;           // 0x80
    u8 pad_84[0x88 - 0x84];
    const Motion* m_Motions;   // 0x88
    u32 m_MotionCount;         // 0x90
    u8 pad_94[0x98 - 0x94];
};
static_assert(sizeof(ModelSet) == 0x98, "ModelSet layout");
static_assert(offsetof(ModelSet, m_HasAccess) == 0x28, "ModelSet layout");
static_assert(offsetof(ModelSet, m_HasHammerHit) == 0x50, "ModelSet layout");
static_assert(offsetof(ModelSet, m_FileCount) == 0x80, "ModelSet layout");
static_assert(offsetof(ModelSet, m_MotionCount) == 0x90, "ModelSet layout");
static_assert(sizeof(ModelSet::Anime) == 0x10, "ModelSet::Anime layout");
static_assert(sizeof(ModelSet::ModelAnimes) == 0x18, "ModelSet::ModelAnimes layout");
static_assert(sizeof(ModelSet::StyleAnimes) == 0x18, "ModelSet::StyleAnimes layout");
static_assert(sizeof(ModelSet::Motion) == 0x18, "ModelSet::Motion layout");

/** The record of the NPC model `id` in "wld::fld::data::s_modelNpc". */
const ModelSet* FindModelNpc(const char* id);

/**
 * One map object placed by the map (an entry of "wld::fld::data::s_disposMobj" in data_Mobj.elf or
 * data_Aobj.elf). The map, the object's name and the flag group are also what its flag and its switch are found by
 * (dbg::mobj::GetFlag, GetSwitch).
 */
struct DisposMobj {
    const char* mapId;
    const char* disposId;  // 0x08: the object's name
    const char* kind;      // 0x10: the MobjData id
    f32 pos[3];            // 0x18
    f32 rot[3];            // 0x24
    // The object starts hidden, its hit shape off (Mobj::init).
    bool hidden;  // 0x30
    u8 pad_31[0x38 - 0x31];
    // Null when the script gives no group.
    const char* flagGroupId;
    // What Mobj::init reads: the house the object is in (Chr::m_HouseId), or null.
    const char* houseId;  // 0x40
    // Null for a stencil shadow, else the model casts a plain shadow.
    const void* shadowModel;  // 0x48
    // The stencil shadows' length (0 keeps the model's) and darkness (negative keeps it).
    f32 shadowLength;    // 0x50
    f32 shadowDarkness;  // 0x54
    bool noShadow;  // 0x58
    u8 pad_59[0x60 - 0x59];
    // The item sets the object gives (mobj::IsDisposItemSet), used when the kind names
    // none; the first id is null for none.
    mobj::MobjItemSet itemSets[mobj::MOBJ_ITEM_SET_NUM];  // 0x60
    // The character the object follows, the locator it follows at and whether it keeps its
    // placement relative to it (Mobj::update), or null.
    const char* followName;     // 0x90
    const char* followLocator;  // 0x98
    bool followKeepRelative;    // 0xa0
    u8 pad_a1[0xb0 - 0xa1];
    // Partners do not stand on the object (IsUnsafeGround in party.cpp).
    bool noPartyStand;  // 0xb0
    u8 pad_b1[0xb4 - 0xb1];
    // Mobj::m_ItemDir, m_ItemDirRange and m_ItemSpd.
    f32 itemDir;       // 0xb4
    f32 itemDirRange;  // 0xb8
    f32 itemSpd;       // 0xbc
    // The locator items come out of (mobj::CheckItemAppearLct).
    const char* itemAppearLct;  // 0xc0
    u8 pad_c8[0xc9 - 0xc8];
    // The object fades out while the camera is near it, or together with its parent (Mobj::update).
    bool distErase;  // 0xc9
    u8 pad_ca[0xd0 - 0xca];
    // Chr::m_DistEraseParent, or null.
    const char* distEraseParent;  // 0xd0
    f32 cameraFadeNear;  // 0xd8: Chr::m_CameraFadeNear, with the fade component
    u8 pad_dc[0xe0 - 0xdc];
    // Non-null hides the object while off screen (sets Chr::m_ScreenCull, which Chr::updateHit tests).
    const char* screenCull;  // 0xe0
    f32 hideDistance;  // 0xe8: Chr::m_DistanceHideLength when positive (with the fade component)
    f32 lod1Dist;      // 0xec: Chr::m_LOD1Dist
    f32 lod2Dist;      // 0xf0: Chr::m_LOD2Dist
    u8 pad_f4[0xf8 - 0xf4];
    // The model options, separated by commas: "reflection", "lod", "fade_apply_gi",
    // "layerd_groupid=<n>", "translucency_render_order=<n>"; or null.
    const char* options;  // 0xf8
    bool dynamicBounding;  // 0x100: the model's bounding type is 3
    u8 pad_101[0x108 - 0x101];
    // The start animation and whether it starts at a random frame (Mobj::runInit).
    const char* startAnime;  // 0x108
    bool startAnimeRandom;   // 0x110
    u8 pad_111[0x118 - 0x111];
    // The record's own script functions of the map object's init, main and action, or null
    // (wld::fld::mobj::Mobj::runInit, runMain, runAction look them up before the kind's).
    const char* funcInit;    // 0x118
    const char* funcMain;    // 0x120
    const char* funcAction;  // 0x128
    // The script functions called back at init, action start and action end (mobj::CallBack_*),
    // or null.
    const char* callBacks[3];  // 0x130
    // The sound trigger and action, before the kind's (Mobj::init), or null.
    const char* soundTrigger;  // 0x148
    const char* soundAction;   // 0x150
};
static_assert(sizeof(DisposMobj) == 0x158 && offsetof(DisposMobj, houseId) == 0x40 &&
                  offsetof(DisposMobj, itemDir) == 0xb4 && offsetof(DisposMobj, options) == 0xf8 &&
                  offsetof(DisposMobj, soundTrigger) == 0x148,
              "DisposMobj layout");

/**
 * An item placed by the map (an entry of "wld::fld::data::s_disposItem" in data_Item.elf; 0x98
 * bytes).
 */
struct DisposItem {
    u8 pad_0[0x10];
    const char* item;  // 0x10: the item's id (item::GetData)
    u8 pad_18[0x98 - 0x18];
};
static_assert(sizeof(DisposItem) == 0x98, "DisposItem size");

/**
 * A gobj resource of the map (an entry of "wld::fld::data::s_resourceGobj" in data_GobjRes.elf;
 * 0x18 bytes).
 */
struct ResourceGobj {
    u8 pad_0[0x8];
    const char* model;  // 0x08: the s_modelGobj entry (FindModelGobj)
    // The gfx::GobjManager group the model goes in (fld::Manager::disposMap).
    s32 group;  // 0x10
    u8 pad_14[0x18 - 0x14];
};
static_assert(sizeof(ResourceGobj) == 0x18 && offsetof(ResourceGobj, group) == 0x10, "ResourceGobj size");

/**
 * A batched object group of the map (an entry of "wld::fld::data::s_disposGobj" in
 * data_Gobj.elf, 0x78 bytes): fld::Manager::disposMap hands its settings to every batched
 * model's bones whose names start with `bonePrefix`.
 */
struct DisposGobj {
    u8 pad_0[0x18];
    const char* bonePrefix;  // 0x18
    bool groupFlag;          // 0x20: gfx::models::BatchObj::setGroupFlag
    u8 pad_21[0x64 - 0x21];
    f32 cullDistance;        // 0x64: gfx::models::BatchObj::setCullDistance
    u8 pad_68[0x78 - 0x68];
};
static_assert(sizeof(DisposGobj) == 0x78 && offsetof(DisposGobj, cullDistance) == 0x64, "DisposGobj layout");

/**
 * A bounding shape of the map (an entry of "wld::fld::data::s_data" in data_Bshape.elf, 0x50
 * bytes; fld::Manager::disposMap adds each to col::Manager).
 */
struct DisposBshape {
    const char* map;   // 0x00: the map, with `name` the key of the positions the save keeps
    const char* name;  // 0x08: "EXBB_..." names take their position from the save when it has one
    f32 pos[3];        // 0x10
    f32 rot[3];        // 0x1c: in degrees
    s32 type;          // 0x28: BSHAPE_TYPE_*
    f32 size[3];       // 0x2c: the box's full size
    f32 radius;        // 0x38: the sphere's
    u8 pad_3c[0x40 - 0x3c];
    const char* attribute;  // 0x40: or null for ""
    const char* group;      // 0x48: or null for ""
};
static_assert(sizeof(DisposBshape) == 0x50 && offsetof(DisposBshape, attribute) == 0x40, "DisposBshape layout");
// DisposBshape::type: a sphere; any other value is a box.
const s32 BSHAPE_TYPE_SPHERE = 1;

/**
 * The batched object settings of a map ("wld::fld::data::s_gobjParam" of
 * contents:/data/param/data_param_gobj.elf, "wld::fld::data::s_data_num" entries, 0x38 bytes),
 * copied into gfx::GobjManager by fld::Manager::disposMap.
 */
struct GobjParam {
    const char* mapId;      // 0x00: the gmap::MapData::m_MapId it applies to
    f32 params[8];          // 0x08: GobjManager::m_MapParams[0] and [2]-[8]
    f32 influenceFill[2];   // 0x28: GobjManager::m_InfluenceFill
    f32 influenceReach;     // 0x30: GobjManager::m_InfluenceReach
    u8 pad_34[0x38 - 0x34];
};
static_assert(sizeof(GobjParam) == 0x38 && offsetof(GobjParam, influenceReach) == 0x30, "GobjParam layout");

/**
 * A group of courses ("wld::fld::data::s_gobjItemGroup" of
 * contents:/data/param/data_param_gobj_item.elf, a null-terminated list of pointers).
 */
struct GobjItemGroup {
    static const s32 COURSE_NUM = 8;
    s32 max;                          // 0x00: how many items the courses give at most (PouchData::gobjItemCount)
    const char* courses[COURSE_NUM];  // 0x08: course ids, or null
};
static_assert(sizeof(GobjItemGroup) == 0x48, "GobjItemGroup layout");
static_assert(offsetof(GobjItemGroup, courses) == 0x8, "GobjItemGroup layout");
/**
 * The gobj item settings of a map ("wld::fld::data::s_gobjItemParam" of the same module,
 * "wld::fld::data::s_data_num" entries, 0x20 bytes).
 */
struct GobjItemParam {
    const char* map;  // 0x00: the map's name, or "default"
    const char* itemId;  // 0x08: the item given
    s32 rate;            // 0x10: the chance of one, in percent
    bool firstAlways;    // 0x14: the map's first one is certain
    u8 pad_15[0x18 - 0x15];
    // The course group; fld::Manager::disposMap fills it in from the course when null.
    const GobjItemGroup* group;  // 0x18
};
static_assert(sizeof(GobjItemParam) == 0x20 && offsetof(GobjItemParam, group) == 0x18, "GobjItemParam layout");

/**
 * An item lot ("wld::fld::data::s_data" of the field's lot module, wld::Manager::m_FldData; 0x60
 * bytes, the table ends with a null id).
 */
struct ItemLot {
    const char* id;
    u8 pad_8[0x10 - 0x8];
    struct {
        const char* item;  // the item's id, or null
        u8 pad_8[0x10 - 0x8];
    } items[4];  // 0x10
    s32 count;   // 0x50
    u8 pad_54[0x60 - 0x54];
};
static_assert(sizeof(ItemLot) == 0x60 && offsetof(ItemLot, count) == 0x50, "ItemLot layout");
/** The map object kind `id`: from the map's data module, then the common one, then the field's. */
const mobj::MobjData* FindMobjData(const char* id);
/** The animated object kind `id` in the field's data module. */
const mobj::MobjData* FindAobjData(const char* id);
/**
 * The records of the other model tables: s_modelGobj, s_modelItem, s_modelMobj (the map's own model
 * modules first) and s_modelPlayer.
 */
const ModelSet* FindModelGobj(const char* id);
const ModelSet* FindModelItem(const char* id);
/**
 * FindModelMobj's second argument is not read: the callers pass whether the object is an
 * animated one (EntryParam::isAobj; fld::Manager::loadModels passes 1 for the Aobj table).
 */
const ModelSet* FindModelMobj(const char* id, bool isAobj);
const ModelSet* FindModelPlayer(const char* id);
/** The number of entries of the table "wld::fld::data::s_data" of `file`. */
s32 GetDataNum(fs::ElfFile* file);
/** The bounding shape `index` of that table in a data_Bshape module, or null without the table. */
const DisposBshape* GetDisposBshape(fs::ElfFile* file, s32 index);

/**
 * A file of the field's data table "wld::fld::data::s_data" ("wld::fld::data::kNum" of them;
 * fld::Manager::cacheLoadMapData loads "contents:<path>").
 */
struct DataFile {
    const char* m_Name;
    const char* m_Path;
};

/**
 * An effect a map places ("wld::fld::data::s_disposEffect", 0x50 bytes; fld::Manager::
 * disposEffects). With a character it plays on the character's joint; with a joint only, on the
 * map model's.
 */
struct DisposEffect {
    u8 pad_0[0x8];
    const char* m_Name;   // 0x08: copied into the effect's name
    const char* m_Label;  // 0x10
    nn::util::Float3 m_Pos;        // 0x18
    nn::util::Float3 m_Rot;        // 0x24
    f32 m_Scale;                   // 0x30
    u8 pad_34[0x38 - 0x34];
    const char* m_Joint;  // 0x38
    const char* m_Chr;    // 0x40
    const char* m_Group;  // 0x48
};
static_assert(sizeof(DisposEffect) == 0x50, "DisposEffect layout");
static_assert(offsetof(DisposEffect, m_Group) == 0x48, "DisposEffect layout");

}  // namespace data
}  // namespace fld
}  // namespace wld
