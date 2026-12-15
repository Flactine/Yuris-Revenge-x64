# SPDX-License-Identifier: GPL-3.0-or-later

function Get-X64RegressionDependencies(
    [string]$BuildDirectory,
    [ValidateSet('Debug', 'Release', 'RelWithDebInfo')][string]$Configuration = 'Release'
) {
    $gameDir = Join-Path $BuildDirectory 'modern/game'
    $projectFile = Join-Path $gameDir 'yr_game_x64.vcxproj'
    $runtimeDirectory = $null

    if (Test-Path -LiteralPath $projectFile -PathType Leaf) {
        # Use the real target's SDK/import libraries, including absolute FFmpeg paths.
        [xml]$project = Get-Content -LiteralPath $projectFile -Raw
        $configurationGroup = $project.Project.ItemDefinitionGroup |
            Where-Object { $_.Condition -match "==\s*'${Configuration}[|]x64'" } |
            Select-Object -First 1
        $dependencies = $configurationGroup.Link.AdditionalDependencies
        if (!$dependencies) { throw "$Configuration x64 link dependencies are absent from $projectFile." }

        $libraries = foreach ($dependency in ($dependencies -split ';' | Select-Object -Unique)) {
            $library = $dependency.Trim()
            if (!$library -or $library -eq '%(AdditionalDependencies)' -or
                [IO.Path]::GetFileName($library) -eq 'yr_modern_core.lib') {
                continue
            }
            if ($library -match '[\\/]') {
                if (![IO.Path]::IsPathRooted($library)) { $library = Join-Path $gameDir $library }
                $library = (Resolve-Path -LiteralPath $library).Path
                if ([IO.Path]::GetFileName($library) -match '^(lib)?avformat[.]lib$') {
                    $runtimeDirectory = Join-Path (Split-Path (Split-Path $library -Parent) -Parent) 'bin'
                }
                '"' + $library + '"'
            } else {
                $library
            }
        }
    } else {
        # Retain support for older builds saved as an object and header snapshot.
        $libraries = 'kernel32.lib', 'user32.lib', 'gdi32.lib', 'winmm.lib', 'ole32.lib',
            'oleaut32.lib', 'uuid.lib', 'comsuppw.lib', 'comctl32.lib', 'shell32.lib',
            'advapi32.lib', 'version.lib', 'ws2_32.lib', 'wsock32.lib', 'dxguid.lib',
            'dsound.lib', 'imm32.lib'
        $objects = Join-Path $gameDir "yr_game_x64.dir/$Configuration"
        if (Get-ChildItem -LiteralPath $objects -Recurse -File -Filter 'game_display*.obj' |
            Where-Object Name -in 'game_display.obj', 'game_display.cpp.obj' | Select-Object -First 1) {
            $libraries += 'd3d11.lib', 'dxgi.lib', 'd3dcompiler.lib', 'dwrite.lib'
        } else {
            $libraries += 'ddraw.lib'
        }

        $cache = Join-Path $BuildDirectory 'CMakeCache.txt'
        if (Test-Path -LiteralPath $cache -PathType Leaf) {
            $rootEntry = Select-String -LiteralPath $cache -Pattern '^FFmpeg_ROOT:[^=]+=(.+)$' |
                Select-Object -First 1
            if ($rootEntry) {
                $ffmpeg = $rootEntry.Matches[0].Groups[1].Value
                $runtimeDirectory = Join-Path $ffmpeg 'bin'
                $libraries += 'xaudio2.lib'
                foreach ($component in 'avformat', 'avcodec', 'avutil', 'swscale') {
                    $path = Join-Path $ffmpeg "lib/$component.lib"
                    $libraries += '"' + (Resolve-Path -LiteralPath $path).Path + '"'
                }
            }
        }
    }

    return [pscustomobject]@{ Libraries = $libraries; RuntimeDirectory = $runtimeDirectory }
}

function Invoke-X64RegressionFixture([string]$Executable, [string]$RuntimeDirectory, [string[]]$Arguments) {
    $previousPath = $env:PATH
    try {
        if ($RuntimeDirectory) { $env:PATH = "$RuntimeDirectory;$previousPath" }
        & $Executable @Arguments
    } finally {
        $env:PATH = $previousPath
    }
}
