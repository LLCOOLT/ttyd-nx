#pragma once

// How the pouch is saved: the serialize templates of its parts, for the save archives
// (save/data/archive.h). Each field goes to the archive with its key in the save file.

#include "font/manager.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "save/data/archive.h"

namespace pouch {

template <class Archive>
void PouchStatus::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("hp", hp)
            & NameValue("max_hp", maxHp)
            & NameValue("fp", fp)
            & NameValue("max_fp", maxFp)
            & NameValue("coin", coin)
            & NameValue("ap", ap)
            & NameValue("max_ap", maxAp)
            & NameValue("pp", pp)
            & NameValue("starRank", starRank)
            & NameValue("audienceNum", audienceCount)
            & NameValue("batstage_set", batStageSet)
            & NameValue("lv", level)
            & NameValue("super_action", starStones)
            & NameValue("max_hp_base", maxHpBase)
            & NameValue("max_fp_base", maxFpBase)
            & NameValue("bp", unallocatedBp)
            & NameValue("bp_base", maxBp)
            & NameValue("star_point", starPoint)
            & NameValue("jump_lv", bootsLv)
            & NameValue("hammer_lv", hammerLv)
            & NameValue("starPiece", starPiece)
            & NameValue("powerUpPiece", superCoin)
            & NameValue("renzokuJumpMaxCount", renzokuJumpRecord)
            & NameValue("escape_rate", escapeRate)
            & NameValue("key_item_str", keyItems)
            & NameValue("have_item_str", haveItems)
            & NameValue("keep_item_str", keepItems)
            & NameValue("have_badge_str", haveBadges)
            & NameValue("equip_badge_str", equipBadges)
            & NameValue("new_badge", newBadge)
            & NameValue("mail_order_id", mails)
            & NameValue("mail_open", mailOpen)
            & NameValue("mail_look", mailLook)
            & NameValue("gallery_art_open", galleryArtOpen)
            & NameValue("gallery_sound_open", gallerySoundOpen)
            & NameValue("gallery_sound_nostalgic_open", gallerySoundNostalgicOpen)
            & NameValue("shop_point", shopPoint)
            & NameValue("shop_point_flag", shopPointExchanged)
            & NameValue("majinai_count", majinaiCount)
            & NameValue("majinai_turn_count", majinaiLeft)
            & NameValue("majinai_effect_type", majinaiUsed)
            & NameValue("yoshiName", yoshiName);
    font::g_Manager->registerText(yoshiName, -1);
}

template <class Archive>
void PouchParty::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("is_joined", joined) & NameValue("is_away", away) & NameValue("color", color)
            & NameValue("max_hp", maxHp) & NameValue("max_hp_base", maxHpBase) & NameValue("hp", hp)
            & NameValue("lv", lv);
}

template <s32 Game>
template <class Archive>
void YuuRanking<Game>::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("rank", rank) & NameValue("record", record) & NameValue("monte", monte)
            & NameValue("date", date);
}

template <class Archive>
void CountDown::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("flag", flags) & NameValue("time", elapsed) & NameValue("time_t", startTime)
            & NameValue("msec", msec) & NameValue("msec2", msec2) & NameValue("px", maxAngle)
            & NameValue("py", minAngle) & NameValue("x", x) & NameValue("y", y)
            & NameValue("seq", state) & NameValue("cnt", result);
}

template <class Archive>
void DeathInfo::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("mapIdLog", mapIdLog);
    archive & NameValue("clearMapId", clearMapId);
}

template <class Archive>
void BadgeBargain::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("item_no", itemNo);
}

template <class Archive>
void BadgeShopWork::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("badge_table_special", badgeTableSpecial)
            & NameValue("badge_table_throw", badgeTableThrow)
            & NameValue("badge_table_starmaniac", badgeTableStarmaniac)
            & NameValue("badge_item_table_bottakuru", badgeItemTableBottakuru)
            & NameValue("badge_item_table_bteresa", badgeItemTableBteresa)
            & NameValue("badge_table_bargain", badgeTableBargain)
            & NameValue("badge_special_su", badgeSpecialSu)
            & NameValue("badge_throw_su", badgeThrowSu)
            & NameValue("badge_table_flag", badgeTableFlag)
            & NameValue("badge_bteresa_head", badgeBteresaHead)
            & NameValue("badge_bteresa_next", badgeBteresaNext);
}

template <class Archive>
void JohoyaSaveData::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("johoya_table_keti", johoyaTableKeti)
            & NameValue("johoya_table_perfect", johoyaTablePerfect)
            & NameValue("johoya_table_luigi", johoyaTableLuigi);
}

template <class Archive>
void Switch::ST::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("step", words);
}

template <class Archive>
void Switch::FT::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("flag", flags);
}

// FAKE: always_inline (docs/FAKES.md); main inlines it into PouchData::serialize for both
// archives, and the reader's copy is past the inliner's threshold otherwise.
template <class Archive>
__attribute__((always_inline)) void Switch::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("m_gs_table", m_Gsw) & NameValue("m_gf_table", m_Gswf)
            & NameValue("m_groups_table", m_Lsw) & NameValue("m_groupf_table", m_Lswf)
            & NameValue("m_read_table", m_MessageFlagHashes);
}

}  // namespace pouch

