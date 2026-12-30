// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include "_rules.h"
#include "radsite.h"
#include "geometry.h"
#include "cell.h"
#include "crc.h"
#include "map.h"
#include "rules.h"
#include "scenario.h"
#include "swizzle.h"
#include "tracker.h"
#include <cstring>
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ecs/radiation_schedule.h"
#include "persistence/load_reference.h"
#include "persistence/reference_kind.h"
#include "globals.h"
#include <climits>
#include <cstdint>
#endif

// SYNTHETIC: GAMEMD 0x0065AF50 SYMBOL
// _$E4
// SYNTHETIC: GAMEMD 0x0065AF80 SYMBOL
// _$E7
// SYNTHETIC: GAMEMD 0x0065AFA0 SYMBOL
// _$E10
// SYNTHETIC: GAMEMD 0x0065AFC0 SYMBOL
// _$E13
// SYNTHETIC: GAMEMD 0x0065AFE0 SYMBOL
// _$E16
// SYNTHETIC: GAMEMD 0x0065B000 SYMBOL
// _$E19
// SYNTHETIC: GAMEMD 0x0065B020 SYMBOL
// _$E22
// SYNTHETIC: GAMEMD 0x0065B060 SYMBOL
// _$E25
// SYNTHETIC: GAMEMD 0x0065B090 SYMBOL
// _$E28
// SYNTHETIC: GAMEMD 0x0065B0C0 SYMBOL
// _$E31
// SYNTHETIC: GAMEMD 0x0065B0F0 SYMBOL
// _$E34
// SYNTHETIC: GAMEMD 0x0065B100 SYMBOL
// _$E37
// SYNTHETIC: GAMEMD 0x0065B120 SYMBOL
// _$E40
// SYNTHETIC: GAMEMD 0x0065B140 SYMBOL
// _$E43


DynamicVectorClass<RadSiteClass *> RadSites;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
YR::ECS::RadiationSchedule fields;
constexpr int MaxSpread = (INT_MAX-128) / CELL_LEPTON;

int Delay(int value) { return value > 0 ? value : 1; }
int BoundedLevel(std::int64_t value) { return value <= 0 ? 0 : value > INT_MAX ? INT_MAX : int(value); }

// Preserve the native 3D center distance, truncation and row order. The
// aggregate belongs to the tile. Visit only this field's clipped footprint
// on application or an actual debit, with a single center read per change.
template<class Visit>
void ChangeField(const RadSiteClass& field, Visit&& visit)
{
    const Cell base = field.BaseCell;
    const int range = field.SpreadInLeptons;
    if (!Map.Is_Valid(base) || range <= 0 || field.RadLevel <= 0) return;
    const auto origin = Map[base].Center_Coord();
    const int x0 = MAX(0,base.X-field.Spread);
    const int y0 = MAX(0,base.Y-field.Spread);
    const int x1 = MIN(MAP_CELL_W,base.X+field.Spread+1);
    const int y1 = MIN(MAP_CELL_H,base.Y+field.Spread+1);
    const int size = Map.Array.Length();
    for (int y=y0; y<y1; ++y) {
        int index = x0+y*MAP_CELL_H;
        for (int x=x0; x<x1 && index<size; ++x,++index) {
            auto* tile = Map.Array[index];
            if (!tile) continue;
            const int distance = int(origin.Distance_To(tile->Center_Coord()));
            if (distance < range) visit(*tile,double(range-distance)/range*field.RadLevel);
        }
    }
}
}

int RadSiteClass::Time_Left() const
{
    return fields.Remaining(this,SavedTimeLeft);
}

void RadSiteClass::Schedule()
{
    // Dose, not local light quality, affects simulation. The absolute
    // level deadline stays fixed when a lamp alone refreshes the schedule.
    CRCEngine state;
    state(BaseCell.X);
    state(BaseCell.Y);
    state(Spread);
    state(RadLevel);
    state(RadDuration);
    state(LevelSteps);
    state(RemainingSteps);
    const int level=RemainingSteps ? RadLevelTimer.Value() : -1;
    if (RemainingSteps) state(int(unsigned(Frame)+unsigned(level)));
    int delay=level;
    if (LightSource) {
        const int light=RadLightTimer.Value();
        if (delay<0 || light<delay) delay=light;
    }
    fields.Set(this,SavedTimeLeft,Frame,delay,unsigned(state()));
}

unsigned RadSiteClass::Sync_Word()
{
    return fields.Sample();
}

