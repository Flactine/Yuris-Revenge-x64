#Requires -Version 5.1
# SPDX-License-Identifier: GPL-3.0-or-later
# Check the linked game itself. The window unit test has a separate manifest.
param([Parameter(Mandatory)][string]$ExecutablePath)
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $ExecutablePath).Path
$mt = (Get-Command mt.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
if (!$mt) {
    $kits = Get-ItemPropertyValue 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots' KitsRoot10
    $mt = Get-ChildItem -Path "$kits\bin\10.*\x64\mt.exe" -File |
        Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName
}
if (!$mt) { throw 'Windows SDK mt.exe is required to verify the game manifest.' }

$temp = [IO.Path]::GetTempFileName()
try {
    & $mt -nologo "-inputresource:$exe;#1" "-out:$temp" | Out-Host
    if ($LASTEXITCODE) { throw "Cannot read the embedded application manifest in $exe" }
    [xml]$manifest = [IO.File]::ReadAllText($temp)
    $ns = [Xml.XmlNamespaceManager]::new($manifest.NameTable)
    $ns.AddNamespace('v3', 'urn:schemas-microsoft-com:asm.v3')
    $ns.AddNamespace('dpi', 'http://schemas.microsoft.com/SMI/2016/WindowsSettings')
    $policy = $manifest.SelectSingleNode('/*/v3:application/v3:windowsSettings/dpi:dpiAwareness', $ns)
    if (!$policy -or ($policy.InnerText.Split(',')[0].Trim() -ne 'PerMonitorV2')) {
        throw "Expected PerMonitorV2 as the first DPI mode in $exe"
    }
} finally {
    Remove-Item -LiteralPath $temp -Force
}
