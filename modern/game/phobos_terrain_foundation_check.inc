// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors

static void PhobosTerrainFoundationChecks()
{
    CCINIClass rules;
    TerrainTypeClass terrain("D71TREE");
    const char *name = terrain.Name();
    rules.Put_Int(name, "Strength", 50);

    Check(terrain.Read_INI(rules) && terrain.Foundation == BSIZE_11 &&
        terrain.Occupy_List()[0] == Cell(0, 0) && terrain.Occupy_List()[1] == REFRESH_EOL,
        "D71 ordinary terrain retains its one-cell default");

    ArtINI.Put_String(name, "Foundation", "0x0");
    Check(terrain.Read_INI(rules) && terrain.Foundation == BSIZE_00 &&
        *terrain.Occupy_List(false) == REFRESH_EOL && *terrain.Occupy_List(true) == REFRESH_EOL,
        "D71 decorative terrain has an empty terminated footprint for placement and removal");

    ArtINI.Put_String(name, "Foundation", "3x3");
    Check(terrain.Read_INI(rules) && terrain.Foundation == BSIZE_33 &&
        terrain.Occupy_List()[8] == Cell(2, 2) && terrain.Occupy_List()[9] == REFRESH_EOL,
        "D71 reloading a full terrain footprint replaces the empty list");

    ArtINI.Put_String(name, "Foundation", "6x4");
    Check(terrain.Read_INI(rules) && terrain.Foundation == BSIZE_64 &&
        terrain.Occupy_List()[0] == Cell(0, 0) && terrain.Occupy_List()[1] == REFRESH_EOL,
        "D71 building shapes absent from the terrain table retain a single safe anchor");
    ArtINI.Put_String(name,"Foundation","Custom");
    ArtINI.Put_Int(name,"Foundation.X",64);
    ArtINI.Put_Int(name,"Foundation.Y",2);
    ArtINI.Put_String(name,"Foundation.0","2,1");
    terrain.Read_Footprint();
    Check(!terrain.CustomCells && terrain.Foundation==BSIZE_11,
        "D419 reject a footprint with no anchor");
    ArtINI.Put_String(name,"Foundation.1","0,0");
    ArtINI.Put_String(name,"Foundation.2","2,1");
    ArtINI.Put_String(name,"Foundation.3","64,0");
    terrain.Read_Footprint();
    Check(!terrain.CustomCells,"D419 reject out-of-bounds cell without a partial footprint");
    for (int i=3;i<43;++i) {
        char key[32],value[32];
        sprintf_s(key,"Foundation.%d",i);
        sprintf_s(value,"%d,0",i);
        ArtINI.Put_String(name,key,value);
    }
    terrain.Read_Footprint();
    Check(terrain.CustomCells==42 && terrain.Occupy_List()[0]==Cell(0,0) &&
        terrain.Occupy_List()[41]==Cell(2,1) && terrain.Occupy_List()[42]==REFRESH_EOL,
        "D419 sorted, deduplicated sparse footprint exceeds the old 32-cell buffer");
    IStream* stream=nullptr;
    if (SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream))) {
        TerrainTypeClass copy("D419COPY");
        LARGE_INTEGER zero{};
        Check(SUCCEEDED(terrain.Save_Footprint(stream)) && SUCCEEDED(stream->Seek(zero,STREAM_SEEK_SET,nullptr)) &&
            SUCCEEDED(copy.Load_Footprint(stream,42)) && copy.CustomCells==42 &&
            copy.Occupy_List()!=terrain.Occupy_List() && copy.Occupy_List()[41]==Cell(2,1),
            "D419 restored heap list is independent and preserves the sparse tail");
        const auto* original=copy.Occupy_List();
        Check(FAILED(copy.Load_Footprint(stream,42)) && FAILED(copy.Load_Footprint(stream,MAP_CELL_TOTAL+1)) &&
            copy.Occupy_List()==original,"D419 reject truncation and excessive count before replacing live offsets");
        const Cell duplicate[]={Cell(0,0),Cell(0,0)};
        ULONG written=0;
        Check(SUCCEEDED(stream->Seek(zero,STREAM_SEEK_SET,nullptr)) &&
            SUCCEEDED(stream->Write(duplicate,sizeof(duplicate),&written)) &&
            SUCCEEDED(stream->Seek(zero,STREAM_SEEK_SET,nullptr)) && FAILED(copy.Load_Footprint(stream,2)) &&
            copy.Occupy_List()==original,"D419 reject duplicate serialized offsets atomically");
        stream->Release();
    } else Check(false,"D419 create terrain stream");
    ArtINI.Put_String(name,"Foundation","0x0");
    terrain.Read_Footprint();
    Check(!terrain.CustomCells && *terrain.Occupy_List()==REFRESH_EOL,"D419 reload clears custom offsets");
    ArtINI.Clear(name);
}