// FAKE: the record reader of JsonReader::load, always inlined for the Switch (docs/FAKES.md):
// main has the Switch's whole reader in PouchData::serialize.
template <>
template <>
inline __attribute__((always_inline)) void save::data::JsonReader::load<pouch::Switch>(
    NameValue<pouch::Switch>& field) {
    if (!field.name().empty()) {
        MpObject* object = m_Stack.top()->GetMapObject(field.name().c_str());
        m_Stack.push(object);
    }
    field.m_Value->serialize(*this);
    if (!field.name().empty()) {
        m_Stack.pop();
    }
}
template <>
inline __attribute__((always_inline)) save::data::JsonReader& save::data::JsonReader::operator&
    <pouch::Switch>(NameValue<pouch::Switch>&& field) {
    load(field);
    return *this;
}

namespace pouch {

// The save data writes some groups of fields that the pouch keeps side by side as objects of
// their own; these views of the pouch describe such a group (the fields are at the same offsets).
struct PouchData::FollowerWork {
    template <class Archive>
    void serialize(Archive& archive) {
        using save::data::NameValue;
        archive & NameValue("partyID", partyId) & NameValue("exID", exId)
                & NameValue("partyID_prev", prevPartyId);
    }

    s32 partyId;      // PouchData::followingParty
    s32 exId[1];      // PouchData::exParty
    s32 prevPartyId;  // PouchData::followerPartyId
};

struct PouchData::KoopaWork {
    template <class Archive>
    void serialize(Archive& archive) {
        using save::data::NameValue;
        archive & NameValue("coin", coin) & NameValue("score", score);
    }

    u8 coin;  // PouchData::koopaCoin
    u32 score;
};

struct PouchData::NextFadeInfo {
    template <class Archive>
    void serialize(Archive& archive) {
        using save::data::NameValue;
        archive & NameValue("name", name);
        archive & NameValue("msec", msec);
    }

    std::string name;  // PouchData::nextRunName
    s32 msec;
};

template <class Archive>
void PouchData::YuugijouWork::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("flag", flag) & NameValue("montemedal_keep", monteKeep)
            & NameValue("montemedal", monte) & NameValue("montemedal_count", monteCount)
            & NameValue("montemedal_disp", monteDisp) & NameValue("yuu00Play", yuu00PlayCount)
            & NameValue("yuu00Rank", yuu00Ranking) & NameValue("yuu01Play", yuu01PlayCount)
            & NameValue("yuu01Rank", yuu01Ranking) & NameValue("yuu02Play", yuu02PlayCount)
            & NameValue("yuu02Rank", yuu02Ranking) & NameValue("yuu03Play", yuu03PlayCount)
            & NameValue("yuu03Rank", yuu03Ranking);
}

template <class Archive>
void PouchData::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("version", version);
    archive & NameValue("sw_event_str", gswEvent);
    archive & NameValue("mario", static_cast<PouchStatus&>(*this));
    archive & NameValue("party", party);
    // FAKE: these groups are views of the pouch (see FollowerWork).
    archive & NameValue("follower", *reinterpret_cast<FollowerWork*>(&followingParty));
    archive & NameValue("koopa", *reinterpret_cast<KoopaWork*>(&koopaCoin));
    archive & NameValue("stage_name", stageName);
    archive & NameValue("course_name", courseName);
    archive & NameValue("map_name", mapName);
    archive & NameValue("bero_name", beroName);
    archive & NameValue("player_side", side);
    archive & NameValue("requested_player_side", requestSide);
    archive & NameValue("entry_mode", entryMode);
    archive & NameValue("is_kagemario", kagemarioMode);
    archive & NameValue("countDownWork", countDown);
    archive & NameValue("lottery", lottery);
    archive & NameValue("deathInfo", deathInfo);
    archive & NameValue("nextFadeInfo", *reinterpret_cast<NextFadeInfo*>(&nextRunName));
    archive & NameValue("playTime", playTime);
    archive & NameValue("time", fieldTime);
    archive & NameValue("badgeShopWork", badgeShopWork);
    archive & NameValue("yuugijouWork", yuugijouWork);
    archive & NameValue("johoyaSaveData", johoyaSaveData);
    archive & NameValue("year", year);
    archive & NameValue("month", month);
    archive & NameValue("day", day);
    archive & NameValue("hour", hour);
    archive & NameValue("minute", minute);
    archive & NameValue("second", second);
    archive & NameValue("gobjItemCount", gobjItemCount);
    archive & NameValue("Switch", *g_Switch);
}

}  // namespace pouch

template <class Archive>
void lottery::Lottery::serialize(Archive& archive) {
    using save::data::NameValue;
    archive & NameValue("flag", flag);
    archive & NameValue("todaytime", todaytime);
    archive & NameValue("todaynum", todaynum);
    archive & NameValue("buytime", buytime);
    archive & NameValue("buynum", buynum);
    archive & NameValue("first", first);
    archive & NameValue("second", second);
    archive & NameValue("third", third);
    archive & NameValue("forth", forth);
    archive & NameValue("accesstime", accesstime);
}
