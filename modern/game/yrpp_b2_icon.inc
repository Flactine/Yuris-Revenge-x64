// SPDX-License-Identifier: GPL-3.0-or-later
// Included by StripClass::Draw with the original cameo cell and clip.
if (index<BuildableCount && GameExtensions::Battle::Enabled(YR_B_CAMEO)) {
    const auto& entry=Buildables[index];
    auto drawLayer=[&](int layer) {
        const auto art=GameExtensions::Battle::Cameo::Read(layer,PlayerPtr,
            entry.BuildableType,entry.BuildableID,darken,lockedIcon);
        if (!art.name[0]) return;
        if (art.pcx) {
            auto* picture=AresUI::Picture(art.name);
            if (!picture || picture->Get_Width()!=60 || picture->Get_Height()!=48) return;
#if defined(YR_X64_DX11)
            if (target==SidebarSurface && YR::Display::Try_Queue_Panel_Image(
                *SidebarSurface,*picture,Rect(x,y,60,48),false)) return;
#endif
            target->Blit_From(Rect(x,y,60,48),*picture,picture->Get_Rect(),false,true);
        } else {
            const auto* image=static_cast<const ShapeSet*>(AresUI::Shape(art.name));
            if (!image || !CameoDrawer || image->Get_Width()!=60 || image->Get_Height()!=48 ||
                art.frame>=image->Get_Count()) return;
            Draw_Shape(*target,*CameoDrawer,image,art.frame,Point2D(x,y),rect,SHAPE_WIN_REL);
        }
    };
    if (darken) {
        if (lockedIcon) drawLayer(1);
        drawLayer(2);
    } else if (entry.BuildableType==RTTI_BUILDINGTYPE) drawLayer(3);
    if (entry.BuildableType==RTTI_BUILDINGTYPE) drawLayer(4);
}
