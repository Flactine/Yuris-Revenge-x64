// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "_map.h"
#include "mouse.h"
#include "game/extensions/battle_scene.h"
#include "game/extensions/bolt_trails_api.h"
#include "game/extensions/service_lookup.h"
#endif
#include "globals.h"
#include "geometry.h"
#include "ebolt.h"
#include "_convert.h"
#include "_rect.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "convert.h"
#include "dsurface.h"
#include "partsys.h"
#include "random.h"
#include "rules.h"
#include "tactical.h"
#include "techno.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "weapon.h"
#include "techtype.h"
#include "house.h"
#include "game/extensions/techno_ref.h"
#include "display/bloom_settings.h"
#endif
#include "unit.h"
#include "xsurface.h"

// SYNTHETIC: GAMEMD 0x004C1B80 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x004C1BB0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x004C1BD0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x004C1BF0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x004C1C10 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x004C1C30 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x004C1C50 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x004C1C90 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x004C1CC0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x004C1CF0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x004C1D20 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x004C1D30 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x004C1D50 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x004C1D70 SYMBOL
// _$E42

DynamicVectorClass<EBolt *> EBoltArray;

#include "ccrand.h"

// SYNTHETIC: GAMEMD 0x004C1D90 SYMBOL
// _$E96
// SYNTHETIC: GAMEMD 0x004C1DD0 SYMBOL
// _$E94

// FUNCTION: GAMEMD 0x004C1E10
EBolt::EBolt(void)
{
	Point1 = Coord(0, 0, 0);
	unknown_18 = 0;
	Lifetime = 0x10000;
	AlternateColor = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Colors[0] = Colors[1] = Colors[2] = -1;
#endif
	Random = 0;
	Owner = NULL;
	WeaponSlot = 0;
	Point2 = Point1;
}

// FUNCTION: GAMEMD 0x004C1E50
void EBolt::ClearOwner(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FollowSource={};
#endif
	if (Owner != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (static_cast<UnitClass*>(Owner)->ElectricBolt==this)
#endif
			((UnitClass *)Owner)->ElectricBolt = NULL;
		Owner = NULL;
	}
}

// FUNCTION: GAMEMD 0x004C1E70
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void __stdcall FUN_004C1E70(Coord start, Coord end, int color, int start_depth, int end_depth, int custom = -1)
#else
void __stdcall FUN_004C1E70(Coord start, Coord end, int color, int start_depth, int end_depth)
#endif
{
	Point2D p1;
	Point2D p2;
	TacticalMap->Coord_To_Pixel(start, p1);
	TacticalMap->Coord_To_Pixel(end, p2);
	int d1 = start_depth - Tactical::Z_Lepton_To_Pixel(start.Z) - 2;
	int d2 = end_depth - Tactical::Z_Lepton_To_Pixel(end.Z) - 2;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CompositeSurface->Draw_Depth_Shaded_Line(TacticalRect, p1, p2, custom < 0 ? NormalDrawer->Convert_Pixel(color) : custom, d1, d2);
#else
	CompositeSurface->Draw_Depth_Shaded_Line(TacticalRect, p1, p2, NormalDrawer->Convert_Pixel(color), d1, d2);
#endif
}

struct BoltSegment
{
	Coord Start[3];
	Coord End[3];
	int Length;
	int Deviation;
	int StartDepth;
	int EndDepth;
};

// FUNCTION: GAMEMD 0x004C1F20
void EBolt::Draw_Bolt(Coord start, Coord end, int color)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	BoltSegment stack[12]; // Maximum accepted depth, independent of DLL input.
#else
	BoltSegment stack[8];
	const int SplitDepth=8;
#endif
	Coord mids[3];
	Coord starts[3];
	Coord ends[3];
	int offsets[6];
	bool first = true;
	int depth = 0;

	// Preserve ordinary weapon RNG. A locally culled trail must never
    // advance the simulation RNG or become dependent on repaint frequency.
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    uint32_t seed=uint32_t(start.X)*2654435761u ^ uint32_t(start.Y)*2246822519u ^ uint32_t(Random);
    auto local=[&](int lo,int hi) {
        seed=seed*1664525u+1013904223u;
        return lo+int((uint64_t(seed)*uint32_t(hi-lo+1))>>32);
    };
    auto jitter=[&](int lo,int hi)->int {return TrailSegment ? local(lo,hi) : Sim_Random_Pick(lo,hi);};
    auto smallJitter=[&](int lo,int hi)->int {return TrailSegment ? local(lo,hi) : NonCriticalRandomNumber(lo,hi);};
