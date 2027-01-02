// SPDX-License-Identifier: GPL-3.0-or-later
#include "temporal.h"
#include "tube.h"

// Phobos-Recya 314a8b2, ShieldClass::ConvertCheck and SelfHealing.
// At 40/200 both types choose red. At 40/100 their yellow art differs.
static void ShieldLifeRules(CCINIClass& rules) {
    rules.Put_String("ShieldTypes","8","P6_OLD");
    rules.Put_String("ShieldTypes","9","P6_NEW");
    rules.Put_String("ShieldTypes","10","P6_DECAY");
    rules.Put_String("P6_LIFE_A","ShieldType","P6_OLD");
    rules.Put_String("P6_LIFE_B","ShieldType","P6_NEW");
    rules.Put_String("P6_LIFE_C","ShieldType","P6_DECAY");
    for (auto* id:{"P6_OLD","P6_NEW","P6_DECAY"}) {
        rules.Put_String(id,"ConditionYellow","0.5");
        rules.Put_String(id,"ConditionRed","0.25");
        rules.Put_String(id,"IdleAnim","P6_SH_GREEN");
        rules.Put_String(id,"IdleAnim.ConditionRed","P6_SH_RED");
    }
    rules.Put_String("P6_OLD","Strength","100");
    rules.Put_String("P6_OLD","InitialStrength","40");
    rules.Put_String("P6_OLD","IdleAnim.ConditionYellow","P6_SH_GREEN");
    rules.Put_String("P6_NEW","Strength","200");
    rules.Put_String("P6_NEW","IdleAnim.ConditionYellow","P6_SH_WORN");
    rules.Put_String("P6_DECAY","Strength","100");
    rules.Put_String("P6_DECAY","IdleAnim.ConditionYellow","P6_SH_WORN");
    rules.Put_String("P6_DECAY","SelfHealing","-60");
    rules.Put_String("P6_DECAY","SelfHealing.Rate",".1");
}
