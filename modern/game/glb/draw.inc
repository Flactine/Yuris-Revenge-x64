// SPDX-License-Identifier: GPL-3.0-or-later
// Included in unit.cpp after the shared unit visibility and bridge helpers.
#include "game/glb/rigid.h"
#include "game/debug_log.h"
#include "display/game_display.h"
#include "display/lighting_controls.h"
#include "game/rgb_sprite.h"
namespace YR::Glb {
#include "rigid.inc"
static void Draw(UnitClass& unit, UnitTypeClass& art, ModelArt& asset,
                 Point2D at, Rect clip, int brightness)
{
    if (!LogicalSurface || !unit.Locomotion || unit.Visual_Character()==VISUAL_HIDDEN) return;
    const auto& variants=asset.variants;
    const bool own=&art==unit.Class;
    const bool multi=variants.mode==Variants::Mode::Mount;
    int slot=0;
    if (own && multi) {
        const int modes=int(variants.slots.size());
        const int native=unit.FUN_0070DCF0();
        // Same extension event as Mount::Model, validated against GLB slots
        // rather than the unavailable ChargerTurrets VXL array.
        const int choice=GameExtensions::Battle::Mount::Choice(unit,true,2,native,0,modes-1,modes);
        slot=unsigned(choice)<unsigned(modes) ? choice : native;
    } else if (own && variants.mode==Variants::Mode::Gattling) {
        slot=unit.CurrentGattlingStage;
    }
    const bool undocked=own && variants.emptyHull>=0 && unit.SpawnManager &&
        unit.SpawnManager->CountDockedSpawns()==0;
    const auto ids=variants.Select(slot,undocked);
    const auto mesh=[&](int i)->const Part& { return asset.model.Get(ids[i]); };
    const int frame=unit.TotalFramesWalked%int(mesh(0).frames.size());
    int key=0;
    Matrix3D hull=unit.Locomotion->Draw_Matrix(&key);
    if (unit.Transporter && unit.Transporter->Fetch_RTTI()==RTTI_UNIT &&
        static_cast<UnitClass*>(static_cast<TechnoClass*>(unit.Transporter))->LiftedUnit==unit.Fetch_ID() &&
        GameExtensions::RulesActive()) {
        hull.Rotate_X(unit.Transporter->AngleRotatedSideways);
        hull.Rotate_Y(unit.Transporter->AngleRotatedForwards);
    }
    std::array<const Layer*,3> layers{};
    std::array<Matrix,3> matrices{};
    DeviceView gpu;
    if (YR::Display::Is_Sprite_Capture_Active(LogicalSurface))
        YR::Display::Get_Game_D3D11_Device(gpu.device,gpu.context);
    const auto view=Get_Isometric_View_Matrix();
    const auto action=Action::At(::Frame,unit.LastFireBulletFrame,
        asset.hasMove && !unit.IsInTransport && unit.Locomotion->Is_Moving_Now());
    auto part=[&](int i, const Matrix3D& pose, int tick) {
        matrices[i]=CameraPose(view*pose,mesh(i),tick,asset,action);
    };
    part(0,hull,frame);
    const int count=int(mesh(1).frames.size());
    if (count) {
        GameExtensions::Battle::Pivot(hull,unit,art.TurretOffset,PIXELS_PER_LEPTON,3);
        hull.Rotate_Z(unit.SecondaryFacing.Current().As_Radian32()-unit.PrimaryFacing.Current().As_Radian32());
        const int turret=GameExtensions::Battle::TurretFrame(unit,art.Fetch_Heap_ID(),frame,
            unit.TurretAnimFrame,count,multi || frame ? frame : unit.TurretAnimFrame%count);
        // The engine advances turret and gun recoil independently. An
        // authored shot replaces recoil only on the animated part.
        if (unit.TurretRecoil.State && !mesh(1).Firing(action)) {
            Matrix3D mount=hull;
            mount.Translate_X(-unit.TurretRecoil.TravelSoFar);
            part(1,mount,turret);
        } else part(1,hull,turret);
        if (!mesh(2).frames.empty()) {
            if (unit.BarrelRecoil.State && !mesh(2).Firing(action))
                hull.Translate_X(-unit.BarrelRecoil.TravelSoFar);
            hull.Rotate_Y(-unit.BarrelPitch.Current().As_Radian32());
            part(2,hull,turret);
        }
    }
    unsigned flags=unit.IsBeingWarpedOut() || unit.IsWarpingIn() ? SHAPE_TRANSLUCENT50 : 0;
    if (GameExtensions::Modules::BlinkVisible(unit)) flags=unit.GetDisguiseFlags(flags);
    const auto& sun=YR::Display::sunLight;
    const bool cast=DrawShapeShadows && NormalDrawer && !art.NoShadow && !unit.Class->NoShadow &&
        !unit.IsInTransport && !unit.IsSinking && !unit.DiveDepth && unit.Cloak==UNCLOAKED &&
        unit.Visual_Character()==VISUAL_NORMAL && !flags && !unit.IsDisguised() &&
        unit.Locomotion->Is_To_Have_Shadow() && (!sun.shadows || sun.opacity>0);
    const int minutes=(sun.enabled || sun.shadows) ? sun.ShadowMinutes() : 660;
    const auto ray=YR::Display::SunRay::Vehicle(minutes);
    // Bit_Blit copies this indexed rectangle into the frame's source stream.
    // Caches hold no destination pointers or player-specific colors.
    auto* combined=ComposeDX(gpu,asset,matrices,cast ? minutes : -1,ray.x,ray.y,nullptr,ids);
    if (!combined) {
        for (int i=0;i<3;++i)
            if (!mesh(i).frames.empty())
                layers[i]=&asset.caches[i].Project(mesh(i),matrices[i],gpu);
    }
    auto& entry=combined ? *combined : asset.Resolve(layers,cast ? minutes : -1,ray.x,ray.y);
    auto& picture=entry.image;
    auto& shadow=entry.shadow;
    if (!picture.w) return;
    if (!asset.logged) {
        asset.logged=true;
        YR::DebugLog::Write("GLB [%s] indexed triangles drawn, bounds=%dx%d, hull=%s turret=%s composite=%s",
            art.GraphicName,picture.w,picture.h,combined || layers[0]->gpu ? "DX11" : "CPU",
            mesh(1).frames.empty() ? "none" : combined || layers[1]->gpu ? "DX11" : "CPU",
            combined ? "DX11" : "CPU");
    }
    auto& cell=Map[unit.Center_Coord().As_Cell()];
    const bool shrouded=cell.Is_Shrouded();
    auto blit=[&](Bitmap& img, Point2D point, const Blitter& drawer, int z, ZGradientType gradient,
                  int light, WORD tint, int predator, int start, int rows) {
        const YR::Display::SpriteRGB companion(img.pixels.data(),
            img.rgb.empty() || (shrouded && img.emissive) ? nullptr : img.rgb.data(),
            img.w,img.h,asset.model.neutral,asset.model.level,img.emissive);
        BSurface source(img.w,img.h,1,img.pixels.data());
        const Rect dest(point.X+img.x,point.Y+img.y+start,img.w,rows);
        Bit_Blit(*LogicalSurface,clip,dest,source,source.Get_Rect(),Rect(0,start,img.w,rows),
                 drawer,z,gradient,light,tint,predator);
    };
    if (cast) {
        const auto* shade=NormalDrawer->Blitter_From_Flags(ShapeFlags_Type(SHAPE_DARKEN|SHAPE_ZGRAD));
        auto point=at+unit.Locomotion->Shadow_Point();
        if (shade) blit(shadow,point,*shade,unit.Get_Z_Adjust()-2,ZGRAD_GROUND,NORMAL_LIGHT,0,0,0,shadow.h);
    }
    if (unit.IsSinking && unit.SinkingYOffset<=0)
        unit.SinkingYOffset=TacticalMap->TacPixelY+at.Y+picture.y+picture.h;
    if (unit.SinkingYOffset>0)
        clip=Intersect(clip,Rect(0,0,TacticalRect.Width,unit.SinkingYOffset-TacticalMap->TacPixelY));
    auto* converter=(unit.Class->Palette || unit.IsDisguised()) ? unit.GetRemapColour() :
        ColorSchemes[unit.House->Scheme]->Converter;
    auto* drawer=converter->Blitter_From_Flags(Unit_Art_Flags(unit,flags));
    if (!drawer) return;
    auto& lights=YR::Display::localLights;
    if (asset.headlights[2] && gpu.device && lights.intensity && sun.enabled &&
        !shrouded && !cell.IsFogged && !unit.IsInTransport && !unit.Transporter &&
        !unit.IsSinking && !unit.DiveDepth && unit.Cloak==UNCLOAKED &&
        unit.Visual_Character()==VISUAL_NORMAL && !flags && !unit.IsDisguised() &&
        !unit.EMPLockRemaining && !unit.IsDeactivated() && unit.Strength>0 &&
        lights.count+2<=YR::Display::LocalLights::Capacity-48) {
        // Fade in 17:00-19:00, reverse at dawn. The camera pose of the
        // hull was captured before turret rotation and barrel elevation.
        const float night=std::clamp((std::abs(sun.minutes-720)-300)/120.f,0.f,1.f);
        const auto& m=matrices[0];
        const float length=std::sqrt(m[0]*m[0]+4*m[4]*m[4]);
        if (night>0 && length>.1f && unit.Get_Height_AGL()<=0) {
            const auto [nose,side,reach]=asset.headlights;
            const float fx=m[0]/length, fy=-m[4]/length;
            const int z=Tactical::Z_Lepton_To_Pixel(unit.Get_Height());
            const int width=std::clamp(int(reach*.33f),8,80);
            for (int i=0;i<(side>0 ? 2 : 1);++i) {
                const float across=i ? side : -side;
                const float x=at.X+fx*nose+m[1]*across;
                const float y=at.Y+fy*nose-m[5]*across;
                lights.Add({int(std::lround(x)),int(std::lround(y)),z,
                    int(std::lround(x+fx*reach)),int(std::lround(y+fy*reach)),z,
                    width,0xffdb93u,1.55f*night,true});
            }
        }
    }
    WORD tint=0;
    brightness=unit.Apparent_Brightness(brightness);
    auto addTint=[&](int idx) {
        const auto& color=Rule->ColorAdd[idx];
        const int r=color.Get_Red(), g=color.Get_Green(), b=color.Get_Blue();
        tint|=WORD(DSurface::Get_Primary_Color_Mode()==1 ? (((g>>1)|(r<<5))<<6)|b : (((g>>1)|(r<<5))<<5)|b);
    };
    if (unit.IsIronCurtained()) {
        brightness=unit.GetEffectTintIntensity(brightness);
        addTint(Rule->IronCurtainColor);
    }
    if (unit.TechnoClass::Berzerk) addTint(Rule->BerserkColor);
    if (unit.IsDeactivated() || unit.EMPLockRemaining) brightness=AresOperator::Brightness(unit,brightness);
    if (GameExtensions::Battle::Enabled(YR_B_TINT)) tint=GameExtensions::Battle::Tint(unit,tint);
    if (GameExtensions::Battle::Enabled(YR_B_COLORIZE))
        GameExtensions::Battle::Colorize(unit,YR_B_COLOR_VEHICLE,shrouded,brightness,tint);
    if (shrouded) tint=0;
    if (auto* pass=GameExtensions::Battle::Marker::ArtPass::active; pass && pass->actor==&unit)
        pass->include(at.X+picture.x,picture.w,true);
    const int predator=unit.Visual_Character()==VISUAL_RIPPLE ? unit.Get_Predator_Offset() : 0;
    const int z=unit.Get_Z_Adjust();
    if (picture.h>16 && Unit_Art_Bridge_Fudge(unit)) {
        blit(picture,at,*drawer,z-5,ZGRAD_GROUND,brightness,tint,predator,0,picture.h-16);
        blit(picture,at,*drawer,z,ZGRAD_90DEG,brightness,tint,predator,picture.h-16,16);
    } else blit(picture,at,*drawer,z,YR::Display::HullGradient(unit),brightness,tint,predator,0,picture.h);
}
} // namespace YR::Glb
