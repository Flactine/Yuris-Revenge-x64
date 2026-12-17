// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/banners.h"
#include "bsurface.h"
#include "display/battle_presentation.h"

#include "bitfont.h"

struct BannerFont : BitFont {
    unsigned short symbols[128]{};
    unsigned char masks[2][6]{{3, 0xe0, 0x20, 0xe0, 0x80, 0xe0}, {2, 0, 0, 0, 0, 0}};
    InternalData data{3, 1, 5, 6, 2, 6, symbols, reinterpret_cast<char*>(masks), 2};

    BannerFont() : BitFont("fixture-no-font.fnt")
    {
        std::fill_n(symbols, 128, 1);
        symbols[' '] = 2;
        InternalPTR = &data;
        field_18 = data.Stride;
        field_1C = data.Lines;
        Make_Missing_Char();
    }
    ~BannerFont() override { InternalPTR = nullptr; }
};

struct BannerFixture {
    char file[128]{};
    BannerFixture(CCINIClass& rules,CCINIClass& map)
    {
        char temp[MAX_PATH]{};
        const auto n=GetTempPathA(MAX_PATH,temp);
        Verify(n && n<MAX_PATH && _snprintf_s(file,sizeof(file),_TRUNCATE,
            "%sp5-banner-%lu-%llu.pcx",temp,GetCurrentProcessId(),GetTickCount64())>0,"banner test path");
        unsigned char bytes[128+8+769]{};
        bytes[0]=10; bytes[1]=5; bytes[2]=1; bytes[3]=8;
        bytes[8]=3; bytes[10]=1; bytes[65]=1; bytes[66]=4;
        bytes[128]=bytes[135]=1; bytes[136]=12;
        bytes[140]=bytes[141]=bytes[142]=255;
        HANDLE f=CreateFileA(file,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY,nullptr);
        DWORD written{};
        Verify(f!=INVALID_HANDLE_VALUE && WriteFile(f,bytes,sizeof(bytes),&written,nullptr) &&
            written==sizeof(bytes),"write 4x2 banner PCX");
        CloseHandle(f);
        rules.Put_String("BannerTypes","0","P5IMAGE");
        rules.Put_String("P5IMAGE","PCX",file);
        rules.Put_String("P5IMAGE","Duration","5");
        rules.Put_String("P5IMAGE","Delay","1");
        rules.Put_String("P5IMAGE","Horizontal","right");
        map.Put_String("P5IMAGE","Horizontal","Centre");
        map.Put_String("P5IMAGE","ClampToScreen","no");
        map.Put_String("BannerTypes","1","P5TEXT");
        map.Put_String("P5TEXT","CSF.VariableFormat","Suffixed");
        map.Put_String("P5TEXT","CSF.Color","35, 128, 255");
        map.Put_String("P5TEXT","CSF.Background","yes");
        map.Put_String("P5TEXT","Vertical","Bottom");
    }

