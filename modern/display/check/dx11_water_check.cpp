// SPDX-License-Identifier: GPL-3.0-or-later
#include "../dx11_frame_renderer.h"
#ifdef YR_PRECOMPILED_RASTER
#include "../display_program.h"
#endif
#include "../dx11_sprite_raster.h"
#include "../scene_color.h"
#include "../../terrain/tile_water.h"
#include "../lighting_controls.h"
#include "../building_shadow.h"
#include "../../game/water_animation.h"
#include "../../game/water_impacts.h"
#include <cstdio>
#include <cstring>
#include <vector>

namespace YR::Display {
struct FrameCheck {
    static auto& Stencil(Dx11FrameRenderer& renderer) { return renderer.smaa.stencil; }
    static auto& Dry(Dx11FrameRenderer& renderer) { return renderer.dryPixelShader; }
};
void Set_Raster_Span_Check(void (*observe)(UINT) noexcept) noexcept;
}

using namespace YR::Display;
using Microsoft::WRL::ComPtr;

// The presentation index only stores keys. No engine object or save layout.
class AnimClass {};

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed line %d: %s\n", __LINE__, #expr); return 1; } } while (0)

// One color after lighting, two materials. Read the native auxiliary plane,
// not the wave brightness, so a single misclassified texel fails the check.
static int CheckCoast(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster)
{
    using Source = TileWaterPalette::Source;
    TileWaterPalette palette;
    TileWaterPalette::Histogram histogram{};
    std::array<unsigned char, 768> rgb{};
    rgb[3] = 64; rgb[4] = 56; rgb[5] = 84; // Low green in temperate sea art.
    rgb[6] = 160; rgb[7] = 140; rgb[8] = 108;
    rgb[9] = 80; rgb[10] = 100; rgb[11] = 92; // Green water between sand and rocks.
    rgb[12] = 28; rgb[13] = 36; rgb[14] = 40; // Also used on dry pavement.
    histogram[1] = TerrainDiamondBytes;
    palette.Reset(rgb.data(), histogram, TerrainDiamondBytes);
    std::array<unsigned char, TerrainDiamondBytes> art;
    art.fill(3);
    CHECK(palette.Classify(art.data(), 60, 29, Source::Beach).kind == TileWaterMask::Littoral);
    CHECK(palette.Classify(art.data(), 60, 29, Source::Bank).kind == TileWaterMask::Bank);
    art.fill(4);
    CHECK(palette.Classify(art.data(), 60, 29, Source::Pier).kind == TileWaterMask::Automatic);
    art.fill(1);
    CHECK(palette.Classify(art.data(), 60, 29, Source::Sea).kind == TileWaterMask::Automatic);
    std::array<unsigned char, TerrainDiamondBytes> quayZ;
    quayZ.fill(15);
    CHECK(palette.Classify(art.data(), 60, 29, Source::Bank, quayZ.data()).kind == TileWaterMask::Littoral);
    std::array<unsigned char, 64*9> z;
    z.fill(8);
    // Identical palette and opaque art. A vertical overhang above the
    // quay must not reflect the sky, while a flat continuation should.
    CHECK(palette.Classify(art.data(), 64, 9, Source::Extra, z.data(), -15).kind == TileWaterMask::Bank);
    z.fill(15);
    CHECK(palette.Classify(art.data(), 64, 9, Source::Extra, z.data(), -1).kind == TileWaterMask::Littoral);
    for (unsigned i = 0; i < z.size(); ++i) z[i] = static_cast<unsigned char>(29 - i/64);
    CHECK(palette.Classify(art.data(), 64, 9, Source::Extra, z.data()).kind == TileWaterMask::Littoral);
    art.fill(2);
    art[432] = 1; // Sparse matching pixels in a retaining wall aren't water.
    CHECK(palette.Classify(art.data(), 60, 29, Source::Bank).kind == TileWaterMask::Bank);
    std::fill_n(art.begin(), 100, 1);
    CHECK(palette.Classify(art.data(), 60, 29, Source::OtherWater).kind == TileWaterMask::Automatic);
    CHECK(palette.Classify(art.data(), 60, 29, Source::Sea).kind == TileWaterMask::Mixed);
    std::fill_n(art.begin(), 420, 1);
    const auto diamond = palette.Classify(art.data(), 60, 29, Source::Sea);
    CHECK(diamond.kind == TileWaterMask::Mixed && diamond.words.size() == 29);
    CHECK((diamond.words[10] & 1u) && !(diamond.words[20] & 1u));

    constexpr unsigned w = 64, h = 9;
    std::array<unsigned char, w*h> split;
    for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x)
        split[y*w+x] = x >= 11 && x < 45 ? 1 : 2;
    const auto mask = palette.Classify(split.data(), w, h, Source::Extra);
    CHECK(mask.kind == TileWaterMask::Mixed);
    std::vector<unsigned> bytes(w/4, 0x01010101u), tables(512);
    const unsigned first = unsigned(bytes.size()) * 32 + 5; // Cross non-aligned word boundaries.
    bytes.resize((first + w*h + 31)/32);
    for (unsigned i = 0; i < w*h; ++i)
        if (mask.words[i/32] & (1u << (i%32))) bytes[(first+i)/32] |= 1u << ((first+i)%32);
    tables[257] = 0xe1a0; // Warm light would fail a post-tint blue key.
    std::vector<unsigned short> base(w*h, 0xe1a0), alpha(w*h, 127);
    alpha[2*w+22] = 0;
    std::vector<SpriteRasterRow> rows(h, {0,w,SpriteRasterRow::FlatDepth,0,0,0,w});
    for (unsigned y = 0; y < h; ++y) rows[y].Bind_Water(first + y*w);
    SpriteRasterCommand tile{0,0,w,h,0,0,256,0,
        SpriteRasterCommand::Tile_Material(15, TileWaterMask::Mixed), SceneRasterMode::Terrain,0};
    CHECK(tile.Water_Tile());
    auto bank = tile;
    bank.tint = SpriteRasterCommand::Tile_Material(15, TileWaterMask::Bank);
    CHECK(bank.Water_Material() && !bank.Water_Tile());
    std::vector<SpriteRasterCommand> commands(4, tile);
    SpriteRasterInput input{w,h,{},{},commands,rows,bytes,tables};
    input.planes.color = base.data();
    input.planes.pitch = w*2;
    input.planes.alpha = alpha;
    input.planes.world = {0,0,w,h};
    input.water.waves = 1;
    input.water.enabled = true;
    auto verify = [&]() -> int {
        RasterFailure failure{};
        CHECK(raster.Render_Checked(device, context, input, failure));
        CHECK(raster.Has_Waves() && raster.Water_View());
        ComPtr<ID3D11Resource> resource;
        raster.Water_View()->GetResource(&resource);
        ComPtr<ID3D11Buffer> plane, readback;
        CHECK(SUCCEEDED(resource.As(&plane)));
        D3D11_BUFFER_DESC desc{};
        plane->GetDesc(&desc);
        CHECK(desc.ByteWidth >= w*h*sizeof(unsigned));
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
        CHECK(SUCCEEDED(device.CreateBuffer(&desc, nullptr, &readback)));
        context.CopyResource(readback.Get(), plane.Get());
        D3D11_MAPPED_SUBRESOURCE data{};
        CHECK(SUCCEEDED(context.Map(readback.Get(),0,D3D11_MAP_READ,0,&data)));
        std::array<unsigned,w*h> tags;
        std::memcpy(tags.data(), data.pData, sizeof(tags));
        context.Unmap(readback.Get(),0);
        for (unsigned i = 0; i < w*h; ++i) {
            const bool wet = i%w >= 11 && i%w < 45;
            const bool transparent = input.commands.front().mode == SceneRasterMode::TerrainExtra && i%w == 16;
            const bool edited = input.commands.front().Light_Only() && base[i] != 0xe1a0;
            CHECK(tags[i] == (!alpha[i] || transparent || edited ? 0u : wet ? 0xc0008080u : 0x40000000u));
        }
        return 0;
    };
    input.commands = std::span(commands).first(1);
    CHECK(verify() == 0); // General path, no other water commands in the frame.
    commands[0].voxelY = SpriteRasterCommand::MaterializedLight;
    base[4*w+19] = 0;
    CHECK(verify() == 0);
    commands[0].voxelY = 0;
    commands[0].mode = SceneRasterMode::TerrainExtra;
    bytes[4] &= ~255u;
    CHECK(verify() == 0);
    bytes[4] |= 1u;
    commands[0] = tile;
    input.commands = commands;
    input.planes.terrain = {2501, h, unsigned(bytes.size()), unsigned(tables.size()), 4, 2501};
    CHECK(verify() == 0 && verify() == 0 && verify() == 0); // Binned, cached and replayed.
    {
        // Disable and resume waves without discarding the retained artwork.
        RasterFailure disabled{};
        input.water.enabled = false;
        CHECK(raster.Render_Checked(device, context, input, disabled) && !raster.Has_Waves());
        input.water.enabled = true;
        CHECK(verify() == 0);
    }
    input.planes.terrain = {};
    // A proof for an unmasked row must never bypass checking its mask extent.
    input.commands = std::span(commands).first(2);
    commands[0].tint = SpriteRasterCommand::Tile_Material(9);
    rows.back().Bind_Water(unsigned(bytes.size())*32 - (w-1));
    RasterFailure failure{};
    CHECK(!raster.Render_Checked(device,context,input,failure));
    return 0;
}

