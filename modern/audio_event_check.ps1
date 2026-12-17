# Run in an x64 MSVC developer shell with CMake's generated headers.
param(
    [Parameter(Mandatory)][string]$LegacyHeaders,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [switch]$Benchmark
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$headers = (Resolve-Path -LiteralPath $LegacyHeaders).Path
New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null
$sources = @('auddev', 'audchanl', 'audattr', 'audlevel', 'audlists', 'audsrc', 'audtimer',
    'audmpool', 'audcache', 'audevent') | ForEach-Object { "$repo/src/wpaudio/$_.cpp" }
# The fixture includes drv_dsnd.cpp to call its private decoder and transfer functions.
Push-Location -LiteralPath $OutputDirectory
try {
    & cl.exe /nologo /O2 /Ob1 /MD /Gy /Gw /EHsc /std:c++20 /Zc:strictStrings- /DNDEBUG /DWIN32 /DYR_MODERN_BUILD `
        /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_WARNINGS "/I$headers" "/I$headers/vqalib" `
        "/I$repo/modern" "/I$repo/src/wpaudio" "$repo/modern/audio_event_check.cpp" "$repo/src/random.cpp" `
        @sources /Fe:audio_event_check.exe /link /MACHINE:X64 /OPT:REF dsound.lib winmm.lib
    if ($LASTEXITCODE -ne 0) { throw 'Audio event fixture build failed' }
    if ($Benchmark) { & .\audio_event_check.exe --bench } else { & .\audio_event_check.exe }
    if ($LASTEXITCODE -ne 0) { throw "Audio event fixture failed ($LASTEXITCODE)" }
} finally {
    Pop-Location
}
