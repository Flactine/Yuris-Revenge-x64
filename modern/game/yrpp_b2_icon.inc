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
            auto* palette=*art.palette ? AresUI::Palette(art.palette,CameoDrawer):CameoDrawer;
            if (palette) Draw_Shape(*target,*palette,image,art.frame,Point2D(x,y),rect,SHAPE_WIN_REL);
        }
    };
    if (darken) {
        if (lockedIcon) drawLayer(1);
        drawLayer(2);
    } else if (entry.BuildableType==RTTI_BUILDINGTYPE) drawLayer(3);
    if (entry.BuildableType==RTTI_BUILDINGTYPE) drawLayer(4);
}

if (obj && obj->Fetch_RTTI()==RTTI_BUILDINGTYPE && PlayerPtr) {
    const auto* style=GameExtensions::RuleViews::Type(obj);
    if (style && style->cameo_statistics && style->cameo_count) {
        int count=0;
        if (style->cameo_alternatives.empty()) count=YR::Common::TriggerCount(*PlayerPtr,*obj);
        else for (const auto* form:style->cameo_alternatives) {
            const int value=YR::Common::TriggerCount(*PlayerPtr,*form);
            count=value>INT_MAX-count ? INT_MAX:count+value;
        }
        if (count>0) {
            wchar_t label[24]{};swprintf_s(label,L"%d",count);
            const Point2D at(x+2,y+1);
            Simple_Text_Print_Wide(label,target,&text_clip,&at,DSurface::Build_Hicolor_Pixel(DAT_00B0FA1C),0,
                TextPrintType(TPF_8POINT|TPF_FULLSHADOW),1);
        }
    }
}
