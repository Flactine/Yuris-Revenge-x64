// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

class AbstractClass;
class CCINIClass;
class CRCEngine;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class FootClass;

// Plain fields survive the engine's NoInit placement construction on load.
struct AresConversion {
    TechnoTypeClass *Veteran, *Elite, *Deploy, *Water, *Land, *Script;
    double VeteranExperience, EliteExperience;

    void Read(CCINIClass const &ini, TechnoTypeClass const &type);
    void Detach(AbstractClass const *target);
    void Swizzle();
    void CRC(CRCEngine &crc) const;
};

bool Convert_Actor_Type(TechnoClass &object, TechnoTypeClass &target);
bool Ares_Convert_Promotion(TechnoClass &object);
bool Ares_Convert_Script(TechnoClass &object);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool Ares_Can_Convert_Deploy(const UnitClass &unit);
#endif
bool Ares_Convert_Deploy(UnitClass &unit);
bool Ares_Convert_Terrain(FootClass &object);
