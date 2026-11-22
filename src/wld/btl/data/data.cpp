// The battle's fixed data tables by name (wld::btl::data, unit ui/hud_3 from 0x71004db03c):
// the snd::fnd::StringFind instances over them, which the RTTI names, and the functions that
// fill them.

#include <string.h>

// FAKE: see StringFind::Search.
#define SND_FND_STRING_FIND_HASH_ESCAPES
#include "snd/fnd/string_find.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/btlunit.h"

namespace snd {
namespace fnd {

template class StringFind<wld::btl::data::WEAPON>;
template class StringFindSearchData<wld::btl::data::WEAPON>;
template class StringFind<wld::btl::data::UNITDATA>;
template class StringFindSearchData<wld::btl::data::UNITDATA>;
template class StringFind<wld::btl::data::UNITFIXDATA>;
template class StringFindSearchData<wld::btl::data::UNITFIXDATA>;
template class StringFind<wld::fld::data::ItemData>;
template class StringFindSearchData<wld::fld::data::ItemData>;
template class StringFind<wld::btl::data::BtlUnitItemList>;
template class StringFindSearchData<wld::btl::data::BtlUnitItemList>;
template class StringFind<wld::btl::data::REGISTSTATUS>;
template class StringFindSearchData<wld::btl::data::REGISTSTATUS>;
template class StringFind<s32>;
template class StringFindSearchData<s32>;
template class StringFind<wld::btl::data::WeaponAC>;
template class StringFindSearchData<wld::btl::data::WeaponAC>;
template class StringFind<wld::btl::data::BATTLEPOSE>;
template class StringFindSearchData<wld::btl::data::BATTLEPOSE>;
template class StringFind<wld::btl::data::BATTLEDATA>;
template class StringFindSearchData<wld::btl::data::BATTLEDATA>;
template class StringFind<wld::btl::data::UNITPARTSFIXDATA>;
template class StringFindSearchData<wld::btl::data::UNITPARTSFIXDATA>;
template class StringFind<wld::btl::data::ENTRYUNIT>;
template class StringFindSearchData<wld::btl::data::ENTRYUNIT>;

}  // namespace fnd
}  // namespace snd