int RadSiteClass::Update_All()
{
    return fields.Run(Frame,[](RadSiteClass& field,int left) { field.Step(left); });
}

bool RadSiteClass::Valid_Field() const
{
    return Spread >= 0 && Spread <= MaxSpread && SpreadInLeptons == Spread*CELL_LEPTON+128 &&
        RadLevel >= 0 && RadDuration >= 0 && SavedTimeLeft >= 0 && SavedTimeLeft <= RadDuration &&
        LevelSteps > 0 && RemainingSteps >= 0 && RemainingSteps <= LevelSteps && IntensitySteps > 0;
}

void RadSiteClass::Restore_Clocks()
{
    // The cell image already contains the combined dose. Only publish the
    // next deadlines, after the saved frame and typed pointers are restored.
    Schedule();
}

void RadSiteClass::Detach(AbstractClass const* target, bool all)
{
    if (all && target == LightSource) {
        LightSource = nullptr;
        SavedTimeLeft = Time_Left();
        Schedule();
    }
}
#endif

// SYNTHETIC: GAMEMD 0x0065B160 SYMBOL
// _$E96
// SYNTHETIC: GAMEMD 0x0065B1A0 SYMBOL
// _$E94

// FUNCTION: GAMEMD 0x0065B1E0
RadSiteClass::RadSiteClass(void) :
	BASECLASS(),
	YR_RAW_LINK(LightSource)(NULL),
	RadLevelTimer(),
	RadLightTimer(),
	BaseCell(0, 0),
	Spread(0),
	SpreadInLeptons(0),
	RadLevel(0),
	LevelSteps(0),
	Intensity(0),
	IntensitySteps(0),
	IntensityDecrement(0),
	RadDuration(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SavedTimeLeft(0),
	RemainingSteps(0)
#else
	RadTimeLeft(0)
#endif
{
	RadSites.Add(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    Tint = {};
    ObjectLinks::Register(this);
    fields.Register(this);
#endif
}

// FUNCTION: GAMEMD 0x0065B2A0
RadSiteClass::RadSiteClass(NoInitClass const & x) :
	BASECLASS(x),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    RadLevelTimer(x),
    RadLightTimer(x)
#else
	RadLevelTimer(),
	RadLightTimer()
#endif
{
}

// FUNCTION: GAMEMD 0x0065B2F0
RadSiteClass::~RadSiteClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    fields.Remove(this);
    const bool pending = ObjectLinks::Unresolved(this);
    ObjectLinks::Unregister(this);
    if (pending) YR_RAW_LINK(LightSource) = nullptr;
    if (!pending && Map.Is_Valid(BaseCell)) {
        auto& cell = Map[BaseCell];
        if (cell.Get_Rad_Site() == this) {
            if (RemainingSteps) Deactivate();
            cell.Set_Rad_Site(nullptr);
        }
    }
#else
	CellClass & cell = Map[BaseCell];
	cell.Set_Rad_Site(NULL);
#endif
	Detach_This_From_All(this, true);
	if (LightSource != NULL) {
		delete LightSource;
		LightSource = NULL;
	}
	RadSites.Delete(this);
}

// FUNCTION: GAMEMD 0x0065B3A0
int RadSiteClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x0065B3B0
void RadSiteClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    crc(BaseCell.X);
    crc(BaseCell.Y);
    crc(Spread);
    crc(RadLevel);
    crc(RadDuration);
    crc(Time_Left());
    crc(LevelSteps);
    crc(RemainingSteps);
    if (RemainingSteps) crc(RadLevelTimer.Value());
#endif
}

// FUNCTION: GAMEMD 0x0065B3C0
RTTIType RadSiteClass::Fetch_RTTI(void) const
{
	return(RTTI_RADSITE);
}

// FUNCTION: GAMEMD 0x0065B3D0
HRESULT STDMETHODCALLTYPE RadSiteClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    // The file factory supplies an empty site. Never orphan an existing
    // owned light or overwrite an already-applied dose in an in-place read.
    if (LightSource || RemainingSteps) return STG_E_INVALIDFUNCTION;
#endif
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) RadSiteClass(NoInitClass());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        fields.Suspend(this);
        ObjectLinks::Restoring(this);
        if (!Valid_Field()) {
            YR_RAW_LINK(LightSource) = nullptr;
            return STG_E_INVALIDHEADER;
        }
        result = NativeSave::RequestReference(YR_RAW_LINK(LightSource),NativeSave::RadiationLamp);
