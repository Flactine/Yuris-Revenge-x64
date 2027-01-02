// SPDX-License-Identifier: GPL-3.0-or-later
// Do not use the host's old hard-coded frame (19) at the yellow threshold.
rules.Put_String("P6_DEFENSE","Pips","18,20,19");
rules.Put_String("P6_DEFENSE","ConditionYellow","0.5");
rules.Put_String("P6_DEFENSE","ConditionRed","0.25");
rules.Put_String("P6_DEFENSE","BracketDelta","-4");
rules.Put_String("ShieldTypes","2","P6_LOOP");
rules.Put_String("P6_VISUAL","ShieldType","P6_LOOP");
rules.Put_String("P6_LOOP","Strength","100");
rules.Put_String("P6_LOOP","Powered","yes");
rules.Put_String("P6_LOOP","IdleAnim","P6_SH_GREEN");
rules.Put_String("P6_LOOP","IdleAnimDamaged","P6_SH_WORN");
rules.Put_String("P6_LOOP","IdleAnim.OfflineAction","PausedTemporal");
rules.Put_String("P6_LOOP","IdleAnim.TemporalAction","Hides");
rules.Put_String("P6_LOOP","Tint.Color","255,0,0");
rules.Put_String("P6_LOOP","Tint.Intensity","0.125");
rules.Put_String("P6_LOOP","Tint.VisibleToHouses","owner");
ArtINI.Put_String("P6_SH_WORN","DetachOnCloak","no");
