// SPDX-License-Identifier: GPL-3.0-or-later
#include "../dx11_sprite_raster.h"
#include "../bloom_settings.h"
#include "../local_light_commands.h"
#include <DirectXPackedVector.h>
#include <d3d11.h>
#include <d3d11sdklayers.h>
#include <wrl/client.h>
#include <array>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace YR::Display;
using Microsoft::WRL::ComPtr;

static bool LocalLightCheck(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster)
{
    constexpr unsigned w = 288, h = 240, middle = 60*w + 80;
    constexpr unsigned short grey = 0x4208;
    std::vector<unsigned short> color(w*h, grey), depth(w*h), alpha(w*h,127);
    for (unsigned i=0; i<w*h; ++i) depth[i] = static_cast<unsigned short>(40-i/w);
    depth[middle+2] -= 120; // foreground object well above the light
    alpha[middle+1] = 0;
    color[middle+3] = 0;
    const ScenePlaneRect world{0,0,260,h};
    std::vector<SpriteRasterCommand> commands;
    constexpr unsigned lamp=180*w+12;
    alpha[lamp+32]=0;
    depth[lamp+33]-=40;
    depth[lamp+34]=65535;
    LocalLights lights;
    lights.Animation(80,60,0,40,false,true,0,10);
    if (lights.count) return false;
    lights.Configure(true,1);
    lights.Animation(80,60,0,40,false,true,0,10);
    lights.Add({110,100,0,270,228,0,24,0x0080ffu,1.f});
    lights.Add({12,180,0,102,180,0,32,0xffdf90u,2.f,true});
    if (lights.Incident(40,180,0).Active()) return false;
    Publish_Lights(lights,0,0,40,world,{},[&](auto cmd){commands.push_back(cmd);});
    if (commands.size()<3) return false;
    std::array<SpriteRasterRow,1> rows{};
    commands.push_back({80,61,1,1,0,0,0,0,0x07e0,SceneRasterMode::Solid,0});
    SpriteRasterInput input{w,h,{},{},commands,rows,{},{}};
    input.planes.color = color.data();
    input.planes.pitch = w*2;
    input.planes.depth = depth;
    input.planes.alpha = alpha;
    input.planes.world = world;
    Set_Bloom_Settings({false});
    auto* scene = raster.Render(device, context, input);
    if (!scene || raster.Emission_View()) return false;
    ComPtr<ID3D11Resource> source;
    scene->GetResource(&source);
    ComPtr<ID3D11Buffer> buffer, staging;
    if (FAILED(source.As(&buffer))) return false;
    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.Usage = D3D11_USAGE_STAGING;
    if (FAILED(device.CreateBuffer(&desc,nullptr,&staging))) return false;
    context.CopyResource(staging.Get(),buffer.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context.Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped))) return false;
    const auto* out = static_cast<const unsigned*>(mapped.pData);
    const auto rgb = [&](unsigned at){return out[at]&65535u;};
    bool valid = rgb(middle)>rgb(middle+45) && rgb(middle+45)>grey &&
        rgb(middle+1)==grey && rgb(middle+2)==grey && rgb(middle+3)==0 &&
        rgb(middle+w)==0x07e0 && rgb(164*w+190)!=grey && rgb(228*w+270)==grey;
    valid &= rgb(lamp+20)>grey && rgb(lamp-1)==grey && rgb(lamp+91)==grey &&
        rgb(lamp+32)==grey && rgb(lamp+33)==grey && rgb(lamp+34)==grey &&
        rgb(lamp+10+7*w)==grey && rgb(lamp+50+7*w)>grey;
    for (unsigned i=0; i<w*h; ++i) valid &= (out[i]>>16)==depth[i];
    context.Unmap(staging.Get(),0);
    lights.Begin(1);
    if (!valid || lights.count) return false;
    lights.Animation(80,60,0,40,false,true,9,10);
    if (lights.count) return false;
    for (unsigned i=0;i<LocalLights::Capacity+10;++i) lights.Animation(80,60,0,40,true,false,9,10);
    if (lights.count!=LocalLights::Capacity) return false;
    commands.front().firstRow = 0;
    RasterFailure failure{};
    return !raster.Render_Checked(device,context,input,failure) && failure==RasterFailure::InvalidInput;
}

