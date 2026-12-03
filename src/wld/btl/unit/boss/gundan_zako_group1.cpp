// The battle unit data file boss/gundan_zako_group1: fixed data for the battle data module, and
// the X-Naut horde's work and its first formation (GameCube TTYD's
// unit_boss_gundan_zako_group1.c, which owns `zakogun` and `work`).

#include <cstring>
#include <new>

#include "math/matrix.h"
#include "snd/manager.h"
#include "wld/btl/battle.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/stage.h"
#include "wld/btl/unit/boss/boss.h"
#include "wld/btl/unit/boss/zakogun.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/model.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/fld/nannpc.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

ZakoGunWork* zakogun_work;
ZakoGun* zakogun;

// The names of the models of the six soldiers in front.
static const char* const s_ZakoModelNames[6] = {"zako1", "zako2", "zako3", "zako4", "zako5", "zako6"};

// 0x71006f8b50
void ZakogunExtInit() {
    StageWork* stage = g_BattleWork->m_StageWork;
    zakogun_work = new (g_BattleAllocator.Allocate(sizeof(ZakoGunWork), 0x20)) ZakoGunWork();
    zakogun_work->members = static_cast<ZakoGun*>(g_BattleAllocator.Allocate(ZAKOGUN_MAX * sizeof(ZakoGun), 0x20));
    memset(zakogun_work->members, 0, ZAKOGUN_MAX * sizeof(ZakoGun));
    zakogun = zakogun_work->members;
    zakogun_work->flag = 0;

    // The iron frame hangs out of the way, and stays there.
    StageWork* stageWork = g_BattleWork->m_StageWork;
    StageObject* body = stageWork->m_Objects;
    while (body->m_Id == 0 || strcmp(body->m_FixData->m_Name, "if_body") != 0) {
        body++;
    }
    body->m_Position = math::Vec3(0.0f, 250.0f, 0.0f);
    stage->m_Flags |= STAGE_FLAG_IRON_FRAME_OFF | 0x8000;

    for (s32 i = 0; i < 6; i++) {
        zakogun_work->models[i] = g_BattleWork->m_UnitModelManager->entry(s_ZakoModelNames[i], "c_zako_n");
        Model* model = zakogun_work->models[i].get();
        // TODO: the model's byte at 0xf90 (in Model::pad_f90) is set to 1 here.
        if (!model->m_SoundActor.isValid()) {
            model->m_SoundActor = snd::g_Manager->GetActorHandle(model->m_Name, 0, -1);
        }
    }
}

// 0x71006f9030
void ZakogunExtMain() {
    // TODO: 8.4 KB, not drafted yet: GameCube TTYD's zakogun_ext_main, which runs the frame of the
    // formation in zakogun_work->flag (the group 1 to 3 state machines of every soldier, their
    // poses' matrices and animations) before queueing the crowd's draw.
}

// 0x71006fb110
void ZakogunDamagePoseCancel(bool isFirstCall) {
    if (!isFirstCall || zakogun == nullptr) {
        return;
    }
    for (s32 i = 0; i < ZAKOGUN_MAX; i++) {
        if (zakogun == nullptr) {
            continue;
        }
        ZakoGun* zako = &zakogun[i];
        switch (zakogun_work->flag) {
        case 0:
            ZakogunSetPose(zako, 0x15, 1, 1);
            break;
        case 1:
            ZakogunSetPose(zako, 0x25, 4, 6);
            break;
        case 2:
            ZakogunSetPose(zako, 0, 20, 2);
            break;
        }
    }
}

// The first unit of one of the three groups of X-Naut soldiers, or null (0x71006fb1f0).
// 0x71006fb1f0
BTLUNIT* FindZakoGroup() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr &&
            (unit->m_KindBase == "UNITKIND_ENEMY_GUNDAN_ZAKO_GROUP1" ||
             unit->m_KindBase == "UNITKIND_ENEMY_GUNDAN_ZAKO_GROUP2" ||
             unit->m_KindBase == "UNITKIND_ENEMY_GUNDAN_ZAKO_GROUP3")) {
            return unit;
        }
    }
    return nullptr;
}

// 0x71006fb330
void ZakogunExtInit1() {
    fld::nannpc::MassNpc* poses = fld::nannpc::GetMassWork().table;
    zakogun_work->flag = 0;
    for (s32 i = 0; i < 6; i++) {
        ZakogunExtInitCommon(&poses[i], i);
    }
}

// 0x71006fb8d0
void ZakogunExtInitCommon(fld::nannpc::MassNpc* pose, s32 i) {
    pose->flags = 9;
    pose->mtx = math::Mtx43::Identity();
    pose->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
    pose->dir = 90.0f;
    zakogun[i].reserved = 0;
    zakogun[i].state = 0;
    zakogun[i].timer = 0.0f;
    zakogun[i].pos = math::Vec3(0.0f, -1000.0f, 0.0f);
    zakogun[i].home = math::Vec3(0.0f, 0.0f, 0.0f);
    zakogun[i].rot.set_y(0.0f);
    zakogun[i].poseBase = 0;
    zakogun[i].posePrev = -1;
}

// 0x71006fba10
s32 ZakogunEscape1(bool isFirstCall) {
    if (isFirstCall) {
        for (s32 i = 0; i < 6; i++) {
            ZakoGun* zako = &zakogun[i];
            zako->state = 90;
            ZakogunSetPose(zako, 0x16, 10, 1);
        }
    }
    s32 gone = 0;
    for (s32 i = 0; i < 6; i++) {
        if (zakogun[i].state == -1) {
            gone++;
        }
    }
    return gone == 6 ? 2 : 0;
}

// 0x71006fbbf0
void ZakogunStartSukima(s32 arg) {
    // The soldiers not dead (80-89) hold still where they stand, shaking when `arg` is 1.
    for (s32 i = 0; i < 6; i++) {
        ZakoGun* zako = &zakogun[i];
        if (zako->state < 80 || zako->state >= 90) {
            if (arg == 1) {
                zako->timer = 0.0f;
                zako->state = 96;
            } else {
                zako->state = 95;
            }
        }
    }
}

data::BATTLEDATA gundan_zako_group1_data_table[] = {
    {20, "damage_event_kaiten_hammer"},
    {52, "dead_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_gundan_zako_group1("ENEMY_GUNDAN_ZAKO_GROUP1_BASIC_PARAM", 0x200000,
                                          "ENEMY_GUNDAN_ZAKO_GROUP1_REGIST_STATUS", 1, "bossGundanZakoGroup1_parts",
                                          "bossGundanZakoGroup1_init_event", gundan_zako_group1_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
