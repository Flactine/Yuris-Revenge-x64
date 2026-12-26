// SPDX-License-Identifier: GPL-3.0-or-later
// Included in RuleViews. Bind once per rules generation, never read INIs in a draw.
void ReadMemberStyle(const Layers& layer,SelectionVisuals::Style& style) {
    style.perRow=std::clamp(layer.integer("ShowCameo.PerRow",style.perRow),1,4096);
    style.translucency=std::clamp(layer.integer("ShowCameo.Translucency",style.translucency),0,100);
    style.primary=layer.flag("ShowCameo.OverlapPrimary",style.primary);
    auto point=[&](const char* key,SelectionVisuals::XY& out,int cap) {
        Point2D xy(out.x,out.y);
        if (RuleINI) xy=RuleINI->Get_Point(layer.section,key,xy);
        if (layer.map) xy=layer.map->Get_Point(layer.section,key,xy);
        out={std::clamp(xy.X,-cap,cap),std::clamp(xy.Y,-cap,cap)};
    };
    point("ShowCameo.BottomOffset",style.bottom,8192);
    point("ShowCameo.OverlapXY",style.overlap,100);
    point("ShowCameo.OffsetXY",style.offset,4096);
}
void BindVisualDefaults(const Layers& layer) {
    auto& ui=SelectionVisuals::config;
    ui.active=true;
    ui.permanent=layer.flag("ShowCameo",false);
    ui.toggleable=layer.flag("ShowCameo.Toggleable",false);
    ui.enabled=RA2MDINI.Get_Bool("Phobos","ShowCameo.Enable",true);
    ui.unified=RA2MDINI.Get_Bool("Phobos","UnifiedTechnoColor",false);
    ui.radar=layer.flag("UnifiedRadarColor",false);
    ReadMemberStyle(layer,ui.defaults);
    constexpr const char* keys[]{"Self","Ally","Enemy","Neutral","Land","Water","Cliff"};
    constexpr const char* fallback[]{"Green","Gold","Red","LightGrey"};
    // Seven fixed settings at bind time. A scheme lookup scans the native
    // palette registry here instead of once per visible unit.
    for (int i=0;i<7;++i) {
        const auto suffix=std::string(".")+keys[i];
        if (i<4) {
            const auto key="UnifiedTechnoColor"+suffix;
            int scheme=Fetch_Scheme_Index_By_Name(fallback[i],53);
            if (RuleINI) scheme=RuleINI->Get_Scheme_Index(layer.section,key.c_str(),scheme);
            if (layer.map) scheme=layer.map->Get_Scheme_Index(layer.section,key.c_str(),scheme);
            ui.schemes[i]=scheme;
        }
        auto& rgb=i<4 ? ui.ink[i] : ui.terrain[i-4];
        const auto key="UnifiedRadarColor"+suffix;
        for (const CCINIClass* ini : {static_cast<const CCINIClass*>(RuleINI),layer.map}) {
            char text[96]{},tail{};
            int red{},green{},blue{};
            if (ini && ini->Get_String(layer.section,key.c_str(),"",text,sizeof(text)) &&
                sscanf(text," %d , %d , %d %c",&red,&green,&blue,&tail)==3 &&
                unsigned(red)<256 && unsigned(green)<256 && unsigned(blue)<256)
                rgb=(red<<16)|(green<<8)|blue;
        }
    }
}
void BindMemberStyle(const Layers& layer,const TechnoTypeClass& type) {
    auto& ui=SelectionVisuals::config;
    auto style=ui.defaults;
    if ((RuleINI && RuleINI->Is_Present(layer.section,"ShowCameo")) ||
        (layer.map && layer.map->Is_Present(layer.section,"ShowCameo")))
        style.show=layer.flag("ShowCameo",ui.permanent);
    ReadMemberStyle(layer,style);
    const auto* art=type.Graphic_Name();
    if (!art || !*art) art=layer.section;
    auto read=[&](const char* key,std::string& out) {
        char str[512]{};
        if (ArtINI.Get_String(art,key,"",str,sizeof(str))) out=str;
    };
    read("ShowCameo.CustomShape",style.shape);
    read("ShowCameo.CustomPCX",style.picture);
    read("ShowCameo.CustomPalette",style.palette);
    if (style!=ui.defaults) ui.styles.insert_or_assign(&type,std::move(style));
}
