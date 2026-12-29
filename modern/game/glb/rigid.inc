// SPDX-License-Identifier: GPL-3.0-or-later
// Inside YR::Glb, with the same RGB sprite lifetime as vehicle draws.
static Matrix CameraPose(Matrix3D camera,const Part& part,int tick,ModelArt& art,Action action)
{
    if (part.frames.empty()) return {};
    if (!art.loggedFire && part.Firing(action)) {
        art.loggedFire=true;
        YR::DebugLog::Write("GLB [%s] fire clip age=%u ticks=%u",art.section.c_str(),
                            action.age,unsigned(part.fire.size()));
    }
    if (action.moving && !art.loggedMove && !part.move.empty() && !part.Firing(action)) {
        art.loggedMove=true;
        YR::DebugLog::Write("GLB [%s] move clip ticks=%u",art.section.c_str(),unsigned(part.move.size()));
    }
    auto f=part.Motion(unsigned(tick),unsigned(::Frame),action);
    if (f!=Identity) camera=camera*Matrix3D(f.data());
    Matrix m{};
    for (int j=0;j<3;++j) {
        m[4*j]=camera[j].X; m[4*j+1]=camera[j].Y;
        m[4*j+2]=camera[j].Z; m[4*j+3]=camera[j].W;
    }
    return m;
}

Picture& Rigid(ModelArt& asset,const Matrix3D& body,int tick,const Matrix3D* barrel,bool cast,bool frozen,int fragment,Action action)
{
    std::array<Matrix,3> poses{};
    const auto ids=fragment>=0 ? PartIds{fragment,-1,-1} : DefaultParts;
    poses[0]=CameraPose(body,asset.model.Get(ids[0]),tick,asset,action);
    if (barrel) poses[1]=CameraPose(*barrel,asset.model.parts[1],tick,asset,action);
    DeviceView gpu;
    if (!frozen && YR::Display::Is_Sprite_Capture_Active(LogicalSurface))
        YR::Display::Get_Game_D3D11_Device(gpu.device,gpu.context);
    const auto& sun=YR::Display::sunLight;
    const int minutes=(sun.enabled || sun.shadows) ? sun.ShadowMinutes() : 660;
    const auto ray=YR::Display::SunRay::Vehicle(minutes);
    const int key=cast && (!sun.shadows || sun.opacity>0) ? minutes : -1;
    auto* out=ComposeDX(gpu,asset,poses,key,ray.x,ray.y,nullptr,ids);
    const bool combined=out!=nullptr;
    if (!out) {
        std::array<const Layer*,3> layers{};
        for (int i=0;i<(barrel ? 2 : 1);++i) {
            const auto& part=asset.model.Get(ids[i]);
            if (!part.frames.empty()) layers[i]=&asset.caches[i].Project(part,poses[i],gpu);
        }
        out=&asset.Resolve(layers,key,ray.x,ray.y);
    }
    if (!asset.logged && !frozen && out->image.w) {
        asset.logged=true;
        YR::DebugLog::Write("GLB [%s] rigid drawn, bounds=%dx%d composite=%s",asset.section.c_str(),
            out->image.w,out->image.h,combined ? "DX11" : "CPU");
    }
    return *out;
}

void Paint(ModelArt& asset, Bitmap& img, Point2D p,const Rect& clip,const Blitter* drawer,int z,
           ZGradientType gradient,int light,WORD tint,bool shrouded,int predator)
{
    if (!LogicalSurface || !drawer || !img.w || !img.h) return;
    const YR::Display::SpriteRGB companion(img.pixels.data(),
        img.rgb.empty() || (shrouded && img.emissive) ? nullptr : img.rgb.data(),
        img.w,img.h,asset.model.neutral,asset.model.level,img.emissive);
    BSurface source(img.w,img.h,1,img.pixels.data());
    Bit_Blit(*LogicalSurface,clip,Rect(p.X+img.x,p.Y+img.y,img.w,img.h),source,source.Get_Rect(),
             source.Get_Rect(),*drawer,z,gradient,light,tint,predator);
}

void Cast(ModelArt& asset, Picture& picture, Point2D at,const Rect& clip,const Blitter* shade,int z,int altitude)
{
    const auto& sun=YR::Display::sunLight;
    if (sun.shadows && sun.opacity<=0) return;
    if (sun.shadows && altitude>0) {
        const auto ray=YR::Display::SunRay::Vehicle(sun.ShadowMinutes());
        const int height=Tactical::Z_Lepton_To_Pixel(altitude);
        at.X+=int(std::lround(ray.x*height));
        at.Y+=int(std::lround(ray.y*height));
    }
    Paint(asset,picture.shadow,at,clip,shade,z,ZGRAD_GROUND,NORMAL_LIGHT);
}
