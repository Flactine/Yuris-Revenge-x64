// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class FootClass;
class UnitClass;
class CellClass;
class ShipLocomotionClass;

namespace GameExtensions::Sea {
bool Diver(const UnitClass& boat);
int MotionHeight(const FootClass& boat);
bool Reserved(const UnitClass& boat,const CellClass& tile);
bool LowerBlocked(const UnitClass& boat,const CellClass& tile);
bool SurfaceBlocked(const UnitClass& boat,const CellClass& tile);
bool RouteBlocked(const UnitClass& boat);
void ChangeLayer(UnitClass& boat,CellClass& tile,bool diving);
void ForgetRoute(const UnitClass& boat);
void ResetRoutes();
void RestoreRoute(UnitClass& boat);
}
