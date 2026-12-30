# SPDX-License-Identifier: GPL-3.0-or-later

function Get-X64GameObjects(
    [string]$BuildDirectory,
    [ValidateSet('Debug', 'Release', 'RelWithDebInfo', 'MinSizeRel')][string]$Configuration = 'Release'
) {
    $game = Join-Path $BuildDirectory 'modern/game'
    $directory = Join-Path $game "yr_game_x64.dir/$Configuration"
    $manifest = Join-Path $game "yr_game_x64-$Configuration.objects"
    if (!(Test-Path -LiteralPath $manifest -PathType Leaf)) {
        # Older VS builds record source;object pairs, including disambiguated
        # names for sources with identical basenames.
        $manifest = Join-Path $directory 'yr_game_x64.tlog/Cl.items.tlog'
    }

    # Rebase copied snapshots onto their own directory, never the donor tree.
    # Leave existence checks to LINK after fixtures have applied replacements.
    if (Test-Path -LiteralPath $manifest -PathType Leaf) {
        $entries = [IO.File]::ReadAllLines($manifest)
    } elseif (Test-Path -LiteralPath "$game/yr_game_x64.vcxproj" -PathType Leaf) {
        # Some VS snapshots omit tracking logs. CMake overrides the default
        # basename only for collisions, using an explicit $(IntDir) path.
        $manifest = Join-Path $game 'yr_game_x64.vcxproj'
        [xml]$project = [IO.File]::ReadAllText($manifest)
        $entries = @(foreach ($source in $project.Project.ItemGroup.ClCompile) {
            if (!$source.Include) { continue }
            if ($source.ObjectFileName) {
                $source.ObjectFileName.Replace('$(IntDir)', "$directory/")
            } else {
                [IO.Path]::Combine($directory, [IO.Path]::GetFileNameWithoutExtension($source.Include) + '.obj')
            }
        })
    } else {
        # Object-only snapshots have no target metadata.
        Write-Warning "No object list for $directory. Use a clean legacy snapshot."
        return Get-ChildItem -LiteralPath $directory -Recurse -File -Filter '*.obj'
    }
    if (!$entries.Count) { throw "Empty object list: $manifest" }
    foreach ($entry in $entries) {
        if ($entry -notmatch "[\\/]yr_game_x64[.]dir[\\/]$Configuration[\\/](.+[.]obj)$" -or
            $Matches[1] -match '(^|[\\/])[.][.]([\\/]|$)|^[/\\]|:') {
            throw "Invalid object path in $manifest - $entry"
        }
        [IO.FileInfo]::new([IO.Path]::Combine($directory, $Matches[1]))
    }
}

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

        # The game loads these APIs at runtime. Regression presenters create
        # their own devices, so include any missing SDK libraries only here.
        $inputs = @($dependencies -split ';' | ForEach-Object { $_.Trim().Trim('"') } | Select-Object -Unique)
        $names = foreach ($item in $inputs) { [IO.Path]::GetFileName($item) }
        foreach ($sdkLibrary in 'd3d11.lib', 'dxgi.lib') {
            if ($names -notcontains $sdkLibrary) { $inputs += $sdkLibrary }
        }
        $libraries = @(foreach ($library in $inputs) {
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
            }
            # LINK splits response files on whitespace, including bare names
            # looked up via LIB. Emit exactly one pair of quotes per library.
            '"' + $library + '"'
        })

        # Native fixtures link the same delayed codecs as the game. MSVC
        # import archives can live in the build tree, separate from the SDK.
        if ($configurationGroup.Link.SelectSingleNode("*[local-name()='DelayLoadDLLs']")) {
            foreach ($dll in ($configurationGroup.Link.DelayLoadDLLs -split ';')) {
                if ($dll -match '^(avformat|avcodec|avutil|swscale|swresample)-\d+\.dll$') {
                    $libraries += "/DELAYLOAD:$dll"
                }
            }
            $root = Select-String -LiteralPath (Join-Path $BuildDirectory 'CMakeCache.txt') -Pattern '^FFmpeg_ROOT:[^=]+=(.+)$' |
                Select-Object -First 1
            if ($root) { $runtimeDirectory = Join-Path $root.Matches[0].Groups[1].Value 'bin' }
        }
    } else {
        # Retain support for older builds saved as an object and header snapshot.
        $libraries = 'kernel32.lib', 'user32.lib', 'gdi32.lib', 'winmm.lib', 'ole32.lib',
            'oleaut32.lib', 'uuid.lib', 'comsuppw.lib', 'comctl32.lib', 'shell32.lib',
            'advapi32.lib', 'version.lib', 'ws2_32.lib', 'wsock32.lib', 'iphlpapi.lib', 'dxguid.lib',
            'dsound.lib', 'imm32.lib'
        if (Get-X64GameObjects $BuildDirectory $Configuration |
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
                foreach ($component in 'avformat', 'avcodec', 'avutil', 'swresample', 'swscale') {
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