#else
    auto jitter=[](int lo,int hi){return Sim_Random_Pick(lo,hi);};
    auto smallJitter=[](int lo,int hi){return NonCriticalRandomNumber(lo,hi);};
#endif
    int length = start.Distance_To(end);
	if (length != 0) {
		int threshold = (length * 102) >> 8;
		int deviation = (length * 23) >> 8;
		int start_z = unknown_18;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!TrailSegment && GameExtensions::Battle::Enabled(YR_B_BEAM))
			start_z=GameExtensions::Battle::Scene(YR_B_BEAM,1,-1,-1,
				{start.X,start.Y,start.Z},{},start_z,-4096,4096);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int arcs=TrailSegment ? 3 : GameExtensions::Battle::Scene(YR_B_ARCS,1,-1,WeaponSlot,
			{start.X,start.Y,start.Z},{Lifetime,0,0,0,0,0,0,int(AlternateColor)},3,0,3);
#endif
		BoltSegment * seg = stack;
		int end_z = 0;
		for (int i = 0; i < 3; i++) {
			starts[i] = start;
			ends[i] = end;
		}

		for (;;) {
			if (length > 64 && depth < SplitDepth) {
				for (int j = 0; j < 3; j++) {
					mids[j].X = (starts[j].X + ends[j].X) >> 1;
					mids[j].Y = (starts[j].Y + ends[j].Y) >> 1;
					mids[j].Z = (starts[j].Z + ends[j].Z) >> 1;
				}
				if (first) {
					first = false;
					double dev = deviation;
					for (int k = 0; k < 6; k++) {
						offsets[k] = fastmath::sin(Random * M_PI / (k + 7)) * dev;
					}
					int zoff = (offsets[2] + offsets[4] + deviation * 2) >> 1;
					for (int m = 0; m < 3; m++) {
						mids[m].X += offsets[0] + offsets[3];
						mids[m].Y += offsets[1] + offsets[5];
						mids[m].Z += zoff;
					}
				}
				if (length <= 128) {
					mids[0].X += smallJitter(-1, 1) * deviation * 2;
					mids[0].Y += smallJitter(-1, 1) * deviation * 2;
					mids[0].Z += smallJitter(-1, 1) * deviation * 2;
				} else {
					mids[0].X += jitter(-deviation, deviation);
					mids[0].Y += jitter(-deviation, deviation);
					mids[0].Z += jitter(-deviation, deviation);
				}
				if (length > threshold) {
					for (int n = 1; n < 3; n++) {
						mids[n].X = mids[0].X + (jitter(-deviation, deviation) >> 1);
						mids[n].Y = mids[0].Y + (jitter(-deviation, deviation) >> 1);
						mids[n].Z = mids[0].Z + (jitter(-deviation, deviation) >> 1);
					}
				} else {
					for (int n2 = 1; n2 < 3; n2++) {
						mids[n2].X += jitter(-deviation, deviation);
						mids[n2].Y += jitter(-deviation, deviation);
						mids[n2].Z += jitter(-deviation, deviation);
					}
				}
				length >>= 1;
				deviation >>= 1;
				int mid_z = (end_z + start_z) >> 1;
				for (int p = 0; p < 3; p++) {
					seg->Start[p] = mids[p];
					seg->End[p] = ends[p];
				}
				seg->Length = length;
				seg->Deviation = deviation;
				seg->StartDepth = mid_z;
				seg->EndDepth = end_z;
				seg++;
				depth++;
				memcpy(ends, mids, sizeof(ends));
				end_z = mid_z;
			} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (arcs>0 && !(HiddenStrands&1)) FUN_004C1E70(starts[1], ends[1], color, start_z, end_z, Colors[0]);
				if (arcs>1 && !(HiddenStrands&2)) FUN_004C1E70(starts[2], ends[2], color, start_z, end_z, Colors[1]);
				if (arcs>2 && !(HiddenStrands&4)) FUN_004C1E70(starts[0], ends[0], 15, start_z, end_z, Colors[2]);
#else
				FUN_004C1E70(starts[1], ends[1], color, start_z, end_z);
				FUN_004C1E70(starts[2], ends[2], color, start_z, end_z);
				FUN_004C1E70(starts[0], ends[0], 15, start_z, end_z);
#endif
				if (--depth < 0) break;
				seg--;
				memcpy(ends, seg->End, sizeof(ends));
				memcpy(starts, seg->Start, sizeof(starts));
				length = seg->Length;
				deviation = seg->Deviation;
				start_z = seg->StartDepth;
				end_z = seg->EndDepth;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004C2790
void EBolt::Draw(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Display::BloomEmissionScope emission(YR::Display::bloomSettings.electric);
#endif
	if (Lifetime != 0) {
		Point2D p1;
		Point2D p2;
		TacticalMap->Coord_To_Pixel(Point1, p1);
		TacticalMap->Coord_To_Pixel(Point2, p2);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!(Map.Is_Fogged(Point1) && Map.Is_Fogged(Point2)) && Clip_Line_To_Rect(p1, p2, TacticalRect)) {
#else
		if (Clip_Line_To_Rect(p1, p2, TacticalRect)) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			int plots=1;
			if (GameExtensions::Battle::Enabled(YR_B_BOLT_PLOTS)) {
				auto e=GameExtensions::Battle::Native(YR_B_BOLT_PLOTS,1,nullptr,Owner);
				e.type_index=WeaponSlot;
				e.position={Point1.X,Point1.Y,Point1.Z};
				e.data.path.destination={Point2.X,Point2.Y,Point2.Z};
				e.data.path.range=Lifetime;
				plots=GameExtensions::Battle::Reduce(e,0,32);
			}
			// Each plot has independent visual displacement. Only repeat the
			// clipped bolt, without ticking its lifetime or advancing game RNG.
			for (int plot=0;plot<plots;++plot)
#endif
				Draw_Bolt(Point1, Point2, AlternateColor ? 5 : 10);
		}
		Random++;
	}
	Lifetime >>= 1;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
// Synchronous and presentation-only. No EBoltArray ownership or weapon
// callbacks. The DLL expires the segment by logic tick, including offscreen.
int32_t __cdecl DrawTrailSegment(void* context,const YR_BoltTrailV1* v)
{
    auto& left=*static_cast<int*>(context);
    if (!v || v->struct_size<sizeof(*v) || !left) return 0;
    if (unsigned(v->age)>30 || v->plots<1 || v->plots>32 || unsigned(v->hidden)>7 ||
        v->z_adjust < -4096 || v->z_adjust>4096 || v->z < -65536 || v->z>524288 ||
        v->tz < -65536 || v->tz>524288 || unsigned(v->x)>=MAP_CELL_W*CELL_LEPTON ||
        unsigned(v->tx)>=MAP_CELL_W*CELL_LEPTON || unsigned(v->y)>=MAP_CELL_H*CELL_LEPTON ||
        unsigned(v->ty)>=MAP_CELL_H*CELL_LEPTON) return 1;
    const Coord a(v->x,v->y,v->z),b(v->tx,v->ty,v->tz);
    if (!Map.In_Radar(a) || !Map.In_Radar(b) || Map.Is_Shrouded(a) || Map.Is_Shrouded(b) ||
        Map.Is_Fogged(a) || Map.Is_Fogged(b)) return 1;
    Point2D start,end;
    TacticalMap->Coord_To_Pixel(a,start);
    TacticalMap->Coord_To_Pixel(b,end);
    if (!Clip_Line_To_Rect(start,end,TacticalRect)) return 1;
    EBolt bolt;
    bolt.TrailSegment=true;
    bolt.HiddenStrands=v->hidden;
    bolt.AlternateColor=v->alternate!=0;
    bolt.unknown_18=unsigned(v->z_adjust);
    for (int i=0;i<3;++i) {
        const int rgb=v->rgb[i];
        if (unsigned(rgb)<=0xffffff)
            bolt.Colors[i]=DSurface::Build_Hicolor_Pixel(rgb>>16,(rgb>>8)&255,rgb&255);
    }
    YR::Display::BloomEmissionScope emission(YR::Display::bloomSettings.electric);
    for (int plot=0;plot<v->plots && left>0;++plot,--left) {
        bolt.Random=v->age+plot;
        bolt.Draw_Bolt(a,b,bolt.AlternateColor ? 5 : 10);
    }
    return left>0;
}
}
#endif

