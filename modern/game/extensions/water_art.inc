// SPDX-License-Identifier: GPL-3.0-or-later
// Included from isotype.cpp to share the validated TMP reader.
#include "_pk.h"
#include "game/extensions/extension.h"
#include "building.h"
#include "_tactica.h"
#include "builtype.h"
#include "game/debug_log.h"
#include "game/extensions/water_art.h"
#include <array>
#include <string>
#include <set>
#include <unordered_map>
#include <tuple>
namespace GameExtensions::WaterArt {
namespace {
struct Colors {
    PaletteClass palette;
    using Key=std::tuple<int,int,int,int,bool>;
    std::map<Key,std::unique_ptr<LightConvertClass>> lights;
    LightConvertClass* resolve(const LightConvertClass& source) {
        const bool ion=source.UseIonLighting;
        const int r=ion ? source.IonRedTint : source.NormalRedTint;
        const int g=ion ? source.IonGreenTint : source.NormalGreenTint;
        const int b=ion ? source.IonBlueTint : source.NormalBlueTint;
        const int levels=TileLightLevels(source.NormalRedTint,source.NormalGreenTint,source.NormalBlueTint);
        Key key{r,g,b,levels,ion};
        auto it=lights.find(key);
        if (it!=lights.end()) return it->second.get();
        if (!VisibleSurface || lights.size()>=512) return nullptr;
        auto value=std::make_unique<LightConvertClass>(palette,GamePalette,*VisibleSurface,r,g,b,true,nullptr,levels);
        value->Apply_Tint(r,g,b,ion);
        return lights.emplace(key,std::move(value)).first->second.get();
    }
};
struct Style {
    int w{},h{};
    std::string image,edge,pal;
    Colors* colors{};
    unsigned drawn{};
    std::array<std::unique_ptr<char[]>,9> tiles;
};
struct Face { const BuildingClass* owner; Style* style; int slot; };
std::unordered_map<const BuildingTypeClass*,Style> styles;
std::map<std::string,Colors> colors;
std::unordered_map<int,Face> faces;
bool filename(const std::string& s) {
    return !s.empty() && s.size()<64 && s.find_first_of("/\\:*?\"<>|")==s.npos && s.find("..")==s.npos;
}
std::string qualify(std::string s,const char* suffix) {
    if (s.find('.')==s.npos) s+="."+std::string(suffix);
    return s;
}
bool load(Style& s,std::set<int>& tried,std::vector<std::unique_ptr<MFCD>>& archives) {
    s.image=qualify(s.image,Theaters[Scen->Theater].Suffix);
    const auto suffix=s.image.substr(s.image.rfind('.')+1);
    if (s.pal.empty()) s.pal="iso"+suffix+".pal";
    if (!filename(s.image) || !filename(s.pal) || (!s.edge.empty() && !filename(s.edge))) return false;
    // Keep foreign archives mounted only during this batch. Never replace
    // the current theater or register foreign tiles in its type array.
    for (int i=0;i<THEATER_COUNT;++i) {
        const auto& t=Theaters[i];
        if (i==Scen->Theater || _stricmp(t.Suffix,suffix.c_str()) || !tried.insert(i).second) continue;
        std::set<std::string> names;
        for (auto tail:{"MD.MIX",".MIX"}) for (auto base:{t.Root,t.Suffix,t.IsoRoot,t.PaletteFileName}) {
            std::string name=std::string(base)+tail;
            if (*base && names.insert(name).second && CCFileClass(name.c_str()).Is_Available())
                archives.push_back(std::make_unique<MFCD>(name.c_str(),&FastKey));
        }
    }
    auto it=colors.find(s.pal);
    if (it==colors.end()) {
        CCFileClass file(s.pal.c_str());
        PaletteClass data;
        if (!file.Is_Available() || file.Size()!=sizeof(data) || file.Read(&data,sizeof(data))!=sizeof(data)) return false;
        auto* bytes=reinterpret_cast<unsigned char*>(&data);
        for (size_t n=0;n<sizeof(data);++n) bytes[n]<<=2;
        auto& bank=colors[s.pal];
        bank.palette=data;
        for (int i=0;i<TileDrawers.Count();++i) if (TileDrawers[i]) bank.resolve(*TileDrawers[i]);
        s.colors=&bank;
    } else s.colors=&it->second;
    const bool edges=!s.edge.empty() && s.w>1 && s.h>1;
    if (edges) s.edge=qualify(s.edge,Theaters[Scen->Theater].Suffix);
    for (int n=0;n<=(edges?8:0);++n) {
        auto name=n?s.edge:s.image;
        if (n) name.insert(name.rfind('.'),"0"+std::to_string(n));
        CCFileClass f(name.c_str());
        if (!f.Is_Available() || f.Size()>65536) return false;
        int bytes{};
        auto data=Read_Iso_Tile_File(name.c_str(),bytes);
        auto* set=reinterpret_cast<const IsoTileSet*>(data.get());
        if (!set || set->Tile_Count()!=1 || set->Pixel_Width()!=60 || set->Pixel_Height()!=30) return false;
        auto* record=set->Fetch_Record_Pointer_Unsafe(0);
        if (!record || record->RampType || record->Height || record->IsHasExtraData) return false;
        s.tiles[n]=std::move(data);
    }
    return true;
}
}
void Clear() {
    faces.clear();
    styles.clear();
    colors.clear();
    active=false;
}
void Bind(const YR_SidebarConfigV2& cfg,const BuildingTypeClass& type) {
    auto read=[&](const char* key) {
        char text[128]{};
        if (cfg.read(cfg.context,YR_INI_MAP,type.Name(),key,text,sizeof text)<=0)
            cfg.read(cfg.context,YR_INI_RULES,type.Name(),key,text,sizeof text);
        text[sizeof text-1]=0;
        return std::string(text);
    };
    Style s;
    s.image=read("DynamicTerrain.Foundation.Tile");
    if (s.image.empty()) return;
    s.edge=read("DynamicTerrain.Foundation.EdgeSet");
    s.pal=read("DynamicTerrain.Foundation.Palette");
    auto size=read("DynamicTerrain.Foundation.Size");
    if (size.empty()) {
        s.w=type.Width();
        s.h=type.Height(false);
        if (type.CustomFoundation) {
            int count=0;
            for (auto* p=type.Occupy_List(false);p && *p!=REFRESH_EOL;++p) ++count;
            if (count!=s.w*s.h) {
                YR::DebugLog::Write("water-art: irregular foundation requires Size");
                return;
            }
        }
    } else {
        char tail;
        if (sscanf_s(size.c_str(),"%3d , %3d %c",&s.w,&s.h,&tail,1u)!=2) return;
    }
    if (s.w>0 && s.h>0 && s.w<=MAP_CELL_W && s.h<=MAP_CELL_H)
        styles.insert_or_assign(&type,std::move(s));
}
void Prepare() {
    if (styles.empty() || !Scen || unsigned(Scen->Theater)>=THEATER_COUNT) return;
    std::vector<std::unique_ptr<MFCD>> archives;
    std::set<int> tried;
    for (auto& [type,style]:styles) {
        if (load(style,tried,archives)) {
            active=true;
            YR::DebugLog::Write("water-art: ready type=%s theater=%d width=%d height=%d edges=%d",type->Name(),int(Scen->Theater),style.w,style.h,int(bool(style.tiles[1])));
        }
        else {
            style.colors=nullptr;
            YR::DebugLog::Write("water-art: missing or invalid palette/TMP for %s",type->Name());
        }
    }
}
void Change(const BuildingClass& b,Cell origin,bool remove) {
    auto it=styles.find(b.Class);
    if (it==styles.end() || !it->second.colors) return;
    auto& s=it->second;
    for (int y=0;y<s.h;++y) for (int x=0;x<s.w;++x) {
        Cell id=origin+Cell(x,y);
        if (!Map.In_Radar(id)) continue;
        int key=id.X+MAP_CELL_W*id.Y;
        if (remove) {
            auto face=faces.find(key);
            if (face==faces.end() || face->second.owner!=&b) continue;
            faces.erase(face);
        } else {
            if (Map[id].Land_Type()!=LAND_WATER) continue;
            faces.insert_or_assign(key,Face{&b,&s,s.tiles[1]?Slot(x,y,s.w,s.h):0});
        }
        if (TacticalMap) Map[id].Register_For_Redraw();
    }
}
const IsoTileSet* Lookup(const CellClass& c,LightConvertClass*& drawer) {
    if (!drawer || c.Land_Type()!=LAND_WATER) return nullptr;
    auto it=faces.find(c.CellID.X+MAP_CELL_W*c.CellID.Y);
    if (it==faces.end()) return nullptr;
    auto& face=it->second;
    auto* light=face.style->colors->resolve(*drawer);
    if (!light) return nullptr;
    if (YR::DebugLog::enabled && !(face.style->drawn&(1u<<face.slot))) {
        face.style->drawn|=1u<<face.slot;
        YR::DebugLog::Write("water-art: draw slot=%d water=%d,%d",face.slot,c.CellID.X,c.CellID.Y);
    }
    drawer=light;
    return reinterpret_cast<const IsoTileSet*>(face.style->tiles[face.slot].get());
}
}