#else
		Swizzle_Pointer(&LightSource);
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0065B450
HRESULT STDMETHODCALLTYPE RadSiteClass::Save(IStream * stream, BOOL cleardirty)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    SavedTimeLeft = Time_Left();
    if (!Valid_Field() || ObjectLinks::Unresolved(this)) return STG_E_INVALIDHEADER;
#endif
	return(BASECLASS::Save(stream, cleardirty));
}

// FUNCTION: GAMEMD 0x0065B470
HRESULT STDMETHODCALLTYPE RadSiteClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) {
		return(E_POINTER);
	}
	*retval = CLSID_RadSiteClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x0065B4B0
int RadSiteClass::GetSpread(void)
{
	return(Spread);
}

// FUNCTION: GAMEMD 0x0065B4C0
void RadSiteClass::SetBaseCell(Cell * cell)
{
	BaseCell = *cell;
}

// FUNCTION: GAMEMD 0x0065B4D0
void RadSiteClass::SetSpread(int spread)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    spread = spread < 0 ? 0 : MIN(spread,MaxSpread);
    Spread = spread;
#else
	Spread = spread;
#endif
	SpreadInLeptons = spread * 256 + 128;
}

// FUNCTION: GAMEMD 0x0065B4F0
void RadSiteClass::SetRadLevel(int level)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    // Replacing an active level must remove the previous dose while its
    // original numerator is still available, including after partial decay.
    if (RemainingSteps) Deactivate();
    RadLevel = BoundedLevel(level);
    RadDuration = BoundedLevel(std::int64_t(Rule->RadDurationMultiple)*RadLevel);
    SavedTimeLeft = RadDuration;
#else
	RadLevel = level;
	RadDuration = Rule->RadDurationMultiple * level;
	RadTimeLeft = RadDuration;
#endif
}

// FUNCTION: GAMEMD 0x0065B510
int RadSiteClass::GetRadLevel(void)
{
	if (RadDuration <= 0) {
		return(0);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    return int(std::int64_t(Time_Left())*RadLevel/RadDuration);
#else
	return(RadTimeLeft * RadLevel / RadDuration);
#endif
}

// FUNCTION: GAMEMD 0x0065B530
void RadSiteClass::Add(int level)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    const int current = GetRadLevel();
    SetRadLevel(BoundedLevel(std::int64_t(current)+level));
#else
	double a = RadLevel;
	double b = RadTimeLeft;
	double c = RadDuration;
	int current = (int)(a * b / c);
	Deactivate();
	RadLevel = current + level;
	RadDuration = Rule->RadDurationMultiple * RadLevel;
	RadTimeLeft = RadDuration;
#endif
	Activate();
}

// FUNCTION: GAMEMD 0x0065B580
void RadSiteClass::Activate(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (RemainingSteps) Deactivate();
    const int leveldelay = Delay(Rule->RadLevelDelay);
    const int lightdelay = Delay(Rule->RadLightDelay);
#else
	int leveldelay = Rule->RadLevelDelay;
	int lightdelay = Rule->RadLightDelay;
#endif
	RadLevelTimer = leveldelay;
	RadLightTimer = lightdelay;

	int green = Rule->RadColor.Get_Green();
	int blue = Rule->RadColor.Get_Blue();
	int red = Rule->RadColor.Get_Red();
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	if (Scen->Theater == THEATER_SNOW) {
		red = blue = -128;
	}
#endif
	int r = red * 1000 / 255;
	int g = green * 1000 / 255;
	int b = blue * 1000 / 255;
	int visibility = SpreadInLeptons;
	double light = RadLevel;
	light *= Rule->RadLightFactor;
	light = (2000.0 < light) ? 2000.0 : light;
	int intensity = (int)light;
	double tr = r * Rule->RadTintFactor;
	tr = (2000.0 < tr) ? 2000.0 : tr;
	int tintr = (int)tr;
	double tg = g * Rule->RadTintFactor;
	tg = (2000.0 < tg) ? 2000.0 : tg;
	int tintg = (int)tg;
	double tb = b * Rule->RadTintFactor;
	tb = (2000.0 < tb) ? 2000.0 : tb;
	int tintb = (int)tb;

	Tint.Red = tintr;
	Tint.Green = tintg;
	Tint.Blue = tintb;
	Intensity = intensity;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    LevelSteps = MAX(1,RadDuration/leveldelay);
    IntensitySteps = MAX(1,RadDuration/lightdelay);
    if (!RadDuration || !Map.Is_Valid(BaseCell)) {
        SavedTimeLeft = 0;
        fields.Set(this,0,Frame,-1);
        return;
    }
#else
	LevelSteps = RadDuration / leveldelay;
	IntensitySteps = RadDuration / lightdelay;
#endif
	IntensityDecrement = intensity / IntensitySteps;

	Coord coord = Map[BaseCell].Center_Coord();
	if (LightSource == NULL) {
		LightSource = new LightSourceClass(coord, visibility, intensity, tintr, tintg, tintb);
		LightSource->DetailLevel = 0;
		LightSource->Enable(false);
	} else {
		LightSource->ChangeLevels(intensity, tintr, tintg, tintb, false);
	}
	Radiate();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    Schedule();
#endif
}