// FUNCTION: GAMEMD 0x004C2830
void EBolt::FUN_004C2830(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (const auto* trails=GameExtensions::Lookup<YR_BoltTrailsV1>(YR_BOLT_TRAILS_SERVICE,1);
        trails && trails->context && trails->visit && TacticalMap && CompositeSurface && NormalDrawer) {
        int budget=4096;
        trails->visit(trails->context,Frame,&budget,DrawTrailSegment);
    }
#endif
	for (int i = EBoltArray.Count() - 1; i >= 0; i--) {
		EBolt * bolt = EBoltArray[i];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bolt->RefreshSource();
#else
		if (bolt->Owner != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Coord source = bolt->GetSourceCoords();
#else
			Coord source = bolt->Owner->Fire_Coord(bolt->WeaponSlot, Coord(0, 0, 0));
#endif
			if (source != COORD_NONE) {
				bolt->Point1 = source;
			}
		}
#endif
		bolt->Draw();
		if (bolt->Lifetime == 0) {
			EBoltArray.Delete(bolt);
			delete bolt;
		}
	}
}

// FUNCTION: GAMEMD 0x004C29E0
void __fastcall FUN_004C29E0(void)
{
	for (int i = 0; i < EBoltArray.Count(); i++) {
		delete EBoltArray[i];
	}
	EBoltArray.Clear();
}