int main(int argc, char** argv)
{
    BuildingSilhouette raw, rle;
    constexpr unsigned char pixels[] = {0,4,3,0,1,1,1,1};
    constexpr unsigned char encoded[] = {8,0,0,1,4,3,0,2,6,0,1,1,1,1};
    CHECK(raw.Read(4,2,-2,-104,2,1,pixels,false));
    CHECK(rle.Read(4,2,-2,-104,2,1,encoded,true));
    CHECK(raw.tops == rle.tops && raw.tops[0]==-103 && raw.tops[1]==-104);
    CHECK(!rle.Read(4,2,-2,-104,2,1,std::span(encoded).first(11),true));
    BuildingProjection mask;
    CHECK(mask.Project(raw,360) && mask.x+mask.width>80);
    for (int j=0;j<mask.height;++j) for (int i=0;i<mask.width;++i) {
        const int col=mask.x+i-raw.left;
        if (mask.mask[j*mask.width+i] && col>=0 && col<raw.width)
            CHECK(j+mask.y<raw.tops[col] || j+mask.y>raw.bottoms[col]);
    }
    CHECK(mask.Project(raw,1080) && mask.x < -80);
    const auto morning=SunRay::At(540), evening=SunRay::At(900);
    CHECK(morning.x>0 && morning.x==-evening.x && morning.y==evening.y);
    CHECK(SunRay::At(720).x==0 && SunRay::At(720).y>0);
    CHECK(mask.Project(raw,720) && mask.width==raw.width+2*BuildingProjection::Pad+1);
    // Even the contour fallback must start at row + height*cos(30),
    // not at the front of the foundation. The strip rises 80 world
    // pixels and ends at its foot plus the projected noon displacement.
    const int tip=-104+int(std::round(80*0.8660254f))+int(std::round(80*SunRay::At(720).y));
    CHECK(mask.y>=-43 && mask.y<=-32 && mask.y+mask.height==tip+BuildingProjection::Pad+2);
    const auto noon=mask.mask;
    const BuildingPart duplicate{&raw,0,0};
    CHECK(mask.Project(raw,720,{&duplicate,1}) && mask.mask==noon);
    const BuildingPart boom{&raw,110,-48};
    CHECK(mask.Project(raw,720,{&boom,1}) && mask.width>110);
    for (int row=0;row<mask.height;++row) CHECK(!mask.mask[row*mask.width+80]);
    CHECK(mask.Project(raw,720) && mask.mask==noon);
    CHECK(Shadow565(0xffff,256u<<16,0)==0xffff && Shadow565(0xffff,256u<<16,128)==0x7bef);
    CHECK(Shadow565(0xffff,0x7bef)==0x7bef && Shadow565(0xffff,256u<<16)==0);
    unsigned receiver=0;
    auto dim=MergeSun565(0xffff,96u<<16,255,&receiver);
    CHECK(MergeSun565(dim,160u<<16,128,&receiver)==dim);
    dim=MergeSun565(dim,192u<<16,255,&receiver);
    CHECK(dim==Shadow565(0xffff,192u<<16));
    CHECK(MergeSun565(dim,192u<<16,255,&receiver)==dim);
    CHECK(MergeSun565(0x7800,64u<<16,255,&receiver)==Shadow565(0x7800,64u<<16));
    std::array<unsigned char,40> atlas{'Y','R','D','1',1,0,0,0,'M','C','V'};
    atlas[24]=254; atlas[25]=255;
    atlas[26]=152; atlas[27]=255;
    atlas[28]=4; atlas[30]=1; atlas[32]=36;
    atlas[37]=41; atlas[38]=41;
    const auto depth=BuildingDepth::Find(atlas,"mcv");
    CHECK(depth.Height(-1,-104)==40 && depth.Height(-2,-104)==-1);
    CHECK(!BuildingDepth::Find(atlas,"bad").pixels);
    CHECK(!BuildingDepth::Find(std::span(atlas).first(39),"MCV").pixels);
    CHECK(mask.Project(raw,720,{},depth) && mask.y<-50);
    // One absent texel in a level roof must not cast a long ray of its own.
    std::array<unsigned char,8> heights;
    heights.fill(41);
    const BuildingDepth roof{-2,-104,4,2,heights.data()};
    CHECK(mask.Project(raw,480,{},roof));
    const auto intact=mask;
    CHECK(mask.ProjectBuildup(raw,480,roof,0,5));
    const int early=mask.x+mask.width;
    CHECK(mask.ProjectBuildup(raw,480,roof,2,5));
    const auto halfBuilt=mask;
    CHECK(early>halfBuilt.x+halfBuilt.width && halfBuilt.x+halfBuilt.width>intact.x+intact.width);
    CHECK(mask.ProjectBuildup(raw,480,roof,4,5) && mask.x==intact.x && mask.y==intact.y &&
        mask.width==intact.width && mask.mask==intact.mask);
    CHECK(mask.ProjectBuildup(raw,480,roof,2,5) && mask.mask==halfBuilt.mask);
    CHECK(mask.ProjectBuildup(raw,960,roof,2,5) && mask.x<halfBuilt.x);
    CHECK(!mask.ProjectBuildup(raw,480,roof,5,5));
    heights[1]=0;
    CHECK(mask.Project(raw,480,{},roof));
    CHECK(mask.x==intact.x && mask.y==intact.y && mask.width==intact.width && mask.mask==intact.mask);
    heights[1]=1; // A measured ground sample stays on the ground.
    CHECK(mask.Project(raw,480,{},roof) && mask.mask!=intact.mask);
    // A raised datum must not turn a broad concrete apron into a caster.
    // Include missing samples and test the same art throughout construction.
    {
        std::array<unsigned char,64*64> base{}, raised{};
        for (int row=0;row<64;++row) for (int col=0;col<64;++col) {
            const int at=row*64+col;
            if ((row<36 && (col<14 || col>50)) || at%47==0) continue;
            base[at]=static_cast<unsigned char>(1+(row<36 ? 36-row : col%2));
            raised[at]=base[at]+86;
        }
        BuildingSilhouette yard;
        CHECK(yard.Read(64,64,-32,-32,2,2,base,false));
        const BuildingDepth normal{-32,-32,64,64,base.data()}, high{-32,-32,64,64,raised.data()};
        CHECK(normal.FoundationOffset()==0 && high.FoundationOffset()==86);
        BuildingProjection a,b;
        for (int time:{360,720,960,1080}) for (int frame:{1,4}) {
            CHECK(a.ProjectBuildup(yard,time,normal,frame,5) && b.ProjectBuildup(yard,time,high,frame,5));
            CHECK(a.x==b.x && a.y==b.y && a.width==b.width && a.height==b.height && a.mask==b.mask);
        }
        raised.fill(87);
        CHECK(high.FoundationOffset()==0); // A level roof has no evidence of a raised base.
        raised[32*64+32]=130;
        raised[48*64+16]=1;
        CHECK(high.FoundationOffset()==0); // A genuine ground sample vetoes the correction.
    }
    // Two identical walls at different heights. The far penumbra
    // reaches three pixels past the edge, but the core stays opaque.
    mask.width=40;
    mask.height=32;
    const auto edge=[&](int z) {
        mask.mask.assign(mask.width*mask.height,0);
        for (int j=6;j<26;++j) for (int i=10;i<30;++i)
            BuildingProjection::Stamp(mask.mask[j*40+i],z);
        mask.Penumbra();
        return mask.mask;
    };
    const auto nearMask=edge(0), farMask=edge(80);
    CHECK(!nearMask[647] && farMask[647]>0 && nearMask[650]>farMask[650]);
    CHECK(nearMask[660]==255 && farMask[660]==255);
    BuildingSilhouette soldier, tracks, turret;
    std::array<unsigned char,120> opaque{};
    opaque.fill(1);
    CHECK(soldier.Read(5,24,-2,-23,1,1,opaque,false));
    CHECK(mask.ProjectMobile(soldier,nullptr,360,true) && mask.x+mask.width>45);
    const auto contact = [&] { return mask.x<=0 && mask.y<=0 && mask.x+mask.width>0 &&
        mask.y+mask.height>0 && mask.mask[-mask.y*mask.width-mask.x]>0; };
    CHECK(contact());
    CHECK(mask.ProjectMobile(soldier,nullptr,1080,true) && mask.x < -45 && contact());
    CHECK(tracks.Read(15,8,-7,-7,1,1,opaque,false));
    CHECK(turret.Read(5,6,-2,-17,1,1,opaque,false));
    CHECK(mask.ProjectMobile(tracks,nullptr,360,false) && contact());
    const int hullEnd = mask.x+mask.width;
    const auto parked=mask.mask;
    CHECK(mask.ProjectMobile(tracks,nullptr,360,false,false,64));
    CHECK(mask.x+mask.width==hullEnd && mask.mask!=parked);
    CHECK(mask.ProjectMobile(tracks,&turret,360,false) && mask.x+mask.width>hullEnd && contact());
    CHECK(mask.ProjectMobile(tracks,&turret,1080,false) && mask.x < -hullEnd && contact());
    BuildingSilhouette tree;
    std::array<unsigned char,31*51> pine{};
    std::fill_n(pine.begin(),31*28,1);
    for (int i=28;i<51;++i) pine[i*31+15]=1;
    CHECK(tree.Read(31,51,-15,-50,1,1,pine,false));
    CHECK(mask.ProjectMobile(tree,nullptr,360,false,true) && contact());
    // Compare opaque extents, excluding the asymmetric filter padding.
    const auto extent = [&] {
        int left=1000, right=-1000;
        for (int i=0;i<int(mask.mask.size());++i) if (mask.mask[i]>=128) {
            left=(std::min)(left,mask.x+i%mask.width);
            right=(std::max)(right,mask.x+i%mask.width);
        }
        return std::pair{left,right};
    };
    const auto dawn=extent();
    CHECK(dawn.second>70 && mask.height>=10 && dawn.first>=-1);
    CHECK(mask.ProjectMobile(tree,nullptr,1080,false,true) && contact());
    const auto dusk=extent();
    CHECK(dusk.first < -70 && dusk.second<=2 && std::abs(dusk.first+dawn.second)<=2);
    bool hardware = argc > 1 && std::strcmp(argv[1], "hardware") == 0;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, hardware ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP,
        nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context))) return hardware ? 77 : 1;
#ifdef YR_PRECOMPILED_RASTER
    // Exercise the same bytecode lookup as the EXE, including optional layers
    // that this offscreen scene never draws. Reject a key of the wrong stage.
    auto verify = [&](const Programs::Program& program, const char* profile) {
        Programs::Code code;
        if (FAILED(code.Load(program)) || !code) return false;
        switch (*profile) {
        case 'v': return SUCCEEDED(device->CreateVertexShader(code.data(), code.size(), nullptr, nullptr));
        case 'p': return SUCCEEDED(device->CreatePixelShader(code.data(), code.size(), nullptr, nullptr));
        case 'c': return SUCCEEDED(device->CreateComputeShader(code.data(), code.size(), nullptr, nullptr));
        default: return false;
        }
    };
#define YR_PROGRAM(name, src, entry, profile, ...) CHECK(verify(Programs::name, profile));
#include "../display_programs.inc"
#undef YR_PROGRAM
    CHECK(RasterBytecode("MissingProgram").empty());
