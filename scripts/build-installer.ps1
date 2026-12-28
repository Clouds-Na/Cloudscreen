param(
    [string]$OutputDirectory = 'build/release-1.0.0',
    [string]$Compiler = 'D:\Tool\InnoSetup\7\ISCC.exe'
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$out = (Resolve-Path $OutputDirectory).Path
$zip = Join-Path $out 'C_Screen-Windows-x64.zip'
$manifest = Join-Path $out 'SHA256SUMS.txt'
$lines = Get-Content $manifest | Where-Object { $_ -notmatch '  C_Screen-Setup-x64\.exe$' }
$zipHash = (Get-FileHash $zip).Hash.ToLowerInvariant()
if ($lines -notcontains "$zipHash  C_Screen-Windows-x64.zip") { throw 'Portable ZIP checksum mismatch' }
$dir = Join-Path $PWD "build/installer-$([guid]::NewGuid())"
Expand-Archive -LiteralPath $zip -DestinationPath $dir
$payload = Join-Path $dir 'C_Screen'
if (!(Test-Path "$payload/C_Screen.exe")) { throw 'Missing executable' }
$version = [regex]::Match((Get-Content CMakeLists.txt -Raw),'project\(C_Screen VERSION ([0-9.]+)').Groups[1].Value
if (!$version) { throw 'Missing CMake version' }
& $Compiler /Qp "/DAppVersion=$version" "/DPayload=$payload" "/O$out" scripts/installer.iss
if ($LASTEXITCODE) { throw "ISCC failed: $LASTEXITCODE" }
$hash = (Get-FileHash "$out/C_Screen-Setup-x64.exe").Hash.ToLowerInvariant()
@($lines) + "$hash  C_Screen-Setup-x64.exe" | Set-Content $manifest -Encoding ascii
Get-Content $manifest