// FUNCTION: GAMEMD 0x004C2A60
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void EBolt::Fire(Coord start, Coord end, int zadjust, WeaponTypeClass const *weapon)
#else
void EBolt::Fire(Coord start, Coord end, int zadjust)
#endif
{
	Point1 = start;
	Point2 = end;
	unknown_18 = zadjust;
	Random = NonCriticalRandomNumber(0, 0x100);
	EBoltArray.Add(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	using namespace GameExtensions::Battle;
	if (weapon && Enabled(YR_B_BOLT_STYLE)) {
		auto e=Native(YR_B_BOLT_STYLE,-1);
		e.type_index=weapon->Fetch_ID();
		e.position={start.X,start.Y,start.Z};
		e.data.path.destination={end.X,end.Y,end.Z};
		const auto r=Decide(e);
		if (r.value>=0) {
			SplitDepth=r.value;
			HiddenStrands=int(r.count);
			FollowMode=r.dy;
			if (r.dx) Lifetime=1u<<((r.dx<1 ? 1 : r.dx>31 ? 31 : r.dx)-1);
		}
	}
	auto *sparks = Rule->DefaultSparkSystem;
	if (weapon) {
		if (weapon->Effects.HasBoltParticles) sparks = weapon->Effects.BoltParticles;
		for (int i = 0; i < 3; ++i) {
			int rgb = weapon->Effects.BoltColor[i];
			if (rgb >= 0) Colors[i] = DSurface::Build_Hicolor_Pixel(rgb >> 16, (rgb >> 8) & 255, rgb & 255);
		}
	}
	if (sparks) new ParticleSystemClass(sparks, end, NULL, NULL, COORD_NONE, NULL);
#else
	new ParticleSystemClass(Rule->DefaultSparkSystem, end, NULL, NULL, COORD_NONE, NULL);
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void EBolt::TrackSource(TechnoClass const& source,int slot)
{
	if (FollowMode!=2 || unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS) return;
	const auto ref=GameExtensions::TechnoRefs::Make(source);
	const TechnoClass* current=nullptr;
	YR_TechnoSnapshotV1 snapshot{};
	if (GameExtensions::TechnoRefs::ResolveRef(&ref,YR_TECHNO_ANY_TYPE,current,&snapshot)!=YR_TECHNO_OK ||
		current!=&source) return;
	const auto* data=source.Get_Class_Weapon_Data(slot);
	if (!data || !data->Weapon) return;
	WeaponSlot=slot;
	FollowSource=ref;
	SourceType=snapshot.type_index;
	SourceHouse=snapshot.owner_id;
	SourceWeapon=data->Weapon->Fetch_ID();
}

void EBolt::RefreshSource()
{
	if (FollowMode==1) return;
	Coord source=COORD_NONE;
	if (FollowMode==2) {
		if (!FollowSource.registration) return;
		const TechnoClass* current=nullptr;
		YR_TechnoSnapshotV1 snapshot{};
		const auto* data=GameExtensions::TechnoRefs::ResolveRef(&FollowSource,SourceType,current,&snapshot)==YR_TECHNO_OK &&
			snapshot.owner_id==SourceHouse ? current->Get_Class_Weapon_Data(WeaponSlot) : nullptr;
		if (!data || !data->Weapon || data->Weapon->Fetch_ID()!=SourceWeapon) {
			FollowSource={};
			return;
		}
		source=current->Muzzle_Coord(WeaponSlot,Coord(0,0,0),LeftMuzzle);
	} else if (Owner) {
		source=GetSourceCoords();
	}
	if (source!=COORD_NONE) Point1=source;
}
#endif

// FUNCTION: GAMEMD 0x004C2B40
Coord EBolt::GetSourceCoords(void) const
{
	if (Owner != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return Owner->Muzzle_Coord(WeaponSlot, Coord(0, 0, 0), LeftMuzzle);
#else
		return(Owner->Fire_Coord(WeaponSlot, Coord(0, 0, 0)));
#endif
	}
	return(COORD_NONE);
}

// FUNCTION: GAMEMD 0x004C2BD0
void EBolt::SetOwner(TechnoClass * owner, int weapon)
{
	if (owner != NULL && owner->RTTI == RTTI_UNIT && owner->IsActive && !owner->IsInLimbo) {
		Owner = owner;
		WeaponSlot = weapon;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		LeftMuzzle = owner->BurstIndex % 2 != 0;
#endif
	}
}

// FUNCTION: GAMEMD 0x004C2C10
EBolt::~EBolt(void)
{
	ClearOwner();
}

// FUNCTION: GAMEMD 0x004C2C30
// Coord::Coord

// TEMPLATE: GAMEMD 0x004C2C40
// ?Clear@?$DynamicVectorClass@PAVEBolt@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x004C2C70
// ?ID@?$DynamicVectorClass@PAVEBolt@@@@UAEHPBQAVEBolt@@@Z

// TEMPLATE: GAMEMD 0x004C2C90
// ?GetItem@?$VectorClass@PAVEBolt@@@@UBEPAVEBolt@@H@Z

// TEMPLATE: GAMEMD 0x004C2CA0
// ??8?$VectorClass@PAVEBolt@@@@UBE_NABV0@@Z

// TEMPLATE: GAMEMD 0x004C2CE0
// ?Resize@?$VectorClass@PAVEBolt@@@@UAE_NHPBQAVEBolt@@@Z

// TEMPLATE: GAMEMD 0x004C2D90
// ?Clear@?$VectorClass@PAVEBolt@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x004C2DC0
// ?ID@?$VectorClass@PAVEBolt@@@@UAEHABQAVEBolt@@@Z

// TEMPLATE: GAMEMD 0x004C2E00
// ?ID@?$VectorClass@PAVEBolt@@@@UAEHPBQAVEBolt@@@Z

// TEMPLATE: GAMEMD 0x004C2E20
// ?Resize@?$DynamicVectorClass@PAVEBolt@@@@UAE_NHPBQAVEBolt@@@Z

// TEMPLATE: GAMEMD 0x004C2ED0
// ?ID@?$DynamicVectorClass@PAVEBolt@@@@UAEHABQAVEBolt@@@Z

// SYNTHETIC: GAMEMD 0x004C2F00
// ??_G?$VectorClass@PAVEBolt@@@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x004C2F50
// ??_G?$DynamicVectorClass@PAVEBolt@@@@UAEPAXI@Z
