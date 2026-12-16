# SPDX-License-Identifier: GPL-3.0-or-later
# Count visits in private build inputs only. Run from an x64 VS developer shell.
param([string]$BuildDirectory = 'build/combo-input/current',
      [string]$OutputDirectory = 'build/gpu-c-visits')
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$repo = (Resolve-Path -LiteralPath "$PSScriptRoot/../../..").Path
$out = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
$display = "$repo/modern/display"
. "$repo/modern/game/x64_regression_dependencies.ps1"
$deps = Get-X64RegressionDependencies $build

# Each anchor must remain unique. Never instrument the shared source tree.
function Write-ProbedSource([string]$path, [hashtable]$probes, [string]$scope) {
    $text = Get-Content -LiteralPath $path -Raw -Encoding UTF8
    foreach ($anchor in $probes.Keys) {
        if ($text.IndexOf($anchor) -lt 0 -or $text.IndexOf($anchor) -ne $text.LastIndexOf($anchor)) {
            throw "Review $scope probe at $anchor"
        }
        $text = $text.Replace($anchor, $probes[$anchor])
    }
    $header = @'
#include <cstdio>
#include <map>
#include <string>
namespace {
struct VisitCounters {
    std::map<std::string, unsigned long long> values;
    ~VisitCounters() {
        for (const auto& [label, value] : values)
            std::printf("VISIT SCOPE %s %llu\n", label.c_str(), value);
    }
} visitCounters;
void noteVisit(const std::string& key, unsigned long long n = 1) { visitCounters.values[key] += n; }
}
'@
    [IO.File]::WriteAllText("$out/$scope.cpp", $header.Replace('SCOPE', $scope) + "`n" + $text)
}

Write-ProbedSource "$display/dx11_voxel_raster.cpp" @{
    'const auto sample = SampleModel(bytes);' = 'noteVisit("requests"); const auto sample = SampleModel(bytes);'
    'return model.size == size && model.sample == sample' = 'noteVisit("candidates"); return model.size == size && model.sample == sample && (noteVisit("compare_bytes",size),true)'
    'models.splice(models.begin(), models, match);' = 'noteVisit("hits"); models.splice(models.begin(), models, match);'
} 'dx11_voxel_raster'
Write-ProbedSource "$display/dx11_sprite_raster.cpp" @{
    'std::vector<OrderedBreak> breaks;' = 'noteVisit("render"); std::vector<OrderedBreak> breaks;'
    'breaks.push_back({' = 'if (breaks.size()==breaks.capacity()) noteVisit("break_growth"); noteVisit("cuts"); breaks.push_back({'
    'const bool ordered = command.Ordered_RLE();' = 'noteVisit("validate"); const bool ordered = command.Ordered_RLE();'
    'visit(command, []' = 'noteVisit("bin_count"); visit(command, []'
    'visit(command, [&]' = 'noteVisit("bin_fill"); visit(command, [&]'
} 'dx11_sprite_raster'
Write-ProbedSource "$repo/modern/game/gpu_sprite_batch.cpp" @{
    'if (!region) published.visibleDamage =' = 'noteVisit(std::string(region?"region.":"lock.")+(caller?caller:"unknown")); if (!region) published.visibleDamage ='
    'if (!Replay_Published(pixels, surface->Stride()' = 'noteVisit(std::string("full.")+(caller?caller:"unknown")); if (!Replay_Published(pixels, surface->Stride()'
    'batch.targets.Add(pending.dest);' = 'noteVisit("detach"); batch.targets.Add(pending.dest);'
    'pending.copy = dest;' = 'noteVisit("attach"); pending.copy = dest;'
    'for (const auto& pending : std::span(batch.pending).subspan(reuse)) {' = 'for (const auto& pending : std::span(batch.pending).subspan(reuse)) { noteVisit("publish_visit");'
    'RleHeaders current, next;' = 'noteVisit("alias_search"); RleHeaders current, next;'
    'const unsigned at = h < 2' = 'noteVisit(h<2?"inline_header":"overflow_header"); const unsigned at = h < 2'
    'const auto match = [&](const SpriteTables& lookup) {' = 'noteVisit("table_request"); const auto match = [&](const SpriteTables& lookup) { noteVisit("table_visit");'
    'std::memcmp(lookup.values.data(), values,' = '(noteVisit("table_bytes",size*2),true) && std::memcmp(lookup.values.data(), values,'
    'batch.lookups.push_back({' = 'noteVisit("table_snapshot"); batch.lookups.push_back({'
} 'gpu_sprite_batch'