int main(int argc, char** argv)
{
    const bool hardware = argc > 1 && std::strcmp(argv[1], "hardware") == 0;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    const auto driver = hardware ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP;
    HRESULT created = D3D11CreateDevice(nullptr, driver, nullptr, D3D11_CREATE_DEVICE_DEBUG,
        nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context);
    if (created == DXGI_ERROR_SDK_COMPONENT_MISSING)
        created = D3D11CreateDevice(nullptr, driver, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context);
    if (FAILED(created)) return hardware ? 77 : 1;
    constexpr unsigned width = 8, height = 8, center = 4 * width + 4;
    std::vector<unsigned> pixels(width * height, 0xffff0000u), alpha(width * height, 127);
    std::array<SpriteRasterRow, 2> rows{};
    SpriteRasterCommand spark{4, 4, 1, 1, 0, 0, 0, 20, 0xff0000u, SceneRasterMode::Spark, 0};
    spark.emission = 4;
    SpriteRasterCommand cover{4, 4, 1, 1, 0, 0, 0, 0, 0, SceneRasterMode::Solid, 0};
    std::vector<SpriteRasterCommand> commands{spark};
    SpriteRasterInput input{width, height, pixels, alpha, commands, rows, {}, {}};
    Dx11SpriteRaster raster;
    if (!LocalLightCheck(*device.Get(),*context.Get(),raster)) {
        std::fprintf(stderr,"FAIL: depth-aware tactical lights\n");
        return 1;
    }
    BloomSettings legacyEnergy{true};
    legacyEnergy.maxBrightness = 100;
    Set_Bloom_Settings(legacyEnergy);
    const auto check = [&](float expected, const char* label, float mask = -1, float green = 0, float blue = 0) {
        input.commands = commands;
        auto* scene = raster.Render(*device.Get(), *context.Get(), input);
        if (!scene) {
            std::fprintf(stderr, "FAIL: %s render\n", label); return false;
        }
        auto* view = raster.Emission_View();
        if (!view) { std::fprintf(stderr, "FAIL: %s emission missing\n", label); return false; }
        ComPtr<ID3D11Resource> resource;
        view->GetResource(&resource);
        ComPtr<ID3D11Buffer> buffer;
        if (FAILED(resource.As(&buffer))) return false;
        D3D11_BUFFER_DESC desc{};
        buffer->GetDesc(&desc);
        if (desc.StructureByteStride != 8) return false;
        desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Buffer> staging;
        if (FAILED(device->CreateBuffer(&desc, nullptr, &staging))) return false;
        context->CopyResource(staging.Get(), buffer.Get());
        D3D11_MAPPED_SUBRESOURCE data{};
        if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &data))) return false;
        const auto* values = static_cast<const DirectX::PackedVector::HALF*>(data.pData);
        const auto channel = [&](unsigned i) { return DirectX::PackedVector::XMConvertHalfToFloat(values[i]); };
        const float actual = channel(center * 4);
        bool valid = std::abs(actual - expected) < 0.001f;
        if (mask >= 0 && std::abs(channel(center * 4 + 3) - mask) >= 0.001f) valid = false;
        for (unsigned i = 0; i < width * height; ++i) {
            if (i != center && channel(i*4) != 0) valid = false;
            if (std::abs(channel(i*4+1) - (i == center ? green : 0)) >= 0.001f || channel(i*4+2) != (i == center ? blue : 0)) valid = false;
        }
        context->Unmap(staging.Get(), 0);
        if (!valid) {
            ComPtr<ID3D11InfoQueue> messages;
            if (SUCCEEDED(device.As(&messages))) {
                for (UINT64 i = 0; i < messages->GetNumStoredMessages(); ++i) {
                    SIZE_T size = 0;
                    messages->GetMessage(i, nullptr, &size);
                    std::vector<char> storage(size);
                    auto* message = reinterpret_cast<D3D11_MESSAGE*>(storage.data());
                    if (SUCCEEDED(messages->GetMessage(i, message, &size))) std::fputs(message->pDescription, stderr);
                }
            }
            scene->GetResource(&resource);
            if (SUCCEEDED(resource.As(&buffer))) {
                buffer->GetDesc(&desc);
                desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
                desc.Usage = D3D11_USAGE_STAGING;
                desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                if (SUCCEEDED(device->CreateBuffer(&desc, nullptr, staging.ReleaseAndGetAddressOf()))) {
                    context->CopyResource(staging.Get(), buffer.Get());
                    if (SUCCEEDED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &data))) {
                        std::fprintf(stderr, "Packed scene center: %08x\n", static_cast<const unsigned*>(data.pData)[center]);
                        context->Unmap(staging.Get(), 0);
                    }
                }
            }
            std::fprintf(stderr, "FAIL: %s expected %.3f got %.3f\n", label, expected, actual);
        }
        return valid;
    };
    if (!check(4, "Visible spark")) return 1;
    commands[0] = cover;
    if (!raster.Render(*device.Get(), *context.Get(), input) || raster.Emission_View() ||
        raster.Bloom_Visibility_View()) return 1;
    auto emptySettings = legacyEnergy;
    emptySettings.exposure = 1.25f;
    Set_Bloom_Settings(emptySettings);
    if (!check(0, "Empty scene still applies exposure and HUD mask", 1)) return 1;
    emptySettings.exposure = 1;
    emptySettings.debug = 1;
    Set_Bloom_Settings(emptySettings);
    if (!check(0, "Empty debug view keeps HUD mask", 1)) return 1;
    Set_Bloom_Settings(legacyEnergy);
    commands[0] = spark;
    if (!check(4, "Emission resumes after empty frames")) return 1;
    commands.push_back(cover);
    if (!check(0, "Later opaque occlusion", 1)) return 1;
    cover.shadeOffset = 129;
    commands.back() = cover;
    if (!check(4 * 127.0f / 256, "Translucent attenuation", 129.0f / 256)) return 1;
    commands = {spark};
    alpha[center] = 0;
    if (!check(0, "Shroud rejects spark")) return 1;
    alpha[center] = 127;
    pixels[center] = 10u << 16;
    if (!check(0, "Nearer depth rejects spark")) return 1;
    pixels[center] = 0xffff0000u;
    std::array<unsigned, 512> palette{};
    palette[257] = 0xf800;
    const std::array<unsigned, 1> indices{1};
    rows[0] = {0, 1, SpriteRasterRow::FlatDepth, 0};
    input.tables = palette;
    input.bytes = indices;
    SpriteRasterCommand shp = spark;
    shp.mode = SceneRasterMode::IndexedSprite;
    shp.tint = 0;
    shp.shadeOffset = 0;
    shp.paletteOffset = 256;
    spark.firstRow = cover.firstRow = 1;
    commands = {shp};
    if (!check(4, "Opaque SHP palette emission")) return 1;
    shp.mode = SceneRasterMode::Blend50;
    shp.tint = 0x7bef;
    commands = {shp};
    if (!check(2, "Translucent SHP source hue and weight")) return 1;
    commands = {spark, shp};
    if (!check(4, "Translucent SHP preserves predecessor energy")) return 1;
    auto fade = cover;
    fade.mode = SceneRasterMode::WhiteBlend;
    fade.tint = 128;
    commands = {spark, fade};
    if (!check(2, "White fade attenuates prior energy and halo", 0.5f)) return 1;
    fade.tint = 0;
    commands = {spark, fade};
    if (!check(4, "Zero white fade preserves emission", 0)) return 1;
    D3D11_BUFFER_DESC frozenDesc{};
    frozenDesc.ByteWidth = UINT(pixels.size() * sizeof(unsigned));
    frozenDesc.Usage = D3D11_USAGE_IMMUTABLE;
    frozenDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    frozenDesc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    frozenDesc.StructureByteStride = sizeof(unsigned);
    const D3D11_SUBRESOURCE_DATA frozenInitial{pixels.data()};
    ComPtr<ID3D11Buffer> frozen;
    ComPtr<ID3D11ShaderResourceView> frozenView;
    if (FAILED(device->CreateBuffer(&frozenDesc, &frozenInitial, &frozen)) ||
        FAILED(device->CreateShaderResourceView(frozen.Get(), nullptr, &frozenView))) return 1;
    const std::array<float, 10240> sine{};
    input.chrono = {frozenView.Get(), sine, width, height};
    auto chrono = fade;
    chrono.mode = SceneRasterMode::Chrono;
    chrono.x = chrono.y = 0;
    chrono.width = width; chrono.height = height;
    commands = {spark, chrono};
    if (!check(0, "Frozen transition blocks untransformed emission", 1)) return 1;
    input.chrono = {};
    rows[0] = {0, 0, 0, 0, 1, 1, 0};
    auto line = spark;
    line.firstRow = 0;
    line.mode = SceneRasterMode::DepthShadedLine;
    line.shadeOffset = 1u << 16;
    line.tint = 0xf800;
    commands = {line};
    if (!check(4, "Depth-shaded electric line")) return 1;
    line.mode = SceneRasterMode::RgbMultiplyingLine;
    line.tint = 255u << 16;
    commands = {spark, line};
    if (!check(8, "Additive laser independent source energy")) return 1;
    alpha[center] = 0;
    if (!check(0, "Shroud rejects additive laser")) return 1;
    alpha[center] = 127;
    auto laser = spark;
    laser.firstRow = 0;
    laser.mode = SceneRasterMode::Laser;
    laser.shadeOffset = 8;
    laser.paletteOffset = 256;
    rows[0] = {0, 0, 0x0088ff, 8192, 0, 64, 0};
    commands = {laser};
    if (!check(4, "Laser emits core color without rim contamination")) return 1;
    laser.tint = 0;
    commands = {spark, laser};
    if (!check(0, "Black laser blocks prior emission")) return 1;
    commands.back().paletteOffset = 128;
    if (!check(2, "Fading black laser transmits prior emission")) return 1;
    alpha[center] = 0;
    laser.tint = 0xff0000;
    commands = {laser};
    if (!check(0, "Shroud rejects laser coverage")) return 1;
    alpha[center] = 127;
    rows[0] = {0, 0, 0, 0, 1, 0, 1};
    line.mode = SceneRasterMode::DepthAntialiasLine;
    line.width = line.height = 2;
    line.shadeOffset = 0x3f800000u;
    line.paletteOffset = 8;
    line.tint = 0xff0000;
    commands = {line};
    if (!check(4, "Antialiased electric line source hue")) return 1;
    std::vector<unsigned short> nativeColor(width * height), nativeAlpha(width * height, 127);
    input.pixels = input.alpha = {};
    input.planes.color = nativeColor.data();
    input.planes.pitch = width * sizeof(unsigned short);
    input.planes.alpha = nativeAlpha;
    input.planes.world = {0, 0, width, height};
    commands = {spark};
    if (!check(4, "Native 16-bit planes emit")) return 1;
    nativeAlpha[center] = 0;
    if (!check(0, "Native shroud rejects source")) return 1;
    input.planes = {};
    input.pixels = pixels;
    input.alpha = alpha;
    cover.x = cover.y = 0;
    cover.shadeOffset = 0;
    commands = {cover};
    input.commands = commands;
    if (!raster.Render(*device.Get(), *context.Get(), input) || raster.Emission_View() ||
        raster.Bloom_Visibility_View() || raster.Emission_Bounds().right) return 1;
    Set_Bloom_Settings(emptySettings);
    if (!check(0, "No stale light when the debug mask returns")) return 1;
    Set_Bloom_Settings({true});
    commands = {spark};
    if (!check(4, "Default ceiling never amplifies unit-range source") ||
        raster.Emission_Bounds() != ScenePlaneRect{4, 4, 5, 5}) return 1;
    auto limited = Get_Bloom_Settings();
    limited.maxBrightness = 2;
    Set_Bloom_Settings(limited);
    if (!check(2, "Source ceiling applies after emission strength")) return 1;
    limited.maxBrightness = 1000;
    Set_Bloom_Settings(limited);
    if (!check(4, "Raising ceiling alone never increases source energy")) return 1;
    Set_Bloom_Settings({true});
    auto hdrCover = cover;
    hdrCover.x = hdrCover.y = 4;
    commands.push_back(hdrCover);
    if (!check(0, "Opaque cover blocks reconstructed HDR energy", 1)) return 1;
    palette[256] = 0xffff;
    std::array<SpriteRasterRow, 3> transparentRows{};
    std::array<unsigned, 3> transparentBytes{};
    auto* raw = reinterpret_cast<unsigned char*>(transparentBytes.data());
    raw[4] = 1;
    for (unsigned y = 0; y < 3; ++y) transparentRows[y] = {y * 3, 3, SpriteRasterRow::FlatDepth, 0};
    auto padded = shp;
    padded.mode = SceneRasterMode::IndexedSprite;
    padded.x = padded.y = 3; padded.width = padded.height = 3;
    padded.firstRow = 0; padded.tint = 0; padded.emission = 4;
    input.rows = transparentRows; input.bytes = transparentBytes; input.tables = palette;
    commands = {padded};
    if (!check(4, "Raw transparent border ignores bright palette zero")) return 1;
    const unsigned char rle[]{0,3, 0,1,1,0,1, 0,3};
    std::memset(transparentBytes.data(), 0, sizeof transparentBytes);
    std::memcpy(transparentBytes.data(), rle, sizeof rle);
    transparentRows = {{{0,2,SpriteRasterRow::FlatDepth,0}, {2,5,SpriteRasterRow::FlatDepth,0}, {7,2,SpriteRasterRow::FlatDepth,0}}};
    padded.mode = SceneRasterMode::LitSprite; commands = {padded};
    if (!check(4, "RLE transparent runs ignore bright palette zero")) return 1;
    palette[257] = 0xf000;
    const float srgb = 30.0f / 31;
    const float linear = std::pow((srgb + 0.055f) / 1.055f, 2.4f);
    // SM5 f32tof16 rounds toward zero. At [2,4) the half spacing is 1/512.
    const float stored = std::floor(4 * linear * 512) / 512;
    if (!check(stored, "Adjacent RGB565 highlight retains linear source units")) return 1;
    palette[257] = 0x001f;
    if (!check(0, "Packed blue energy stays independent of HUD occlusion", 0, 0, 4)) return 1;
    commands[0].emissionPaletteOffset = 256 | SpriteRasterCommand::BuildingEmission;
    palette[257] = 0x8410;
    if (!check(0, "Building midtones never turn into a diffuse light source")) return 1;
    palette[257] = 0xf800;
    if (!check(4, "Building full highlight preserves colored emission")) return 1;
    palette[257] = 0xffe0;
    if (!check(4, "Daytime gold keeps original intensity", -1, 4)) return 1;
    input.water.daylight = 0x5f77a8;
    if (!check(10, "Night enhances warm building lights", -1, 10)) return 1;
    commands[0].emissionPaletteOffset = 256;
    if (!check(4, "Other sprites retain their emission at night", -1, 4)) return 1;
    commands[0].emissionPaletteOffset = 256 | SpriteRasterCommand::BuildingEmission;
    palette[257] = 0xf800;
    if (!check(4, "Red building paint receives no extra energy")) return 1;
    input.water.daylight = 0;
    const auto original = commands[0];
    commands[0].voxelX = SpriteRasterCommand::MaterializedLight;
    commands[0].depthWrite = 1;
    pixels[center] = 0xf800;
    if (!check(4, "Materialized building recovers light at equal Z")) return 1;
    pixels[center] = 0x07e0;
    if (!check(0, "CPU overpaint hides the old light")) return 1;
    pixels[center] = 0x0001f800;
    if (!check(0, "Different depth rejects a same-color replacement")) return 1;
    commands[0].depthWrite = 0;
    if (!check(4, "Read-only Z recovers light with the original strict comparison")) return 1;
    alpha[center] = 0;
    if (!check(0, "Materialized lighting respects shroud")) return 1;
    alpha[center] = 127;
    pixels[center] = 0xffff0000u;
    commands[0] = original;
    std::array<unsigned, 1024> ambientPalette{};
    ambientPalette[127] = 512;
    ambientPalette[257] = 0xf800;
    input.tables = ambientPalette;
    commands[0].emissionPaletteOffset = SpriteRasterCommand::NoShade;
    if (!check(0, "Ambient palette alone has no self emission")) return 1;
    commands[0].emissionPaletteOffset = 256;
    if (!check(4, "Self emission uses nominal palette even when scene palette is black")) return 1;
    for (unsigned light : {16u, 64u, 255u}) {
        alpha[center] = light;
        if (!check(4, "Nonzero lighting never scales nominal self emission")) return 1;
    }
    alpha[center] = 0;
    if (!check(0, "Nominal palette never bypasses shroud")) return 1;
    alpha[center] = 127;
    Set_Bloom_Settings({false});
    if (!raster.Render(*device.Get(), *context.Get(), input) || raster.Emission_View()) return 1;
    Set_Bloom_Settings({true});
    commands = {spark};
    commands[0].emission = NAN;
    input.commands = commands;
    RasterFailure failure{};
    if (raster.Render_Checked(*device.Get(), *context.Get(), input, failure) ||
        failure != RasterFailure::InvalidInput || raster.Emission_View()) return 1;
    ComPtr<ID3D11InfoQueue> messages;
    if (SUCCEEDED(device.As(&messages))) {
        for (UINT64 i = 0; i < messages->GetNumStoredMessages(); ++i) {
            SIZE_T size = 0;
            messages->GetMessage(i, nullptr, &size);
            std::vector<char> storage(size);
            auto* message = reinterpret_cast<D3D11_MESSAGE*>(storage.data());
            if (SUCCEEDED(messages->GetMessage(i, message, &size)) && message->Severity <= D3D11_MESSAGE_SEVERITY_WARNING) {
                std::fprintf(stderr, "FAIL: D3D validation: %s\n", message->pDescription);
                return 1;
            }
        }
    }
    std::printf("Emission: visibility, order, attenuation, shroud, depth, lifetime and disabled checks passed (%s)\n",
        hardware ? "hardware" : "WARP");
    return 0;
}
