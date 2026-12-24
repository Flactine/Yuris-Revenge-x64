# SPDX-License-Identifier: GPL-3.0-or-later
# Use an x64 Visual Studio developer shell and existing Release game objects.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory
)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$output = [IO.Path]::GetFullPath($OutputDirectory)
$null = New-Item -ItemType Directory -Force -Path $output
$core = Join-Path $build 'Release/yr_modern_core.lib'
$gameObjects = Join-Path $build 'modern/game/yr_game_x64.dir/Release'
if (!(Test-Path -LiteralPath $core) -or !(Test-Path -LiteralPath $gameObjects)) {
    throw 'Supply a Release Visual Studio build of yr_game_x64.'
}

$fixtureObjects = foreach ($stem in 'frame_trace_capture_check', 'frame_trace_capture', 'frame_trace') {
    $object = Join-Path $output "$stem.obj"
    & cl.exe /nologo /c /std:c++20 /O2 /EHsc /MD /DNDEBUG /DWIN32 /DYR_MODERN_BUILD /Zc:strictStrings- `
        "/I$build/legacy-headers" "/I$PSScriptRoot/.." "/Fo$object" (Join-Path $PSScriptRoot "$stem.cpp") | Out-Host
    if ($LASTEXITCODE) { throw "Failed to compile $stem." }
    '"' + $object + '"'
}
. (Join-Path $PSScriptRoot 'x64_regression_dependencies.ps1')
$gameInputs = Get-X64GameObjects $build |
    ForEach-Object { '"' + $_.FullName + '"' }
$dependencies = Get-X64RegressionDependencies $build
$exe = Join-Path $output 'frame_trace_capture_check.exe'
$response = Join-Path $output 'capture-link.rsp'
$linkArgs = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO',
    ('/OUT:"' + $exe + '"')) + $fixtureObjects + $gameInputs + @('"' + $core + '"') + $dependencies.Libraries
[IO.File]::WriteAllLines($response, $linkArgs, [Text.Encoding]::Unicode)
& link.exe "@$response"
if ($LASTEXITCODE) { throw 'Frame capture fixture link failed.' }

$oldSummary = $env:YR_X64_FRAME_TRACE_SUMMARY
$oldTrace = $env:YR_X64_FRAME_TRACE
$oldStartupTrace = $env:YR_X64_STARTUP_TRACE
$marker = 'Skirmish frame 0: sample complete: 0x00000000'
try {
    $env:YR_X64_FRAME_TRACE_SUMMARY = $null
    $startup = Join-Path $output 'first.startup.log'
    [IO.File]::WriteAllBytes($startup, [byte[]]@())
    foreach ($variant in 'first', 'relocated', 'credits', 'replay-win') {
        $trace = Join-Path $output "$variant.trace"
        $env:YR_X64_FRAME_TRACE = $trace
        $env:YR_X64_STARTUP_TRACE = if ($variant -eq 'first') { $startup } else { $null }
        # A stale trace must never count if the child fails to open its output.
        [IO.File]::WriteAllBytes($trace, [byte[]]@())
        $capture = Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory @($variant)
        $address = if ($variant -eq 'relocated') { '0000000200000000' } else { '0000000100000000' }
        if ($LASTEXITCODE -ne 0 -or -not ($capture -cmatch "^RNG=([0-9a-f]{16}) ADDRESS=$address$")) {
            throw "Fixture failed for $variant (exit $LASTEXITCODE): $capture"
        }
        $rng = $Matches[1]
        $cash = if ($variant -eq 'credits') { 9251 } else { 9250 }
        $lines = Get-Content -LiteralPath $trace
        $outcome = if ($variant -eq 'replay-win') { '00000001' } else { '00000000' }
        $expected = @(
            "F2 0 89abcdef $rng 2 2 $outcome 12345",
            'O 0 902 1 200 512 768 24 70 00000005',
            'O 1 901 1 100 256 512 0 90 00000001',
            'H 0 100 10000 0 -1 1 00000003',
            "H 1 200 $cash 250 5 2 00000008"
        )
        if ($lines.Count -ne 6 -or $lines[5] -cnotmatch '^E [0-9a-f]{16}$' -or
            ($lines[0..4] -join "`n") -cne ($expected -join "`n")) {
            throw "Unexpected initial frame for ${variant}: $($lines -join ' | ')"
        }
        Write-Output "$variant $capture"
    }
    if (@(Get-Content -LiteralPath $startup | Where-Object { $_ -ceq $marker }).Count -ne 1) {
        throw 'A successful sample must produce exactly one startup marker.'
    }

    # Compare all batch boundaries, a mid-match double flush and the partial
    # final batch at process exit with the original synchronous writer.
    $reference = $null
    foreach ($mode in '0', '1') {
        $env:YR_X64_FRAME_TRACE_SUMMARY = $mode
        $env:YR_X64_FRAME_TRACE = Join-Path $output "batches-$mode.trace"
        Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory @('batches') | Out-Null
        if ($LASTEXITCODE) { throw "Trace batch fixture failed for mode $mode" }
        $lines = [IO.File]::ReadAllLines($env:YR_X64_FRAME_TRACE)
        if ($mode -eq '0') {
            $reference = @($lines | Where-Object { $_ -cmatch '^(F2|E) ' })
            if ($reference.Count -ne 6152) { throw 'Unexpected reference count' }
        } elseif ($lines.Count -ne $reference.Count -or ($lines -join "`n") -cne ($reference -join "`n")) {
            throw 'Summary records differ from full capture'
        }
    }
    Write-Output 'All 3076 frame summaries match full capture'
    $env:YR_X64_FRAME_TRACE_SUMMARY = $null

    # A regular file as parent forces the frame writer open to fail.
    $blockedParent = Join-Path $output 'invalid-frame-output.parent'
    [IO.File]::WriteAllBytes($blockedParent, [byte[]]@())
    foreach ($variant in 'frame-disabled', 'frame-unopenable') {
        $startup = Join-Path $output "$variant-$([Guid]::NewGuid()).startup.log"
        $env:YR_X64_STARTUP_TRACE = $startup
        $env:YR_X64_FRAME_TRACE = if ($variant -eq 'frame-unopenable') {
            Join-Path $blockedParent 'invalid.trace'
        } else { $null }

        Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory @('first') | Out-Null
        if ($LASTEXITCODE -ne 0 -or (Test-Path -LiteralPath $startup)) {
            throw "Unexpected frame capture result for $variant."
        }
        Write-Output "$variant produced no completion marker"
    }

    $stem = Join-Path $output "inactive-$([Guid]::NewGuid())"
    $env:YR_X64_STARTUP_TRACE = "$stem.startup.log"
    $env:YR_X64_FRAME_TRACE = "$stem.trace"
    Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory @('inactive')
    if ($LASTEXITCODE -ne 0 -or (Test-Path -LiteralPath "$stem.startup.log") -or (Test-Path -LiteralPath "$stem.trace")) {
        throw 'An inactive skirmish tick must return without producing either trace.'
    }
    Write-Output 'inactive skirmish tick produced neither trace'
} finally {
    $env:YR_X64_FRAME_TRACE_SUMMARY = $oldSummary
    $env:YR_X64_FRAME_TRACE = $oldTrace
    $env:YR_X64_STARTUP_TRACE = $oldStartupTrace
}

$first = Join-Path $output 'first.trace'
$relocated = Join-Path $output 'relocated.trace'
$credits = Join-Path $output 'credits.trace'
$compare = Join-Path $PSScriptRoot 'compare_frame_traces.mjs'
& node $compare $first $relocated
if ($LASTEXITCODE -or (Get-FileHash -LiteralPath $first).Hash -ne (Get-FileHash -LiteralPath $relocated).Hash) {
    throw 'Equivalent captures at different addresses must match byte for byte.'
}
$difference = (& node $compare $first $credits 2>&1 | Out-String).Trim()
if ($LASTEXITCODE -ne 1 -or $difference -cne 'DIFFER: frame 0 house[1] (expected ID 200) credits: expected 9250, actual 9251') {
    throw "Expected the first difference to identify AI credits: $difference"
}
Write-Output $difference
exit 0