$flags = '/nologo','/std:c++20','/O2','/EHsc','/MD','/DNDEBUG','/DWIN32',
    '/DYR_MODERN_BUILD','/DNO_BLOWFISH_DLL','/D_CRT_SECURE_NO_WARNINGS',
    '/D_CRT_NONSTDC_NO_WARNINGS','/Zc:strictStrings-',"/I$build/legacy-headers",
    "/I$build/legacy-headers/vqalib","/I$repo/modern","/I$display","/I$repo/modern/game"
Push-Location -LiteralPath $out
try {
    & cl.exe @flags /DWIN32_LEAN_AND_MEAN /DYR_DX11_VOXEL_CHECK "$display/voxel-check/dx11_voxel_projection_check.cpp" dx11_sprite_raster.cpp dx11_voxel_raster.cpp "$repo/modern/voxel_raster.cpp" /Fevoxel.exe /link d3d11.lib d3dcompiler.lib
    if ($LASTEXITCODE) { throw 'Voxel probe build failed' }
    foreach ($device in 'warp','hardware') {
        & .\voxel.exe $device
        if ($LASTEXITCODE) { throw "Voxel probe failed $device" }
    }
    Copy-Item -LiteralPath "$repo/include/rlerle.h" -Destination $out
    $flags = @('/c', '/DYR_X64_DX11',"/I$out") + $flags
    $sources = 'gpu_sprite_batch.cpp','dx11_sprite_raster.cpp','dx11_voxel_raster.cpp',"$repo/src/blit.cpp",
        "$repo/src/tactical.cpp","$repo/src/smudtype.cpp","$repo/src/cell.cpp","$repo/src/abuffer.cpp",
        "$repo/src/zbuffer.cpp","$repo/src/dsurface.cpp","$repo/src/xsurface.cpp","$repo/modern/game/gpu_shroud.cpp"
    & cl.exe @flags @sources
    if ($LASTEXITCODE) { throw 'Game probe build failed' }
    $local = $sources | ForEach-Object { [IO.Path]::GetFileNameWithoutExtension($_) + '.obj' }
    $objects = foreach ($obj in Get-ChildItem "$build/modern/game/yr_game_x64.dir/Release" -Recurse -Filter '*.obj') {
        if ($obj.Name -notin $local -and $obj.Name.Replace('.cpp.obj','.obj') -notin $local) { '"' + $obj.FullName + '"' }
    }
    foreach ($fixture in 'rle_warp_check','terrain_smudge_check') {
        # Compile the actual fixture against the test header, never an old generated copy.
        & cl.exe @flags "$PSScriptRoot/$fixture.cpp"
        if ($LASTEXITCODE) { throw "$fixture compile failed" }
        $link = @('/NOLOGO','/MACHINE:X64','/SUBSYSTEM:CONSOLE','/INCREMENTAL:NO',
            "/OUT:$fixture.exe","$fixture.obj") + $local + $objects + @('"' + "$build/Release/yr_modern_core.lib" + '"') + $deps.Libraries
        [IO.File]::WriteAllLines("$out/$fixture.rsp", $link, [Text.Encoding]::Unicode)
        & link.exe "@$fixture.rsp"
        if ($LASTEXITCODE) { throw "$fixture link failed" }
        foreach ($device in 'warp','hardware') {
            Invoke-X64RegressionFixture "$out/$fixture.exe" $deps.RuntimeDirectory @($device)
            if ($LASTEXITCODE) { throw "$fixture failed $device" }
        }
    }
} finally {
    Pop-Location
}