// FUNCTION: GAMEMD 0x0065B800
void RadSiteClass::AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (ObjectLinks::Unresolved(this)) return;
    const int left = Time_Left();
    fields.Suspend(this);
    Step(left > 0 ? left-1 : 0);
}

void RadSiteClass::Step(int left)
{
    SavedTimeLeft = left;
    if (RemainingSteps && !RadLevelTimer.Value()) {
        DecreaseRadiation();
        RadLevelTimer = Delay(Rule->RadLevelDelay);
    }
    if (LightSource && !RadLightTimer.Value()) {
        DecreaseLight();
        RadLightTimer = Delay(Rule->RadLightDelay);
    }
    if (!left) {
        // Short durations and sites created before this frame's radiation
        // pass can expire before the last clock edge.
        if (RemainingSteps) Deactivate();
        delete this;
        return;
    }
    Schedule();
#else
	RadTimeLeft--;
	if (RadLevelTimer.Value() == 0) {
		DecreaseRadiation();
		RadLevelTimer = Rule->RadLevelDelay;
	}
	if (RadLightTimer.Value() == 0) {
		DecreaseLight();
		RadLightTimer = Rule->RadLightDelay;
	}
	if (RadTimeLeft <= 0) {
		delete this;
	}
#endif
}

// FUNCTION: GAMEMD 0x0065B8F0
double RadSiteClass::GetRadLevelAt(Cell const & cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (SpreadInLeptons <= 0 || !Map.Is_Valid(BaseCell) || !Map.Is_Valid(cell)) return 0.0;
#endif
	CellClass & here = Map[BaseCell];
	CellClass & there = Map[cell];
	Coord a = here.Center_Coord();
	Coord b = there.Center_Coord();
	int distance = a.Distance_To(b);
	int range = SpreadInLeptons;
	double result = 0.0;
	if (distance <= range) {
		result = (double)(range - distance) / range * RadLevel;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0065B9C0
void RadSiteClass::Radiate(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (RemainingSteps) return;
    RemainingSteps = LevelSteps;
    ChangeField(*this,[](CellClass& tile,double amount) { tile.RadLevel_Increase(amount); });
#else
	int x0 = BaseCell.X - Spread;
	int y0 = BaseCell.Y - Spread;
	int xend = x0 + Spread * 2 + 1;
	int yend = y0 + Spread * 2 + 1;
	for (int y = y0; y < yend; y++) {
		for (int x = x0; x < xend; x++) {
			Cell cell(x, y);
			CellClass & here = Map[BaseCell];
			CellClass & there = Map[cell];
			Coord a = here.Center_Coord();
			Coord b = there.Center_Coord();
			int distance = a.Distance_To(b);
			int range = SpreadInLeptons;
			double amount = 0.0;
			if (distance <= range) {
				amount = (double)(range - distance) / range * RadLevel;
			}
			CellClass & target = Map[cell];
			double level = amount;
			target.RadLevel_Increase(level);
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x0065BB50
void RadSiteClass::Deactivate(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (RemainingSteps <= 0) return;
    // Subtract only the fraction actually left by this site. A rounded
    // time/delay estimate would consume a neighbouring field on refresh.
    ChangeField(*this,[&](CellClass& tile,double amount) {
        tile.RadLevel_Decrease(RemainingSteps == LevelSteps ? amount : amount/LevelSteps*RemainingSteps);
    });
    RemainingSteps = 0;
#else
	int steps = RadTimeLeft / Rule->RadLevelDelay + 1;
	int x0 = BaseCell.X - Spread;
	int y0 = BaseCell.Y - Spread;
	int xend = x0 + Spread * 2 + 1;
	int yend = y0 + Spread * 2 + 1;
	for (int y = y0; y < yend; y++) {
		for (int x = x0; x < xend; x++) {
			Cell cell(x, y);
			CellClass & here = Map[BaseCell];
			CellClass & there = Map[cell];
			Coord a = here.Center_Coord();
			Coord b = there.Center_Coord();
			int distance = a.Distance_To(b);
			int range = SpreadInLeptons;
			double amount = 0.0;
			if (distance <= range) {
				amount = (double)(range - distance) / range * RadLevel;
			}
			double level = amount;
			level = level / LevelSteps * steps;
			CellClass & target = Map[cell];
			target.RadLevel_Decrease(level);
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x0065BD00
void RadSiteClass::DecreaseRadiation(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (RemainingSteps <= 0) return;
    ChangeField(*this,[&](CellClass& tile,double amount) { tile.RadLevel_Decrease(amount/LevelSteps); });
    --RemainingSteps;
#else
	int x0 = BaseCell.X - Spread;
	int y0 = BaseCell.Y - Spread;
	int xend = x0 + Spread * 2 + 1;
	int yend = y0 + Spread * 2 + 1;
	for (int y = y0; y < yend; y++) {
		for (int x = x0; x < xend; x++) {
			Cell cell(x, y);
			CellClass & here = Map[BaseCell];
			CellClass & there = Map[cell];
			Coord a = here.Center_Coord();
			Coord b = there.Center_Coord();
			int distance = a.Distance_To(b);
			int range = SpreadInLeptons;
			double amount = 0.0;
			if (distance <= range) {
				amount = (double)(range - distance) / range * RadLevel;
			}
			double level = amount;
			level /= LevelSteps;
			CellClass & target = Map[cell];
			target.RadLevel_Decrease(level);
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x0065BE90
void RadSiteClass::DecreaseLight(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (!LightSource || RadDuration <= 0) return;
    const auto left = std::int64_t(Time_Left());
    const auto scale = [&](int tint) { return int(tint*left/RadDuration); };
    const auto next = std::int64_t(LightSource->Intensity)-IntensityDecrement;
    LightSource->ChangeLevels(int(MAX(INT_MIN,MIN(INT_MAX,next))),scale(Tint.Red),scale(Tint.Green),scale(Tint.Blue),false);
#else
	LightSource->ChangeLevels(LightSource->Intensity - IntensityDecrement, Tint.Red * RadTimeLeft / RadDuration, Tint.Green * RadTimeLeft / RadDuration, Tint.Blue * RadTimeLeft / RadDuration, false);
#endif
}

// SYNTHETIC: GAMEMD 0x0065BED0
// ??_GRadSiteClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x0065BEF0
// ?Clear@?$DynamicVectorClass@PAVRadSiteClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x0065BF20
// ?ID@?$DynamicVectorClass@PAVRadSiteClass@@@@UAEHPBQAVRadSiteClass@@@Z
// TEMPLATE: GAMEMD 0x0065BF40
// ?GetItem@?$VectorClass@PAVRadSiteClass@@@@UBEPAVRadSiteClass@@H@Z
// TEMPLATE: GAMEMD 0x0065BF50
// ??8?$VectorClass@PAVRadSiteClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x0065BF90
// ?Resize@?$VectorClass@PAVRadSiteClass@@@@UAE_NHPBQAVRadSiteClass@@@Z
// TEMPLATE: GAMEMD 0x0065C040
// ?Clear@?$VectorClass@PAVRadSiteClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0065C070
// ?ID@?$VectorClass@PAVRadSiteClass@@@@UAEHABQAVRadSiteClass@@@Z
// TEMPLATE: GAMEMD 0x0065C0B0
// ?ID@?$VectorClass@PAVRadSiteClass@@@@UAEHPBQAVRadSiteClass@@@Z
// TEMPLATE: GAMEMD 0x0065C0D0
// ?Resize@?$DynamicVectorClass@PAVRadSiteClass@@@@UAE_NHPBQAVRadSiteClass@@@Z
// TEMPLATE: GAMEMD 0x0065C180
// ?ID@?$DynamicVectorClass@PAVRadSiteClass@@@@UAEHABQAVRadSiteClass@@@Z
// SYNTHETIC: GAMEMD 0x0065C1B0
// ??_G?$VectorClass@PAVRadSiteClass@@@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x0065C200
// ??_G?$DynamicVectorClass@PAVRadSiteClass@@@@UAEPAXI@Z