#endif
    Dx11FrameRenderer renderer;
    Dx11SpriteRaster raster;
    CHECK(CheckCoast(*device.Get(), *context.Get(), raster) == 0);
    CHECK(SUCCEEDED(renderer.Initialize(*device.Get())));
    constexpr unsigned w = 320, h = 352;
    constexpr RECT world{0, 0, w - 16, h};
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = w; desc.Height = h;
    desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> output, staging;
    ComPtr<ID3D11RenderTargetView> view;
    CHECK(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &output)));
    CHECK(SUCCEEDED(device->CreateRenderTargetView(output.Get(), nullptr, &view)));
    desc.BindFlags = 0;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    CHECK(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &staging)));

    std::vector<unsigned short> background(w*h), alpha(w*h, 127);
    std::vector<unsigned> bytes(w/4 + 16, 0x01010101), tables(1024);
    tables[257] = 0x2210; // Same blue in the water and the control strip on land.
    tables[513] = 0xff80;
    tables[769] = 0xaff0;
    std::vector<SpriteRasterRow> rows;
    std::vector<SpriteRasterCommand> draws;
    const auto rect = [&](int x, int y, unsigned width, int height, SceneRasterMode mode, unsigned tint, unsigned palette) {
        draws.push_back({x, y, int(width), height, unsigned(rows.size()), 0, palette, 10, tint, mode, 0});
        rows.insert(rows.end(), height, {0, width, SpriteRasterRow::FlatDepth, 10, 0, 0, width});
    };
    rect(0, 0, w, h, SceneRasterMode::Terrain, SpriteRasterCommand::Tile_Material(9), 256);
    rect(0, 0, 32, h, SceneRasterMode::Terrain, 0, 256);
    rect(32, 0, 16, h, SceneRasterMode::Terrain, SpriteRasterCommand::Tile_Material(10), 768);
    rect(48, 0, 16, h, SceneRasterMode::Terrain, SpriteRasterCommand::Tile_Material(10), 256);
    rect(112, 40, 64, 40, SceneRasterMode::IndexedSprite, 0, 512);
    draws.back().Set_Water_Line(39);
    rect(152, 40, 24, 40, SceneRasterMode::IndexedSprite, 0, 768); // occluder
    rect(212, 48, 48, 40, SceneRasterMode::ShadowSprite, 0x7bef, 0);
    rect(96, 110, 96, 4, SceneRasterMode::Solid, 0x07e0, 0);
    rows[draws.back().firstRow] = {};
    for (unsigned y = 0; y < h; ++y) alpha[y*w + 288] = 0;
    SpriteRasterInput input{w, h, {}, {}, draws, rows, bytes, tables};
    input.planes.color = background.data();
    input.planes.pitch = w * 2;
    input.planes.alpha = alpha;
    input.planes.world = {0, 0, unsigned(world.right), h};
    ID3D11ShaderResourceView* retainedScene=nullptr;
    auto capture = [&](WaterView camera, std::vector<unsigned>& pixels, bool retain=false, ColorOutput888* rgb=nullptr) {
        input.water = camera;
        RasterFailure error{};
        auto* scene = retain ? retainedScene : raster.Render_Checked(*device.Get(), *context.Get(), input, error, rgb);
        if (!scene) { std::fprintf(stderr, "raster error %u\n", unsigned(error)); return false; }
        retainedScene=scene;
        if (rgb) {
            if (rgb->status != ColorStatus888::Ready || !rgb->view) {
                std::fprintf(stderr, "water RGB888 status %u mode %u\n", unsigned(rgb->status), rgb->rejectedMode);
                return false;
            }
            scene = rgb->view;
        }
        if (camera.surface.Ground() && !raster.Water_View()) return false;
        if (!camera.NeedsPlane() && raster.Water_View()) return false;
        if (raster.Reflection_View() && (!raster.Water_View() || camera.reflection <= 0)) return false;
        camera.enabled = raster.Has_Waves();
        if (!renderer.Draw_Sprite_Scene(*context.Get(), *view.Get(), w, h, *scene, w, h, {}, nullptr, world,
                0, nullptr, 1, 0, nullptr, raster.Water_View(), camera, raster.Reflection_View(), {},
                rgb ? FrameSceneColor::BGRA8 : FrameSceneColor::RGB565)) return false;
        context->OMSetRenderTargets(0, nullptr, nullptr);
        context->CopyResource(staging.Get(), output.Get());
        D3D11_MAPPED_SUBRESOURCE m{};
        if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &m))) return false;
        pixels.resize(w*h);
        for (unsigned y = 0; y < h; ++y)
            std::memcpy(pixels.data()+w*y, static_cast<const char*>(m.pData)+m.RowPitch*y, w*4);
        context->Unmap(staging.Get(), 0);
        return true;
    };
    std::vector<unsigned> original, waves, animated, pan, reflected, off;
    CHECK(capture({}, original));
    {
        // An unchanged solid outside the sidebar forces the reference
        // through the general painter, even with the same overlapping art.
        auto hud = draws;
        auto lines = rows;
        auto art = bytes;
        auto tile = draws[4];
        tile.x = 233;
        tile.y = 223;
        tile.baseZ = -1;
        tile.tint = 0;
        tile.shadeOffset = SpriteRasterCommand::NoShade;
        hud.insert(hud.end(), 32, tile);
        tile.paletteOffset = 768;
        tile.firstRow = unsigned(lines.size());
        lines.insert(lines.end(), tile.height, {unsigned(art.size()*4),64,SpriteRasterRow::FlatDepth,10});
        art.insert(art.end(), 16, 0x01000100u);
        hud.push_back(tile);
        auto glyph = tile;
        glyph.mode = SceneRasterMode::GlyphMask;
        glyph.tint = 0xf800;
        glyph.width = 12;
        glyph.height = 1;
        glyph.firstRow = unsigned(lines.size());
        lines.push_back({unsigned(art.size()*4),2,SpriteRasterRow::FlatDepth,-1,3});
        art.push_back(0x0000ff10u);
        hud.push_back(glyph);
        auto reference = hud;
        reference.push_back(draws.back());
        std::vector<unsigned short> depth(w*h,65535);
        const unsigned first = tile.y*w + tile.x;
        depth[first+2] = 9;
        input.planes.depth = depth;
        input.rows = lines;
        input.bytes = art;
        static unsigned suffix;
        Set_Raster_Span_Check([](UINT span) noexcept { suffix += span == 5; });
        input.commands = reference;
        CHECK(capture({},off) && !suffix);
        input.commands = hud;
        CHECK(capture({},pan) && suffix == 1 && pan == off);
        CHECK(pan[first] != pan[first+1] && pan[first+1] != pan[first+4]);
        CHECK(pan[first+2] == original[first+2]);
        Set_Raster_Span_Check(nullptr);
        input.commands = draws;
        input.rows = rows;
        input.bytes = bytes;
        input.planes.depth = {};
    }
    {
        // Reflection-tagged draws stay on the general path. With water
        // disabled, this changes no visible pixels or draw boundaries.
        auto art = bytes;
        const auto add = [&](unsigned n, unsigned fill) {
            const unsigned start = unsigned(art.size()*4);
            art.resize(art.size() + n/4, fill);
            return start;
        };
        const unsigned raw = add(128, 0x01000101);
        const unsigned rle = add(128, 0x01010101);
        art[rle/4] = 0x01010300; // leading skip overshoots the crop
        art[rle/4+8] = 0x01010500;
        const unsigned shape = add(128, 0x02ff0001); // signed Z offsets
        const unsigned gain = add(128*96, 0x4080a0ff);
        auto lines = rows;
        auto dense = draws;
        for (unsigned i = 0; i < 24; ++i) {
            const bool compressed = i % 2 != 0;
            const int z = 120 - int(i);
            SpriteRasterCommand cmd{37 + int(i % 5), 141, 109, 96, unsigned(lines.size()),
                0, i % 3 ? 512u : 768u, z, i & 7u,
                compressed ? SceneRasterMode::LitSprite : SceneRasterMode::IndexedSprite, unsigned(i % 3 == 0)};
            if (compressed) {
                cmd.lightOffset = gain;
                cmd.lightStride = 128;
            }
            lines.insert(lines.end(), 96, compressed ? SpriteRasterRow{rle,128,shape,z,1,2,0}
                : SpriteRasterRow{raw,109,SpriteRasterRow::FlatDepth,z,0,0,0});
            dense.push_back(cmd);
        }
        // A later, depth-tested colour must still see the previous Z writer.
        dense.push_back(draws.back());
        auto probe = dense[dense.size()-2];
        probe.firstRow = unsigned(lines.size());
        probe.baseZ = 99;
        probe.tint = 0x001f;
        probe.mode = SceneRasterMode::IndexedSprite;
        probe.lightStride = probe.lightOffset = 0;
        lines.insert(lines.end(), 96, {0,109,SpriteRasterRow::FlatDepth,99,0,0,0});
        dense.push_back(probe);
        auto generic = dense;
        for (unsigned i = unsigned(draws.size()); i < draws.size()+24; ++i) generic[i].tint |= 0x80000000u;
        std::vector<unsigned> reference, actual;
        static unsigned deferred;
        Set_Raster_Span_Check([](UINT span) noexcept { deferred += span == 0; });
        input.bytes = art;
        input.rows = lines;
        input.commands = generic;
        CHECK(capture({}, reference) && !deferred && reference != original);
        input.commands = dense;
        CHECK(capture({}, actual) && deferred == 1 && actual == reference);

        // Same clipped art with ordered translucent overdraw, raw index
        // rows, signed Z offsets, lit/unlit tables and a later Z probe.
        for (unsigned i = 0; i < 24; ++i) {
            auto& c = dense[draws.size()+i];
            c.mode = SceneRasterMode(unsigned(SceneRasterMode::Blend25) + i % 3);
            c.tint = i % 3 == 1 ? 0x7bef : 0x39e7;
            c.lightStride = c.lightOffset = 0;
            c.depthWrite = i % 6 == 3;
            if (i % 5 == 0) c.shadeOffset = SpriteRasterCommand::NoShade;
            if (!(i & 1)) {
                for (int y = 0; y < c.height; ++y) lines[c.firstRow+y].pixelCount = c.width;
            }
        }
        generic = dense;
        for (unsigned i = unsigned(draws.size()); i < draws.size()+24; ++i) generic[i].tint |= 0x80000000u;
        static unsigned blended;
        Set_Raster_Span_Check([](UINT span) noexcept { blended += span == 6; });
        input.commands = generic;
        CHECK(capture({}, reference) && !blended && reference != original && reference != actual);
        input.commands = dense;
        CHECK(capture({}, actual) && blended == 1 && actual == reference);
        Set_Raster_Span_Check(nullptr);
        if (argc > 2 && !std::strcmp(argv[2], "blend-timing")) {
            ComPtr<IDXGIDevice> dxgi;
            ComPtr<IDXGIAdapter> adapter;
            DXGI_ADAPTER_DESC info{};
            CHECK(SUCCEEDED(device.As(&dxgi)) && SUCCEEDED(dxgi->GetAdapter(&adapter)) &&
                SUCCEEDED(adapter->GetDesc(&info)));
            std::printf("device %ls\n", info.Description);
            ComPtr<ID3D11Query> timer, start, stop;
            D3D11_QUERY_DESC desc{D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
            CHECK(SUCCEEDED(device->CreateQuery(&desc, &timer)));
            desc.Query = D3D11_QUERY_TIMESTAMP;
            CHECK(SUCCEEDED(device->CreateQuery(&desc, &start)) && SUCCEEDED(device->CreateQuery(&desc, &stop)));
            for (int n : {24, 96}) {
                auto layers = draws;
                for (int i = 0; i < n; ++i) {
                    auto c = dense[draws.size() + 1 + 2 * (i % 12)];
                    c.shadeOffset = 0;
                    c.depthWrite = 0;
                    layers.push_back(c);
                }
                auto general = layers;
                auto opaque = layers;
                for (unsigned i = unsigned(draws.size()); i < layers.size(); ++i) {
                    general[i].tint |= 0x80000000u;
                    opaque[i].mode = SceneRasterMode::LitSprite;
                    opaque[i].tint = 0;
                }
                input.commands = general;
                CHECK(capture({}, reference));
                input.commands = layers;
                CHECK(capture({}, actual) && actual == reference);
                input.commands = opaque;
                CHECK(capture({}, actual));
                // Warm each path and alternate submission order to reduce clock bias.
                for (int r = -1; r < 8; ++r) {
                    for (int t = 0; t < 3; ++t) {
                        const int k = (r & 1) ? 2 - t : t;
                        input.commands = k == 0 ? general : k == 1 ? layers : opaque;
                        RasterFailure error{};
                        context->Begin(timer.Get());
                        context->End(start.Get());
                        for (int j = 0; j < 24; ++j)
                            CHECK(raster.Render_Checked(*device.Get(), *context.Get(), input, error));
                        context->End(stop.Get());
                        context->End(timer.Get());
                        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT clock{};
                        UINT64 a{}, b{};
                        HRESULT status;
                        const auto begin = GetTickCount64();
                        while ((status = context->GetData(timer.Get(), &clock, sizeof(clock), 0)) == S_FALSE) {
                            CHECK(GetTickCount64() - begin < 10000);
                            Sleep(1);
                        }
                        CHECK(status == S_OK && context->GetData(start.Get(), &a, sizeof(a), 0) == S_OK &&
                            context->GetData(stop.Get(), &b, sizeof(b), 0) == S_OK);
                        if (r >= 0 && !clock.Disjoint && clock.Frequency)
                            std::printf("gpu %d %d %d %.5f\n", n, r, k, (b - a) * 1000.0 / clock.Frequency / 24.0);
                    }
                }
            }
            return 0;
        }
        input.bytes = bytes;
        input.rows = rows;
        input.commands = draws;
    }
    // Offset into a padded light atlas. Only the second row has a shadow.
    const auto start=bytes.size();
    draws[4].lightOffset=unsigned(start*4);
    draws[4].lightStride=68;
    bytes.resize(start+17*40,0x80808080u);
    input.bytes=bytes;
    CHECK(capture({},off) && off==original);
    bytes[start+17]=0x40404040u;
    CHECK(capture({},off));
    CHECK((off[41*w+112]&255)<(original[41*w+112]&255));
    CHECK(off[41*w+116]==original[41*w+116] && off[40*w+112]==original[40*w+112]);
    CHECK(draws[4].Relight(0xff80,64)==0x83c0 && draws[4].Relight(0xffff,255)==0xffff);
    draws[4].lightOffset=draws[4].lightStride=0;
    bytes.resize(start);
    input.bytes=bytes;
    WaterView detail{};
    detail.surface.relief = 0.85f;
    detail.rayX = 0.55f;
    detail.rayY = 0.75f;
    // Resolve a strip on the CPU before a placement redraw. Its unedited
    // fringe must look identical, while new CPU pixels remain untouched.
    input.commands=std::span(&draws[1],1);
    CHECK(capture(detail,waves));
    {
        // Water enabled on a dry frame must retain ground detail. Compare
        // against the general shader with the same scene and material plane.
        auto dry = detail;
        dry.enabled = true;
        CHECK(capture(dry,pan) && !raster.Has_Waves() && raster.Water_View() && pan == waves);
        auto shader = std::move(FrameCheck::Dry(renderer));
        CHECK(shader && capture(dry,off) && off == pan);
        FrameCheck::Dry(renderer) = std::move(shader);
    }
    for (unsigned y=0;y<h;++y) std::fill_n(background.data()+y*w,32,0x2210);
    draws[1].voxelY=SpriteRasterCommand::MaterializedLight;
    CHECK(draws[1].Light_Only() && capture(detail,pan) && pan==waves);
    background[80*w+15]=0xffff;
    CHECK(capture(detail,pan) && capture({},off));
    CHECK(pan[80*w+15]==off[80*w+15] && (pan[80*w+15]&0xffffff)==0xffffff);
    CHECK(pan[80*w+16]==waves[80*w+16]);
    std::fill(background.begin(),background.end(),0);
    draws[1].voxelY=0;
    input.commands=draws;
    CHECK(capture(detail,waves) && waves != original);
    CHECK(waves[85*w+88]==original[85*w+88] && waves[120*w+35]==original[120*w+35]); // water and coast
    detail.x=5; detail.y=4;
    // Pan both adjoining TMP spans with the camera, including the bank.
    const auto landWidth=[&](unsigned width) {
        for (unsigned y=0;y<h;++y) {
            auto& row=rows[draws[1].firstRow+y];
            row.pixelCount=row.rleSize=width;
        }
    };
    landWidth(27);
    draws[2].x-=5;
    CHECK(capture(detail,pan));
    draws[2].x+=5;
    landWidth(32);
    for (unsigned y=0;y<100;++y) for (unsigned x=0;x<27;++x)
        CHECK(pan[y*w+x]==waves[(y+4)*w+x+5]);
    // A road and a snow tile can have identical palette colours.
    draws[1].tint=SpriteRasterCommand::Tile_Material(11);
    CHECK(capture(detail,off) && off==original);
    draws[1].tint=0;
    detail.surface.relief=0;
    detail.surface.ao=1;
    CHECK(capture(detail,off) && off!=original);
    detail.surface.ao=0;
    detail.surface.clouds=1;
    CHECK(capture(detail,waves));
    detail.tick=600;
    detail.cloudTime=10;
    CHECK(capture(detail,pan) && pan!=waves);
    detail.cloudTime=20;
    CHECK(capture(detail,off,true) && off!=pan && off!=waves);
    detail.cloudTime=10;
    CHECK(pan[w-1]==original[w-1]);
    CHECK(capture(detail,off) && off==pan);
    detail.surface.cloudEnabled=false;
    CHECK(capture(detail,off) && off==original);
    detail.surface.cloudEnabled=true;
    detail.surface.clouds=0;
    CHECK(capture(detail,off) && off==original);
    detail.surface.clouds=0.5f;
    CHECK(capture(detail,off) && off!=original && off!=pan);
    detail.surface.clouds=1;
    const auto retainedCloud=detail;
    cloudMotion.Begin(0);
    cloudMotion.Update(1800,4);
    CHECK(capture(retainedCloud,off) && off==pan);
    {
        auto dryShader=std::move(FrameCheck::Dry(renderer));
        CHECK(dryShader && capture(retainedCloud,off) && off==pan);
        FrameCheck::Dry(renderer)=std::move(dryShader);
    }
    detail.cloudTime=0;
    CHECK(capture(detail,off) && off==waves);
    detail.sunStrength=0;
    CHECK(capture(detail,off) && off==original);
    detail.sunStrength=1;
    detail.surface={};
    const auto savedRows=rows;
    const auto savedDraws=draws;
    // An inclined snow/road seam with exactly the same colour on both sides.
    // Compare full-strength shading against a continuous patch of snow.
    WaterView snow{};
    snow.surface.relief=snow.surface.ao=1;
    snow.rayX=0.55f;
    snow.rayY=0.75f;
    tables[513]=0xbdd7;
    rect(64,128,80,112,SceneRasterMode::Terrain,0,512);
    rect(80,128,64,112,SceneRasterMode::Terrain,0,512);
    for (unsigned y=0;y<112;++y) {
        auto& row=rows[draws.back().firstRow+y];
        row.firstColumn=2*(y%30);
        row.pixelCount=row.rleSize=64-row.firstColumn;
        auto& left=rows[draws[draws.size()-2].firstRow+y];
        left.pixelCount=left.rleSize=16+row.firstColumn;
    }
    input.rows=rows;
    input.commands=draws;
    CHECK(capture({},off) && capture(snow,waves));
    draws.back().tint=SpriteRasterCommand::Tile_Material(14);
    CHECK(capture(snow,pan) && pan==waves); // No seam between clear and rough.
    draws.back().tint=SpriteRasterCommand::Tile_Material(11);
    CHECK(capture(snow,pan));
    unsigned softened=0;
    for (unsigned y=5;y<105;++y) {
        if (y%30<5 || y%30>24) continue;
        unsigned edge=(128+y)*w+80+2*(y%30);
        CHECK(pan[edge]==off[edge] && pan[edge-1]==off[edge-1]);
        CHECK(pan[edge-10]==waves[edge-10]);
        softened+=waves[edge-1]!=off[edge-1];
    }
    CHECK(softened>30);
    tables[513]=0xff80;
    rows=savedRows;
    draws=savedDraws;
    // A stepped high-contrast diagonal should blend, the sidebar should not.
    detail.surface.smaa=true;
    for (int j=0;j<40;++j) rect(70+j/2,240+j,40,1,SceneRasterMode::IndexedSprite,0,512);
    input.rows=rows;
    input.commands=draws;
    CHECK(capture({},off) && capture(detail,pan));
    bool blended=false;
    for (unsigned j=240;j<280;++j) {
        for (unsigned i=65;i<135;++i) blended |= pan[j*w+i]!=off[j*w+i];
        CHECK(pan[j*w+w-1]==off[j*w+w-1]);
    }
    CHECK(blended);
    {
        auto stencil = std::move(FrameCheck::Stencil(renderer));
        std::vector<unsigned> fullSearch;
        CHECK(stencil && capture(detail,fullSearch) && fullSearch == pan);
        FrameCheck::Stencil(renderer) = std::move(stencil);
    }
    // Search must replace prior non-zero weights even when this frame is flat.
    input.commands = std::span(&draws[0], 1);
    CHECK(capture(detail,pan) && capture({},off) && pan == off);
    rows=savedRows;
    draws=savedDraws;
    input.rows=rows;
    input.commands=draws;
    CHECK(capture({},off) && off==original);
    auto& shadowTint = draws[draws.size()-2].tint;
    // Give the raw shadow a private coverage row, independent of terrain art.
    const unsigned coverage = unsigned(bytes.size()*4);
    bytes.resize(bytes.size()+12,0xffffffffu);
    input.bytes = bytes;
    for (unsigned i=0;i<40;++i) rows[draws[draws.size()-2].firstRow+i].rleOffset=coverage;
    shadowTint |= 128u<<16;
    // Revisit a receiver exactly when its first stamp would alias. The new
    // base is deliberately the old shaded color, so RGB alone cannot reject it.
    {
        auto cast = draws[draws.size()-2];
        input.commands = std::span(&cast, 1);
        const auto pixel = 60*w + 220;
        background[pixel] = 0xffff;
        CHECK(capture({},off));
        const auto once = off[pixel];
        cast.x = 100;
        for (unsigned i=1; i<127; ++i)
            CHECK(raster.Render(*device.Get(), *context.Get(), input));
        cast.x = 212;
        background[pixel] = Shadow565(0xffff,cast.tint);
        CHECK(capture({},off) && off[pixel] != once);
        background[pixel] = 0;
        input.commands = draws;
    }
    CHECK(capture({}, off) && off == original);
    // A weaker, stronger or identical second caster cannot multiply
    // the receiver again. Reversing submission order must be bit-exact.
    {
        auto pair=draws;
        auto second=pair[pair.size()-2];
        second.tint=64u<<16;
        pair.push_back(second);
        input.commands=pair;
        CHECK(capture({},off) && off==original);
        std::swap(pair.back().tint,pair[pair.size()-3].tint);
        CHECK(capture({},off) && off==original);
        pair[pair.size()-3].tint=128u<<16;
        CHECK(capture({},off) && off==original);
        // One isolated opaque voxel. At ground level the tent reaches
        // one pixel. At altitude the core is lighter and the edge wider.
        const std::array<std::uint8_t,13> blob{0,0,0,0,4,0,0,0,0,1,255,0,1};
        VoxelProjectionInput dot{};
        dot.bytes=blob;
        dot.endTable=4;
        dot.columnData=8;
        dot.xCount=dot.yCount=dot.zCount=1;
        dot.strideX=dot.strideY=1;
        dot.origin=(128u<<24)|(128u<<8);
        // Enable before the first projection. The split below must exercise
        // the same atlas shader and resource aliases as the game.
        CHECK(SetEnvironmentVariableA("YR_X64_VXL_ATLAS", "1"));
        input.voxels={&dot,1};
        auto& cast=pair.back();
        cast.x=64;
        cast.y=64;
        cast.width=cast.height=9;
        cast.Bind_Voxel(0,124,124);
        cast.tint=(1u<<25)|(256u<<16);
        CHECK(capture({},off));
        const auto centre=68*w+68;
        CHECK(off[centre]!=original[centre] && off[centre+2]==original[centre+2]);
        const auto core=off[centre]&0xffffffu;
        {
            // At the slot limit the projection shader temporarily owns sprite
            // SRVs. A palette-backed strip across the sidebar must survive.
            auto commands = pair;
            auto strip = draws[4];
            strip.x = w - strip.width;
            commands.push_back(strip);
            // A uniform source at offset zero hides missing row bindings.
            auto stripRows = rows;
            stripRows[strip.firstRow].rleOffset = coverage - 16;
            input.rows = stripRows;
            input.commands = commands;
            std::vector<unsigned> reference, split;
            CHECK(capture({}, reference) && reference != off);
            const auto model = VoxelModel::Read(unsigned(blob.size()), [&](auto* dest) {
                std::memcpy(dest, blob.data(), blob.size());
                return true;
            });
            auto layer = dot;
            layer.bytes = model->Bytes();
            layer.model = &model;
            VoxelProjectionPart part{layer, 128, 128, 1, 1, 128, 128};
            std::array<std::uint8_t, 256> identity{};
            identity[255] = 255;
            std::vector<VoxelProjectionInput> poses(Dx11VoxelRaster::MaxSlots + 1, dot);
            poses.back() = {};
            poses.back().parts = {&part, 1};
            poses.back().indexTranslation = identity;
            commands[pair.size() - 1].Bind_Voxel(Dx11VoxelRaster::MaxSlots, 124, 124);
            input.voxels = poses;
            CHECK(capture({}, split) && split == reference);
            // A new 1x1 crop leaves the old dot outside its write area.
            // First read the whole 9x9 cast, then only a neighbour whose
            // filter taps still reach the old centre. Both must see zero.
            part.destX = 129;
            identity[255] = 0;
            auto& cropped = commands[pair.size() - 1];
            input.voxels = {&poses.back(), 1};
            cropped.Bind_Voxel(0, 124, 124);
            cropped.tint = 256u << 16;
            std::vector<unsigned> empty;
            CHECK(capture({}, empty) && empty[centre] == original[centre]);
            identity[255] = 255;
            part.destX = 128;
            cropped.Bind_Voxel(0, 128, 128);
            cropped.x = cropped.y = 68;
            cropped.width = cropped.height = 1;
            CHECK(capture({}, split) && split[centre] != original[centre]);
            part.destX = 129;
            identity[255] = 0;
            cropped.Bind_Voxel(0, 129, 128);
            cropped.tint |= 1u << 25;
            CHECK(capture({}, split) && split == empty);
            input.voxels = {&dot, 1};
            input.commands = pair;
            input.rows = rows;
        }
        {
            // Break the reference run with an idempotent opaque strip far
            // from the dots. Transparent holes, overlapping tints, shadows
            // and the tail must match the generic painter pixel for pixel.
            auto dense = draws, generic = draws;
            auto body = draws[4];
            body.y = 128;
            body.width = body.height = 96;
            body.firstRow = 0;
            body.mode = SceneRasterMode::Voxel;
            body.Bind_Voxel(0,80,80);
            tables[512 + 255] = 0x07e0;
            for (unsigned i = 0; i < 40; ++i) {
                body.x = 25 + i % 7;
                body.tint = i % 2 ? 0xf800 : 31;
                auto shade = body;
                shade.mode = SceneRasterMode::ShadowSprite;
                shade.x += 3;
                shade.tint = ((64 + i) << 16) | 0x7befu;
                dense.push_back(body);
                dense.push_back(shade);
                generic.push_back(body);
                generic.push_back(shade);
                generic.push_back(draws.back());
            }
            auto tail = draws.back();
            tail.x = 80;
            tail.y = 176;
            dense.push_back(tail);
            generic.push_back(tail);
            std::vector<unsigned> reference, actual;
            static unsigned specialized;
            Set_Raster_Span_Check([](UINT span) noexcept { specialized += span == 1; });
            input.commands = generic;
            CHECK(capture({}, reference) && !specialized && reference != original);
            input.commands = dense;
            CHECK(capture({}, actual) && specialized == 1 && actual == reference);
            CHECK(reference[176*w + 73] != original[176*w + 73]);
            std::vector<unsigned short> receivers(w*h,65535);
            receivers[176*w + 73] = 7;
            input.planes.depth = receivers;
            input.commands = generic;
            CHECK(capture({}, reference) && reference[176*w + 73] == original[176*w + 73]);
            input.commands = dense;
            CHECK(capture({}, actual) && specialized == 2 && actual == reference);
            input.planes.depth = {};
            // A dispersed patrol has gaps between groups and little
            // overdraw. Keep the ordinary reference broken up by a solid.
            dense = generic = draws;
            body.width = body.height = 48;
            body.Bind_Voxel(0,104,104);
            for (unsigned i = 0; i < 16; ++i) {
                body.x = 6 + i % 5 * 60;
                body.y = 128 + i / 5 * 55;
                auto shade = body;
                shade.mode = SceneRasterMode::ShadowSprite;
                shade.x += 3;
                shade.tint = (115u << 16) | 0x7befu;
                dense.insert(dense.end(), {body, shade});
                generic.insert(generic.end(), {body, shade, draws.back()});
            }
            input.commands = generic;
            CHECK(capture({}, reference) && specialized == 2 && reference != original);
            input.commands = dense;
            CHECK(capture({}, actual) && specialized == 3 && actual == reference);
            // Break the patrol in half with a lit SHP and its shadow.
            // The whole stream must still match the original painter.
            auto shp = draws[5], drop = draws[6];
            shp.mode = SceneRasterMode::LitSprite;
            shp.x = drop.x = 137;
            shp.y = drop.y = 193;
            shp.depthWrite = 1;
            dense.insert(dense.begin() + draws.size() + 16, {shp, drop});
            generic.insert(generic.begin() + draws.size() + 24, {shp, drop});
            static unsigned mixed;
            Set_Raster_Span_Check([](UINT span) noexcept { mixed += span == 3; });
            input.commands = generic;
            CHECK(capture({}, reference) && !mixed && reference != actual);
            input.commands = dense;
            CHECK(capture({}, actual) && mixed == 1 && actual == reference);
            Set_Raster_Span_Check(nullptr);
            tables[512 + 255] = 0;
            input.commands = pair;
        }
        cast.tint=(3u<<25)|(256u<<16);
        CHECK(capture({},off));
        CHECK((off[centre]&0xffffffu)>core && off[centre+2]!=original[centre+2]);
        // Radius shares the upper tint word with opacity. At the default
        // 45% strength a ground voxel must be lighter than the 100% cast.
        cast.tint=(1u<<25)|(115u<<16)|0x7befu;
        CHECK(capture({},off) && (off[centre]&0xffffffu)>core && off[centre]!=original[centre]);
        // A roof can hide a ground cast but receive a flying VXL shadow.
        // A higher surface stays in front. XY, HVA pose and mask are unchanged.
        std::vector<unsigned short> receivers(w*h,65535);
        receivers[centre]=7;
        input.planes.depth=receivers;
        CHECK(capture({},off) && off[centre]==original[centre]);
        auto& castRow=rows[cast.firstRow+4];
        const int base=castRow.baseZ;
        CHECK(Air_Shadow_Adjust(15,0)==-19 && Air_Shadow_Adjust(15,-1)==-19);
        castRow.baseZ=base+Air_Shadow_Adjust(15,3)-Air_Shadow_Adjust(15,0);
        CHECK(capture({},off) && off[centre]!=original[centre]);
        receivers[centre]=5;
        CHECK(capture({},off) && off[centre]==original[centre]);
        castRow.baseZ=base;
        input.planes.depth={};
        // Put the filtered VXL inside a fully covered 50% terrain shadow.
        // Neither the core nor the penumbra may darken it in either order.
        cast.x=216;
        cast.y=56;
        CHECK(capture({},off) && off==original);
        std::swap(pair.back(),pair[pair.size()-3]);
        CHECK(capture({},off) && off==original);
        input.voxels={};
        input.commands=draws;
    }
    shadowTint = 256u<<16;
    CHECK(capture({}, off) && (off[60*w+220]&0xffffffu)==0 && off[60*w+220]!=original[60*w+220]);
    bytes[coverage/4+2] = 0x80808080u;
    CHECK(capture({}, off) && (off[60*w+220]&0xffffffu)!=0 && off[60*w+220]!=original[60*w+220]);
    bytes[coverage/4+2] = 0xffffffffu;
    // Both ground samples are in front of the flat shadow at Z=10.
    // Only the first is behind the ramp-adjusted shadow at Z=4.
    std::vector<unsigned short> slopes(w*h,65535);
    slopes[60*w+220]=7;
    slopes[60*w+221]=3;
    input.planes.depth=slopes;
    CHECK(capture({},off) && (off[60*w+220]&0xffffffu)!=0);
    auto& slopeRow=rows[draws[draws.size()-2].firstRow+12];
    slopeRow.depthOffset=unsigned(bytes.size()*4);
    bytes.resize(bytes.size()+12,0x06060606u);
    input.bytes=bytes;
    CHECK(capture({},off) && (off[60*w+220]&0xffffffu)==0 && (off[60*w+221]&0xffffffu)!=0);
    slopeRow.depthOffset=SpriteRasterRow::FlatDepth;
    input.planes.depth={};
    shadowTint = 0x7bef;
    LightingPanel panel;
    panel.Toggle();
    auto saved=panel.Current();
    unsigned savedFlags=0;
    auto storeSetting=[&](const char* key,const char* value) {
        if (!std::strcmp(key,"Daylight.Hour")) savedFlags|=1;
        if (!std::strcmp(key,"DynamicBuildingShadows") && !std::strcmp(value,"yes")) savedFlags|=2;
        if (!std::strcmp(key,"Bloom.Intensity") && !std::strcmp(value,"0.4")) savedFlags|=4;
        if (!std::strcmp(key,"Water.ReflectionStrength") && !std::strcmp(value,"1")) savedFlags|=8;
        if (!std::strcmp(key,"SMAA") && !std::strcmp(value,"yes")) savedFlags|=16;
        if (!std::strcmp(key,"Daylight.Auto") && !std::strcmp(value,"yes")) savedFlags|=32;
        return true;
    };
    panel.Layout(0,0,640,480,14);
    CHECK(!panel.Contains(0,0) && !sunLight.Tint());
    CHECK(panel.Count()==8 && panel.Contains(panel.End(),panel.Top()+7*panel.step));
    {
        CloudMotion clock;
        clock.Begin(90);
        clock.Update(150,1); CHECK(clock.Seconds()==1);
        clock.Update(150,4); CHECK(clock.Seconds()==1);
        clock.Update(210,0); CHECK(clock.Seconds()==1);
        clock.Update(270,1); CHECK(clock.Seconds()==2);
        clock.Update(330,4); CHECK(clock.Seconds()==6);
        clock.Update(270,4); CHECK(clock.Seconds()==2);
        clock.Begin(0);
        clock.Update(512*60,1); CHECK(!clock.phase);
        clock.Update(-60,1); CHECK(clock.Seconds()==511);
        clock.Begin(0);
        clock.Update(120,0.05f); CHECK(clock.Seconds()==0.1f);
        CHECK(CloudMotion::Speed(-1)==0 && CloudMotion::Speed(10)==4);
        CHECK(CloudMotion::Speed(std::nanf(""))==1 && CloudMotion::Speed(INFINITY)==1);
        CloudPublication publication;
        publication.Publish({clock.Seconds(),0.65f});
        const auto held=publication.Read();
        clock.Update(180,4);
        publication.Publish({clock.Seconds(),0});
        CHECK(held.time==0.1f && held.opacity==0.65f);
        CHECK(publication.Read().time==4.1f && !publication.Read().opacity);
    }
    {
        SunLight clock;
        clock.automatic = clock.shadows = true;
        clock.SetSpeed(24);
        clock.SetTime(1435);
        clock.Begin(0);
        ShadowSchedule plan;
        unsigned slots = 0;
        for (int frame = 0; frame <= 13; ++frame) {
            clock.Update(frame);
            plan.Begin(clock);
            if (frame < 13) CHECK(plan.next == 0);
            if (plan.facade) ++slots;
            CHECK(plan.facade == plan.pose);
            plan.facade = plan.pose = false;
            plan.Begin(clock);
            CHECK(!plan.facade && !plan.pose);
        }
        CHECK(slots == 11 && plan.clock == 0);
        clock.Update(21);
        plan.Begin(clock);
        CHECK(!plan.facade && !plan.pose);
        clock.automatic = false;
        clock.Update(22);
        plan.Begin(clock);
        CHECK(!plan.facade && !plan.pose);
    }
    sunLight.Begin(90);
    sunLight.Update(150);
    CHECK(!sunLight.automatic && sunLight.minutes==720);
    panel.Press(panel.Track(),panel.Top()+6*panel.step);
    CHECK(sunLight.automatic && sunLight.enabled && panel.Value(7)==1.f);
    sunLight.Update(210);
    CHECK(sunLight.minutes==721 && sunLight.ShadowMinutes()==720);
    CHECK(panel.SaveChanges(saved,storeSetting) && savedFlags==32 && !panel.pending);
    sunLight.Update(210);
    CHECK(sunLight.minutes==721);
    panel.Press(panel.Track(),panel.Top()+7*panel.step);
    CHECK(panel.dragging && panel.Value(7)==0.25f);
    sunLight.Update(449);
    CHECK(sunLight.minutes==721);
    sunLight.Update(450);
    CHECK(sunLight.minutes==722);
    panel.Drag(panel.End());
    CHECK(panel.Value(7)==24.f && sunLight.minutes==722);
    panel.dragging=false;
    panel.Press(panel.End(),panel.Top()+3*panel.step);
    panel.dragging=false;
    CHECK(sunLight.automatic && sunLight.minutes==1425);
    sunLight.Update(487);
    CHECK(sunLight.minutes==1439 && panel.Position(3)==95);
    sunLight.Update(488);
    CHECK(sunLight.minutes==0 && sunLight.ShadowMinutes()==0);
    sunLight.Update(450);
    CHECK(sunLight.minutes==1425 && sunLight.fraction==0);
    sunLight.Update(4050);
    CHECK(sunLight.minutes==1425);
    panel.Press(panel.Track(),panel.Top()+6*panel.step);
    sunLight.Update(5000);
    CHECK(!sunLight.automatic && sunLight.minutes==1425);
    panel.Adjust(1);
    sunLight.Update(5010);
    CHECK(sunLight.minutes==1429);
    sunLight.Begin(0);
    CHECK(sunLight.minutes==1425 && sunLight.fraction==0);
    sunLight.SetSpeed(200.f);
    CHECK(sunLight.speed==SunLight::maxSpeed);
    sunLight.SetSpeed(-5.f);
    CHECK(sunLight.speed==1);
    sunLight.Update(240);
    panel.Reset();
    CHECK(!sunLight.automatic && !sunLight.enabled && sunLight.lastFrame==240 && sunLight.minutes==720);
    CHECK(panel.Value(7)==1.f);
    panel.Press(panel.Track(),panel.Top()+3*panel.step);
    CHECK(panel.dragging && sunLight.enabled && sunLight.minutes == 0);
    WaterView night{};
    night.daylight = sunLight.Tint();
    CHECK(night.daylight && capture(night, off));
    CHECK(off[80] != original[80] && off[w-1] == original[w-1]);
    panel.Drag(panel.End()+80);
    CHECK(sunLight.minutes == 1425);
    panel.dragging = false;
    panel.Adjust(-47);
    CHECK(sunLight.minutes == 720 && !sunLight.Tint());
    panel.Press(panel.Track(),panel.Top()+4*panel.step);
    CHECK(sunLight.shadows);
    panel.Press(panel.End(),panel.Top()+5*panel.step);
    CHECK(sunLight.opacity==1);
    panel.dragging = false;
    panel.Press(panel.x+panel.width*3/8,panel.y+panel.step);
    panel.Press(panel.x+5,panel.Top()+panel.step,1);
    CHECK(panel.page == 1 && bloomSettings.enabled && panel.Position(1) == 8);
    panel.Press(panel.x+panel.width*5/8,panel.y+panel.step);
    panel.Press(panel.End(),panel.Top()+3*panel.step);
    CHECK(panel.page == 2 && waterSettings.enabled && waterSettings.reflection == 1.f);
    panel.Press(panel.x+panel.width*7/8,panel.y+panel.step);
    panel.Press(panel.End(),panel.Top());
    panel.Press(panel.Track(),panel.Top()+4*panel.step);
    CHECK(panel.page==3 && surfaceSettings.relief==1 && surfaceSettings.smaa);
    CHECK(panel.pending && !panel.ReadyToSave());
    CHECK(panel.SaveChanges(saved,storeSetting) && savedFlags==62);
    panel.Press(panel.End(),panel.y);
    CHECK(panel.SaveChanges(saved,storeSetting) && !saved.surface.smaa && !saved.bloom.enabled && !saved.water);
    CHECK(!surfaceSettings.Ground() && !surfaceSettings.smaa);
    CHECK(!waterSettings.enabled && !sunLight.enabled && !sunLight.shadows && !bloomSettings.enabled);
    panel.Toggle();
    CHECK(!panel.Contains(panel.x,panel.y));
    waterSettings.Configure(true, 1, 1, 0);
    CHECK(capture(waterSettings.Camera(0,0,60), waves));
    CHECK(capture(waterSettings.Camera(0,0,90), animated));
    CHECK(capture(waterSettings.Camera(7,4,60), pan));
    waterSettings.Configure(true, 1, 1, 0.7f);
    CHECK(capture(waterSettings.Camera(0,0,60), reflected) && raster.Reflection_View());
    // Switching to open water must not reuse the previous frame's scattered rows.
    const auto casterTint = draws[4].tint;
    draws[4].tint = 0;
    CHECK(capture(waterSettings.Camera(0,0,60), off) && off == waves);
    CHECK(raster.Water_View() && !raster.Reflection_View());
    draws[4].tint = casterTint;
    input.commands = std::span(&draws[1], 1);
    CHECK(capture(waterSettings.Camera(0,0,60), off) && !raster.Water_View() && !raster.Reflection_View());
    input.commands = draws;
    CHECK(capture(waterSettings.Camera(0,0,60), off) && off == reflected && raster.Reflection_View());
    auto mixed=waterSettings.Camera(0,0,60);
    mixed.surface.ao=1;
    mixed.surface.relief=1;
    mixed.rayX=0.55f;
    mixed.rayY=0.75f;
    {
        // Pin a solid under the first opaque tile to force the general path.
        // Check the same water, coast, reflection and ground tags after resolve.
        auto generic = draws;
        generic.insert(generic.begin(), draws.back());
        static unsigned terrainPasses;
        Set_Raster_Span_Check([](UINT span) noexcept { terrainPasses += span == 2; });
        std::vector<unsigned> reference;
        input.commands = generic;
        CHECK(capture(mixed,reference) && !terrainPasses);
        input.commands = draws;
        input.planes.terrain = {21, unsigned(rows.size()), unsigned(bytes.size()), unsigned(tables.size()), 4, 11};
        CHECK(capture(mixed,off) && terrainPasses == 1 && raster.Has_Waves() && off == reference);
        CHECK(capture(mixed,off) && off == reference); // seed
        CHECK(capture(mixed,off) && off == reference); // replay tags, not foreground
        // Change visibility under cached water without changing the TMP
        // prefix. Old wave tags must disappear immediately and stay gone.
        for (unsigned y=128; y<192; ++y) std::fill_n(alpha.data()+y*w+80,64,0);
        CHECK(capture(mixed,off) && off != reference);
        CHECK(capture(mixed,reference) && reference == off);
        input.planes.terrain = {};
        input.commands = generic;
        CHECK(capture(mixed,reference) && reference == off);
        for (unsigned y=128; y<192; ++y) std::fill_n(alpha.data()+y*w+80,64,127);
        input.commands = draws;
        Set_Raster_Span_Check(nullptr);
    }
    CHECK(capture(mixed,off) && off!=reflected);
    for (unsigned y=0;y<h;++y)
        CHECK(std::equal(off.begin()+y*w+32,off.begin()+(y+1)*w,reflected.begin()+y*w+32));
    CHECK(capture({}, off));
    CHECK(off == original);
    unsigned moving = 0, mirror = 0, shadow = 0, coast = 0;
    for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) {
        unsigned i = w*y+x;
        if (x < 48 || x >= world.right || x == 288 ||
                (x >= 112 && x < 176 && y >= 40 && y < 80) ||
                (x >= 96 && x < 192 && y >= 110 && y < 114)) CHECK(reflected[i] == original[i]);
        // Both samples must stay in open water, left of the HUD at x=96.
        if (x >= 64 && x + 7 < 96 && y < h-4) CHECK(pan[i] == waves[i+4*w+7]);
        if (x >= 48 && x < 64) coast += waves[i] != animated[i];
        if (x >= 212 && x < 260 && y >= 48 && y < 88) shadow += waves[i] != animated[i];
        moving += waves[i] != animated[i];
        if (reflected[i] != waves[i]) {
            CHECK(x >= 107 && x < 157 && y >= 75 && y < 125);
            ++mirror;
        }
    }
    std::printf("animated %u, shadow %u, coast %u, reflected %u\n", moving, shadow, coast, mirror);
    CHECK(moving > 30000 && shadow > 1000 && coast > 1500 && mirror > 1000);
    // Remove only the bank material, keeping identical terrain RGB. The
    // near water should lose the shallow tint, the far water should match.
    std::vector<unsigned> noBank;
    draws[2].tint = 0;
    CHECK(capture(waterSettings.Camera(0,0,60), noBank));
    draws[2].tint = SpriteRasterCommand::Tile_Material(10);
    CHECK(noBank[40*w+48] != reflected[40*w+48] && noBank[40*w+55] == reflected[40*w+55]);

    const auto plain = waterSettings.Camera(0,0,60);
    // Rigid crane uses a level axis inside the deck, stable across crops.
    const auto beforeCrane = draws.size();
    AnimClass crane;
    const auto foundation = Foundation_Profile(4, 4, 10);
    buildingWaterLines.Bind(&crane, foundation, 17, -36);
    const auto profile = buildingWaterLines.Profile(&crane, 217, 5);
    CHECK(profile.x == 200 && profile.y == 160 && profile.upperInset == 30);
    buildingWaterLines.Forget(&crane);
    CHECK(buildingWaterLines.Profile(&crane, 217, 5).y == -1);
    buildingWaterLines.Bind(&crane, foundation, -19, -18);
    const auto rebound = buildingWaterLines.Profile(&crane, 181, 23);
    CHECK(rebound.x == profile.x && rebound.y == profile.y);
    buildingWaterLines.Clear();
    CHECK(buildingWaterLines.Profile(&crane, 181, 23).y == -1);
    rect(176, 10, 52, 12, SceneRasterMode::IndexedSprite, 0, 512);
    draws.back().Set_Water_Profile(profile);
    rect(176, 78, 52, 12, SceneRasterMode::IndexedSprite, 0, 512);
    draws.back().Set_Water_Profile(profile);
    input.commands = draws;
    input.rows = rows;
    std::vector<unsigned> withCrane, disturbed, later, removed;
    CHECK(capture(plain, withCrane));
    CHECK(withCrane[177*w+200] != reflected[177*w+200]);
    CHECK(withCrane[305*w+200] == reflected[305*w+200]);
    CHECK(withCrane[248*w+200] == reflected[248*w+200]);

    SpriteRasterCommand foam{101, 95, 8, 8, 0, 0, 0, 0, 0x7bef, SceneRasterMode::Blend50, 0};
    foam.Set_Wake(Water_Wake_Phase(2, 9));
    CHECK(foam.Has_Wake() && (foam.tint & 65535u) == 0x7bef);
    const auto wake = foam.Wake_Area(0, 0, world.right, h);
    draws.push_back(wake);
    input.commands = draws;
    CHECK(capture(plain, disturbed));
    draws.back().tint = Water_Wake_Phase(6, 9);
    CHECK(capture(plain, later));
    draws.pop_back();
    input.commands = draws;
    CHECK(capture(plain, removed) && removed == withCrane);
    unsigned ripples = 0, distortedEdge = 0;
    for (int y = 0; y < int(h); ++y) for (int x = 0; x < int(w); ++x) {
        const int i = y*w+x;
        if (x < wake.x || x >= wake.x + wake.width || y < wake.y || y >= wake.y + wake.height ||
                (x >= 96 && y >= 110 && y < 114))
            CHECK(disturbed[i] == withCrane[i] && later[i] == withCrane[i]);
        if (disturbed[i] != later[i]) ++ripples;
        if (x >= 107 && x < 117 && y >= 82 && y < 110 &&
                std::abs(int(disturbed[i] & 255u) - int(withCrane[i] & 255u)) > 65) ++distortedEdge;
    }
    std::printf("wake pixels %u, displaced reflection edge %u\n", ripples, distortedEdge);
    CHECK(ripples > 200 && distortedEdge > 0);

    // Keep ambient time frozen to isolate the two impact crests.
    // The synthetic ships stay screen-fixed while the camera pans, so
    // exclude their stationary reflections from the world-space comparison.
    waterSettings.Configure(true, 1, 0, 0);
    WaterImpacts impacts;
    const auto baseCount = draws.size();
    auto publish = [&](WaterView view) {
        draws.resize(baseCount);
        impacts.Publish(view, [&](int x, int y, int radius, unsigned phase) {
            auto cmd = SpriteRasterCommand::Impact_Area(x, y, radius, phase, 0, 0, world.right, h);
            if (cmd.width > 0 && cmd.height > 0) draws.push_back(cmd);
        });
        input.commands = draws;
        return draws.size() - baseCount;
    };
    const auto first = waterSettings.Camera(0,0,100);
    const auto middle = waterSettings.Camera(0,0,124);
    impacts.Add(93,100,-1,100);
    impacts.Add(93,100,0,100);
    CHECK(!publish(first) && capture(first, removed));
    impacts.Add(93,100,9,100);
    CHECK(publish(middle) == 1 && draws.back().paletteOffset == 24);
    CHECK(capture(middle, disturbed));
    impacts.Clear();
    impacts.Add(93,100,400,100);
    CHECK(!publish(waterSettings.Camera(0,0,99)));
    CHECK(publish(first) == 1 && draws.back().tint == 0 && draws.back().width == 25);
    CHECK(capture(first, animated));
    CHECK(publish(middle) == 1 && draws.back().paletteOffset == 92);
    CHECK(capture(middle, later));
    unsigned nearCount = 0, farCount = 0;
    for (int y = 0; y < int(h); ++y) for (int x = 0; x < int(w); ++x) {
        const int i = y*w+x;
        const int d2 = (x-93)*(x-93) + 4*(y-100)*(y-100);
        const bool covered = x < 48 || (x >= 112 && x < 176 && y >= 40 && y < 80) ||
            (x >= 96 && x < 192 && y >= 110 && y < 114);
        if (covered || d2 > 52*52) CHECK(later[i] == removed[i]);
        if (d2 > 18*18) CHECK(animated[i] == removed[i] && disturbed[i] == removed[i]);
        if (d2 < 18*18 && disturbed[i] != removed[i]) ++nearCount;
        if (d2 > 32*32 && later[i] != removed[i]) ++farCount;
    }
    std::printf("impact inner pixels %u, large blast outer pixels %u\n", nearCount, farCount);
    CHECK(nearCount > 30 && farCount > 300);
    const auto moved = waterSettings.Camera(7,4,124);
    CHECK(publish(moved) == 1 && draws.back().baseZ == 86 && draws.back().shadeOffset == 96);
    CHECK(capture(moved, pan));
    for (int y = 95; y < 107; ++y) for (int x = 70; x < 145; ++x)
        CHECK(pan[(y-4)*w+x-7] == later[y*w+x]);
    CHECK(!publish(waterSettings.Camera(0,0,148)) && capture(middle, off) && off == removed);
    impacts.Add(90,-3,2147483647,100);
    CHECK(publish(middle) == 1 && draws.back().paletteOffset == WaterImpactMaxRadius &&
        draws.back().y == 0 && capture(middle, animated) && animated != removed);
    CHECK(!publish({}) && !publish(middle));
    for (unsigned n = 0; n <= WaterImpacts::Capacity; ++n) impacts.Add(80+n,100,25,100);
    CHECK(publish(middle) == WaterImpacts::Capacity && draws[baseCount].baseZ == 81);
    CHECK(capture(middle, disturbed));
    impacts.Clear();
    CHECK(!publish(middle));
    impacts.Add(180,100,100,~0u - 23);
    CHECK(publish(waterSettings.Camera(0,0,0)) == 1 && draws.back().tint == 127);
    CHECK(!publish(waterSettings.Camera(0,0,24)));

    // Impacts and the ship wake share one slope field, even with mirrors.
    waterSettings.Configure(true, 1, 1, 0.7f);
    impacts.Add(105,99,100,36);
    CHECK(publish(plain) == 1);
    draws.push_back(wake);
    input.commands = draws;
    CHECK(capture(plain, animated) && animated != withCrane);
    draws.erase(draws.begin() + baseCount);
    input.commands = draws;
    CHECK(capture(plain, disturbed) && animated != disturbed);

    // An asymmetric box. Each wall column has a red lower band, a green
    // upper band and the same flat roof. Reflect only the two side bands.
    draws.resize(beforeCrane);
    waterSettings.Configure(true, 0, 1, 1);
    const auto still = waterSettings.Camera(0,0,0);
    input.commands = draws;
    CHECK(capture(still, removed));
    const auto box = Foundation_Profile(3, 2, 2).At(130, 135);
    CHECK(box.x == 160 && box.y == 209 && box.wall == 30);
    tables[513] = 0xf800;
    tables[769] = 0x07e0;
    for (int x = 70; x < 220; x += 2) {
        const int edge = 209 - (x < 160 ? (158 - x) / 2 : (x - 160) / 2);
        rect(x, 118, 2, edge - 147, SceneRasterMode::IndexedSprite, 0, 512);
        draws.back().Set_Water_Profile(box);
        rect(x, edge - 29, 2, 15, SceneRasterMode::IndexedSprite, 0, 768);
        draws.back().Set_Water_Profile(box);
        rect(x, edge - 14, 2, 15, SceneRasterMode::IndexedSprite, 0, 512);
        draws.back().Set_Water_Profile(box);
    }
    input.commands = draws;
    input.rows = rows;
    CHECK(capture(still, reflected));
    for (int x = 70; x < 220; ++x) {
        const int edge = 209 - (x < 160 ? (159 - x) / 2 : (x - 160) / 2);
        for (int d = 1; d <= 42; ++d) {
            const auto i = (edge + d) * w + x;
            const auto p = reflected[i];
            if (d <= 15) CHECK((p & 255) > ((p >> 8) & 255));
            else if (d <= 30) CHECK((p & 255) < ((p >> 8) & 255) && p != removed[i]);
            else CHECK(p == removed[i]);
        }
    }
    auto cut = draws.back();
    cut.Clip_Water_Profile(1, 2);
    ++cut.x; cut.y += 2;
    auto direct = cut;
    direct.Set_Water_Profile(box);
    CHECK(direct.tint == cut.tint && direct.voxelY == cut.voxelY);

    // A CPU-resolved wall still reflects at the sloping water line. Use
    // water only below the wall so it cannot overwrite the CPU base.
    {
        const auto first = draws.size();
        rect(0,210,w,h-210,SceneRasterMode::Terrain,SpriteRasterCommand::Tile_Material(9),256);
        rect(152,180,8,27,SceneRasterMode::IndexedSprite,0,512);
        auto& wall = draws.back();
        wall.Set_Water_Profile(box);
        input.commands = std::span(draws).subspan(first);
        input.rows = rows;
        std::vector<unsigned> directWall, cachedWall;
        CHECK(capture(still,directWall));
        for (int y=180;y<207;++y) std::fill_n(background.data()+y*w+152,8,tables[513]);
        wall.voxelX = SpriteRasterCommand::MaterializedLight;
        CHECK(wall.Light_Only() && !wall.Ordered_RLE() && capture(still,cachedWall) && cachedWall==directWall);
        wall.tint=0;
        CHECK(capture(still,cachedWall) && cachedWall!=directWall);
        std::fill(background.begin(),background.end(),0);
    }

    // Like NGYARD_A, a single attachment contains a sloping deck stripe
    // and a level beam. Its right-hand stripe must not flip away from
    // the hull, even in columns beyond the beam's horizontal pivot.
    draws.resize(beforeCrane);
    for (int x = 264; x < 286; x += 2) {
        const int edge = profile.y - (x - profile.x) / 2;
        rect(x, edge - 9, 2, 3, SceneRasterMode::IndexedSprite, 0, 512);
        draws.back().Set_Water_Profile(profile);
    }
    rect(264, 62, 22, 4, SceneRasterMode::IndexedSprite, 0, 768);
    draws.back().Set_Water_Profile(profile);
    input.commands = draws;
    input.rows = rows;
    CHECK(capture(still, reflected));
    for (int x = 264; x < 286; ++x) {
        const int edge = profile.y - (x - profile.x) / 2;
        CHECK((reflected[(edge+9)*w+x] & 255u) > 140);
        CHECK(reflected[(edge+22)*w+x] == removed[(edge+22)*w+x]);
        CHECK(reflected[197*w+x] != removed[197*w+x]);
    }

    // A flat elevated layer stays level from end to end. The near stripe
    // remains sharp, the middle softens and the distant rows are water only.
    draws.resize(beforeCrane);
    const WaterProfile high{200, 150, 150};
    rect(100, 10, 128, 141, SceneRasterMode::IndexedSprite, 0, 512);
    draws.back().Set_Water_Profile(high);
    rect(160, 10, 1, 141, SceneRasterMode::IndexedSprite, 0, 768);
    draws.back().Set_Water_Profile(high);
    input.commands = draws;
    input.rows = rows;
    CHECK(capture(still, reflected));
    const auto red = [&](unsigned x, unsigned d) { return reflected[(151+d)*w+x] & 255u; };
    CHECK(red(120, 3) > red(120, 48) && red(120, 48) > red(120, 80));
    CHECK(red(120, 48) == red(213, 48));
    CHECK(red(159, 3) == red(120, 3) && red(159, 48) < red(120, 48));
    CHECK(red(160, 48) > red(160, 3));
    CHECK(red(120, 80) > 100);
    for (int d = 132; d <= 140; ++d)
        CHECK(reflected[(151+d)*w+120] == removed[(151+d)*w+120]);
    auto rough = still;
    rough.waves = 2;
    CHECK(capture(rough, disturbed));
    // Primary/power labels cover the wall with a black rectangle and text.
    // The UI itself must remain visible without punching holes into the
    // reflection, tinting it, or suppressing the wave-distorted neighbours.
    const auto withoutUI = draws.size();
    const auto makeColors = [&](SceneColors888& colors, unsigned red) {
        colors.Capture(std::span(tables).first(256), 0, SceneColors888::Role::Shades);
        std::array<BGRA8, 256> palette{};
        for (unsigned i = 1; i <= 3; ++i) {
            // Keep low bits that cannot survive a round trip through 565.
            palette[1] = {i == 1 ? 0xff234183u : i == 2 ? red : 0xff01fe03u};
            colors.Capture(std::span(tables).first(256*(i+1)), 256*i, SceneColors888::Role::Palette, palette);
        }
    };
    SceneColors888 colors;
    makeColors(colors, 0xfffb0107u);
    ColorOutput888 rgb{colors, ColorOutput888::DefaultBudget};
    std::vector<unsigned> detailed;
    CHECK(capture(rough, detailed, false, &rgb));
    CHECK(detailed[86*w+154] != disturbed[86*w+154]);
    const auto cover = [&](int x, int y, int dx, int dy, unsigned ink) {
        rect(x, y, dx, dy, SceneRasterMode::Solid, ink, 0);
        rows[draws.back().firstRow] = {};
    };
    cover(139, 81, 42, 22, 0);
    cover(143, 85, 32, 12, 0x001fu);
    // An icon mixed into the scene, antialiased text, and a terminal
    // monochrome glyph hit three distinct HUD paths on the same donor.
    rect(134, 84, 12, 6, SceneRasterMode::IndexedSprite, 0, 768);
    draws.back().shadeOffset = SpriteRasterCommand::NoShade;
    draws.back().baseZ = -1;
    for (int row=0; row<6; ++row) rows[draws.back().firstRow+row].baseZ = -1;
    const unsigned inkOffset = unsigned(bytes.size()*4);
    bytes.push_back(0xff8080ffu);
    rect(149, 82, 4, 12, SceneRasterMode::GlyphAlpha, 0xffffu, 0);
    for (int row=0; row<12; ++row) rows[draws.back().firstRow+row].rleOffset = inkOffset;
    rect(153, 84, 8, 7, SceneRasterMode::GlyphMask, 0xffffu, 0);
    for (int row=0; row<7; ++row) {
        auto& glyph = rows[draws.back().firstRow+row];
        glyph.rleOffset = inkOffset;
        glyph.rleSize = 1;
    }
    input.bytes = bytes;
    input.commands = draws;
    input.rows = rows;
    CHECK(capture(still, off) && off[92*w+154] != reflected[92*w+154]);
    CHECK(std::equal(off.begin()+151*w, off.end(), reflected.begin()+151*w));
    CHECK(capture(rough, off));
    CHECK(std::equal(off.begin()+151*w, off.end(), disturbed.begin()+151*w));
    CHECK(capture(rough, off, false, &rgb));
    CHECK(off[86*w+154] != detailed[86*w+154]);
    CHECK(std::equal(off.begin()+151*w, off.end(), detailed.begin()+151*w));
    cover(150, 190, 20, 9, 0);
    input.commands = draws;
    input.rows = rows;
    CHECK(capture(still, off) && (off[192*w+158] & 0xffffffu) == 0u);
    draws.resize(withoutUI);
    // A later object covering the green source stripe must also remove
    // its contribution to the adjacent red reflection's blur.
    rect(160, 10, 1, 141, SceneRasterMode::IndexedSprite, 0, 768);
    input.commands = draws;
    input.rows = rows;
    CHECK(capture(still, off));
    CHECK(off[199*w+159] == reflected[199*w+120] && off[199*w+160] == removed[199*w+160]);
    draws.resize(beforeCrane);
    input.commands = draws;
    CHECK(capture(rough, waves));
    for (unsigned x = 106; x < 220; ++x)
        for (unsigned d = 97; d <= 140; ++d)
            CHECK(disturbed[(151+d)*w+x] == waves[(151+d)*w+x]);

    // A tall wall retains the same contact line, but the high central
    // columns no longer produce a long spear beneath the front corner.
    rect(100, 60, 120, 140, SceneRasterMode::IndexedSprite, 0, 512);
    draws.back().Set_Water_Profile(foundation.At(160,80));
    input.commands = draws;
    input.rows = rows;
    CHECK(capture(still, reflected));
    for (int y = 200; y < 240; ++y) CHECK(reflected[y*w+160] != removed[y*w+160]);
    CHECK(reflected[270*w+160] != removed[270*w+160]);
    CHECK(reflected[310*w+160] == removed[310*w+160]);

    // A sloping mobile hull and separate superstructure share one contact
    // profile, in both headings. The deck remains parallel to the hull.
    using Contact = WaterProfile::Contact;
    const auto hull = WaterProfile::Mobile(Contact::Hull, 31);
    const auto swimmer = WaterProfile::Mobile(Contact::Swimmer, 32);
    draws.resize(beforeCrane);
    input.commands = draws;
    CHECK(capture(still, removed));
    for (bool reverse : {false, true}) {
        draws.resize(beforeCrane);
        const auto edge = [&](int x) { return 182 + (reverse ? 79-x : x)/2; };
        for (int x=0; x<80; x+=2) {
            rect(110+x, edge(x)-9, 2, 10, SceneRasterMode::IndexedSprite, 0, 512);
            draws.back().Set_Water_Profile(hull);
        }
        rect(146, 177, 8, 8, SceneRasterMode::IndexedSprite, 0, 768);
        draws.back().Set_Water_Profile(hull);
        auto clipped = draws.back();
        clipped.Clip_Water_Profile(2, 7);
        CHECK(clipped.Mobile_Water_Contact() && clipped.tint == draws.back().tint);
        input.commands = draws;
        input.rows = rows;
        CHECK(capture(still, reflected));
        for (int x=0; x<80; ++x) {
            const auto base = (edge(x)+1)*w + x+110;
            CHECK((reflected[base] & 255u) > 140);
            CHECK((reflected[base+6*w] & 255u) > 140);
            CHECK(reflected[base+10*w] == removed[base+10*w]);
        }
        const auto tower = (edge(40)+1+15)*w + 150;
        CHECK(((reflected[tower] >> 8) & 255u) > (reflected[tower] & 255u));
        cover(128,165,39,40,0);
        input.commands = draws;
        input.rows = rows;
        CHECK(capture(still, off));
        CHECK(std::equal(off.begin()+222*w, off.end(), reflected.begin()+222*w));
    }

    // Wet SHP frames contain a ring above the arms, a remappable torso,
    // and already-painted submerged legs. Only the exposed body may reflect.
    draws.resize(beforeCrane);
    const auto wetPart = [&](int x, int y, int dx, int dy, unsigned index) {
        const auto start = unsigned(bytes.size()*4);
        bytes.insert(bytes.end(), (dx+3)/4, 0x01010101u * index);
        tables[512+index] = index == 16 ? 0xf800u : 0x07e0u;
        rect(x,y,dx,dy,SceneRasterMode::IndexedSprite,0,512);
        for (int j=0; j<dy; ++j) rows[draws.back().firstRow+j].rleOffset = start;
        draws.back().Set_Water_Profile(swimmer);
    };
    wetPart(110,170,36,1,192);
    wetPart(120,174,16,7,16);
    wetPart(125,181,4,16,92);
    wetPart(113,181,10,1,199);
    input.commands = draws;
    input.rows = rows;
    input.bytes = bytes;
    CHECK(capture(still, reflected));
    CHECK((reflected[182*w+121] & 255u) > (removed[182*w+121] & 255u));
    CHECK(reflected[182*w+113] == removed[182*w+113]); // ring
    CHECK(reflected[188*w+122] == removed[188*w+122]); // no second ring
    CHECK(reflected[200*w+126] == removed[200*w+126]); // no mirrored legs
    CHECK(reflected[186*w+126] != removed[186*w+126]); // original legs remain
    // Turn a prone swimmer through the four cardinal headings. The same
    // pixels can be raised arms or trailing legs in the displayed pose.
    for (int facing : {0, 2, 4, 6}) {
        draws.resize(beforeCrane);
        const auto stroke = WaterProfile::Mobile(Contact::Swimmer, 33, facing);
        wetPart(140,175,8,6,16);
        wetPart(142,169,4,2,92);
        wetPart(129,177,5,2,92);
        wetPart(155,177,5,2,92);
        for (auto i = beforeCrane; i < draws.size(); ++i) draws[i].Set_Water_Profile(stroke);
        input.commands = draws;
        input.rows = rows;
        input.bytes = bytes;
        CHECK(capture(still, off));
        const auto visible = [&](int x, int y) { return off[y*w+x] != removed[y*w+x]; };
        CHECK(visible(143,181));
        CHECK(visible(143,188) == (facing != 4));
        CHECK(visible(131,182) == (facing != 6));
        CHECK(visible(157,182) == (facing != 2));
    }
    // An unremappable sprite beside a second swimmer has no team pixels
    // to guide it. Keep its own midline, independent of the other actor.
    draws.resize(beforeCrane);
    wetPart(142,172,8,2,92);
    wetPart(142,190,8,2,92);
    wetPart(152,174,8,3,16);
    draws.back().Set_Water_Profile(WaterProfile::Mobile(Contact::Swimmer, 34));
    input.commands = draws;
    input.rows = rows;
    input.bytes = bytes;
    CHECK(capture(still, off));
    CHECK(off[187*w+145] != removed[187*w+145] && off[177*w+155] != removed[177*w+155]);
    CHECK(off[177*w+145] == removed[177*w+145] && off[192*w+145] == removed[192*w+145]);
    draws.resize(beforeCrane);
    input.commands = draws;
    CHECK(capture(still, off) && off == removed);

    // A one-voxel reflected image is already in screen space. No row
    // scatter, source-side cutoff, or second reflection below the image.
    {
        const std::array<std::uint8_t,13> blob{0,0,0,0,4,0,0,0,0,1,1,0,1};
        VoxelProjectionInput dot{};
        dot.bytes = blob;
        dot.endTable = 4;
        dot.columnData = 8;
        dot.xCount = dot.yCount = dot.zCount = 1;
        dot.strideX = dot.strideY = 1;
        dot.origin = (128u << 24) | (128u << 8);
        draws.resize(1); // water
        input.commands = draws;
        CHECK(capture(still, removed));
        std::vector<unsigned> native, high;
        CHECK(capture(still, high, false, &rgb));
        CHECK(capture({}, native));
        rect(32, 32, 96, 96, SceneRasterMode::Voxel, SpriteRasterCommand::HullImage, 512);
        draws.back().Bind_Voxel(0, 64, 64);
        CHECK(draws.back().Hull_Image() && !draws.back().Mobile_Water_Contact());
        input.voxels = {&dot, 1};
        input.commands = draws;
        input.rows = rows;
        CHECK(capture({}, off) && off == native && !raster.Reflection_View());
        auto disabled = still;
        disabled.reflection = 0;
        CHECK(capture(disabled, off) && off == removed && !raster.Reflection_View());
        CHECK(capture(still, reflected));
        CHECK(capture(still, detailed, false, &rgb));
        const unsigned at = 96 * w + 96;
        CHECK(reflected[at] != removed[at] && detailed[at] != high[at]);
        CHECK((reflected[at] & 255u) > (removed[at] & 255u));
        // Exact low-bit comparison is independent of the water's own color.
        SceneColors888 variant;
        makeColors(variant, 0xfff80000u);
        ColorOutput888 other{variant, ColorOutput888::DefaultBudget};
        CHECK(capture(still, off, false, &other) && off[at] != detailed[at]);
        // Let a green SHP cast onto the same pixel and its neighbour.
        // A row scatter must never replace the VXL color, in either order.
        rect(96, 75, 2, 1, SceneRasterMode::IndexedSprite, 0, 768);
        draws.back().Set_Water_Line(10);
        input.commands = draws;
        input.rows = rows;
        CHECK(capture(still, off) && off[at] == reflected[at] && off[at+1] != removed[at+1]);
        std::swap(draws[1], draws[2]);
        CHECK(capture(still, waves) && waves == off);
        CHECK(capture(still, off, false, &rgb) && off[at] == detailed[at] && off[at+1] != high[at+1]);
        std::swap(draws[1], draws[2]);
        draws.resize(2);
        reflected[at] = removed[at];
        detailed[at] = high[at];
        CHECK(reflected == removed && detailed == high);
        // A later label or world occluder wins. Never expose the mirror
        // itself as an opaque scene pixel on a map without visible water.
        cover(94, 94, 4, 4, 0x07e0);
        input.commands = draws;
        input.rows = rows;
        CHECK(capture(still, reflected) && capture(disabled, off) && off == reflected);
        draws.resize(2);
        draws[0].tint = 0;
        input.commands = draws;
        CHECK(capture(still, off) && !raster.Reflection_View());
        input.commands = std::span(draws).first(1);
        input.voxels = {};
        CHECK(capture(still, removed) && off == removed);
    }
    return 0;
}