    void Check(HouseClass& player) {
        namespace B=GameExtensions::Banners;
        char line[]="3,800,4,p5image,33,50,50,1234,A,801,4,P5IMAGE,33,0,0,512,A,802,0,33,0,0,0,0,A";
        strtok(line,",");
        TActionClass local,global,erase;
        local.Read_INI(); global.Read_INI(); erase.Read_INI();
        char tmp[128]{};
        local.Build_INI_Entry(tmp);
        Verify(B::Available() && !strcmp(tmp,"800,4,p5image,33,50,50,1234,A"),"800 banner action roundtrip");
        auto run=[&](TActionClass& action){return action(&player,nullptr,nullptr,CELL_NONE);};
        BSurface dst(120,60,2);
        const Rect view(10,10,100,30);
        dst.Fill(0x1111);
        const auto white=static_cast<unsigned short>(DSurface::Build_Hicolor_Pixel(255,255,255));
        Verify(run(local) && B::Render(dst,view,false)==Rect(58,24,4,2) &&
            dst.Get_Pixel(Point2D(58,24))==white && dst.Get_Pixel(Point2D(59,24))==0,
            "800 centered local PCX in offset viewport with map override");
        Verify(run(global) && B::Render(dst,view,false)==Rect(10,10,2,1) &&
            dst.Get_Pixel(Point2D(11,10))==white && dst.Get_Pixel(Point2D(9,10))==0x1111,
            "801 clipped replacement samples the correct source and preserves margins");
        NativeSave::PolicyBlock current;
        B::Capture(current);
        Verify(current.banners.size()==1 && current.banners[0].duration==3 &&
            current.banners[0].global && current.banners[0].variable==512,"801 keeps clock and changes scope");
        Verify(current.bannerTypes.size()==2 && current.bannerTypes[1].format==3 &&
            current.bannerTypes[1].background && current.bannerTypes[1].rgb==0x2380ff &&
            current.bannerTypes[1].vertical==2 && current.bannerTypes[1].clamp,"banner text and alignment options");
        strcpy_s(local.Text,"UNREGISTERED");
        Verify(run(local) && B::Render(dst,view,false)==Rect(10,10,2,1),"unknown banner leaves previous item");
        Verify(run(erase) && run(erase) && !B::Render(dst,view,false).Is_Valid(),"802 idempotent delete");
        {
            auto* previous=BitFont::Instance;
            auto* writer=BitText::Instance;
            BannerFont font;
            BitText text;
            BitFont::Instance=&font;
            BitText::Instance=&text;
            strcpy_s(local.Text,"P5TEXT");
            Verify(run(local),"800 create text");
            auto first=B::Render(dst,view,false);
            Verify(first.Is_Valid() && first.Y+first.Height==25 &&
                dst.Get_Pixel(first.Top_Left())==0,"text anchored at bottom with background");
            Verify(GameExtensions::MapRules::Action(501,1234,0,-12345,0,0) &&
                B::Render(dst,view,false).Width>first.Width,"local variable refreshes text without recreating it");
            Verify(GameExtensions::MapRules::Action(501,1234,0,7,0,0) &&
                B::Render(dst,view,false)==first,"text returns to initial width");
            local.Action=TActionType(801);
            local.TriggerRect.Height=1;
            Verify(run(local) && B::Render(dst,view,false).Width>first.Width,"801 replaces local with global text");
            local.TriggerRect.Height=987654;
            Verify(run(local) && !B::Render(dst,view,false).Is_Valid() && run(erase),"missing variable suppresses text");
            BitFont::Instance=previous;
            BitText::Instance=writer;
        }
        global.TriggerRect.Y=50;
        global.TriggerRect.Width=50;
        Verify(run(global),"801 create new global banner");
        using namespace YR::Display;
        const auto oldPresentation=battlePresentation;
        const auto oldHud=battleHud;
        battlePresentation.logical.cx=120;
        battlePresentation.logical.cy=60;
        B::Render(dst,view,true);
        const auto revision=battleHud.layers[7].revision;
        battleHud.mask=0;
        B::Render(dst,view,true);
        Verify(revision && (battleHud.mask&(1u<<7)) && battleHud.layers[7].revision==revision &&
            *battleHud.layers[7].data==white,"unchanged banner reuses uploaded pixels");
        B::Render(dst,Rect(0,0,80,40),true);
        Verify(battleHud.layers[7].revision!=revision && battleHud.layers[7].bounds.left==38,
            "banner follows new viewport width");
        battlePresentation=oldPresentation;
        battleHud=oldHud;
    }

    void Restored() {
        namespace B=GameExtensions::Banners;
        BSurface dst(100,40,2);
        auto visible=[&](){return B::Render(dst,dst.Get_Rect(),false)==Rect(48,19,4,2);};
        Verify(visible() && visible() && !visible() && visible(),"restored image, anchor, delay and render clock");
    }
    void Cleared() {
        NativeSave::PolicyBlock empty;
        GameExtensions::Banners::Capture(empty);
        Verify(empty.bannerTypes.empty() && empty.banners.empty(),"banner configuration retired on clear");
        Verify(DeleteFileA(file)!=0,"remove test PCX");
    }
};