namespace wld {
namespace btl {
namespace data {

ParamData* GetParamData(const char* name, s32 index) {
    ParamData* data = static_cast<ParamData*>(
        g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    s32 num = *static_cast<s32*>(g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum"));
    bool found = false;
    s32 n = 0;
    for (s32 i = 0; i < num; i++, data++) {
        if (found) {
            if (n == index) {
                return data;
            }
        } else if (data->m_Name != nullptr && strcmp(data->m_Name, name) == 0) {
            if (index == 0) {
                return data;
            }
            found = true;
            n = 0;
        }
        n++;
    }
    return nullptr;
}

// The area whose battle placements a battle setup table ("btlsetup_<area>_tbl") uses; nothing
// for another name.
void LoadDisposForSetupTable(const char* table) {
    const char* area;
    if (strcmp(table, "btlsetup_bom_tbl") == 0) {
        area = "bom";
    } else if (strcmp(table, "btlsetup_gor_tbl") == 0) {
        area = "gor";
    } else if (strcmp(table, "btlsetup_tik_tbl") == 0) {
        area = "tik";
    } else if (strcmp(table, "btlsetup_gon_tbl") == 0) {
        area = "gon";
    } else if (strcmp(table, "btlsetup_mri_tbl") == 0) {
        area = "mri";
    } else if (strcmp(table, "btlsetup_nok_tbl") == 0) {
        area = "nok";
    } else if (strcmp(table, "btlsetup_hei_tbl") == 0) {
        area = "hei";
    } else if (strcmp(table, "btlsetup_aji_tbl") == 0) {
        area = "aji";
    } else if (strcmp(table, "btlsetup_tou_tbl") == 0) {
        area = "tou";
    } else if (strcmp(table, "btlsetup_dou_tbl") == 0) {
        area = "dou";
    } else if (strcmp(table, "btlsetup_las_tbl") == 0) {
        area = "las";
    } else if (strcmp(table, "btlsetup_muj_tbl") == 0) {
        area = "muj";
    } else if (strcmp(table, "btlsetup_jin_tbl") == 0) {
        area = "jin";
    } else if (strcmp(table, "btlsetup_rsh_tbl") == 0) {
        area = "rsh";
    } else if (strcmp(table, "btlsetup_moo_tbl") == 0) {
        area = "moo";
    } else if (strcmp(table, "btlsetup_eki_tbl") == 0) {
        area = "eki";
    } else if (strcmp(table, "btlsetup_jon_tbl") == 0) {
        area = "jon";
    } else if (strcmp(table, "btlsetup_gra_tbl") == 0) {
        area = "gra";
    } else if (strcmp(table, "btlsetup_win_tbl") == 0) {
        area = "win";
    } else if (strcmp(table, "btlsetup_pik_tbl") == 0) {
        area = "pik";
    } else if (strcmp(table, "btlsetup_usu_tbl") == 0) {
        area = "usu";
    } else if (strcmp(table, "btlsetup_hom_tbl") == 0) {
        area = "hom";
    } else if (strcmp(table, "btlsetup_test_tbl") == 0) {
        area = "test";
    } else {
        return;
    }
    LoadDispos(area);
}

// The audience setting called `name` (AUDIENCE_SETTING_*), AUDIENCE_SETTING_NORMAL for an
// unknown name.
s32 GetAudienceSetting(const char* name) {
    if (strcmp(name, "通常") == 0) {
        return AUDIENCE_SETTING_NORMAL;
    }
    if (strcmp(name, "ステージ２ボスバトル") == 0) {
        return AUDIENCE_SETTING_STAGE2_BOSS;
    }
    if (strcmp(name, "満席設定") == 0) {
        return AUDIENCE_SETTING_FULL;
    }
    if (strcmp(name, "首領戦設定") == 0) {
        return AUDIENCE_SETTING_BOSS;
    }
    if (strcmp(name, "バラエティ満席") == 0) {
        return AUDIENCE_SETTING_VARIETY_FULL;
    }
    if (strcmp(name, "バラエティ満席ヘビーボム抜き") == 0) {
        return AUDIENCE_SETTING_VARIETY_FULL_NO_HEAVY_BOMB;
    }
    if (strcmp(name, "バラエティ満席ヘビーボム・テレサ・パンジーさん抜き") == 0) {
        return AUDIENCE_SETTING_VARIETY_FULL_NO_HEAVY_BOMB_TERESA_PANSY;
    }
    return AUDIENCE_SETTING_NORMAL;
}

weapon::DamageFunction GetDamageFunction(const char* name) {
    if (name == nullptr) {
        return nullptr;
    }
    if (strcmp(name, "weaponGetPowerDefault") == 0) {
        return weapon::weaponGetPowerDefault;
    }
    if (strcmp(name, "weaponGetPowerFromMarioJumpLv") == 0) {
        return weapon::weaponGetPowerFromMarioJumpLv;
    }
    if (strcmp(name, "weaponGetPowerFromMarioHammerLv") == 0) {
        return weapon::weaponGetPowerFromMarioHammerLv;
    }
    if (strcmp(name, "weaponGetFPPowerDefault") == 0) {
        return weapon::weaponGetFPPowerDefault;
    }
    if (strcmp(name, "weaponGetPowerOverlapJump1") == 0) {
        return weapon::weaponGetPowerOverlapJump1;
    }
    if (strcmp(name, "weaponGetPowerOverlapHammer1") == 0) {
        return weapon::weaponGetPowerOverlapHammer1;
    }
    if (strcmp(name, "weaponGetPowerFromPartyAttackLv") == 0) {
        return weapon::weaponGetPowerFromPartyAttackLv;
    }
    if (strcmp(name, "weaponGetPowerFromGulliblePartyAttackLv") == 0) {
        return weapon::weaponGetPowerFromGulliblePartyAttackLv;
    }
    if (strcmp(name, "weaponGetACOutputParam") == 0) {
        return weapon::weaponGetACOutputParam;
    }
    if (strcmp(name, "weaponGetPowerHPHalf") == 0) {
        return weapon::weaponGetPowerHPHalf;
    }
    if (strcmp(name, "weaponGetPowerHPHalf2") == 0) {
        return weapon::weaponGetPowerHPHalf2;
    }
    if (strcmp(name, "weaponGetFPPowerFPHalf") == 0) {
        return weapon::weaponGetFPPowerFPHalf;
    }
    if (strcmp(name, "weaponGetPowerTatsumaki") == 0) {
        return weapon::weaponGetPowerTatsumaki;
    }
    if (strcmp(name, "weaponGetPower_Deka") == 0) {
        return weapon::weaponGetPower_Deka;
    }
    if (strcmp(name, "weaponGetPower_Scissor") == 0) {
        return weapon::weaponGetPower_Scissor;
    }
    if (strcmp(name, "weaponGetPower_ZubaStar") == 0) {
        return weapon::weaponGetPower_ZubaStar;
    }
    if (strcmp(name, "weaponGetPower_Gonbaba") == 0) {
        return weapon::weaponGetPower_Gonbaba;
    }
    if (strcmp(name, "weaponGetPowerSlotPoisonKinokoHP") == 0) {
        return weapon::weaponGetPowerSlotPoisonKinokoHP;
    }
    if (strcmp(name, "weaponGetPowerSlotPoisonKinokoFP") == 0) {
        return weapon::weaponGetPowerSlotPoisonKinokoFP;
    }
    return nullptr;
}

void AddWeapon(const char* name, WEAPON* weapon) {
    if (g_WeaponTable.Get(name) != nullptr) {
        return;
    }
    weapon->m_Name = name;
    g_WeaponTable.Append(name, weapon);
}

void AddWeaponAC(const char* name, WeaponAC* data) {
    if (g_WeaponACTable.Get(name) != nullptr) {
        return;
    }
    data->m_Name = name;
    g_WeaponACTable.Append(name, data);
}

void AddUnitPartsFixData(const char* name, UNITPARTSFIXDATA* data) { g_UnitPartsFixDataTable.Add(name, data); }

void AddDefence(const char* name, s32* data) {
    if (g_DefenceTable.Get(name) != nullptr) {
        return;
    }
    g_DefenceTable.Append(name, data);
}

void AddDefenceAttr(const char* name, s32* data) {
    if (g_DefenceAttrTable.Get(name) != nullptr) {
        return;
    }
    g_DefenceAttrTable.Append(name, data);
}

void AddRegistStatus(const char* name, REGISTSTATUS* data) { g_RegistTable.Add(name, data); }

WEAPON* GetWeapon(const char* name) { return g_WeaponTable.Find(name); }

void AddUnitData(const char* name, UNITDATA* data) { g_UnitDataTable.Add(name, data); }

void AddBattleData(const char* name, BATTLEDATA* data) { g_BattleDataTable.Add(name, data); }

void AddEntryUnit(const char* name, ENTRYUNIT* data) { g_EntryUnitTable.Add(name, data); }

}  // namespace data
}  // namespace btl
}  // namespace wld
