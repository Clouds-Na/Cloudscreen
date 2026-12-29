param(
    [string]$OutputDirectory = 'build/release-3.0.1',
    [string]$Compiler = 'D:\Tool\InnoSetup\7\ISCC.exe'
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$out = (Resolve-Path $OutputDirectory).Path
$zip = Join-Path $out 'Cloudscreen-Windows-x64.zip'
$manifest = Join-Path $out 'SHA256SUMS.txt'
$lines = Get-Content $manifest | Where-Object { $_ -notmatch '  Cloudscreen-Setup-x64\.exe$' }
$zipHash = (Get-FileHash $zip).Hash.ToLowerInvariant()
if ($lines -notcontains "$zipHash  Cloudscreen-Windows-x64.zip") { throw 'Portable ZIP checksum mismatch' }
$dir = Join-Path $PWD "build/installer-$([guid]::NewGuid())"
Expand-Archive -LiteralPath $zip -DestinationPath $dir
$payload = Join-Path $dir 'Cloudscreen'
if (!(Test-Path "$payload/Cloudscreen.exe")) { throw 'Missing executable' }
$version = [regex]::Match((Get-Content CMakeLists.txt -Raw),'project\(Cloudscreen VERSION ([0-9.]+)').Groups[1].Value
if (!$version) { throw 'Missing CMake version' }
& $Compiler /Qp "/DAppVersion=$version" "/DPayload=$payload" "/O$out" scripts/installer.iss
if ($LASTEXITCODE) { throw "ISCC failed: $LASTEXITCODE" }
$hash = (Get-FileHash "$out/Cloudscreen-Setup-x64.exe").Hash.ToLowerInvariant()
@($lines) + "$hash  Cloudscreen-Setup-x64.exe" | Set-Content $manifest -Encoding ascii
Get-Content $manifest
