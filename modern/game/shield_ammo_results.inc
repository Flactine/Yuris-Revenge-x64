// SPDX-License-Identifier: GPL-3.0-or-later
Verify(cargoAmmoResults.receipt,"receipt removes one round after transfer and before penetration");
Verify(cargoAmmoResults.point,"point detonation removes one round after transfer and before penetration");
Verify(cargoAmmoResults.area,"area detonation removes one round after transfer and before penetration");
Verify(explicitTargetOK,"zero-radius explicit target includes 64 while an ordinary bullet excludes 64");
Verify(releasedRingOK,"release restores the original owner before same-house control and ring attachment");
Verify(cargoAmmoResults.offset,"seated rider uses the carrier position for the 3-D impact and break weapon");
