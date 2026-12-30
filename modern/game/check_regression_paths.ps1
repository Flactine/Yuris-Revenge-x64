# SPDX-License-Identifier: GPL-3.0-or-later
# Use a separate project so this check never changes the game build's link inputs.
param([Parameter(Mandatory)][string]$OutputDirectory)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'x64_regression_dependencies.ps1')

$fixture = Join-Path $OutputDirectory 'link fixture'
$game = Join-Path $fixture 'modern/game'
$sdk = Join-Path $game 'test SDK'
$null = New-Item -ItemType Directory -Force -Path (Join-Path $sdk 'lib')
$import = Join-Path $sdk 'lib/avformat.lib'
[IO.File]::WriteAllBytes($import, [byte[]]@())
@'
<Project>
  <ItemDefinitionGroup Condition="'$(Configuration)|$(Platform)'=='Release|x64'">
    <Link>
      <AdditionalDependencies>fixture support.lib;&quot;test SDK\lib\avformat.lib&quot;;yr_modern_core.lib;%(AdditionalDependencies)</AdditionalDependencies>
    </Link>
  </ItemDefinitionGroup>
</Project>
'@ | Set-Content -LiteralPath (Join-Path $game 'yr_game_x64.vcxproj') -Encoding UTF8

$deps = Get-X64RegressionDependencies $fixture Release
if ($deps.Libraries.Count -ne 4 -or $deps.Libraries[0] -ne '"fixture support.lib"' -or
    $deps.Libraries[1] -ne ('"' + (Resolve-Path -LiteralPath $import).Path + '"') -or
    $deps.Libraries[2] -ne '"d3d11.lib"' -or $deps.Libraries[3] -ne '"dxgi.lib"') {
    throw "Expected one quoted argument per library in the LINK response file. Got $($deps.Libraries)"
}
if ($deps.RuntimeDirectory -ne (Join-Path $sdk 'bin')) { throw "Incorrect runtime path: $($deps.RuntimeDirectory)" }

# One project dependency must not become a single concatenated string.
# When the project already specifies a presenter library, do not add it twice.
$projectFile = Join-Path $game 'yr_game_x64.vcxproj'
$project = Get-Content -LiteralPath $projectFile -Raw
foreach ($inputLib in 'fixture support.lib', 'D3D11.lib') {
    ($project -replace '<AdditionalDependencies>.*</AdditionalDependencies>', "<AdditionalDependencies>$inputLib</AdditionalDependencies>") |
        Set-Content -LiteralPath $projectFile -Encoding UTF8
    $libs = (Get-X64RegressionDependencies $fixture Release).Libraries
    $expected = if ($inputLib -eq 'D3D11.lib') { '"D3D11.lib";"dxgi.lib"' } else { '"fixture support.lib";"d3d11.lib";"dxgi.lib"' }
    if (($libs -join ';') -cne $expected) { throw "Unexpected fixture libraries for $inputLib : $libs" }
}

# A copied build must use its own objects. Keep source-name collisions in
# separate directories and ignore unrelated OBJ files left by older targets.
$debug = Join-Path $game 'yr_game_x64.dir/Debug'
$null = New-Item -ItemType Directory -Force -Path "$debug/one", "$debug/two"
foreach ($name in 'one/audio.cpp.obj', 'two/audio.cpp.obj', 'obsolete_module.obj') {
    [IO.File]::WriteAllBytes((Join-Path $debug $name), [byte[]]@())
}
@('C:/original/yr_game_x64.dir/Debug/one/audio.cpp.obj',
  'C:/original/yr_game_x64.dir/Debug/two/audio.cpp.obj') |
    Set-Content -LiteralPath "$game/yr_game_x64-Debug.objects" -Encoding UTF8
$objects = @(Get-X64GameObjects $fixture Debug)
if ($objects.Count -ne 2 -or $objects[0].FullName -ne [IO.Path]::GetFullPath("$debug/one/audio.cpp.obj") -or
    $objects[1].FullName -ne [IO.Path]::GetFullPath("$debug/two/audio.cpp.obj")) {
    throw 'Expected only the two distinct Debug objects from the relocated CMake manifest.'
}

$release = Join-Path $game 'yr_game_x64.dir/Release'
$null = New-Item -ItemType Directory -Force -Path "$release/yr_game_x64.tlog"
'C:\src\radio.cpp;C:\original\yr_game_x64.dir\Release\radio.obj' |
    Set-Content -LiteralPath "$release/yr_game_x64.tlog/Cl.items.tlog" -Encoding UTF8
$objects = @(Get-X64GameObjects $fixture Release)
if ($objects.Count -ne 1 -or $objects[0].FullName -ne [IO.Path]::GetFullPath("$release/radio.obj")) {
    throw 'Expected the Release object from the relocated MSBuild list.'
}
