// The bones of the Smorg's model its moamoa are spread between, shared by the battle's swarm
// (boss/moamoa.cpp) and the field's (script/rsh_06.cpp). A unit of its own: main holds the two
// (0x7100ecbdd8, 0x7100ecc1a8) next to each other between the data of the angle functions
// (0x71003fe...) and of the item data search (0x71003ffffc), and both users reach them through the
// GOT. The original file is unknown.

#include "wld/btl/unit/boss/moamoa.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

const char* g_MoamoaChainBones[EXT_MOAMOA_CHAIN_NUM][2] = {
    {"Hip_Jnt", "Arm_C1_Jnt"}, {"Arm_C1_Jnt", "Arm_C2_Jnt"}, {"Arm_C2_Jnt", "Arm_C3_Jnt"},
    {"Arm_C3_Jnt", "Arm_C4_Jnt"}, {"Arm_C4_Jnt", "Arm_C5_Jnt"}, {"Arm_C5_Jnt", "Arm_C6_Jnt"},
    {"Hip_Jnt", "Arm_B1_Jnt"}, {"Arm_B1_Jnt", "Arm_B2_Jnt"}, {"Arm_B2_Jnt", "Arm_B3_Jnt"},
    {"Arm_B3_Jnt", "Arm_B4_Jnt"}, {"Arm_B4_Jnt", "Arm_B5_Jnt"}, {"Arm_B5_Jnt", "Arm_B6_Jnt"},
    {"Hip_Jnt", "Arm_A1_Jnt"}, {"Arm_A1_Jnt", "Arm_A2_Jnt"}, {"Arm_A2_Jnt", "Arm_A3_Jnt"},
    {"Arm_A3_Jnt", "Arm_A4_Jnt"}, {"Arm_A4_Jnt", "Arm_A5_Jnt"}, {"Arm_A5_Jnt", "Arm_A6_Jnt"},
    {"Hip_Jnt", "Arm_D1_Jnt"}, {"Arm_D1_Jnt", "Arm_D2_Jnt"}, {"Arm_D2_Jnt", "Arm_D3_Jnt"},
    {"Arm_D3_Jnt", "Arm_D4_Jnt"}, {"Arm_D4_Jnt", "Arm_D5_Jnt"}, {"Arm_D5_Jnt", "Arm_D6_Jnt"},
    {"Arm_D6_Jnt", "Arm_D7_Jnt"}, {"Arm_D7_Jnt", "Arm_D8_Jnt"}, {"Arm_D8_Jnt", "UpArm_D1_Jnt"},
    {"UpArm_D1_Jnt", "UpArm_D2_Jnt"}, {"UpArm_D2_Jnt", "UpArm_D3_Jnt"}, {"UpArm_D3_Jnt", "UpArm_D4_Jnt"},
    {"UpArm_D4_Jnt", "UpArm_D5_Jnt"}, {"Arm_D8_Jnt", "UnderArm_D1_Jnt"},
    {"UnderArm_D1_Jnt", "UnderArm_D2_Jnt"}, {"UnderArm_D2_Jnt", "UnderArm_D3_Jnt"},
    {"UnderArm_D3_Jnt", "UnderArm_D4_Jnt"}, {"UnderArm_D4_Jnt", "UnderArm_D5_Jnt"},
    {"Hip_Jnt", "LegL_B1_Jnt"}, {"LegL_B1_Jnt", "LegL_B2_Jnt"}, {"LegL_B2_Jnt", "LegL_B3_Jnt"},
    {"LegL_B3_Jnt", "LegL_B4_Jnt"}, {"LegL_B4_Jnt", "LegL_B5_Jnt"}, {"LegL_B5_Jnt", "LegL_B6_Jnt"},
    {"Hip_Jnt", "LegL_A1_Jnt"}, {"LegL_A1_Jnt", "LegL_A2_Jnt"}, {"LegL_A2_Jnt", "LegL_A3_Jnt"},
    {"LegL_A3_Jnt", "LegL_A4_Jnt"}, {"LegL_A4_Jnt", "LegL_A5_Jnt"}, {"LegL_A5_Jnt", "LegL_A6_Jnt"},
    {"Hip_Jnt", "LegR_B1_Jnt"}, {"LegR_B1_Jnt", "LegR_B2_Jnt"}, {"LegR_B2_Jnt", "LegR_B3_Jnt"},
    {"LegR_B3_Jnt", "LegR_B4_Jnt"}, {"LegR_B4_Jnt", "LegR_B5_Jnt"}, {"LegR_B5_Jnt", "LegR_B6_Jnt"},
    {"Hip_Jnt", "LegR_A1_Jnt"}, {"LegR_A1_Jnt", "LegR_A2_Jnt"}, {"LegR_A2_Jnt", "LegR_A3_Jnt"},
    {"LegR_A3_Jnt", "LegR_A4_Jnt"}, {"LegR_A4_Jnt", "LegR_A5_Jnt"}, {"LegR_A5_Jnt", "LegR_A6_Jnt"},
    {"Hip_Jnt", "Center_Jnt"},
};

const char* g_MoamoaRootBone = "Hip_Jnt";

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
